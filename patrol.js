import {segment, motorway, divided} from "./network.js";
import { laneSign, currency } from "./world.js";
import { distance, angle, bearing, limitAt, road, snap } from "./navigation.js";
import { STEP } from "./explore.js";
import { casebook } from "./casebook.js";

const PATIENCE = 4, // seconds over the limit before anybody minds
  EASING = 4, // extra seconds to slow down where the limit drops
  repeatCharge = 18; // seconds over the limit before the next fine
const MPH = 0.44704;
// Nights in jail run faster than the street: two seconds an hour, and you can
// sleep through them. The first one starts at 20:00, and 08:00 ends each.
const HOUR = 2,
  BOOKED = 20,
  WAKE = 8;
export const BAIL = 60; // dollars for every night that is left

// A point given in a car's own frame: metres to its right and behind it.
export const local = (car, right, back) => ({
  x: car.x + right * Math.cos(car.yaw) + back * Math.sin(car.yaw),
  z: car.z - right * Math.sin(car.yaw) + back * Math.cos(car.yaw),
});
// The reverse: how far right of and ahead of `car` a point lies.
export function relative(car, p) {
  const dx = p.x - car.x,
    dz = p.z - car.z,
    c = Math.cos(car.yaw),
    s = Math.sin(car.yaw);
  return { right: dx * c - dz * s, ahead: -dx * s - dz * c };
}
// “a 55 zone”, “an 80 zone”
const inZone = (limit) => (limit === 80 ? "an " : "a ") + limit + " zone";
const upright = (yaw) => Math.abs(Math.cos(yaw)) > 0.7;

// Cruisers follow the actual path taken around corners. Distance along the
// trail is independent of the frame rate and the player's speed.
export class Patrol {
  // Nothing here is random. Every fine, stop, tactic and pursuit is certain
  // once its condition is met, and nobody under the limit gets stopped.
  constructor(
    ledger,
    { storage, walkable = () => true, emit = () => {}, choose, limit = limitAt, patience = PATIENCE } = {},
  ) {
    Object.assign(this, { ledger, walkable, emit, choose, patience, posted: limit });
    this.cases = casebook(storage);
    this.reset();
  }
  reset() {
    this.phase = "clear";
    this.cooldown = this.over = this.slow = this.overTotal = 0;
    this.limit = this.former = this.easing = 0;
    this.trail = [];
    this.travel = 0;
    this.units = [];
    this.props = [];
    this.leaving = [];
    this.officers = [];
    this.scene = this.plan = this.strip = null;
    this.flat = this.deciding = this.ran = false;
    this.chased = this.siege = 0;
    this.dodged = [];
    this.robbed = null;
    this.site = false;
    this.message = "";
    this.messageTime = this.range = this.ids = this.mph = 0;
  }
  get unit() {
    return this.units[0] ?? null;
  }
  // Everything with wheels, for the street to draw and collide with.
  get cruisers() {
    return [...this.units, ...this.props, ...this.leaving.map((l) => l.unit)];
  }
  get agents() {
    return [
      ...this.officers,
      ...this.leaving.map((l) => l.officer).filter(Boolean),
    ];
  }
  cruiser(values) {
    return {
      id: -1 - this.ids++,
      police: true,
      active: true,
      speed: 0,
      lane: 0,
      ...values,
    };
  }
  record(car) {
    this.car = car;
    // Cruisers at a robbery follow the street to the shop, not the car.
    if (this.site) return;
    let tail = this.trail.at(-1);
    // Backing up rolls the trail back in, so cruisers stay behind the car.
    while (this.trail.length > 1 && relative(car, tail).ahead > 0.4 && distance(car, tail) < 3) {
      this.trail.pop();
      tail = this.trail.at(-1);
      this.travel = tail.s;
    }
    if (tail) {
      const delta = distance(car, tail);
      if (delta < 0.75) return;
      this.travel += delta;
    }
    this.trail.push({ x: car.x, z: car.z, yaw: car.yaw, s: this.travel });
    while (this.trail.length > 2 && this.travel - this.trail[1].s > 450)
      this.trail.shift();
  }
  add(gap, lane) {
    // With no road behind the player yet, assume it is straight.
    const [first] = this.trail;
    if (this.travel - first.s < gap)
      this.trail.unshift({ ...local(first, 0, gap), yaw: first.yaw, s: first.s - gap });
    const s = Math.max(this.trail[0].s, this.travel - gap);
    const u = this.cruiser({ lane, s, speed: 13 });
    this.units.push(u);
    this.place(u);
  }
  place(u) {
    if (!u.free) {
      const i = this.trail.findIndex((p) => p.s >= u.s);
      const b = this.trail.at(i),
        a = this.trail[Math.max(0, i - 1)];
      const t = Math.min(1, (u.s - a.s) / (b.s - a.s || 1));
      const at = {
        x: a.x + t * (b.x - a.x),
        z: a.z + t * (b.z - a.z),
        yaw: a.yaw + t * angle(b.yaw - a.yaw),
      };
      // Past the end of the trail a cruiser is in front of the player.
      const beyond = Math.min(0, this.travel - u.s);
      let next=local(at,u.lane,beyond);
      // Stay on the same carriageway when following a bend or a narrow slip road.
      if(at.x>728 && (!road(next.x,next.z) || (divided(at.x) &&
         (next.z-motorway.at(next.x))*(at.z-motorway.at(at.x))<0)))next={x:at.x,z:at.z};
      Object.assign(u,next,{yaw:at.yaw});
    }
    u.vertical = upright(u.yaw);
  }
  // `prior` is the ticket count before this stop, which is what a record shows.
  start(reason, detail = reason, prior = this.ledger.state.tickets, gap = 34) {
    this.prior = prior;
    this.phase = "stop";
    this.reason = reason;
    this.detail = detail;
    this.elapsed = this.slow = this.far = this.chased = 0;
    this.ran = false;
    this.dodged = [];
    this.cases.book.stops++;
    this.cases.save();
    this.add(gap, -3.1);
    this.emit("siren");
  }
  pursue() {
    this.phase = "chase";
    this.slow = this.far = 0;
    this.next = 5;
    if (this.units.length === 1) this.add(this.robbed ? 108 : 48, 3);
    this.emit("chase");
  }
  // A robbery alarm. Two cruisers come for the shop if the robber is on foot
  // there, and for the car if it is already on its way.
  raid(crime, walker = null) {
    if (this.custody) return;
    this.robbed = crime;
    const detail = "Robbing " + crime.name;
    if (this.scene) {
      this.scene.reason = this.reason = this.detail = detail;
      return;
    }
    if (!this.unit) {
      const { car } = this;
      if (walker && distance(walker, car) > 40) this.approachShop(crime.shop);
      this.start("Robbery", detail, undefined, 92);
    } else this.reason = this.detail = detail;
    if (this.phase !== "chase") this.pursue();
  }
  // Give the cruisers a straight run along the avenue, up to the door.
  approachShop({ avenue, side, z }) {
    const yaw = side * laneSign < 0 ? 0 : Math.PI,
      x = avenue - side * 3;
    const end = { x, z: z + (side * laneSign < 0 ? 5 : -5), yaw };
    const far = { ...local(end, 0, 112), yaw };
    this.site = true;
    this.trail = [{ ...far, s: this.travel - 112 }, { ...end, s: this.travel }];
  }
  // Back behind the car after that, at a distance that makes sense.
  regroup() {
    const { car } = this;
    this.site = false;
    this.trail = [
      { ...local(car, 0, 130), yaw: car.yaw, s: this.travel - 130 },
      { x: car.x, z: car.z, yaw: car.yaw, s: this.travel },
    ];
    for (const u of this.units) {
      u.s = this.travel - Math.min(110, Math.max(24, distance(u, car)));
      u.free = false;
    }
  }
  charge(amount, title) {
    const paid = this.ledger.ticket(amount, title);
    return paid ? " · −" + currency + paid : " · Wallet empty";
  }

  // ---- Driving -------------------------------------------------------------
  follow(dt, mph) {
    const chase = this.phase === "chase",
      top = chase ? 62 : 34;
    this.units.forEach((u, index) => {
      if (u.free) {
        // Cutting in: slide across to the player's line while braking.
        u.speed = Math.max(0, u.speed - 7.5 * dt);
        const slide = u.drift * Math.min(1, dt * 1.6);
        u.drift -= slide;
        const next = local(u, slide, -u.speed * dt);
        if (road(next.x, next.z)) Object.assign(u, next);
        else u.speed = 0;
        // Once the player is past it, it joins the pursuit from behind.
        const { right, ahead } = relative(this.car, u);
        if (ahead < -5) {
          u.free = false;
          u.lane = right;
          u.s = Math.max(this.trail[0].s, this.travel + ahead);
        }
        return this.place(u);
      }
      // On a stop the cruiser parks behind; in a chase the two flank the car.
      const hold = u.hold ?? (chase ? 4.5 + index * 2.5 : 8.4);
      const lane = u.want ?? (chase ? (index ? 3 : -3.1) : laneSign * 0.3);
      const gap = this.travel - u.s;
      const desired = Math.min(
        top,
        Math.max(0, mph * MPH + (gap - hold) * 0.92),
      );
      u.speed = Math.max(
        u.speed - 14 * dt,
        Math.min(desired, u.speed + dt * 11),
      );
      u.s += Math.min(Math.max(0, gap - hold + 1), u.speed * dt);
      // A player backing up pushes the cruiser behind them back as well.
      if (!chase && this.travel - u.s < 6.6) u.s = this.travel - 6.6;
      u.lane +=
        (lane - u.lane) * Math.min(1, dt * 1.5) * Math.min(1, u.speed / 4);
      this.place(u);
    });
    const { unit } = this;
    this.range = unit.free
      ? Math.round(distance(unit, this.car))
      : Math.max(0, Math.round(this.travel - unit.s));
  }
  closest(p) {
    return Math.min(
      ...[...this.units, ...this.props].map((u) => distance(u, p)),
    );
  }

  // ---- Officers on foot ----------------------------------------------------
  // `side` is -1 at the driver's door and 1 at the passenger's.
  deploy(unit, side) {
    const o = {
      unit,
      side,
      yaw: unit.yaw,
      steps: 0,
      progress: 0,
      remaining: 0,
      offset: 0,
      bob: 0,
      ...local(unit, side * 1.5, -0.2),
    };
    this.officers.push(o);
    this.emit("door", o);
  }
  // Walk straight there, sliding past cars and walls on the way.
  walk(o, target, dt, pace) {
    const left = distance(o, target);
    o.run = pace > 2;
    if (left < 0.22) {
      o.remaining = 0;
      return true;
    }
    const step = Math.min(left, pace * dt);
    const talking = this.scene && ["out", "talk"].includes(this.scene.stage);
    const clear = (x, z) => {
      if (!this.walkable(x, z)) return false;
      // Step around the person being talked to.
      const { walker } = this;
      if (
        walker &&
        talking &&
        Math.hypot(x - walker.x, z - walker.z) < Math.min(0.9, distance(o, walker))
      )
        return false;
      const r = relative(this.car, { x, z });
      return Math.abs(r.right) > 1.15 || Math.abs(r.ahead) > 2.55;
    };
    const ideal = bearing(o, target);
    for (const turn of [0, 0.5, -0.5, 1, -1, 1.6, -1.6, 2.2, -2.2]) {
      const yaw = ideal + turn,
        x = o.x - Math.sin(yaw) * step,
        z = o.z - Math.cos(yaw) * step;
      if (!clear(x, z)) continue;
      o.yaw += angle(yaw - o.yaw) * Math.min(1, dt * 9);
      o.x = x;
      o.z = z;
      o.remaining = Infinity;
      o.progress += step / STEP;
      while (o.progress >= 1) {
        o.progress--;
        o.steps++;
        this.emit("step", o);
      }
      return false;
    }
    o.remaining = 0;
    return false;
  }
  // Where an officer stands to talk: at the window, or facing someone on foot.
  post(o, walker) {
    if (!walker)
      return {
        ...local(this.car, o.side * 1.5, 0.1),
        yaw: this.car.yaw + (o.side * Math.PI) / 2,
      };
    // In front and to the left, where the player can see them both next to
    // the conversation.
    const a = this.scene.facing + (o.side < 0 ? 0.6 : 1.35);
    return {
      x: walker.x - Math.sin(a) * 1.7,
      z: walker.z - Math.cos(a) * 1.7,
      yaw: bearing(o, walker),
    };
  }
  approach(reason) {
    const { x, z, yaw } = this.walker ?? this.car;
    this.scene = {
      stage: "out",
      t: 0,
      reason,
      chased: this.phase === "chase",
      at: { x, z },
      facing: yaw,
    };
    this.slow = 0;
    for (const u of this.units) u.speed = 0;
  }
  face(o, post, dt) {
    o.yaw += angle(post.yaw - o.yaw) * Math.min(1, dt * 8);
  }
  talk(dt) {
    const { scene, walker } = this,
      pace = scene.chased ? 3.1 : 1.6;
    scene.t += dt;
    if (scene.stage === "out") {
      const crew = this.units.slice(0, scene.chased ? 2 : 1);
      if (scene.t > 0.8 && this.officers.length < crew.length)
        this.deploy(
          crew[this.officers.length],
          this.officers.length ? laneSign : -laneSign,
        );
      let ready = this.officers.length > 0;
      for (const o of this.officers) {
        const post = this.post(o, walker);
        if (this.walk(o, post, dt, pace)) this.face(o, post, dt);
        else if (o === this.officers[0]) ready = false;
      }
      if (!ready) return;
      scene.stage = "talk";
      scene.t = 0;
      this.emit("talk", scene);
      return;
    }
    for (const o of this.officers) {
      const post = this.post(o, walker);
      if (distance(o, post) < 0.7) {
        o.remaining = 0;
        this.face(o, post, dt);
      } else this.walk(o, post, dt, pace);
    }
    // Nobody stands at a window forever.
    if (scene.t > 75) this.robbed ? this.arrest("robbery") : this.decide("let_go");
  }
  // ---- Under arrest ---------------------------------------------------------
  // cuff: hands behind the back. escort: the walk to the cruiser. ride: the
  // screen goes dark. cell: questioning, until discharge() is called. booked:
  // dark again. jail: the sentence. free: back to the street.
  get custody() {
    const stage = this.scene?.stage;
    return ["cuff", "escort", "ride", "cell", "booked", "jail", "free"].includes(stage) ? stage : "";
  }
  arrest(reason) {
    if (this.scene?.stage !== "talk") return;
    this.cases.book.busts += this.scene.chased ? 0 : 1;
    this.cases.save();
    Object.assign(this.scene, { stage: "cuff", t: 0, hold: 0, reason });
    this.emit("arrest", reason);
  }
  detain(dt) {
    const { scene, walker } = this,
      [lead, partner] = this.officers;
    scene.t += dt;
    if (scene.stage === "cuff") {
      if (!walker) return;
      // Turn around, with the back to the officer.
      if (!scene.hold)
        walker.yaw += angle(bearing(lead, walker) - walker.yaw) * Math.min(1, dt * 6);
      const behind = { ...local(walker, 0, 0.58), yaw: walker.yaw };
      const there = scene.hold || this.walk(lead, behind, dt, 1.7) || distance(lead, behind) < 0.3 || scene.t > 7;
      if (partner) {
        const post = { ...local(walker, -1.5, 0.5), yaw: 0 };
        post.yaw = bearing(partner, walker);
        if (this.walk(partner, post, dt, 1.7)) this.face(partner, post, dt);
      }
      if (!there) return;
      lead.remaining = 0;
      lead.pose = "cuffing";
      this.face(lead, behind, dt);
      const before = scene.hold;
      scene.hold += dt;
      if (before <= 0.7 && scene.hold > 0.7) {
        walker.pose = "cuffed";
        this.emit("cuffs", walker);
      }
      if (scene.hold > 2.6) {
        scene.stage = "escort";
        scene.t = 0;
        lead.pose = "escort";
      }
      return;
    }
    if (scene.stage === "escort") {
      const door = local(lead.unit, -1.55, 0.75);
      walker.offset = 0;
      const there = this.walk(walker, door, dt, 1.35);
      const beside = local(walker, -0.56, 0.2);
      this.walk(lead, beside, dt, distance(lead, beside) > 1 ? 1.9 : 1.2);
      if (partner && this.walk(partner, local(partner.unit, partner.side * 1.5, -0.2), dt, 1.6)) partner.remaining = 0;
      // After a foot chase the cruiser can be far away. Nobody has to watch that.
      if (there || scene.t > 10) {
        walker.remaining = 0;
        this.emit("door", lead);
        scene.stage = "ride";
        scene.t = 0;
        this.emit("ride");
      }
      return;
    }
    if (scene.stage === "ride" && scene.t > 3.4) {
      scene.stage = "cell";
      scene.t = 0;
      this.emit("cell", scene);
    } else if (scene.stage === "booked" && scene.t > 3.2) {
      Object.assign(scene, { stage: "jail", t: 0, hours: 0 });
      this.emit("jail", scene);
    } else if (scene.stage === "jail") {
      scene.hours += dt / HOUR;
      if (scene.hours >= this.term) this.unlock("Sentence served");
    } else if (scene.stage === "free" && scene.t > 2.2) {
      const { amount, how } = scene,
        hour = this.jailHour;
      this.finish();
      // They are long gone by the time the player is back on the street.
      this.leaving = [];
      this.cooldown = 45;
      this.emit("free", hour);
      return how + (amount ? this.charge(amount, "Police charges") : " · No fine");
    }
  }
  // The interrogation is over: so much to pay, so many nights to serve.
  discharge(amount, nights = 1) {
    if (this.scene?.stage !== "cell") return;
    Object.assign(this.scene, { stage: "booked", t: 0, amount, nights });
    this.emit("verdict", nights);
  }
  // Hours from booking until the morning of release.
  get term() {
    return 24 * (this.scene.nights - 1) + (24 - BOOKED) + WAKE;
  }
  get jailHour() {
    return (BOOKED + (this.scene.hours ?? 0)) % 24;
  }
  // Mornings seen so far.
  get served() {
    return Math.floor(((this.scene.hours ?? 0) + BOOKED - WAKE) / 24);
  }
  get bail() {
    return BAIL * (this.scene.nights - this.served);
  }
  // Skip ahead to the next morning.
  sleepIn() {
    const { scene } = this;
    if (scene?.stage !== "jail") return;
    scene.hours = 24 * (this.served + 1) - (BOOKED - WAKE);
  }
  postBail() {
    if (this.scene?.stage !== "jail" || !this.ledger.pay("Bail", this.bail)) return false;
    this.unlock("Out on bail");
    return true;
  }
  unlock(how) {
    Object.assign(this.scene, { stage: "free", t: 0, how });
    this.emit("unlock", how);
  }
  // Everything an interview can check an answer against.
  get facts() {
    return {
      reason: this.detail,
      mph: Number(this.detail?.match(/(\d+) mph/)?.[1] ?? 0),
      limit: Number(this.detail?.match(/(\d+) zone/)?.[1] ?? this.limit),
      chased: this.chased > 0,
      seconds: Math.max(5, Math.round(this.chased)),
      // Half a minute of running, or any running on foot, means the station.
      long: this.chased > 28 || this.ran || !!this.robbed,
      robbed: this.robbed,
      onFoot: this.ran,
      dodged: this.dodged.filter((name) => name === "spike_strip" || name === "roadblock"),
      record: this.history,
    };
  }
  // The officer's decision, from the language model or the fallback script.
  // `forgive` takes the speeding fine back as well.
  decide(action, reason = "Extra ticket", forgive = false) {
    if (this.scene?.stage !== "talk") return;
    const event =
      action === "write_ticket"
        ? reason + this.charge(30, reason)
        : action === "give_warning"
          ? (forgive && this.ledger.forgive() ? "Warning given · Fine cancelled" : "Warning given · Free to go")
          : "Check complete · Free to go";
    this.finish();
    this.announce(event);
    return event;
  }
  // The stop is over. Officers walk back, get in and drive off in their own
  // time while the player is free to go.
  finish() {
    for (const unit of this.units) {
      unit.active = false;
      const officer = this.officers.find((o) => o.unit === unit);
      this.leaving.push({ unit, officer, t: 0 });
    }
    this.units = [];
    this.release(4);
    this.officers = [];
    this.scene = this.plan = this.strip = null;
    this.flat = this.site = false;
    this.robbed = null;
    this.siege = 0;
    this.phase = "clear";
    this.cooldown = 20;
    this.emit("clear");
  }
  // Parked cruisers leave one after another, nearest to the left first.
  release(delay) {
    this.props.reverse().forEach((unit, i) => {
      unit.active = false;
      this.leaving.push({ unit, t: -delay - i * 2.5 });
    });
    this.props = [];
  }
  depart(dt, player) {
    this.leaving = this.leaving.filter((l) => {
      const { unit, officer } = l;
      if (officer) {
        l.t += dt;
        const door = local(unit, officer.side * 1.5, -0.2);
        if (this.walk(officer, door, dt, 1.9) || l.t > 14) {
          this.emit("door", officer);
          l.officer = null;
          l.t = 0;
        }
        return true;
      }
      l.t += dt;
      if (l.t > 1.2) {
        // Pull out past the player, then away down the street.
        const { turn } = unit;
        unit.speed = Math.min(turn ? 5 : 17, unit.speed + 4 * dt);
        if (turn && relative(turn, unit).right < 0.6) {
          // From across the road, round into the opposite lanes.
          const left = angle(turn.yaw + Math.PI - unit.yaw);
          unit.yaw += Math.sign(left) * Math.min(Math.abs(left), (unit.speed / 4.6) * dt);
          unit.vertical = upright(unit.yaw);
          if (Math.abs(left) < 0.02) unit.turn = null;
        }
        const { right, ahead } = relative(unit, player);
        const around = !turn && ahead > -4 && ahead < 22 && Math.abs(right) < 2.9;
        const pull = around ? -laneSign * 2.4 * dt * Math.min(1, unit.speed / 3) : 0;
        const next = local(unit, pull, -unit.speed * dt);
        if (!road(next.x, next.z)) return distance(unit, player) < 45;
        Object.assign(unit, next);
      }
      return distance(unit, player) < 95;
    });
  }

  // ---- Tactics -------------------------------------------------------------
  // A clear stretch of road ahead in the direction of travel, mid-block.
  ahead(from, to) {
    const { car } = this;
    if(car.x>728){
      const edge=segment(car.x,car.z),dir=-Math.sign(Math.sin(car.yaw));
      if(edge!==motorway || !dir || from>to)return;
      const x=car.x+dir*from;
      if(!divided(x) || !divided(car.x))return;
      const z=edge.at(x)+dir*laneSign*edge.lanes[0];
      return {x,z,yaw:Math.atan2(-dir,edge.at(x)-edge.at(x+dir)),
        center:laneSign*edge.lanes[0]-(car.z-edge.at(car.x))*dir};
    }
    const yaw = (Math.round(car.yaw / (Math.PI / 2)) * Math.PI) / 2;
    if (Math.abs(angle(car.yaw - yaw)) > 0.2) return;
    const straight = { x: car.x, z: car.z, yaw },
      vertical = upright(yaw);
    const center = vertical
      ? (snap(car.x) - car.x) * Math.cos(yaw)
      : -(snap(car.z) - car.z) * Math.sin(yaw);
    if (Math.abs(center) > 8) return;
    for (let d = from; d <= to; d += 5) {
      const p = local(straight, center, -d),
        along = vertical ? p.z : p.x;
      if (road(p.x, p.z) && Math.abs(along - snap(along)) > 24)
        return { ...p, yaw, center };
    }
  }
  reach(mph) {
    return Math.max(95, mph * MPH * 4);
  }
  options(mph) {
    const list = [],
      close = this.range < 18 && !this.unit.free;
    if (mph > 30) {
      if (this.ahead(this.reach(mph), 300))
        list.push("spike_strip", "roadblock");
      if (close && mph < 115) list.push("pit_maneuver");
    }
    if (close && mph > 14 && mph < 95) list.push("box_in");
    return list;
  }
  tactics(dt, mph) {
    if (this.plan) return this[this.plan.name](dt, mph);
    this.next -= dt;
    if (this.next > 0 || this.deciding) return;
    const ready = this.options(mph);
    if (!ready.length) {
      this.next = 1;
      return;
    }
    const { cases } = this,
      options = cases.sensible(ready);
    const go = (name) => {
      this.deciding = false;
      if (this.phase !== "chase" || this.plan || this.scene) return;
      // Things move on while dispatch thinks, so check again.
      const now = this.options(this.mph);
      if (!now.includes(name)) name = cases.best(cases.sensible(now));
      if (name) this.launch(name);
      else this.next = 1;
    };
    const fallback = () => go(cases.best(options));
    if (!this.choose || options.length === 1) return fallback();
    this.deciding = true;
    this.choose({
      mph: Math.round(mph),
      range: this.range,
      available: options,
      results: cases.results(options),
    }).then(
      (name) => (options.includes(name) ? go(name) : fallback()),
      fallback,
    );
  }
  launch(name) {
    this.plan = { name, t: 0, stage: 0 };
    const reach = this.reach(this.mph);
    if (name === "spike_strip") {
      const p = this.ahead(reach, 300);
      // Across the lane being driven in. Changing lanes gets around it.
      this.strip = { ...local(p, -p.center, 0), yaw: p.yaw, half: 2.6 };
      this.props.push(
        this.cruiser({
          ...local(p, laneSign*5.9, 9),
          yaw: p.yaw,
          vertical: upright(p.yaw),
        }),
      );
    } else if (name === "roadblock") {
      const p = this.ahead(Math.max(125, reach), 320) ?? this.ahead(reach, 300);
      const yaw = p.yaw + Math.PI / 2;
      this.plan.at = { x: p.x, z: p.z, yaw: p.yaw };
      // Two cruisers nose to tail. The far lane stays open for a good driver.
      for (const side of [5.1, 0.2])
        this.props.push(
          this.cruiser({
            ...local(p, laneSign*side, 0),
            yaw,
            vertical: upright(yaw),
            turn: this.plan.at,
          }),
        );
    }
    this.emit("tactic", name);
  }
  // Record how it went, so dispatch knows better next time.
  settle(worked, cancelled = false) {
    const { plan } = this;
    if (!plan) return;
    if (!cancelled) {
      this.cases.note(plan.name, worked);
      if (!this.dodged.includes(plan.name)) this.dodged.push(plan.name);
    }
    for (const u of this.units) {
      delete u.hold;
      delete u.want;
    }
    this.plan = null;
    if (!worked) this.release(0);
    this.next = worked ? 9 : 5;
    if (!worked && !cancelled) this.emit("failed", plan.name);
  }
  spike_strip(dt) {
    const { plan, strip, car } = this;
    plan.t += dt;
    const { right, ahead } = relative(strip, car);
    if (ahead > 0.5) {
      const hit = Math.abs(right) < strip.half + 0.85 && ahead < 30;
      if (hit) {
        this.flat = true;
        this.emit("flat");
        this.announce("Tyres blown · Spike strip");
      }
      this.settle(hit);
    } else if (plan.t > 16 || Math.abs(right) > 30) this.settle(false);
  }
  roadblock(dt, mph) {
    const { plan, car } = this;
    plan.t += dt;
    const { right, ahead } = relative(plan.at, car);
    if (mph < 6 && ahead > -30 && ahead < 4) this.settle(true);
    else if (ahead > 4 || plan.t > 20 || Math.abs(right) > 30)
      this.settle(false);
  }
  pit_maneuver(dt, mph) {
    const { plan, unit } = this;
    plan.t += dt;
    if (plan.stage === 0) {
      unit.hold = 3.4;
      unit.want = -1.5;
      if (this.travel - unit.s < 4.8 && plan.t > 1.3) {
        plan.stage = 1;
        plan.t = 0;
        this.emit("pit");
      } else if (plan.t > 7) this.settle(false);
    } else if (mph < 14) this.settle(true);
    else if (plan.t > 4) this.settle(false);
  }
  box_in(dt, mph) {
    const { plan, unit, car } = this;
    plan.t += dt;
    if (plan.stage === 0) {
      unit.hold = -9;
      unit.want = -3.3;
      if (this.travel - unit.s < -7.5) {
        // In front: cut across and brake on its own path from here.
        plan.stage = 1;
        plan.t = 0;
        unit.free = true;
        unit.drift = -unit.lane;
        unit.speed = Math.max(unit.speed, mph * MPH);
      } else if (plan.t > 9) this.settle(false);
      return;
    }
    if (mph < 4) this.settle(true);
    else if (relative(car, unit).ahead < -1 || plan.t > 9) this.settle(false);
  }

  // ---- Every frame ---------------------------------------------------------
  announce(event) {
    this.message = event;
    this.messageTime = 5;
  }
  update(dt, car, mph, walker = null, indoors = false) {
    this.walker = walker || null;
    if (this.custody) {
      this.messageTime = 0;
      const event = this.detain(dt) ?? "";
      if (event) this.announce(event);
      return event;
    }
    this.mph = mph;
    this.messageTime -= dt;
    this.cooldown = Math.max(0, this.cooldown - dt);
    this.record(car);
    this.depart(dt, walker || car);
    let event = "";
    const limit = this.posted(car);
    if (limit < this.limit) {
      this.former = this.easing > 0 ? Math.max(this.former, this.limit) : this.limit;
      this.easing = EASING;
    }
    this.limit = limit;
    this.easing -= dt;
    // Judged by the number on the dashboard, so exactly at the limit is fine.
    const allowed = this.easing > 0 ? Math.max(this.former, limit) : limit;
    if (Math.round(mph) <= allowed || walker) this.over = this.overTotal = 0;
    else {
      const first = this.overTotal < this.patience;
      this.overTotal += dt;
      this.over += dt;
      if (first ? this.overTotal >= this.patience : this.over >= repeatCharge) {
        this.over = 0;
        const reading = Math.round(mph) + " mph",
          prior = this.ledger.state.tickets;
        event =
          "Speeding · " +
          reading +
          this.charge(mph > limit + 30 ? 60 : 25, "Speeding fine");
        if (!this.unit && !this.cooldown)
          this.start(
            "Speeding",
            "Speeding, " + reading + " in " + inZone(limit),
            prior,
          );
      }
    }
    if (this.unit) event = this.enforce(dt, mph, indoors) || event;
    if (event) this.announce(event);
    return event;
  }
  enforce(dt, mph, indoors) {
    const { car, walker, scene } = this;
    if (scene) {
      const gone = walker
        ? distance(scene.at, walker) > 12
        : distance(scene.at, car) > 7 && mph > 5 ||
          // There is a police car right behind.
          relative({ ...scene.at, yaw: car.yaw }, car).ahead < -2.6;
      if (!gone) return void this.talk(dt);
      this.scene = null;
      this.detail = "Driving off during a stop";
      this.emit("flee");
      this.pursue();
      return "Fleeing the stop · Police in pursuit";
    }
    // Officers left on the street get back in before their cruiser moves.
    if (this.officers.length && !walker) {
      this.officers = this.officers.filter((o) => {
        const door = local(o.unit, o.side * 1.5, -0.2);
        const back = this.walk(o, door, dt, 3.6);
        if (back) this.emit("door", o);
        return !back;
      });
      this.range = Math.round(distance(this.unit, car));
      if (this.officers.length) return;
      // The chase resumes from where the cruisers stand.
      if (this.site) this.regroup();
      for (const u of this.units)
        if (!u.free) u.s = Math.max(this.trail[0].s, this.travel - distance(u, car));
    }
    if (this.site && !walker) this.regroup();
    if (this.phase === "chase") this.chased += dt;
    if (this.phase === "chase" && walker) return this.onFoot(dt, indoors);
    this.follow(dt, mph);
    this.elapsed += dt;
    if (this.phase === "chase") this.tactics(dt, mph);
    const near = this.closest(walker ?? car) < 24;
    this.slow = mph < 2 && near ? this.slow + dt : 0;
    if (this.phase === "stop") {
      if (this.slow > 1) this.approach(this.detail);
      else if (this.elapsed >= 9 && mph > 8) {
        this.detail = "Failing to stop, long chase";
        this.pursue();
        return "Failing to stop · Police in pursuit";
      }
      return;
    }
    this.far = this.range > 170 ? this.far + dt : 0;
    if (this.far > 5) return this.escape();
    if (this.slow >= 3) return this.bust();
  }
  // The driver bailed out, so the officers do too.
  onFoot(dt, indoors) {
    const { walker } = this;
    // They know where a robber is, so hiding in that same shop does not work.
    const trapped = indoors === "robbery",
      hidden = indoors && !trapped;
    this.settle(false, true);
    if (!this.officers.length) {
      this.follow(dt, 0);
      if (this.units.some((u) => u.speed > 1.5)) {
        this.range = Math.round(this.closest(walker));
        return;
      }
      this.units.forEach((u, i) => this.deploy(u, i ? laneSign : -laneSign));
      this.ran = true;
      this.emit("foot");
    }
    let gap = Infinity;
    for (const o of this.officers) {
      const away = distance(o, walker);
      gap = Math.min(gap, away);
      if (hidden || away < (trapped ? 2.2 : 1.2)) {
        o.remaining = 0;
        continue;
      }
      // Split up: the second officer runs to cut the suspect off.
      const lead = o.side > 0 && walker.remaining && away > 5 ? 4 : 0;
      const aim = {
        x: walker.x - Math.sin(walker.yaw) * lead,
        z: walker.z - Math.cos(walker.yaw) * lead,
      };
      // They can keep up with a sprint, but not catch it.
      this.walk(o, aim, dt, walker.sprint && walker.remaining ? 5.2 : 3.15);
    }
    this.range = Math.round(gap);
    this.siege = trapped && gap < 3 ? this.siege + dt : 0;
    if (this.siege > 6) {
      this.siege = 0;
      this.emit("storm");
      return;
    }
    this.far = gap > 45 || hidden ? this.far + dt : 0;
    if (this.far > (hidden ? 14 : 4)) return this.escape();
    this.slow = !indoors && gap < 1.5 ? this.slow + dt : 0;
    if (this.slow > 0.35) return this.bust();
  }
  bust() {
    this.settle(true);
    this.cases.book.busts++;
    this.cases.save();
    const event = "Busted" + this.charge(45, "Failure to stop");
    this.approach(this.detail);
    this.emit("bust");
    return event;
  }
  escape() {
    this.settle(false);
    this.cases.book.escapes++;
    this.cases.save();
    this.finish();
    this.emit("lost");
    return "Police lost you";
  }
  get history() {
    return this.cases.history(this.prior ?? this.ledger.state.tickets);
  }
  get instruction() {
    if (!this.unit) return this.messageTime > 0 ? this.message : "";
    if (this.custody) return "";
    if (this.scene?.stage === "talk") return "";
    if (this.messageTime > 2 && /^(?:Busted|Tyres)/.test(this.message))
      return this.message;
    if (this.scene) return "Stay put · Officer approaching";
    // Steps of five keep the readout calm while the gap closes.
    const gap =
      (this.range > 10 ? Math.round(this.range / 5) * 5 : this.range) + " m";
    if (this.phase === "stop") return this.reason + " · Pull over · " + gap;
    if (this.siege) return "Police at the door · " + Math.ceil(6 - this.siege) + "s";
    if (this.walker) return (this.officers.length ? "Foot chase · " : "Police arriving · ") + gap;
    if (this.slow > 0) return "Hold still · " + Math.ceil(3 - this.slow) + "s";
    return (
      ({
        spike_strip: "Spikes ahead · Change lanes",
        roadblock: "Roadblock ahead",
        pit_maneuver: "Ramming · Speed up",
        box_in: "Boxing you in",
      }[this.plan?.name] ?? "Pursuit · Stop now or outrun them") +
      " · " +
      gap
    );
  }
}
