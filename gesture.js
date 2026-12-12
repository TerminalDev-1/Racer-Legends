// Palm landmarks only. MediaPipe's image z uses the same scale as x.
// Including depth prevents a wrist tilt from looking like a pullback.
export function measure(points, aspect, world) {
  const dist = (i, j) =>
    Math.hypot(
      (points[i].x - points[j].x) * aspect,
      points[i].y - points[j].y,
      ((points[i].z ?? 0) - (points[j].z ?? 0)) * aspect,
    );
  const size =
    (dist(0, 9) + dist(5, 17) + dist(0, 5) + dist(0, 17) + dist(0, 13)) / 5;
  const length = world
    ? (i, j) =>
        Math.hypot(
          world[i].x - world[j].x,
          world[i].y - world[j].y,
          world[i].z - world[j].z,
        )
    : dist;
  const extended = [8, 12, 16, 20].filter((i) => {
    const reach = length(i, i - 3);
    const path = length(i, i - 1) + length(i - 1, i - 2) + length(i - 2, i - 3);
    return length(i, 0) > length(i - 2, 0) * 1.14 && reach >= path * 0.84;
  }).length;
  return {
    size,
    pose: extended >= 3 ? "open" : extended <= 1 ? "fist" : "relaxed",
  };
}

// Acquire a right hand, then associate by palm position during brief label flips.
export class RightHand {
  select(result, now) {
    const centers = result.landmarks.map((p) =>
      [5, 9, 13, 17].reduce(
        (c, i) => [c[0] + p[i].x / 4, c[1] + p[i].y / 4],
        [0, 0],
      ),
    );
    let index = -1,
      best = Infinity;
    centers.forEach(([x, y], i) => {
      const right = result.handedness[i]?.[0]?.categoryName === "Right";
      const delta = this.center
        ? Math.hypot(x - this.center[0], y - this.center[1])
        : 1;
      if (!right && !(now - this.confirmed < 650 && delta < 0.14)) return;
      const score = delta + (right ? 0 : 0.04);
      if (score < best) {
        index = i;
        best = score;
      }
    });
    if (index >= 0) {
      this.center = centers[index];
      if (result.handedness[index][0].categoryName === "Right")
        this.confirmed = now;
    }
    return index;
  }
}

export class Driver {
  constructor() {
    this.reset();
  }
  reset() {
    this.last = this.poseSince = -Infinity;
    this.action = "Coast";
    this.pose = "relaxed";
    this.votes = [];
    this.samples = [];
    this.resetMotion();
  }
  resetMotion(size) {
    this.history = [];
    this.high = this.low = size;
    this.boostUntil = 0;
    this.retreat = 0;
  }
  output(now) {
    // Never continue powering the car on stale video.
    return now - this.last > 260 ? "Coast" : this.action;
  }
  sample({ size, pose }, now) {
    if (!(size > 0)) return this.output(now);
    const gap = now - this.last;
    if (gap > 1200 && this.action !== "Brake") this.reset();
    if (gap > 260) {
      this.samples = [];
      this.votes = [];
      if (this.action !== "Brake") this.action = "Coast";
      this.resetMotion();
    }
    this.last = now;
    this.votes.push(pose);
    if (this.votes.length > 3) this.votes.shift();
    const previous = this.pose;
    if (pose !== "relaxed" && this.votes.filter((p) => p === pose).length >= 2)
      this.pose = pose;
    const changed = this.pose !== previous;
    if (changed) {
      this.poseSince = now;
      const approach = this.history.filter((f) => now - f.time < 220);
      this.samples = [];
      this.resetMotion();
      if (this.pose === "fist") {
        this.action = "Drive";
        this.history = approach;
      } else if (previous === "fist") this.action = "Brake";
    }
    // Hold the confirmed command during ambiguous fingers and single-frame
    // pose changes. Never use those samples to set a new depth reference.
    if (pose !== this.pose && pose !== "relaxed" && this.pose !== "relaxed")
      return this.action;
    if (now >= this.boostUntil && this.action === "Boost")
      this.action = "Drive";
    this.samples.push(size);
    if (this.samples.length > 3) this.samples.shift();
    if (this.samples.length < 3) return this.action;
    const depth = [...this.samples].sort((a, b) => a - b)[1];
    // During closure the palm can shorten even when the wrist stays put.
    // Establish the resting distance after this brief transition.
    if (now - this.poseSince < 225) {
      this.high = this.low = depth;
    }
    this.high = Math.max(this.high ?? depth, depth);
    this.low = Math.min(this.low ?? depth, depth);
    this.history = this.history.filter((f) => now - f.time < 320);
    this.history.push({ time: now, depth });
    this.retreat = 1 - depth / this.high;
    // A brake persists through pose noise and tracking gaps until the next
    // confirmed close or forward stroke. Never use a held fist to override it.
    if (this.action === "Brake") {
      if (depth > this.low * 1.14) {
        this.resetMotion(depth);
        this.action = "Drive";
      }
    } else if (this.retreat >= 0.085) {
      this.resetMotion(depth);
      this.action = "Brake";
    } else {
      const rise = depth / Math.min(...this.history.map((f) => f.depth));
      if (this.pose === "fist" && rise > 1.21 && now >= this.boostUntil)
        this.boostUntil = now + 1400;
      if (now < this.boostUntil) this.action = "Boost";
      else if (this.pose === "fist" || depth > this.low * 1.1)
        this.action = "Drive";
    }
    return this.action;
  }
}
