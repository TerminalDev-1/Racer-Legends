import { EAST, SLIP, WATER, WEST, afloat, launch, slipAt, slipHeight, slips, surface } from "./river.js";

// The car in and on the water. Straight through the railing, down, under,
// and up again as a boat. Nothing here is random: driving into the railing at
// about 9 mph or more always goes through.
export const FLOAT = -0.12, // how deep the hull sits in the water
  DEEP = WATER - 3.5, // where the hull unfolds
  GRAVITY = 9.8,
  PADDLE = 14; // metres down a slipway where the tyres stop touching
const SINK = 2.3,
  TURN = 2.7,
  RISE = 1.5;
const clamp = (v, a, b) => Math.max(a, Math.min(b, v));
const smooth = (t) => {
  const k = clamp(t, 0, 1);
  return k * k * (3 - 2 * k);
};
// Open water for a boat: not the bank, nothing standing in it, and not the
// side of a slipway.
export function wet(x, z, r = 1.7) {
  if (!afloat(x, z, r)) return false;
  return !slips.some((s) => {
    const along = (x - s.x) * s.out;
    return along < PADDLE + r && Math.abs(z - s.z) < SLIP + r;
  });
}
// The closest open water to a point, looking further and further out.
export function open(x, z, r = 3) {
  if (wet(x, z, r)) return { x, z };
  for (let d = 1; d < 90; d += 1.5)
    for (let i = 0; i < 24; i++) {
      const a = (i * Math.PI) / 12,
        p = { x: x + d * Math.cos(a), z: z + d * Math.sin(a) };
      if (wet(p.x, p.z, r)) return p;
    }
  return { x: clamp(x, WEST + 20, EAST - 40), z };
}

export class Voyage {
  constructor(emit = () => {}) {
    this.emit = emit;
    this.reset();
  }
  reset() {
    this.mode = ""; // "", glide, fall, sink, turn, rise or boat
    this.t = 0;
    this.k = 0; // how far the hull is unfolded
    this.y = this.pitch = this.roll = this.lift = 0;
    this.v = { x: 0, z: 0 };
    this.spin = 0;
    this.plan = null;
    this.clock = 0;
  }
  // In the cutscene, where nobody steers.
  get film() {
    return !!this.mode && this.mode !== "boat";
  }
  get boat() {
    return this.mode === "boat";
  }
  get speed() {
    return Math.hypot(this.v.x, this.v.z);
  }
  // Whether a car going this way goes through a railing. `v` in metres per second.
  dive(vehicle, v, reverse = false) {
    if (this.mode) return false;
    const plan = launch(vehicle, v, reverse);
    if (!plan) return false;
    // Quick enough to clear the wall, slow enough to see it happen.
    const way = reverse ? -1 : 1,
      pace = clamp(v, 10, 21),
      dir = { x: -Math.sin(vehicle.yaw) * way, z: -Math.cos(vehicle.yaw) * way };
    const left = Math.hypot(plan.hit.x - vehicle.x, plan.hit.z - vehicle.z);
    Object.assign(this, {
      mode: "glide",
      t: 0,
      k: 0,
      y: 0,
      pitch: 0,
      roll: 0,
      lift: 0,
      spin: 0,
      v: { x: dir.x * pace, z: dir.z * pace },
      plan: { ...plan, dir, way, left, from: { x: vehicle.x, z: vehicle.z }, yaw: vehicle.yaw },
    });
    this.emit("glide", this.plan);
    return true;
  }
  // Down a slipway, the tyres let go and the hull comes out without a fuss.
  float(vehicle, v) {
    Object.assign(this, { mode: "boat", t: 0, spin: 0, lift: 0, plan: null });
    this.v = { x: -Math.sin(vehicle.yaw) * v, z: -Math.cos(vehicle.yaw) * v };
    this.emit("float");
  }
  // Straight to the boat, for whoever has seen it before.
  skip(vehicle) {
    if (!this.film) return;
    if (this.mode === "glide") this.emit("rail", this.plan);
    const { hit, normal } = this.plan;
    const under = this.mode === "glide" || this.mode === "fall" ? { x: hit.x + normal.x * 11, z: hit.z + normal.z * 11 } : vehicle;
    Object.assign(vehicle, open(under.x, under.z));
    this.settle();
  }
  settle() {
    Object.assign(this, { mode: "boat", t: 0, k: 1, y: WATER + FLOAT, pitch: 0, roll: 0, lift: 0, spin: 0, v: { x: 0, z: 0 }, plan: null });
    this.emit("boat");
  }
  next(mode) {
    this.mode = mode;
    this.t = 0;
  }
  // Moves `vehicle`. `controls` are { move, turn }, `craft` is { top, go, grip }
  // with the top speed in metres per second.
  update(dt, vehicle, controls, craft, rough = 0) {
    this.clock += dt;
    if (!this.mode) return this.ashore(dt, vehicle);
    if (this.boat) return this.sail(dt, vehicle, controls, craft, rough);
    // Slow motion from the railing until the car has tipped over.
    const { plan } = this;
    const rate = this.mode === "fall" && this.t < 0.34 ? 0.3 : 1;
    const h = dt * rate;
    this.t += h;
    if (this.mode === "glide") {
      vehicle.x += this.v.x * h;
      vehicle.z += this.v.z * h;
      // Up the kerb and across the promenade.
      this.y = 0.13 * smooth(this.t * 9);
      this.pitch = 0.05 * Math.sin(Math.min(1, this.t * 6) * Math.PI) * plan.way;
      const gone = Math.hypot(vehicle.x - plan.from.x, vehicle.z - plan.from.z);
      if (gone >= plan.left - 2.2) {
        this.emit("rail", plan);
        this.next("fall");
        this.lift = 1.6;
      }
    } else if (this.mode === "fall") {
      vehicle.x += this.v.x * h;
      vehicle.z += this.v.z * h;
      this.lift -= GRAVITY * h;
      this.y += this.lift * h;
      this.pitch = -0.62 * smooth(this.t / 1.15) * plan.way;
      this.roll = 0.13 * smooth(this.t / 1.1);
      if (this.y < WATER - 0.1) {
        this.emit("splash", { x: vehicle.x, z: vehicle.z, power: 1 });
        this.home = open(vehicle.x + this.v.x * 0.25, vehicle.z + this.v.z * 0.25);
        this.start = { x: vehicle.x, z: vehicle.z, y: this.y, pitch: this.pitch, roll: this.roll };
        this.next("sink");
      }
    } else if (this.mode === "sink") {
      const s = this.start,
        u = this.t / SINK,
        e = 1 - (1 - clamp(u, 0, 1)) ** 2.2;
      vehicle.x = s.x + (this.home.x - s.x) * e;
      vehicle.z = s.z + (this.home.z - s.z) * e;
      this.y = s.y + (DEEP - s.y) * smooth(u) ** 0.8;
      this.pitch = s.pitch * (1 - smooth((u - 0.25) / 0.75)) + 0.04 * Math.sin(this.t * 2);
      this.roll = s.roll + 0.16 * Math.sin(u * Math.PI) - (s.roll * smooth(u));
      if (u >= 1) {
        this.emit("unfold");
        this.next("turn");
      }
    } else if (this.mode === "turn") {
      this.k = smooth((this.t - 0.25) / (TURN - 0.7));
      this.y = DEEP + 0.14 * Math.sin(this.t * 1.7);
      this.pitch = 0.05 * Math.sin(this.t * 1.3);
      this.roll = 0.05 * Math.sin(this.t * 1.9);
      if (this.t >= TURN) {
        this.k = 1;
        this.emit("rise");
        this.next("rise");
      }
    } else if (this.mode === "rise") {
      const u = this.t / RISE,
        was = this.y;
      // Out of the water like a cork, and back down on it.
      this.y = DEEP + (WATER + 1.05 - DEEP) * smooth(Math.min(1, u)) ** 1.15;
      this.pitch = 0.42 * Math.sin(Math.min(1, u) * Math.PI * 0.85);
      if (was < WATER - 0.4 && this.y >= WATER - 0.4) this.emit("breach", { x: vehicle.x, z: vehicle.z, power: 0.8 });
      if (u >= 1) {
        this.k = 1;
        this.next("boat");
        this.lift = 0;
        // A little way on, so it does not just sit there.
        const pace = 5;
        this.v = { x: -Math.sin(vehicle.yaw) * pace, z: -Math.cos(vehicle.yaw) * pace };
        this.emit("boat");
      }
    }
  }
  // On tyres: the height of a slipway, and the hull folding away.
  ashore(dt, vehicle) {
    this.k = Math.max(0, this.k - dt / 1.1);
    const on = slipAt(vehicle.x, vehicle.z),
      facing = -Math.sin(vehicle.yaw) * (on?.slip.out ?? 0);
    const want = on && on.along > 0 ? slipHeight(on.along) : 0,
      tilt = on && on.along > 1 ? -0.183 * facing : 0;
    this.y = on ? want : this.y * Math.exp(-9 * dt);
    this.pitch += (tilt - this.pitch) * Math.min(1, dt * 7);
    this.roll *= Math.exp(-7 * dt);
    if (Math.abs(this.y) < 0.001) this.y = 0;
    if (Math.abs(this.pitch) < 0.0005) this.pitch = 0;
  }
  sail(dt, vehicle, { move = 0, turn = 0 }, { top, go = 1, grip = 1 }, rough) {
    this.t += dt;
    this.k = Math.min(1, this.k + dt / 1.2);
    const sin = Math.sin(vehicle.yaw),
      cos = Math.cos(vehicle.yaw);
    let ahead = -this.v.x * sin - this.v.z * cos,
      side = this.v.x * cos - this.v.z * sin;
    const push = 8.5 * go;
    if (move > 0) ahead += push * dt * (ahead < 0 ? 1.6 : 1 - Math.min(1, ahead / top) ** 2.2);
    else if (move < 0) ahead = ahead > 0.3 ? Math.max(0, ahead - 10 * dt) : Math.max(-5, ahead - 4 * dt);
    else ahead *= Math.exp(-0.42 * dt);
    if (ahead > top) ahead += (top - ahead) * Math.min(1, dt * 1.5);
    // It slides through a bend and then bites.
    side *= Math.exp(-(0.9 + 0.55 * grip) * dt);
    const bite = Math.min(1, Math.abs(ahead) / 4) * Math.sign(ahead || 1),
      want = (turn * bite * (0.75 + 0.4 * grip)) / (1 + (ahead / 30) ** 2);
    this.spin += (want - this.spin) * Math.min(1, dt * 3.4);
    vehicle.yaw += this.spin * dt;
    const s = Math.sin(vehicle.yaw),
      c = Math.cos(vehicle.yaw);
    this.v = { x: -s * ahead + c * side, z: -c * ahead - s * side };
    const to = { x: vehicle.x + this.v.x * dt, z: vehicle.z + this.v.z * dt };
    // Onto a slipway, heading up it, the tyres touch and it is a car again.
    const ramp = slipAt(to.x, to.z, 1);
    if (ramp && ramp.along < PADDLE && this.v.x * ramp.slip.out < 0 && -s * ramp.slip.out < -0.7) {
      Object.assign(vehicle, to);
      const pace = Math.max(3, ahead);
      this.mode = "";
      this.v = { x: 0, z: 0 };
      this.emit("land", { speed: pace, slip: ramp.slip });
      return;
    }
    const mouth = ramp && -s * ramp.slip.out < -0.4 && afloat(to.x, to.z, 1.2);
    if (wet(to.x, to.z) || mouth || !wet(vehicle.x, vehicle.z)) Object.assign(vehicle, to);
    else this.bounce(vehicle, to);
    // Ride the swell that is drawn, nose up under power and leaning into bends.
    const w = surface(vehicle.x, vehicle.z, this.clock, rough),
      plane = clamp(ahead / top, 0, 1),
      chop = 1 + 0.045 * Math.abs(ahead);
    const level = w.y + FLOAT + 0.2 * plane;
    this.lift += ((level - this.y) * 62 - this.lift * 7.5) * dt;
    this.y += this.lift * dt;
    const rise = (-w.sx * s - w.sz * c) * chop,
      bank = (w.sx * c - w.sz * s) * chop;
    const pitch = rise + (move > 0 ? 0.11 : 0.02) * plane + (move > 0 ? 0.08 * Math.max(0, 1 - plane * 1.4) * Math.min(1, ahead / 4) : 0) - (move < 0 && ahead > 2 ? 0.06 : 0),
      roll = bank + this.spin * 0.26 * Math.min(1, Math.abs(ahead) / 10);
    this.pitch += (pitch - this.pitch) * Math.min(1, dt * 5);
    this.roll += (roll - this.roll) * Math.min(1, dt * 5);
  }
  // Off the wall, a pier or a jetty.
  bounce(vehicle, to) {
    let nx = 0,
      nz = 0;
    for (let i = 0; i < 24; i++) {
      const a = (i * Math.PI) / 12;
      if (!wet(to.x + Math.cos(a) * 1.1, to.z + Math.sin(a) * 1.1)) continue;
      nx += Math.cos(a);
      nz += Math.sin(a);
    }
    const l = Math.hypot(nx, nz);
    if (l < 0.01) {
      this.v = { x: 0, z: 0 };
      return;
    }
    const normal = { x: nx / l, z: nz / l },
      closing = -(this.v.x * normal.x + this.v.z * normal.z);
    if (closing > 0) {
      this.v.x += normal.x * closing * 1.35;
      this.v.z += normal.z * closing * 1.35;
      this.emit("hit", { closing, normal, at: { x: to.x - normal.x * 1.7, z: to.z - normal.z * 1.7 } });
    }
    const slide = { x: vehicle.x + normal.x * 0.05, z: vehicle.z + normal.z * 0.05 };
    if (wet(slide.x, slide.z)) Object.assign(vehicle, slide);
  }
}
