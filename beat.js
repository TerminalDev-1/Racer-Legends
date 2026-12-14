import { clearance, sweep } from "./collisions.js";
import { autopilot, block, district, followRoad, road, snap, zone } from "./navigation.js";
import { bridgeAt } from "./river.js";
import { currency, laneSign } from "./world.js";
import { relative } from "./patrol.js";
import { RoadRules } from "./rules.js";

// A shift as a police officer. There is always somebody speeding nearby and
// always somebody wanted, and everything they do follows from what the player
// does: stay close with the siren on and they stop, every time.
const MPH = 0.44704,
  SPEEDERS = 2,
  WANTED = 1,
  SIGHT = 34, // metres ahead in which a siren makes a suspect pull over
  HEARD = 120, // and in which everybody else makes way
  LOST = 300, // metres after which somebody has got away
  KERB = 3.55, // metres from the inside lane to the kerb
  ARREST = 150,
  REACH = 3; // a lunge, for handcuffs
export const FLEE = 62; // mph, less the longer somebody is right behind them
const distance = (a, b) => Math.hypot(a.x - b.x, a.z - b.z);
const over = [18, 24, 31, 22, 14];
const crimes = ["burglary", "armed robbery", "car theft", "assault", "fraud"];
const men = ["Daniel Marsh", "Marcus Cole", "Tom Ellery", "Omar Farouk", "Joe Hartley", "Vikram Shah", "Ryan Doyle", "Ben Okafor"],
  women = ["Aisha Khan", "Ellen Price", "Priya Nair", "Katie Lowe", "Sana Malik", "Zara Siddiqui", "Leila Haddad", "Nina Rossi"];
// Who is behind the wheel. `look` is one of the six passengers in wardrobe.js.
const driver = (n) => {
  const look = n % 6,
    woman = look === 1 || look === 4,
    list = woman ? women : men;
  return { look, woman, name: list[Math.floor((n * 5) / 6) % list.length] };
};
const excuses = [
  "I'm so sorry, officer. I'm late to pick up my kid.",
  "Was I really going that fast? It didn't feel like it.",
  "Everybody drives like that here. Why me?",
  "My speedometer has been acting up all week.",
  "Look, I know. I wasn't paying attention.",
];
const fled = [
  "Okay! Okay. I panicked, alright?",
  "I didn't think you'd actually catch me.",
  "I can't afford to lose my licence. Please.",
];
const calm = [
  "Evening, officer. Did I do something wrong?",
  "Hello. Is one of my lights out?",
  "Can I help you? I was doing the limit, I'm sure of it.",
];
const turns = [0, 1, 0, -1, 0, 0, -1, 1, 0, 1, -1]; // straight on, right, left

// A drive through town that never leaves it: `n` decides where it turns.
export function wander(from, n = 0, legs = 9) {
  let vertical = Math.abs(Math.cos(from.yaw)) > 0.7,
    dir = vertical ? -Math.sign(Math.cos(from.yaw)) : -Math.sign(Math.sin(from.yaw)),
    street = snap(vertical ? from.x : from.z);
  const s = vertical ? from.z : from.x;
  let next = (dir > 0 ? Math.floor(s / block + 0.12) + 1 : Math.ceil(s / block - 0.12) - 1) * block;
  // Lanes are 2.2 m from the middle, on the side people drive on here.
  const lane = (v, axis, d) => axis + (v ? -d : d) * laneSign * 2.2,
    point = (v, axis, d, along) => (v ? { x: lane(v, axis, d), z: along } : { x: along, z: lane(v, axis, d) }),
    open = (v, axis, d, at) => {
      const p = point(v, axis, d, at + (d * block) / 2),
        end = point(v, axis, d, at + d * block);
      return road(p.x, p.z) && !!district(p.x, p.z) && !!district(end.x, end.z) && !bridgeAt(p.x, p.z);
    };
  const nodes = [{ x: from.x, z: from.z }];
  if ((next - s) * dir > 50) nodes.push(point(vertical, street, dir, s + dir * 24));
  for (let k = 0; k < legs; k++) {
    const want = turns[(n * 5 + k) % turns.length];
    // Right of somebody heading along +z is -x.
    const turned = (t) => (t ? { v: !vertical, axis: next, d: vertical ? -t * dir : t * dir, at: street } : { v: vertical, axis: street, d: dir, at: next });
    const go = [want, 0, 1, -1].map(turned).find((o) => open(o.v, o.axis, o.d, o.at));
    if (!go) break;
    if (go.v !== vertical) {
      const a = point(vertical, street, dir, next),
        b = point(go.v, go.axis, go.d, street);
      nodes.push(vertical ? { x: a.x, z: b.z } : { x: b.x, z: a.z });
    }
    ({ v: vertical, axis: street, d: dir } = go);
    next = go.at + dir * block;
  }
  nodes.push(point(vertical, street, dir, next - (dir * block) / 2));
  const plan = followRoad("Drive", nodes);
  plan.through = true;
  return plan;
}
// How many metres it is to the next junction, or from the last one.
const clear = (c) => {
  const vertical = Math.abs(Math.cos(c.yaw)) > 0.7,
    s = vertical ? c.z : c.x;
  return Math.abs(s - snap(s));
};
const person = (at) => ({ steps: 0, progress: 0, remaining: 0, offset: 0, bob: 0, pose: "", ...at });

export class Beat {
  // `walk(person, target, dt, pace)` moves somebody around obstacles and
  // `walkable(x, z)` says where people can stand.
  constructor(ledger, { walk, walkable = () => true, traffic = () => [], emit = () => {} }) {
    Object.assign(this, { ledger, walk, walkable, traffic, emit });
    this.state = ledger.state.duty ??= { tickets: 0, arrests: 0, warnings: 0, complaints: 0, escaped: 0, calls: 0 };
    this.reset();
  }
  reset() {
    for (const c of this.flagged ?? []) c.halt = null;
    this.cars = []; // everybody we know something about
    this.flagged = []; // ordinary traffic that is making way
    this.stop = null; // the car that is being dealt with at the kerb
    this.runner = null; // somebody on foot, or in handcuffs
    this.aim = null; // the one the arrow points to
    this.siren = false;
    this.wait = 0;
    this.message = "";
    this.shown = 0;
  }
  say(message) {
    this.message = message;
    this.shown = 5;
  }
  // ---- Who is out there ------------------------------------------------------------
  get suspects() {
    return this.cars.filter((c) => !c.done);
  }
  get target() {
    if (this.aim && this.cars.includes(this.aim) && !this.aim.done) return this.aim;
    return null;
  }
  // Whether the road belongs to the police car: with the siren on, or with
  // somebody running from it.
  get urgent() {
    return this.siren || this.suspects.some((c) => c.state === "flee" && c.away < 220);
  }
  // Somebody to run after.
  get onFoot() {
    return !!this.runner && !this.runner.cuffed;
  }
  next() {
    const list = this.suspects.sort((a, b) => a.away - b.away);
    if (!list.length) return null;
    this.aim = list[(list.indexOf(this.target) + 1) % list.length];
    this.emit("target", this.aim);
    return this.aim;
  }
  spawn(kind, me) {
    const n = this.state.calls++,
      spots = [];
    for (let i = -3; i <= 3; i++)
      for (let j = -3; j <= 3; j++)
        for (const vertical of [true, false])
          for (const dir of [1, -1]) {
            const axis = snap(vertical ? me.x : me.z) + i * block,
              s = snap(vertical ? me.z : me.x) + j * block + block / 2;
            const off = axis + (vertical ? -dir : dir) * laneSign * 2.2;
            const at = vertical ? { x: off, z: s } : { x: s, z: off };
            const away = distance(at, me);
            if (away < 140 || away > 300 || !road(at.x, at.z) || !district(at.x, at.z) || bridgeAt(at.x, at.z)) continue;
            if (this.cars.some((c) => distance(c, at) < 60)) continue;
            spots.push({ ...at, yaw: vertical ? (dir === 1 ? Math.PI : 0) : (-dir * Math.PI) / 2 });
          }
    if (!spots.length) return null;
    const at = spots[(n * 37 + 11) % spots.length],
      { limit, name } = zone(at),
      extra = over[n % over.length];
    const car = {
      id: 90000 + n, ...at, vertical: Math.abs(Math.cos(at.yaw)) > 0.7, speed: limit * MPH, kmh: limit * 1.609,
      suspect: true, kind, n, ...driver(n), offset: 0, lean: 0, pressure: 0, floor: 0, far: 0, state: "cruise",
      // Every third one thinks they can get away with it.
      bold: kind === "wanted" || n % 3 === 2,
      crime: crimes[n % crimes.length], prior: n % 3, over: 0, clocked: 0, away: distance(at, me),
      rules: new RoadRules(), ajar: 0,
      pace: kind === "speeding" ? limit + extra : limit,
      extra,
    };
    if (kind === "speeding") Object.assign(car, { clocked: limit + extra, over: extra, zone: limit, where: name });
    car.plan = wander(car, n);
    this.cars.push(car);
    this.emit("call", car);
    return car;
  }
  label(c) {
    if (c.kind === "wanted") return "Wanted · " + c.crime;
    if (c.kind === "speeding") return c.clocked + " in a " + c.zone;
    return "Traffic stop";
  }

  // ---- Every frame -------------------------------------------------------------------
  // `car` is the player's police car, `walker` the officer on foot.
  update(dt, car, mph, walker = null, time = 0) {
    const me = walker ?? car;
    this.shown = Math.max(0, this.shown - dt);
    this.me = me;
    for (const c of this.cars) c.away = distance(c, me);
    // Cars that are done with disappear once nobody is near them.
    this.cars = this.cars.filter((c) => !(c.done && c.away > (c.empty ? 75 : 170)));
    for (const c of this.suspects) {
      c.far = c.away > LOST && c !== this.stop && !(this.runner && this.runner.car === c) ? c.far + dt : 0;
      if (c.far < 6) continue;
      if (c.state === "flee") {
        this.state.escaped++;
        this.ledger.save();
        this.say("They got away");
        this.emit("escaped", c);
      }
      c.done = true;
      c.away = Infinity;
    }
    this.cars = this.cars.filter((c) => c.away < Infinity);
    this.wait -= dt;
    const count = (kind) => this.suspects.filter((c) => c.kind === kind).length;
    if (this.wait <= 0 || !count("speeding") || !count("wanted")) {
      const kind = count("speeding") < SPEEDERS ? "speeding" : count("wanted") < WANTED ? "wanted" : "";
      if (kind) this.spawn(kind, me);
      // The first ones are there at once. Later calls come in one by one.
      this.wait = this.state.calls && this.suspects.length < SPEEDERS + WANTED && !this.settled ? 0 : 9;
      this.settled ||= this.suspects.length >= SPEEDERS + WANTED;
    }
    if (!this.target) this.next();
    for (const c of this.cars) this.drive(c, dt, car, mph, walker, time);
    this.flag(dt, car, mph, walker);
    this.door(dt, walker);
    this.foot(dt, car, walker);
    // Walking off ends a stop without a decision.
    if (this.stop && this.stop.away > 60) this.release(this.stop);
    if (this.stop && !this.cars.includes(this.stop) && distance(this.stop, me) > 60) this.release(this.stop);
  }
  // Whether the police car is somebody's problem: behind them, or next to them.
  pressed(c, car) {
    const { ahead, right } = relative(car, c);
    return this.siren && ahead > -7 && ahead < SIGHT && Math.abs(right) < 9;
  }
  drive(c, dt, car, mph, walker, time) {
    if (c.motion) {
      // Knocked sideways. They straighten out on their own line again.
      c.motion = null;
      c.speed *= 0.5;
      c.kmh *= 0.5;
    }
    if (c.state === "stopped" || c.empty) {
      c.speed = c.kmh = 0;
      c.stalled = 5; // hazards on
      return;
    }
    c.stalled = 0;
    c.bumped = Math.max(0, (c.bumped ?? 0) - dt);
    const near = c.away,
      police = walker ? null : car;
    if (c.state === "cruise" && !c.done) {
      const scared = police && this.pressed(c, police);
      // Somebody who is wanted does not wait for the siren to make up their mind.
      if (c.kind === "wanted" && police && (scared || near < 20)) this.bolt(c);
      else if (scared) {
        c.heard = (c.heard ?? 0) + dt;
        if (c.heard > 1.2) c.bold ? this.bolt(c) : this.yield(c);
      } else c.heard = 0;
    }
    let target = c.pace * MPH;
    if (c.state === "flee") {
      // Right behind them it takes about nine seconds before they give up.
      const close = police && this.siren ? (near < 17 ? 1 / 9 : near < 36 ? 1 / 18 : -1 / 30) : near < 10 ? 1 / 14 : -1 / 30;
      c.pressure = Math.max(c.floor, Math.min(1, c.pressure + close * dt));
      c.floor = Math.max(c.floor, c.pressure * 0.6);
      target = FLEE * MPH * (1 - 0.42 * c.pressure);
      if (c.pressure >= 1) this.yield(c, true);
    }
    let out = 0;
    if (c.state === "yield") {
      // Not in the middle of a junction: up to it, or past it.
      const room = clear(c) > 19;
      target = room ? 0 : 7;
      out = laneSign * KERB;
    }
    if (c.state === "leave") {
      // Door shut first.
      if (c.ajar) c.ajar = Math.max(0, c.ajar - dt / 0.5);
      target = c.ajar ? 0 : c.pace * MPH;
      if (Math.abs(c.offset) < 0.05) c.state = "cruise";
    }
    if (c.plan.length - c.plan.s < 70) c.plan = wander(c.offset ? this.onLane(c) : c, c.n + Math.round(c.plan.length));
    // People who are not running keep their distance from what is ahead.
    if (c.state !== "flee") {
      const { ahead, right } = relative(c, car);
      if (ahead > 0 && ahead < 45 && Math.abs(right) < 2.1) target = Math.min(target, Math.sqrt(7 * Math.max(0, ahead - 6.5)));
    } else {
      // And those who are swerve around a car that blocks their lane.
      const { ahead, right } = relative(c, car);
      if (ahead > 2 && ahead < 26 && Math.abs(right) < 2.3) out = -laneSign * 3.3;
    }
    // Whoever else is in the way. Running from the police still takes a road.
    const others = [...new Set([...this.traffic(), ...this.cars])].filter((o) => o !== c && distance(o, c) < 30);
    const ghost = (c.jam ?? 0) > 2.5; // two cars waiting for each other
    if (!ghost)
      for (const o of others) {
        const { ahead, right } = relative(c, o);
        if (ahead > 0 && ahead < 28 && Math.abs(right) < 2 - ahead * 0.02) target = Math.min(target, Math.max(0, o.speed * Math.cos(o.yaw - c.yaw)) + Math.sqrt(9 * Math.max(0, ahead - 6)));
      }
    if (c.state === "cruise") target = Math.min(target, Math.sqrt(8 * c.rules.room(c, c.kmh / 1.609, time)));
    if (walker) {
      const { ahead, right } = relative(c, walker);
      if (ahead > 0 && ahead < 18 && Math.abs(right) < 1.9) target = 0;
    }
    const old = { x: c.x, z: c.z, yaw: c.yaw },
      was = c.plan.s;
    c.plan.limit = target;
    c.yaw -= c.lean;
    // The plan runs down the middle of the lane. The offset comes on top.
    const lane = c.plan.at(c.plan.s);
    c.x = lane.x;
    c.z = lane.z;
    c.kmh = autopilot(c, c.plan, c.kmh, dt);
    if (target < 0.5 && c.kmh < 2.5) c.kmh = 0;
    const step = Math.sign(out - c.offset) * Math.min(Math.abs(out - c.offset), dt * Math.min(2.6, 0.35 + c.kmh / 3.6 / 3));
    // Changing lanes turns the nose a little.
    const place = (offset) => ({ x: c.x + offset * Math.cos(c.yaw), z: c.z - offset * Math.sin(c.yaw), yaw: c.yaw });
    const wish = place(c.offset + step);
    const moves = step && others.every((o) => clearance(wish, o) > 0.25 || clearance(wish, o) > clearance(old, o));
    if (moves) c.offset += step;
    const { x, z } = place(c.offset),
      lean = moves ? -Math.sign(step) * Math.min(0.13, Math.abs(step) / Math.max(dt, 1e-3) / Math.max(6, c.kmh / 3.6)) : 0;
    c.lean += (lean - c.lean) * Math.min(1, dt * 5);
    Object.assign(c, { x, z, yaw: c.yaw + c.lean });
    c.vertical = Math.abs(Math.cos(c.yaw)) > 0.7;
    // Never through another car. Being held up by the police car is as good as
    // being caught.
    const hit = sweep(old, { x: c.x, z: c.z, yaw: c.yaw }, [car, ...(ghost ? [] : others)].filter((o) => clearance(old, o) > 0));
    c.jam = hit && hit.other !== car ? (c.jam ?? 0) + dt : Math.max(0, Math.min(4, c.jam ?? 0) - dt * 0.6);
    if (hit) {
      Object.assign(c, old);
      c.plan.s = was;
      c.lean = 0;
      c.kmh *= 0.4;
      if (c.state === "flee" && hit.other === car) {
        c.boxed = (c.boxed ?? 0) + dt;
        c.pressure = Math.min(1, c.pressure + dt * 0.45);
        c.floor = Math.max(c.floor, c.pressure * 0.8);
      }
    }
    c.speed = c.kmh / 3.6;
    if (c.state === "yield" && c.speed < 0.15 && clear(c) > 12 && (Math.abs(c.offset - out) < 0.4 || (c.still = (c.still ?? 0) + dt) > 1.2)) this.halted(c);
  }
  // Where the lane is for somebody who is at the kerb.
  onLane(c) {
    return { x: c.x - c.offset * Math.cos(c.yaw), z: c.z + c.offset * Math.sin(c.yaw), yaw: c.yaw };
  }
  bolt(c) {
    c.state = "flee";
    c.fled = true;
    this.aim = c;
    this.say(c.kind === "wanted" ? "They have seen you · Stay on them" : "They are not stopping · Stay on them");
    this.emit("flee", c);
  }
  yield(c, beaten = false) {
    c.state = "yield";
    c.still = 0;
    this.aim = c;
    this.say(beaten ? "They are giving up" : "They are pulling over");
    this.emit("yield", c);
  }
  halted(c) {
    c.state = "stopped";
    c.speed = c.kmh = 0;
    this.stop = c;
    this.aim = c;
    c.excuse = c.fled ? fled[c.n % fled.length] : excuses[c.n % excuses.length];
    this.emit("stopped", c);
    if (c.kind === "wanted") this.bail(c);
    else this.say("Get out and walk up to the driver");
  }
  // Ordinary people pull over for the siren, on both sides of the road and long
  // before the police car gets there. Whoever it stops behind stays there, and
  // everybody else goes on once it has passed.
  flag(dt, car, mph, walker) {
    for (const c of this.traffic()) if (c.free > 0) c.free -= dt;
    const { urgent } = this,
      driving = mph > 2;
    if (urgent && !walker)
      for (const c of this.traffic()) {
        if (c.free > 0 || c.suspect || c.police || c.motion || c.stalled > 0 || c.halt) continue;
        const { ahead, right } = relative(car, c);
        if (ahead < 3 || ahead > (driving ? HEARD : SIGHT) || Math.abs(right) > 9.5 || Math.abs(Math.cos(c.yaw - car.yaw)) < 0.7) continue;
        c.halt = this;
        this.flagged.push(c);
      }
    // The closest one in front, going the same way.
    const first = this.flagged
      .filter((c) => {
        const { ahead, right } = relative(car, c);
        return ahead > 2 && ahead < 30 && Math.abs(right) < 6.5 && Math.cos(c.yaw - car.yaw) > 0.7;
      })
      .sort((a, b) => distance(a, car) - distance(b, car))[0];
    this.flagged = this.flagged.filter((c) => {
      const { ahead } = relative(car, c);
      if (c === this.stop) return true;
      if (c.ajar) {
        c.ajar = Math.max(0, c.ajar - dt / 0.5);
        return true;
      }
      if (c.free > 0) {
        c.halt = null;
        return false;
      }
      if (!walker && !this.stop && c === first && mph < 2 && c.speed < 0.3 && !this.suspects.some((s) => ["flee", "yield"].includes(s.state))) {
        this.stop = this.profile(c);
        return true;
      }
      if (walker ? distance(c, walker) < 30 : urgent && ahead > -8 && ahead < HEARD + 15) return true;
      c.halt = null;
      return false;
    });
  }
  // What the computer knows about somebody who was only driving past.
  profile(c) {
    Object.assign(c, { kind: "check", n: c.id, ...driver(c.id), prior: c.id % 3, over: 0, fled: false, state: "stopped", away: distance(c, this.me) });
    c.uninsured = c.id % 4 === 1;
    c.hidden = c.id % 9 === 4 ? crimes[c.id % crimes.length] : "";
    c.excuse = calm[c.id % calm.length];
    c.checked = false;
    this.say("Get out and walk up to the driver");
    this.emit("stopped", c);
    return c;
  }
  release(c) {
    c.driver = null;
    if (c.halt) {
      c.state = "";
      c.free = 20; // seconds without being stopped again
    }
    else if (c.state === "stopped" && !c.empty) {
      c.state = "leave";
      c.done = true;
      c.stalled = 0;
      c.pace = zone(c).limit;
      c.yaw -= c.lean;
      c.lean = 0;
      c.plan = wander(this.onLane(c), c.n + 1);
    }
    if (this.stop === c) this.stop = null;
    if (this.aim === c) this.aim = null;
    this.emit("release", c);
  }
  // The player hit somebody with the car. That takes the fight out of them.
  rammed(c, closing) {
    c.motion = null;
    c.kmh *= 0.55;
    c.speed = c.kmh / 3.6;
    if (c.state === "cruise" && !c.done) return this.bolt(c);
    // One crash is one crash, however often the bumpers touch.
    if (c.state !== "flee" || c.bumped > 0) return;
    c.bumped = 0.9;
    c.pressure = Math.min(1, c.pressure + 0.16 + closing * 0.025);
    c.floor = Math.max(c.floor, c.pressure * 0.85);
    this.say("Hit · Keep pushing");
  }

  // ---- At the window ------------------------------------------------------------------
  // A place next to the car: metres out from the driver's side, and towards
  // the back.
  beside(c, out, back) {
    const side = -laneSign * out;
    return { x: c.x + side * Math.cos(c.yaw) + back * Math.sin(c.yaw), z: c.z - side * Math.sin(c.yaw) + back * Math.cos(c.yaw) };
  }
  // Where the driver stands after getting out, and the officer opposite.
  spot(c) {
    return this.beside(c, 1.62, 0.85);
  }
  window(c) {
    return this.beside(c, 1.75, 2.35);
  }
  // Told to pull over, the driver gets out when the officer walks up.
  door(dt, walker) {
    const c = this.stop;
    if (!c || c.empty) return;
    if (!c.driver && !(walker && distance(walker, c) < 13)) return;
    if (!c.ajar) this.emit("door", c);
    c.ajar = Math.min(1, (c.ajar ?? 0) + dt / 0.5);
    if (c.ajar < 1) return;
    c.driver ??= person({ ...this.spot(c), yaw: c.yaw, name: c.name, look: c.look, pose: "waiting" });
    if (walker) c.driver.yaw = Math.atan2(c.driver.x - walker.x, c.driver.z - walker.z);
  }
  canTalk(walker) {
    return !!walker && !!this.stop?.driver && !this.runner && distance(walker, this.stop.driver) < 2.7;
  }
  // The licence and the record.
  check() {
    const c = this.stop;
    c.checked = true;
    const list = [
      c.hidden ? "WANTED for " + c.hidden : "Licence valid",
      c.uninsured ? "no insurance" : "insured",
      c.prior ? c.prior + (c.prior === 1 ? " earlier ticket" : " earlier tickets") : "clean record",
    ];
    this.emit("check", c);
    return c.name + " · " + list.join(" · ");
  }
  // Whether a decision can be defended afterwards, and what it earns.
  static judge(c, action) {
    const offence = c.over > 0 || c.fled || (c.uninsured && c.checked),
      serious = c.over >= 20 || c.fled || (c.uninsured && c.checked) || (c.over > 0 && c.prior > 1);
    if (action === "arrest") {
      if (c.kind === "wanted" || c.fled || (c.hidden && c.checked)) return { right: true, pay: ARREST };
      return { right: false, pay: -30, why: "No grounds for an arrest · They filed a complaint" };
    }
    if (action === "ticket") return offence ? { right: true, pay: 40 + Math.max(0, c.over) } : { right: false, pay: -30, why: "They did nothing wrong · They filed a complaint" };
    if (action === "court") return serious ? { right: true, pay: 75 } : { right: false, pay: offence ? 0 : -30, why: offence ? "The court sent it back · A ticket was enough" : "They did nothing wrong · They filed a complaint" };
    if (c.hidden && c.checked) return { right: false, pay: -30, why: "You let a wanted person go" };
    return serious ? { right: false, pay: 0, why: "The sergeant says that was too soft" } : { right: true, pay: 20 };
  }
  decide(action) {
    const c = this.stop;
    if (!c) return null;
    const result = Beat.judge(c, action),
      { state, ledger } = this;
    if (action === "arrest" && result.right) {
      // Out of the car and into handcuffs. The pay comes with the ride.
      this.cuffAtCar(c);
      return { ...result, says: "Hands behind your back." };
    }
    if (result.pay > 0) ledger.earn({ ticket: "Ticket written", court: "Summons served", warn: "Good judgement" }[action] ?? "Duty", result.pay);
    else if (result.pay < 0) ledger.ticket(-result.pay, "Complaint");
    if (result.right) state[action === "warn" ? "warnings" : "tickets"]++;
    else if (result.pay < 0) state.complaints++;
    ledger.save();
    this.say(result.right ? { ticket: "Ticket written", court: "Sent to court", warn: "Warning given" }[action] + " · +" + currency + result.pay : result.why + (result.pay ? " · −" + currency + -result.pay : ""));
    this.emit("decided", { car: c, action, ...result });
    this.release(c);
    return result;
  }

  // ---- On foot --------------------------------------------------------------------------
  bail(c) {
    c.empty = true;
    c.ajar = 1;
    const { x, z } = this.spot(c);
    this.emit("door", c);
    this.runner = person({ x, z, yaw: c.yaw, car: c, name: c.name, look: c.look, t: 0, run: true });
    this.say("They are running · Get out and catch them");
    this.emit("bail", c);
  }
  cuffAtCar(c) {
    c.empty = true;
    c.driver = null;
    this.runner = person({ ...this.spot(c), yaw: c.yaw, car: c, name: c.name, look: c.look, t: 0, pose: "cuffed", cuffed: true });
    this.say("Walk them to your car");
    this.emit("cuffed", this.runner);
  }
  canCuff(walker) {
    return !!walker && !!this.runner && !this.runner.cuffed && distance(walker, this.runner) < REACH;
  }
  cuff(walker) {
    if (!this.canCuff(walker)) return false;
    Object.assign(this.runner, { cuffed: true, pose: "cuffed", remaining: 0 });
    this.say("Got them · Walk them to your car");
    this.emit("cuffed", this.runner);
    return true;
  }
  canLoad(walker, car) {
    return !!walker && !!this.runner?.cuffed && distance(this.runner, car) < 4.6 && distance(walker, car) < 4.6;
  }
  load() {
    const { runner, state, ledger } = this;
    if (!runner?.cuffed) return false;
    state.arrests++;
    ledger.earn("Arrest", ARREST);
    this.say("Arrested " + runner.name + " · +" + currency + ARREST);
    this.finish(runner.car);
    this.runner = null;
    this.emit("arrested", runner);
    return true;
  }
  finish(c) {
    c.done = true;
    c.state = "stopped";
    // Their car stays until somebody picks it up.
    if (this.flagged.includes(c)) {
      this.flagged = this.flagged.filter((f) => f !== c);
      c.halt = null;
      c.stalled = 60;
    }
    if (this.stop === c) this.stop = null;
    if (this.aim === c) this.aim = null;
  }
  foot(dt, car, walker) {
    const r = this.runner;
    if (!r) return;
    r.t += dt;
    if (r.cuffed) {
      // A step ahead of the officer, who has a hand on their arm.
      if (!walker) return void (r.remaining = 0);
      const to = { x: walker.x - Math.sin(walker.yaw) * 0.8 + 0.5 * Math.cos(walker.yaw), z: walker.z - Math.cos(walker.yaw) * 0.8 - 0.5 * Math.sin(walker.yaw) };
      const goal = this.walkable(to.x, to.z) ? to : walker;
      if (distance(r, goal) > 0.3) this.walk(r, goal, dt, distance(r, goal) > 2.5 ? 4.4 : walker.run ? 4.2 : 3.1);
      else r.remaining = 0;
      r.pose = "cuffed";
      return;
    }
    const me = walker ?? car,
      gap = distance(r, me);
    // Away from the officer, wherever there is room. They pick a new line every
    // so often, and they run out of breath.
    if (!r.goal || distance(r, r.goal) < 1.5 || (r.turn -= dt) < 0) {
      const away = Math.atan2(r.x - me.x, r.z - me.z);
      let best = null;
      for (let i = 0; i < 16; i++) {
        const a = away + (i * Math.PI) / 8;
        let d = 0;
        while (d < 22 && this.walkable(r.x + Math.sin(a) * (d + 1), r.z + Math.cos(a) * (d + 1))) d++;
        if (d < 2) continue;
        const score = d * (1.3 + Math.cos(a - away)) - (r.a === undefined ? 0 : 2 * (1 - Math.cos(a - r.a)));
        if (!best || score > best.score) best = { score, a, d };
      }
      if (best) {
        r.a = best.a;
        r.goal = { x: r.x + Math.sin(best.a) * best.d, z: r.z + Math.cos(best.a) * best.d };
      }
      r.turn = 1.1;
    }
    const pace = r.t < 4 ? 5 : Math.max(2.9, 5 - (r.t - 4) * 0.22);
    if (r.goal) this.walk(r, r.goal, dt, pace);
    r.lost = gap > 110 ? (r.lost ?? 0) + dt : 0;
    if (r.lost > 7) {
      this.state.escaped++;
      this.say("They got away on foot");
      this.finish(r.car);
      this.runner = null;
      this.emit("escaped", r.car);
    }
  }
  // ---- What to do now --------------------------------------------------------------------
  hint(walker, car) {
    if (this.canCuff(walker)) return "Handcuff them";
    if (this.canLoad(walker, car)) return "Put them in the car";
    if (this.canTalk(walker)) return "Talk to the driver";
    return "";
  }
  instruction(walker) {
    const { runner, stop, target } = this;
    if (runner && !runner.cuffed) return (walker ? "Run them down · " : "On foot · Get out and catch them · ") + Math.round(distance(runner, this.me)) + " m";
    if (runner) return this.shown > 3 ? this.message : walker ? "Walk them to your car" : "Your prisoner is waiting outside";
    if (stop && !walker) return "Get out and walk up to the driver";
    if (stop) return this.canTalk(walker) ? "" : "Walk up to the driver";
    if (this.shown > 0) return this.message;
    if (target?.state === "flee") return "Stay on them · " + Math.round(target.pressure * 100) + "%";
    if (target?.state === "cruise" && target.away < 45 && !this.siren) return "Q · Siren on to pull them over";
    return "";
  }
}
