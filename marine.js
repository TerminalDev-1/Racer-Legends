import { angle } from "./navigation.js";
import { NORTH, SOUTH } from "./river.js";
import { wet } from "./voyage.js";

// The river police. They come for anybody who goes through a railing, every
// time. Stopping next to them ends in an arrest, 140 metres of open water for
// five seconds ends the chase, like on the road.
export const FAR = 140,
  CLEAR = 5,
  HOLD = 3,
  SPRINT = 24, // how long their engines take being flat out
  WARNING = 6; // seconds of shouting before anybody shoots
// They carry rifles. Past 48 metres they hold their fire, and alongside they
// put the gun down and try to board.
export const RIFLE = { range: 48, burst: 3, every: 0.16, pause: 1.9, spread: 0.035, team: "police", power: 6 };
const clamp = (v, a, b) => Math.max(a, Math.min(b, v));
const away = (a, b) => Math.hypot(a.x - b.x, a.z - b.z);

export class Marine {
  constructor(emit = () => {}) {
    this.emit = emit;
    this.reset();
  }
  reset() {
    this.phase = ""; // "", called or chase
    this.boats = [];
    this.leaving = [];
    this.t = this.hold = this.far = this.seconds = this.range = 0;
    this.hull = 100;
  }
  get fleet() {
    return [...this.boats, ...this.leaving];
  }
  call(delay = 6) {
    if (this.phase) return;
    this.phase = "called";
    this.t = delay;
    this.hold = this.far = this.seconds = 0;
    this.hull = 100;
    this.warned = false;
    this.emit("called");
  }
  // The boats with somebody aiming at the player right now.
  shooters(me) {
    if (this.phase !== "chase" || this.seconds < WARNING || Math.hypot(me.v.x, me.v.z) < 2.4 || !this.hull) return [];
    return this.boats.filter((b) => away(b, me) > 9);
  }
  // A round through the hull. At nothing left the engine is gone, and that is
  // the end of it.
  struck(power) {
    if (!this.hull) return;
    this.hull = Math.max(0, this.hull - power);
    if (!this.hull) this.emit("dead");
  }
  // One from behind and one from ahead, along the river.
  spawn(me) {
    const back = Math.cos(me.yaw) >= 0 ? 1 : -1;
    this.boats = [back, -back].map((way, i) => {
      let z = me.z + way * (i ? 150 : 105);
      if (z < NORTH + 30 || z > SOUTH - 30) z = me.z - way * (i ? 190 : 150);
      let x = me.x;
      for (let d = 0; d < 120 && !wet(x, z, 4); d += 2) x = wet(me.x - d, z, 4) ? me.x - d : me.x + d;
      return { x, z, yaw: Math.atan2(x - me.x, z - me.z), speed: 10, spin: 0, police: true, active: true, id: -900 - i, lane: i ? 5.5 : -5.5 };
    });
  }
  // The player is off the water, or under arrest.
  stand(reason) {
    if (!this.phase) return;
    this.phase = "";
    this.leaving = this.boats.map((b) => ({ ...b, active: false, t: 0 }));
    this.boats = [];
    this.emit(reason);
  }
  steer(b, goal, want, dt, others) {
    const heading = Math.atan2(b.x - goal.x, b.z - goal.z);
    // The first course that is free, starting with the direct one.
    let best = b.yaw;
    for (const off of [0, 0.3, -0.3, 0.6, -0.6, 1, -1, 1.5, -1.5, 2.2, -2.2, 3.1]) {
      const a = heading + off,
        look = Math.max(6, b.speed * 1.3);
      let free = true;
      for (let d = 3; d <= look && free; d += 2.5) {
        const p = { x: b.x - Math.sin(a) * d, z: b.z - Math.cos(a) * d };
        if (away(p, goal) < 3) break;
        free = wet(p.x, p.z, 1.9) && others.every((o) => away(o, p) > 4.6);
      }
      if (free) {
        best = a;
        break;
      }
    }
    const turn = angle(best - b.yaw);
    b.spin += (clamp(turn * 2.4, -1.35, 1.35) - b.spin) * Math.min(1, dt * 4);
    b.yaw += b.spin * dt;
    // Off the throttle in a sharp bend.
    const speed = want * (Math.abs(turn) > 1 ? 0.45 : 1);
    b.speed += clamp(speed - b.speed, -11 * dt, 9.5 * dt);
    const to = { x: b.x - Math.sin(b.yaw) * b.speed * dt, z: b.z - Math.cos(b.yaw) * b.speed * dt };
    if (wet(to.x, to.z, 1.8) || !wet(b.x, b.z, 1.8)) Object.assign(b, to);
    else b.speed *= Math.exp(-6 * dt);
  }
  // `me` is the player's boat { x, z, yaw, v:{x,z} }, `top` its top speed.
  // Returns the push it gets from a police boat against it, if any.
  update(dt, me, top) {
    for (const b of this.leaving) {
      b.t += dt;
      this.steer(b, { x: b.x - Math.sin(b.yaw) * 40, z: b.z + (b.z > me.z ? 40 : -40) }, 13, dt, []);
    }
    this.leaving = this.leaving.filter((b) => b.t < 25 && away(b, me) < 240);
    if (this.phase === "called") {
      if ((this.t -= dt) <= 0) {
        this.phase = "chase";
        this.spawn(me);
        this.emit("chase");
      }
      return null;
    }
    if (this.phase !== "chase") return null;
    this.seconds += dt;
    const pace = Math.hypot(me.v.x, me.v.z),
      c = Math.cos(me.yaw),
      s = Math.sin(me.yaw);
    if (this.seconds >= WARNING && pace >= 2.4 && !this.warned) {
      this.warned = true;
      this.emit("fire");
    }
    let shove = null;
    this.boats.forEach((b, i) => {
      const gap = away(b, me),
        lead = clamp(gap / 26, 0, 1.6);
      // Close in on either side, a little ahead, so the two box the car in.
      const beside = gap < 34 ? 1 : 0.2,
        front = gap < 34 ? (i ? 4 : 1) : 0;
      const goal = {
        x: me.x + me.v.x * lead + beside * b.lane * c - front * s,
        z: me.z + me.v.z * lead - beside * b.lane * s - front * c,
      };
      const reach = away(b, goal),
        flat = top * (this.seconds < SPRINT ? 1.04 : 0.86),
        want = gap > 34 ? flat : clamp(pace + (reach - 1.5) * 0.9, pace < 3 ? 0 : 3, flat);
      this.steer(b, goal, want, dt, this.boats.filter((o) => o !== b));
      // Hull against hull.
      const near = away(b, me);
      if (near < 3.9) {
        const nx = (me.x - b.x) / (near || 1),
          nz = (me.z - b.z) / (near || 1);
        const closing = -(nx * (me.v.x + Math.sin(b.yaw) * b.speed) + nz * (me.v.z + Math.cos(b.yaw) * b.speed));
        const out = { x: b.x - nx * (3.95 - near), z: b.z - nz * (3.95 - near) };
        if (wet(out.x, out.z, 1.7)) Object.assign(b, out);
        if (closing > 0.5) {
          b.speed *= 0.72;
          shove = { x: nx * closing * 0.8, z: nz * closing * 0.8, closing, normal: { x: nx, z: nz }, at: { x: me.x - nx * 1.9, z: me.z - nz * 1.9 }, boat: b };
          this.emit("bump", shove);
        }
      }
    });
    this.range = Math.round(Math.min(...this.boats.map((b) => away(b, me))));
    this.hold = pace < 2.4 && this.range < 11 ? this.hold + dt : 0;
    this.far = this.range > FAR ? this.far + dt : 0;
    if (this.hold >= HOLD) this.stand("bust");
    else if (this.far >= CLEAR) this.stand("lost");
    return shove;
  }
  get instruction() {
    if (this.phase === "called") return "River police are on their way";
    if (this.phase !== "chase") return "";
    if (this.hold > 0) return "Hold still · " + Math.ceil(HOLD - this.hold) + "s";
    if (!this.hull) return "Engine shot out";
    const state = this.hull < 100 ? "Hull " + this.hull + "%" : this.warned ? "Weave or outrun them" : "Stop now or outrun them";
    return (this.range > RIFLE.range && this.warned ? "Out of their range · " : "Police boats · " + state + " · ") + (this.range > 10 ? Math.round(this.range / 5) * 5 : this.range) + " m";
  }
}
