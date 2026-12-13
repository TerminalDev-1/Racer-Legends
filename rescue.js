import { clearance } from "./collisions.js";
import { gap } from "./detour.js";
import { angle, bearing, block, distance, district, followRoad, road, snap } from "./navigation.js";
import { motorway, segment } from "./network.js";
import { laneSign } from "./world.js";

// What happens to people after a crash. Whoever was in the other car gets out
// and sits or lies down next to it, an ambulance comes, and its two medics
// treat them. Nothing is left to chance: every hard crash brings them.
export const HURT = 10; // m/s at impact from which somebody needs a stretcher
const REPORT = 5, // and from which anybody calls at all
  CENTRE = 1.7, // the ambulance drives down the middle, between the lanes
  FAR = 200;
export const SIZE = { halfWidth: 1.08, halfLength: 2.85 };
const driverSide = -laneSign;

const local = (car, right, back) => ({
  x: car.x + right * Math.cos(car.yaw) + back * Math.sin(car.yaw),
  z: car.z - right * Math.sin(car.yaw) + back * Math.cos(car.yaw),
});
const ease = (t) => {
  const k = Math.max(0, Math.min(1, t));
  return k * k * (3 - 2 * k);
};
const person = (at, yaw) => ({ x: at.x, z: at.z, yaw, steps: 0, progress: 0, remaining: 0, offset: 0, pose: "" });

// The way to a crash and on from there. In town it comes out of a side street
// and leaves by one, so nobody sees it appear.
export function approach(at, yaw = 0) {
  const edge = !district(at.x, at.z) && segment(at.x, at.z);
  if (edge) return alongLink(edge, at);
  const vertical = Math.abs(at.x - snap(at.x)) <= Math.abs(at.z - snap(at.z));
  // `u` runs along the street and `v` across it.
  const axis = vertical ? snap(at.x) : snap(at.z),
    u = vertical ? at.z : at.x;
  const point = (along, across) => (vertical ? { x: across, z: along } : { x: along, z: across });
  const exists = (p) => !!district(p.x, p.z);
  const keep = (dir) => axis + (vertical ? -dir : dir) * laneSign * CENTRE;
  // The next junction that is far enough away, and a street to turn into.
  const corner = (way) => {
    let j = way > 0 ? Math.ceil((u + 45) / block) * block : Math.floor((u - 45) / block) * block;
    if (!exists(point(j, axis))) return null;
    const turn = [1, -1].find((s) => exists(point(j, axis + s * 95)));
    return turn ? { j, turn } : null;
  };
  const side = ({ j, turn }, inward) => {
    const dir = inward ? -turn : turn;
    return point(j + (vertical ? dir : -dir) * laneSign * CENTRE, axis + turn * 95);
  };
  const ahead = Math.sign(vertical ? Math.cos(yaw) : Math.sin(yaw)) || 1;
  for (const dir of [ahead, -ahead]) {
    const from = corner(-dir);
    if (!from) continue;
    const to = corner(dir),
      line = keep(dir),
      first = side(from, true),
      nodes = [first, vertical ? { x: line, z: first.z } : { x: first.x, z: line }];
    if (to) {
      const last = side(to, false);
      nodes.push(vertical ? { x: line, z: last.z } : { x: last.x, z: line }, last);
    } else {
      let end = u;
      while (exists(point(end + dir * 5, axis))) end += dir * 5;
      nodes.push(point(end, line));
    }
    return followRoad("Ambulance", nodes);
  }
}
// Out of town it comes up from behind, in the lane between the others.
function alongLink(edge, at) {
  const dir = edge.dir || (Math.sign(at.z - edge.at(at.x)) || 1) * laneSign;
  const z = (x) => {
    if (x >= edge.start && x <= edge.end) return edge.at(x) + dir * laneSign * (edge.dir ? 2.6 : 6.2);
    if (edge.dir) return motorway.at(x) + dir * laneSign * 9.8;
    return edge.at(x < edge.start ? edge.start : edge.end) + dir * laneSign * CENTRE;
  };
  const there = (x) => road(x, z(x)),
    nodes = [];
  let from = at.x,
    to = at.x;
  while (Math.abs(from - at.x) < 320 && there(from - dir * 20)) from -= dir * 20;
  while (Math.abs(to - at.x) < 320 && there(to + dir * 20)) to += dir * 20;
  for (let x = from; (to - x) * dir >= 0; x += dir * 20) nodes.push({ x, z: z(x) });
  if (nodes.length < 2) nodes.push({ x: at.x + dir * 8, z: z(at.x + dir * 8) });
  return followRoad("Ambulance", nodes);
}

export class Rescue {
  // `walk(person, target, dt, pace)` returns true on arrival. `cars()` is
  // everything with wheels nearby and `player()` is { car, walker, still }.
  constructor({ walk, cars, player, walkable = () => true, emit = () => {} }) {
    Object.assign(this, { walk, cars, player, walkable, emit });
    this.reset();
  }
  reset() {
    for (const v of this.victims ?? []) this.discharge(v);
    this.victims = [];
    this.medics = [];
    this.van = this.cot = this.case = this.check = null;
    this.called = 0;
    this.ids = 0;
  }
  // Somebody lying or sitting there with nobody looking after them yet.
  get waiting() {
    return this.victims.filter((v) => v.stage === "down");
  }
  // Everyone on the road, for the traffic to stop for.
  get people() {
    return [...this.victims.filter((v) => !v.hidden && v.stage !== "aboard"), ...this.medics.filter((m) => !m.hidden)];
  }
  // A crash. `car` is the other car, if there was one.
  crash({ car = null, closing }) {
    if (car && car.id >= 0 && closing >= REPORT) {
      const known = this.victims.find((v) => v.car === car);
      // Hit again before they got out: it counts as the harder of the two.
      if (known) {
        if (known.stage === "inside") known.hurt ||= closing >= HURT;
      } else if (!car.left) {
        const v = { ...person(car, car.yaw), car, id: this.ids++, hurt: closing >= HURT, stage: "inside", t: 0, hidden: true, care: 0 };
        car.casualty = v;
        this.victims.push(v);
      }
    }
    if (closing >= (car ? HURT : 14)) this.check ??= { closing, t: 0 };
  }
  discharge(v) {
    if (v.car.casualty === v) v.car.casualty = null;
    // With the driver gone, the car stays where it is.
    if (v.stage !== "aboard") v.car.ajar = 0;
    v.stage = "gone";
  }

  // ---- The people in the car ------------------------------------------------
  // Room to sit or lie next to the car: the driver's side if there is any.
  spot(v) {
    const { car, hurt } = v,
      others = [...this.cars(), this.player().car].filter((c) => c !== car);
    const free = (p, room) => this.walkable(p.x, p.z) && others.every((c) => gap(c, p) > room) && this.victims.every((o) => o === v || o.hidden || distance(o, p) > 1.5);
    for (const room of [1, 0.45])
      for (const side of [driverSide, -driverSide])
        for (const back of hurt ? [0.7, 1.9, -0.9] : [0.95, 1.6, -0.4]) {
          const at = local(car, side * (hurt ? 2.25 : 1.36), back),
            clear = local(car, side * 2.2, back);
          if (free(at, room) && free(clear, room)) return { ...at, side, yaw: hurt ? car.yaw : car.yaw - (side * Math.PI) / 2 };
        }
    for (const end of [1, -1]) {
      const at = local(car, 0, end * 4);
      if (free(at, 0.45)) return { ...at, side: 0, yaw: car.yaw + (hurt ? Math.PI / 2 : end > 0 ? Math.PI : 0) };
    }
    return { ...local(car, driverSide * 2.25, 0.7), side: driverSide, yaw: car.yaw };
  }
  getOut(v, dt) {
    const { car } = v;
    v.t += dt;
    if (v.stage === "inside") {
      if (car.motion) v.t = 0;
      if (v.t < 1.1) return;
      v.place ??= this.spot(v);
      const door = v.place.side === driverSide && !car.police;
      if (door) {
        if (!car.ajar) this.emit("door", car);
        car.ajar = Math.min(1, (v.t - 1.1) / 0.45);
      }
      if (v.t < 1.8) return;
      const side = v.place.side || driverSide;
      Object.assign(v, local(car, side * 1.42, -0.1), { yaw: car.yaw - (side * Math.PI) / 2, hidden: false, stage: "out", t: 0 });
      return;
    }
    // A few unsteady steps, and down they go.
    if (this.walk(v, v.place, dt, 0.95) || v.t > 5) {
      Object.assign(v, { x: v.place.x, z: v.place.z, yaw: v.place.yaw, remaining: 0, stage: "down", t: 0, pose: v.hurt ? "lying" : "sitting" });
      v.bed = this.ground(v);
    }
  }
  // Lying flat, `x` and `z` are the middle of the body.
  ground(v) {
    return { ...local(v, 0, -0.9), y: 0.15, yaw: v.yaw };
  }
  // Patched up: back on their feet, into the car, and the door closes.
  goHome(v, dt) {
    const { car } = v,
      side = v.place.side || driverSide;
    v.t += dt;
    if (v.stage === "up") {
      v.pose = "";
      if (v.t < 1.1) return;
      if (!this.walk(v, local(car, side * 1.42, -0.1), dt, 1.3) && v.t < 14) return;
      v.hidden = true;
      v.stage = "home";
      v.t = 0;
      return;
    }
    if (car.ajar) {
      car.ajar = Math.max(0, car.ajar - dt / 0.45);
      if (!car.ajar) this.emit("door", car);
    } else if (v.t > 1) this.discharge(v);
  }

  // ---- The ambulance --------------------------------------------------------
  dispatch(at) {
    const path = approach(at, this.player().car.yaw);
    if (!path) return;
    let stop = 0,
      least = Infinity;
    for (let s = 0; s <= path.length; s += 1) {
      const d = distance(path.at(s), at);
      if (d < least) {
        least = d;
        stop = s;
      }
    }
    this.van = { ...SIZE, id: -500, ambulance: true, active: true, siren: true, stage: "coming", path, s: 0, stop: Math.max(0, stop - 11), side: 0, speed: 16, t: 0, doors: 0, still: 0 };
    this.put(this.van);
    this.emit("ambulance", this.van);
  }
  pose(van, s = van.s, side = van.side) {
    const { path } = van,
      a = path.at(Math.max(0, s - 1.6)),
      b = path.at(Math.min(path.length, s + 1.6)),
      at = path.at(s),
      yaw = bearing(a, b);
    return { x: at.x + side * Math.cos(yaw), z: at.z - side * Math.sin(yaw), yaw };
  }
  put(van) {
    Object.assign(van, this.pose(van));
    van.vertical = Math.abs(Math.cos(van.yaw)) > 0.7;
  }
  // How many metres are free ahead, `side` metres off its usual line.
  clear(van, side, far, blocks) {
    for (let k = 1; k <= far; k += 2) {
      if (van.s + k > van.path.length) break;
      const p = { ...this.pose(van, van.s + k, side), ...SIZE };
      if ((side && !road(p.x, p.z)) || blocks.some((c) => clearance(p, c) < 0.2 && clearance(p, c) < clearance(van, c))) return k - 1;
    }
    return far;
  }
  drive(dt) {
    const { van } = this,
      { car, walker } = this.player();
    const small = (p) => ({ x: p.x, z: p.z, yaw: 0, halfWidth: 0.8, halfLength: 0.8 });
    const blocks = [...this.cars().filter((c) => c !== van), car, ...this.people.map(small), ...(walker ? [small(walker)] : [])].filter((c) => distance(c, van) < 75);
    const goal = van.stage === "coming" ? van.stop : van.path.length,
      left = goal - van.s,
      far = Math.min(Math.max(16, (van.speed * van.speed) / 11 + 8), left + 2);
    // Around whatever is in the way, and back to the middle after that.
    const ways = [0, van.want ?? 0, 1.3, -1.3, 2.6, -2.6, 3.9, -3.9, 5.2, -5.2].map((side) => ({ side, room: this.clear(van, side, far, blocks) }));
    const best = ways.find((w) => w.room >= far) ?? ways.reduce((a, b) => (b.room > a.room ? b : a));
    van.want = best.side;
    const room = Math.min(best.room, van.stage === "coming" ? left : Infinity);
    const bend = van.path.bends.find((p) => p.s > van.s - 2),
      corner = bend ? Math.sqrt(64 + 9 * Math.max(0, bend.s - van.s)) : Infinity;
    const top = district(van.x, van.z) ? 23 : 36;
    const aim = Math.min(top, corner, Math.sqrt(11 * Math.max(0, room - 0.3)));
    van.speed = Math.max(0, Math.max(van.speed - 9 * dt, Math.min(aim, van.speed + 5 * dt)));
    van.s = Math.min(van.path.length, van.s + van.speed * dt);
    van.side += Math.max(-1, Math.min(1, van.want - van.side)) * Math.min(1, dt * 2.2) * Math.min(1, van.speed / 3);
    this.put(van);
    van.still = van.speed < 0.4 ? van.still + dt : 0;
  }
  // The victims this ambulance came for.
  get patients() {
    return this.victims.filter((v) => distance(v.car, this.van) < 70 && !["home", "gone", "aboard"].includes(v.stage));
  }
  crew(dt) {
    const { van } = this;
    van.t += dt;
    if (van.t > 0.7 && !this.medics.length)
      this.medics = [driverSide, -driverSide].map((side) => {
        const m = { ...person(local(van, side * 1.5, -1.5), van.yaw), side, medic: true, job: null, t: 0 };
        this.emit("door", m);
        return m;
      });
    if (!this.medics.length) return;
    const [a, b] = this.medics,
      { patients } = this;
    // The worst first. A stretcher needs both of them.
    this.case ??= patients.find((v) => v.hurt && v.stage === "down") ?? patients.find((v) => v.stage === "down") ?? null;
    if (this.case) {
      this.treat(this.case, a, b, dt);
      return;
    }
    if (this.check && this.examine(a, dt)) return void this.idle(b, dt);
    if (patients.some((v) => ["inside", "out", "up"].includes(v.stage))) {
      this.idle(a, dt);
      return void this.idle(b, dt);
    }
    // All done. Back in, and off they go.
    let aboard = true;
    for (const m of this.medics) {
      if (m.hidden) continue;
      aboard = false;
      m.pose = "";
      m.reach = null;
      if (this.walk(m, local(van, m.side * 1.5, -1.5), dt, 1.9) || (m.late = (m.late ?? 0) + dt) > 25) {
        m.hidden = true;
        this.emit("door", m);
      }
    }
    if (!aboard) return;
    const loaded = this.victims.some((v) => v.stage === "aboard");
    Object.assign(van, { stage: "leaving", t: 0, still: 0, siren: loaded, active: loaded });
    this.medics = [];
  }
  // Waiting next to the ambulance.
  idle(m, dt) {
    m.reach = null;
    m.pose = "";
    if (this.walk(m, local(this.van, m.side * 1.6, -3.4), dt, 1.6)) m.pose = "waiting";
  }
  face(m, yaw, dt) {
    m.remaining = 0;
    m.yaw += angle(yaw - m.yaw) * Math.min(1, dt * 8);
  }
  // Go there and turn round. Gives up on the last bit if something is in the way.
  reachPost(m, at, yaw, dt, pace) {
    if (!m.goal || distance(m.goal, at) > 0.6) m.spent = 0;
    m.goal = { x: at.x, z: at.z };
    m.spent += dt;
    if (!this.walk(m, at, dt, pace) && !(m.spent > 6 && distance(m, at) < 1.2) && m.spent < 30) return false;
    this.face(m, yaw, dt);
    return Math.abs(angle(yaw - m.yaw)) < 0.25;
  }
  // Where somebody kneels next to a victim. 1 is the side away from the car.
  bedside(v, side) {
    const away = (v.place.side || 1) * side;
    const at = v.hurt ? local(v, away * 0.66, 0.15) : local(v, side * 0.34, -0.82);
    return { ...at, yaw: bearing(at, v.hurt ? local(v, 0, 0.15) : v) };
  }
  // For the police officer who gets there first.
  firstAid(v) {
    const { yaw, ...at } = this.bedside(v, v.hurt ? 1 : -1),
      away = v.place.side || 1;
    return {
      post: { ...at, yaw },
      hands: (time) => {
        const m = { yaw };
        this.hands(m, v, time);
        return m.reach;
      },
      watch: v.hurt ? local(v, away * 2.7, -1.5) : local(v, 1.6, -1.9),
    };
  }
  // Both hands on the patient, always doing something.
  hands(m, v, time) {
    const at = v.hurt ? local(v, 0, 0.42) : local(v, 0, -0.1),
      y = (v.hurt ? 0.3 : 0.84) + (v.lift ?? 0);
    const across = { x: Math.cos(m.yaw), z: -Math.sin(m.yaw) };
    m.reach = [-1, 1].map((s) => ({
      x: at.x + across.x * s * (0.1 + 0.03 * Math.sin(time * 2.3 + s)),
      y: y + 0.025 * Math.sin(time * 3.4 + s * 1.7),
      z: at.z + across.z * s * (0.1 + 0.03 * Math.sin(time * 2.3 + s)),
    }));
  }
  treat(v, a, b, dt) {
    const { van } = this;
    v.claimed = true;
    if (v.stage === "down") {
      a.pose = "";
      a.reach = null;
      const post = this.bedside(v, v.hurt ? -1 : 1);
      v.medicNear = distance(a, v) < 3.2;
      if (this.reachPost(a, post, post.yaw, dt, 3.4)) {
        v.stage = "care";
        v.t = 0;
      }
    } else if (v.stage === "care") {
      v.care += dt;
      a.remaining = 0;
      a.pose = "kneel";
      this.hands(a, v, v.care);
      if (v.care > 4.5) v.bandage = true;
      if (!v.hurt && v.care > 8) {
        v.stage = "up";
        v.t = 0;
        a.pose = "";
        a.reach = null;
        this.case = null;
        return;
      }
    }
    if (!v.hurt) return void this.idle(b, dt);
    this.stretcher(v, a, b, dt, van);
  }
  stretcher(v, a, b, dt, van) {
    const rear = van.halfLength,
      side = v.place.side || 1;
    const cot = (this.cot ??= { stage: "fetch", t: 0, ...local(van, 0, 0.9), yaw: van.yaw, y: 0.35 });
    cot.t += dt;
    const next = (stage) => Object.assign(cot, { stage, t: 0 });
    const push = () => {
      Object.assign(cot, local(b, 0, -1.3), { yaw: b.yaw });
      b.pose = "push";
      b.reach = [-1, 1].map((s) => ({ ...local(cot, s * 0.2, 1), y: 0.94 }));
    };
    if (cot.stage === "fetch") {
      b.pose = "";
      b.reach = null;
      if (this.reachPost(b, local(van, 0, rear + 1.5), van.yaw, dt, 3)) next("unload");
      if (cot.t < dt * 1.5) this.emit("door", van);
    } else if (cot.stage === "unload") {
      van.doors = ease(cot.t / 0.8);
      // It rolls out, and the medic steps back with it.
      const out = ease((cot.t - 0.8) / 1.6);
      Object.assign(cot, local(van, 0, 0.9 + (rear + 0.6) * out), { yaw: van.yaw, y: 0.35 * (1 - ease((out - 0.7) / 0.3)) });
      const back = local(van, 0, Math.max(rear + 1.5, 0.9 + (rear + 0.6) * out + 1.3));
      Object.assign(b, back, { pose: "push", yaw: van.yaw });
      b.reach = out > 0.3 ? [-1, 1].map((s) => ({ ...local(cot, s * 0.2, 1), y: 0.94 + cot.y })) : null;
      if (cot.t > 2.6) next("roll");
    } else if (cot.stage === "roll") {
      cot.y = 0;
      const there = this.reachPost(b, local(v, side * 0.88, 1.3), v.yaw, dt, 1.9);
      push();
      if (there) next("beside");
    } else if (cot.stage === "beside") {
      b.remaining = 0;
      push();
      if (v.care > 7) {
        next("lift");
        v.from = { x: v.x, z: v.z };
        v.stage = "lift";
      }
    } else if (cot.stage === "lift") {
      const up = ease(cot.t / 1.1),
        over = ease((cot.t - 0.7) / 1.1);
      a.pose = b.pose = "lift";
      v.lift = 0.72 * up;
      v.x = v.from.x + (cot.x - v.from.x) * over;
      v.z = v.from.z + (cot.z - v.from.z) * over;
      v.yaw += angle(cot.yaw - v.yaw) * over;
      v.bed = { ...this.ground(v), y: 0.15 + v.lift };
      a.reach = [-0.35, 0.5].map((k) => ({ ...local(v, 0, k), y: 0.2 + v.lift }));
      b.reach = [-1, 1].map((s) => ({ ...local(v, s * 0.16, 0.62), y: 0.22 + v.lift }));
      if (cot.t > 2) {
        cot.load = true;
        next("return");
      }
    } else if (cot.stage === "return") {
      const there = this.reachPost(b, local(van, 0, rear + 2.5), van.yaw, dt, 1.45);
      push();
      a.pose = "";
      // The other one walks alongside with a hand on the rail.
      const beside = local(cot, -side * 0.78, 0.1);
      if (there) this.face(a, van.yaw, dt);
      else this.walk(a, beside, dt, 1.75);
      a.reach = distance(a, beside) < 0.5 ? [null, null].map((_, i) => ((i ? 1 : -1) === side ? { ...local(cot, -side * 0.3, 0.1), y: 0.86 } : null)) : null;
      if (there) next("load");
    } else if (cot.stage === "load") {
      a.reach = null;
      a.remaining = 0;
      const into = ease(cot.t / 2.1);
      Object.assign(cot, local(van, 0, rear + 1.2 - (rear + 0.3) * into), { yaw: van.yaw, y: 0.35 * ease(into / 0.25) });
      Object.assign(b, local(van, 0, rear + 2.5 - 1.3 * into), { yaw: van.yaw });
      b.reach = into < 0.6 ? [-1, 1].map((s) => ({ ...local(cot, s * 0.2, 1), y: 0.94 + cot.y })) : null;
      if (into > 0.6) b.pose = "";
      if (cot.t > 2.2) van.doors = 1 - ease((cot.t - 2.2) / 0.7);
      if (cot.t > 2.9) {
        this.emit("door", van);
        v.hidden = true;
        v.stage = "aboard";
        v.car.empty = true;
        this.cot = this.case = null;
        return;
      }
    }
    if (cot.load) {
      Object.assign(v, { x: cot.x, z: cot.z, yaw: cot.yaw });
      v.bed = { ...this.ground(v), y: 0.87 + cot.y };
    }
  }
  // A look at the player as well, at the other window from the police.
  examine(m, dt) {
    const { car, walker, still } = this.player(),
      { check, van } = this,
      at = walker ?? car;
    if (!still || distance(at, van) > 60 || (check.late = (check.late ?? 0) + dt) > 40) {
      this.check = null;
      m.talking = false;
      return false;
    }
    const post = walker ? local(walker, 0.45, -1) : local(car, laneSign * 1.5, 0.1);
    m.reach = null;
    m.pose = "";
    if (!this.reachPost(m, post, bearing(post, at), dt, 2.6)) return true;
    if (!check.t) this.emit("examine", check);
    check.t += dt;
    m.talking = check.t < 5;
    if (check.t > 5.6) this.check = null;
    return true;
  }

  update(dt) {
    const { car, walker } = this.player(),
      focus = walker ?? car;
    for (const v of this.victims) {
      // Out of sight their car gets towed away.
      if (distance(v.car, focus) > FAR && v.stage !== "aboard") this.discharge(v);
      else if (v.stage === "inside" || v.stage === "out") this.getOut(v, dt);
      else if (v.stage === "up" || v.stage === "home") this.goHome(v, dt);
      if (v.stage !== "gone") v.car.stalled = Math.max(v.car.stalled ?? 0, 2);
    }
    this.victims = this.victims.filter((v) => v.stage !== "gone");
    if (this.case && !this.victims.includes(this.case)) this.case = this.cot = null;
    const { van } = this;
    if (!van) {
      const open = this.victims.find((v) => !v.claimed && v.stage !== "up" && v.stage !== "home");
      if (!open && !this.check) return;
      this.called += dt;
      if (this.called < 1.6) return;
      this.called = 0;
      this.dispatch(open?.car ?? car);
      if (!this.van) this.check = null;
      return;
    }
    if (van.stage === "coming") {
      this.drive(dt);
      // With no way through, they walk the rest.
      if (van.stop - van.s < 0.6 || van.still > 3) {
        Object.assign(van, { stage: "there", t: 0, speed: 0, siren: false });
        for (const v of this.victims) if (v.claimed && v.stage === "down") v.claimed = false;
      }
    } else if (van.stage === "there") this.crew(dt);
    else {
      van.t += dt;
      // Blocked in for good: back out the way it came.
      if (van.still > 7) van.stage = "reversing";
      if (van.stage === "reversing") {
        van.s = Math.max(0, van.s - 8 * dt);
        this.put(van);
      } else if (van.t > 1) this.drive(dt);
    }
    const away = distance(van, focus);
    if (away > (van.stage === "coming" ? 600 : 330) || (van.stage === "leaving" && van.s >= van.path.length - 1) || (van.stage === "reversing" && van.s === 0)) {
      for (const v of this.victims) if (v.stage === "aboard") this.discharge(v);
      this.victims = this.victims.filter((v) => v.stage !== "gone");
      this.medics = [];
      this.van = this.cot = this.case = null;
    }
  }
}
