import { clearance } from "./collisions.js";
import { gap } from "./detour.js";
import { angle, bearing, block, distance, district, followRoad, road, snap } from "./navigation.js";
import { motorway, segment } from "./network.js";
import { laneSign } from "./world.js";

// What happens to people after a crash. Whoever was in the other car gets out
// and deals with it in their own way, an ambulance comes, and its two medics
// treat them. Nothing is left to chance: every hard crash brings them.
export const HURT = 10; // m/s at impact from which somebody has to go to hospital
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
    this.van = this.case = this.check = null;
    this.called = 0;
    this.ids = 0;
  }
  // Somebody hurt or shaken with nobody looking after them yet.
  get waiting() {
    return this.victims.filter((v) => v.stage === "shaken" && (!v.hurt || v.settled));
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
  // Nobody stays in the car and nobody lies down in the road. Whoever is fine
  // looks at the damage, has words with the player, takes pictures and makes
  // phone calls. Whoever is hurt props themselves up against the car.
  free(v, p, room = 0.45) {
    const others = [...this.cars(), this.player().car];
    return this.walkable(p.x, p.z) && others.every((c) => gap(c, p) > room) && this.victims.every((o) => o === v || o.hidden || distance(o, p) > 1.2);
  }
  // Which side of the car has room to stand: the driver's, if there is any.
  side(v) {
    const open = (side) => [0.4, 1.4, -0.6].some((back) => this.free(v, local(v.car, side * 1.95, back)) || this.free(v, local(v.car, side * 1.5, back), 0.3));
    return open(driverSide) || !open(-driverSide) ? driverSide : -driverSide;
  }
  // Where the crash left its mark, and a spot to look at it from.
  mark(v) {
    const { car } = v,
      { dent } = car;
    if (!dent) return { x: 0, z: 2.3 };
    return { x: dent.x, z: dent.z };
  }
  scenes(v) {
    const { car } = v,
      { car: mine, walker } = this.player(),
      dent = this.mark(v),
      hit = local(car, dent.x, dent.z),
      long = Math.abs(dent.z) > 1.7;
    const look = long ? [local(car, dent.x * 0.4, dent.z + Math.sign(dent.z) * 1.35)] : [];
    look.push(...[1, -1].map((k) => local(car, (Math.sign(dent.x) || v.side) * k * 2.05, dent.z)));
    const them = walker ?? mine,
      front = walker
        ? [0.4, -0.5, 1.2].map((a) => ({ x: walker.x - 2.1 * Math.sin(walker.yaw + a), z: walker.z - 2.1 * Math.cos(walker.yaw + a) }))
        : [local(mine, driverSide * 1.5, -3.4), local(mine, -driverSide * 1.6, -3.3), local(mine, -driverSide * 2.5, -1.2)];
    const wide = [local(car, v.side * 3.6, 3.2), local(car, v.side * 3.6, -3.4), local(car, -v.side * 3.6, 3.2)];
    const first = (list) => list.find((p) => this.free(v, p));
    const acts = [{ name: "inspect", at: first(look), face: hit, time: 6.5 }];
    if (distance(them, car) < 30) acts.push({ name: "rant", at: first(front), face: them, time: 8 });
    acts.push({ name: "film", at: first(wide), face: hit, time: 6.5 });
    acts.push({ name: "phone", at: first([local(car, v.side * 2.4, 1.6), local(car, v.side * 2.4, -1.6)]), pace: [local(car, v.side * 2.5, 2.4), local(car, v.side * 2.5, -2.2)], time: 13 });
    return acts.filter((a) => a.at);
  }
  getOut(v, dt) {
    const { car } = v;
    v.t += dt;
    if (v.stage === "inside") {
      if (car.motion) v.t = 0;
      if (v.t < 1.1) return;
      v.side ??= this.side(v);
      if (v.side === driverSide && !car.police) {
        if (!car.ajar) this.emit("door", car);
        car.ajar = Math.min(1, (v.t - 1.1) / 0.45);
      }
      if (v.t < 1.8) return;
      Object.assign(v, local(car, v.side * 1.42, -0.1), { yaw: car.yaw - (v.side * Math.PI) / 2, hidden: false, stage: "out", t: 0, pose: v.hurt ? "limp" : "" });
      return;
    }
    // A moment to steady themselves next to the door.
    v.remaining = 0;
    if (v.t < (v.hurt ? 1.6 : 0.8)) return;
    Object.assign(v, { stage: "shaken", t: 0, act: 0, acts: null });
  }
  // What they do until somebody looks after them.
  cope(v, dt) {
    const { car } = v;
    v.t += dt;
    if (v.hurt) {
      // Back against the side of the car, holding their ribs, and every few
      // seconds a hand to the head.
      const post = local(car, v.side * 1.3, 0.75);
      if (!v.settled) {
        v.pose = "limp";
        if (this.walk(v, post, dt, 0.8) || distance(v, post) < 0.35 || v.t > 6) v.settled = true;
        return;
      }
      v.remaining = 0;
      this.face(v, car.yaw - (v.side * Math.PI) / 2, dt);
      v.pose = v.t % 9 < 5.4 ? "propped" : "dizzy";
      return;
    }
    v.acts ??= this.scenes(v);
    if (!v.acts.length) {
      v.remaining = 0;
      v.pose = "phone";
      return;
    }
    const act = v.acts[v.act % v.acts.length];
    if (!v.busy) {
      v.pose = act.name === "phone" ? "phone" : "";
      v.going = (v.going ?? 0) + dt;
      if (!this.walk(v, act.at, dt, 1.7) && v.going < 9) return;
      v.busy = 0.001;
      v.going = 0;
      if (act.name === "rant") this.emit("rant", v);
      if (act.name === "film") this.emit("film", v);
    }
    v.busy += dt;
    if (act.pace) {
      // Up and down next to the car while they talk.
      v.pose = "phone";
      v.leg ??= 0;
      if (this.walk(v, act.pace[v.leg], dt, 0.9)) v.leg = 1 - v.leg;
      v.talking = v.busy % 4 < 2.6;
    } else {
      v.remaining = 0;
      v.pose = act.name;
      this.face(v, bearing(v, act.face), dt);
      v.talking = act.name === "rant";
    }
    if (v.busy > act.time) {
      v.busy = 0;
      v.talking = false;
      // The second time round, look at where everybody is now.
      if (++v.act % v.acts.length === 0) v.acts = null;
    }
  }
  // Patched up: into the car, and the door closes.
  goHome(v, dt) {
    const { car } = v,
      { side } = v;
    v.t += dt;
    if (v.stage === "up") {
      v.pose = "";
      v.talking = false;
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
  // Somebody who is fine gets to say their piece to the player and look at the
  // car before a medic takes them aside.
  ready(v) {
    return v.act >= 2 || (!!v.acts && !v.acts.length);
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
    // The worst first. Getting somebody into the ambulance takes both of them.
    this.case ??= patients.find((v) => v.hurt && v.stage === "shaken") ?? patients.find((v) => v.stage === "shaken" && this.ready(v)) ?? null;
    if (this.case) {
      this.treat(this.case, a, b, dt);
      return;
    }
    if (this.check && this.examine(a, dt)) return void this.idle(b, dt);
    if (patients.some((v) => ["inside", "out", "up", "shaken"].includes(v.stage))) {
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
  // Where somebody stands to look after them: -1 and 1 are their two sides.
  bedside(v, side) {
    const at = local(v, side * 0.62, -0.52);
    return { ...at, yaw: bearing(at, v) };
  }
  // For the police officer who gets there first.
  firstAid(v) {
    const { yaw, ...at } = this.bedside(v, 1);
    return {
      post: { ...at, yaw },
      hands: (time) => {
        const m = { yaw };
        this.hands(m, v, time);
        return m.reach;
      },
      watch: local(v, 1.5, -1.9),
    };
  }
  // A hand on their shoulder and one on their arm, or a light in their eyes.
  hands(m, v, time) {
    const across = { x: Math.cos(m.yaw), z: -Math.sin(m.yaw) },
      light = time % 5 > 2.6;
    m.reach = [-1, 1].map((s) => ({
      x: v.x + across.x * s * 0.2 + (light && s > 0 ? -across.x * 0.12 - Math.sin(v.yaw) * 0.2 : 0),
      y: (s > 0 ? (light ? 1.58 : 1.36) : 1.1) + 0.015 * Math.sin(time * 3.4 + s),
      z: v.z + across.z * s * 0.2 + (light && s > 0 ? -across.z * 0.12 - Math.cos(v.yaw) * 0.2 : 0),
    }));
  }
  treat(v, a, b, dt) {
    const { van } = this;
    v.claimed = true;
    if (v.stage === "shaken") {
      a.pose = "";
      a.reach = null;
      v.medicNear ||= distance(a, v) < 3.2;
      // Whoever is up and about stops when the medic gets to them.
      if (v.medicNear && !v.hurt) Object.assign(v, { remaining: 0, pose: "", talking: false });
      else this.cope(v, dt);
      // Both settle on one way to face, or they would circle each other.
      if (v.medicNear && !v.hurt) this.face(v, (v.facing ??= bearing(v, a)), dt);
      const post = v.facing === undefined ? this.bedside(v, -1) : this.bedside({ ...v, yaw: v.facing }, -1);
      if (this.reachPost(a, post, post.yaw, dt, 3.4)) Object.assign(v, { stage: "care", t: 0 });
    } else if (v.stage === "care") {
      v.care += dt;
      v.remaining = a.remaining = 0;
      v.pose = v.hurt ? "propped" : "held still";
      a.pose = "";
      a.talking = v.care % 4 < 2;
      this.hands(a, v, v.care);
      if (v.care > 4.5) v.bandage = true;
      if (v.care > (v.hurt ? 6.5 : 8)) {
        a.talking = false;
        a.reach = null;
        if (!v.hurt) {
          Object.assign(v, { stage: "up", t: 0 });
          this.case = null;
          return;
        }
        Object.assign(v, { stage: "walk", t: 0 });
      }
    }
    if (!v.hurt) return void this.idle(b, dt);
    this.help(v, a, b, dt, van);
  }
  // Nobody gets carried. One medic opens up the ambulance, the other walks
  // them over with an arm round their back, and they climb in together.
  help(v, a, b, dt, van) {
    const rear = van.halfLength,
      step = local(van, 0, rear + 1.25);
    // The doors.
    if (this.reachPost(b, local(van, van.halfWidth + 0.45, rear + 0.75), van.yaw + Math.PI / 2, dt, 2.6)) {
      if (!van.doors) this.emit("door", van);
      van.opening = true;
    }
    b.pose = "";
    if (van.opening && v.stage !== "aboard") van.doors = Math.min(1, van.doors + dt / 0.8);
    if (v.stage === "walk") {
      v.t += dt;
      v.pose = "limp";
      const there = this.walk(v, step, dt, 0.95) || (v.t > 8 && distance(v, step) < 0.9) || v.t > 45;
      // Half a step behind, on the outside.
      const beside = local(v, -0.52, 0.16),
        left = distance(a, beside);
      if (left > 1.5) this.walk(a, beside, dt, 2.2);
      else {
        const k = Math.min(1, dt * 6);
        a.x += (beside.x - a.x) * k;
        a.z += (beside.z - a.z) * k;
        a.yaw += angle(v.yaw - a.yaw) * k;
        Object.assign(a, { remaining: v.remaining, run: false, steps: v.steps, progress: v.progress, way: null });
      }
      a.pose = "";
      a.reach = left < 0.9 ? [{ ...local(v, -0.24, -0.08), y: 1.02 }, { ...local(v, 0.16, 0.15), y: 1.3 }] : null;
      if (there && van.doors >= 1) {
        v.remaining = a.remaining = 0;
        v.from = { x: v.x, z: v.z };
        Object.assign(v, { stage: "climb", t: 0 });
      } else if (there) v.remaining = a.remaining = 0;
    } else if (v.stage === "climb") {
      v.t += dt;
      const up = ease((v.t - 0.5) / 1.1),
        into = ease((v.t - 0.4) / 2.2),
        seat = local(van, 0, rear - 0.75);
      this.face(v, van.yaw, dt);
      v.x = v.from.x + (seat.x - v.from.x) * into;
      v.z = v.from.z + (seat.z - v.from.z) * into;
      v.lift = 0.62 * up;
      v.duck = 0.4 * Math.sin(Math.PI * into);
      const post = local(van, -0.62, rear + 1.3);
      a.x += (post.x - a.x) * Math.min(1, dt * 4);
      a.z += (post.z - a.z) * Math.min(1, dt * 4);
      this.face(a, van.yaw, dt);
      a.reach = v.t < 1.7 ? [null, { ...local(v, -0.1, 0.16), y: 1.15 + v.lift }] : null;
      if (v.t > 2.4) v.hidden = true;
      if (v.t > 2.6) van.doors = Math.max(0, 1 - (v.t - 2.6) / 0.7);
      if (v.t > 3.4) {
        van.doors = 0;
        van.opening = false;
        this.emit("door", van);
        v.stage = "aboard";
        v.car.empty = true;
        this.case = null;
      }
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
      else if (v.stage === "shaken" && this.case !== v) this.cope(v, dt);
      else if (v.stage === "up" || v.stage === "home") this.goHome(v, dt);
      if (v.stage !== "gone") v.car.stalled = Math.max(v.car.stalled ?? 0, 2);
    }
    this.victims = this.victims.filter((v) => v.stage !== "gone");
    if (this.case && !this.victims.includes(this.case)) this.case = null;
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
        for (const v of this.victims) if (v.claimed && v.stage === "shaken") v.claimed = false;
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
      this.van = this.case = null;
    }
  }
}
