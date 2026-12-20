import {clearance,sweep,pose,between} from "./collisions.js";
import {district} from "./navigation.js";
import {segment, motorway, divided, SHIFT} from "./network.js";
import { laneSign, currency } from "./world.js";
import { distance, angle, bearing, limitAt, road, snap } from "./navigation.js";
import { STEP } from "./explore.js";
import { docket } from "./docket.js";
import { casebook } from "./casebook.js";
import { detour, gap } from "./detour.js";
import { HURT } from "./rescue.js";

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
  // While this is set they have other things to do than look for speeders.
  lenient = false;
  // While this is set nothing starts a chase: City Chase's head start.
  truce = false;
  constructor(
    ledger,
    { storage, speedChecks = false, traffic, nearby = () => false, walkable = () => true, victims = () => [], aid, emit = () => {}, choose, limit = limitAt, patience = PATIENCE, court = false, wanted = false, sighted = () => null, armed = () => false, crashDelay = 0, arcade = false, bikes = false } = {},
  ) {
    // `arcade` is City Chase: being caught ends the run, with no cuffs,
    // cell, fines or court.
    Object.assign(this, { ledger, speedChecks, traffic, nearby, walkable, victims, aid, emit, choose, patience, court, posted: limit, wanted, sighted, armed, crashDelay, arcade, bikes });
    this.cases = casebook(storage);
    // Everything no judge has seen yet.
    this.docket = docket(this.cases.book, () => this.cases.save());
    this.reset();
  }
  reset() {
    this.speedEpisode = null;
    this.boarding = null;
    this.posts = this.speedChecks ? [
      [120,-53,0],[360,-654,Math.PI],[600,-1500,0],[480,424,Math.PI],
      [240,-1130,0],[2640+SHIFT,-1740,Math.PI],[4440+SHIFT,60,0],[960,-414,0],[1200,520,Math.PI],
    ].filter(([x,z])=>district(x,z)).map(([x,z,yaw],i)=>{
      const unit={...local({x,z,yaw},laneSign*7.65,0),yaw,vertical:true,police:true,active:false,speed:0,id:-200-i};
      const officer={...local(unit,laneSign*2.15,3.65),yaw:yaw+Math.PI,steps:0,progress:0,remaining:0,offset:0,pose:"radar"};
      return {unit,officer,home:{...unit},stand:{...officer},away:false};
    }):[];
    this.phase = "clear";
    this.over = this.slow = this.overTotal = 0;
    this.cooldown = this.wanted ? 12 : 0; // a head start
    this.limit = this.former = this.easing = 0;
    this.trail = [];
    this.travel = 0;
    this.units = [];
    this.props = [];
    this.leaving = [];
    this.officers = [];
    this.fallen = [];
    // Cruisers rammed out of the chase, and the officers who climbed out.
    this.wrecks = [];
    this.stranded = [];
    this.backup = 0; // seconds until the next car called in arrives
    this.calls = 0; // cars still to come
    this.waves = this.fighting = 0;
    this.ambushed = this.provoked = false;
    this.helper = null;
    this.scene = this.plan = this.strip = null;
    this.flat = this.deciding = this.ran = false;
    this.chased = this.siege = 0;
    this.dodged = [];
    this.robbed = this.wreck = this.pendingCrash = null;
    this.site = false;
    this.message = "";
    this.messageTime = this.range = this.ids = this.mph = 0;
  }
  get unit() {
    return this.units[0] ?? null;
  }
  // How far you have to get before they lose you. For somebody in a mask they
  // keep going a good while longer.
  get lead() {
    return this.wanted ? 230 : 170;
  }
  // The mask went past a police car. `seen` is that car: it gives chase from
  // right where it is.
  recognise(seen) {
    const { car, walker } = this,
      unit = this.cruiser({ x: seen.x, z: seen.z, yaw: seen.yaw, speed: Math.max(8, seen.speed ?? 0) });
    let gap;
    if (walker) {
      // Along its own street until it is next to them.
      const along = Math.max(7, relative(unit, walker).ahead);
      this.site = true;
      this.trail = [
        { x: unit.x, z: unit.z, yaw: unit.yaw, s: this.travel - along },
        { ...local(unit, 0, -along), yaw: unit.yaw, s: this.travel },
      ];
      gap = along;
    } else gap = Math.max(5.5, -relative(car, unit).ahead);
    if (this.travel - this.trail[0].s < gap) {
      const [first] = this.trail,
        more = gap + 1 - (this.travel - first.s);
      this.trail.unshift({ ...local(first, 0, more), yaw: first.yaw, s: first.s - more });
    }
    this.start("Wanted", "Wanted by the police", undefined, gap, unit);
    return "Recognised by a police car · Run";
  }
  // Somebody fired at them in this pursuit. Before that nobody shoots.
  provoke() {
    if (this.unit) this.provoked = true;
  }
  // They found the house: three cars come down the street with their lights on.
  // The way out is the car at the kerb. They are in it for the chase, and only
  // shoot at somebody who shoots first.
  ambush(walker, shop) {
    if (this.custody) return;
    if (this.unit) this.finish();
    this.walker = walker;
    this.trail = [];
    this.record(this.car ?? walker);
    this.approachShop(shop);
    this.ambushed = true;
    this.start("Wanted", "Fleeing the country", undefined, 118);
    if (this.units.length < 3) this.add(150, -3.1);
    this.waves = 1;
    this.announce("They found you · Jump in the car and lose them");
  }
  // Everything with wheels, for the street to draw and collide with.
  get cruisers() {
    return [...this.units, ...this.props, ...this.wrecks.filter((u) => !this.units.includes(u)), ...this.leaving.map((l) => l.unit)];
  }
  get standby(){
    return this.posts.filter(p=>!p.away);
  }
  get streetCars(){
    return [...this.cruisers,...this.standby.map(p=>p.unit)];
  }
  checkSpeed(dt,allowed,mph,walker){
    const car=this.car;
    for(const post of this.posts){
      if(post.away){
        if(!this.unit && !this.leaving.length && distance(car,post.home)>230){
          post.unit={...post.home};post.officer={...post.stand};post.away=false;
        }
        continue;
      }
      const {unit,officer}=post;
      const {ahead,right}=relative(unit,car);
      const approaching= Math.abs(right+laneSign*5)<4.1 && Math.abs(angle(unit.yaw-car.yaw))<.55;
      if(!this.boarding && !walker && !this.unit && approaching && ahead>=-4 && ahead<18 &&
        Math.round(mph)>allowed && !this.speedEpisode?.responded){
        this.boarding={post,reading:Math.round(mph),limit:this.limit,at:this.travel-ahead,repeat:this.known};
        this.speedEpisode={repeat:this.known,responded:true};
        officer.pose="";
        unit.active=true;
        this.announce("Radar · "+Math.round(mph)+" mph · Officer responding");
      }
      if(this.boarding?.post!==post){
        // Back to the radar once there is time for it again.
        if(!officer.pose && this.walk(officer,post.stand,dt,1.6))Object.assign(officer,post.stand);
        continue;
      }
      if(this.unit){
        Object.assign(officer,post.stand);unit.active=false;this.boarding=null;
        continue;
      }
      const door=local(unit,laneSign*1.38,-.25);
      if(!this.walk(officer,door,dt,5.4))continue;
      const {reading,limit,at,repeat}=this.boarding;
      this.boarding=null;
      this.emit("door",officer);
      post.away=true;
      const gap=Math.max(0,this.travel-at);
      const prior=this.ledger.state.tickets;
      this.charge(reading>limit+30?60:25,"Speeding fine",reading+" in "+inZone(limit));
      if(this.speedEpisode)this.speedEpisode.radarFine=true;
      this.over=0;
      this.start("Speeding","Radar, "+reading+" mph in "+inZone(limit),prior,gap,unit);
      if(repeat||walker)this.pursue();
      return "Radar · "+reading+" mph · "+(this.phase==="chase"?"Police in pursuit":"Pull over");
    }
  }
  // Whoever was being stopped for speeding is let go, and an
  // officer on the way to a car goes back to their post.
  waive(dt) {
    this.over = this.overTotal = 0;
    this.speedEpisode = null;
    if (this.boarding) this.boarding.post.unit.active = false;
    this.boarding = null;
    for (const { away, officer, stand } of this.posts) {
      if (away) continue;
      officer.pose = "";
      if (distance(officer, stand) > 0.05 && this.walk(officer, stand, dt, 3.6)) Object.assign(officer, stand, { pose: "" });
    }
    if (!this.unit || this.reason !== "Speeding" || this.robbed || this.wreck) return;
    this.settle(false, true);
    this.finish();
    return "Police have let you go";
  }
  get agents() {
    return [
      ...this.officers,
      ...this.stranded,
      ...this.fallen,
      ...this.leaving.map((l) => l.officer).filter(Boolean),
      ...(this.helper ? [this.helper] : []),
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
    // With `bikes`, every other unit after the first car is a motorcycle,
    // unless officers are waiting for a lift: a bike cannot take them.
    const waiting = this.stranded.some((o) => o.stage !== "run"),
      bike = this.bikes && !waiting && this.units.some((u) => !u.bike) && this.units.length % 2 === 1;
    const u = this.cruiser({ lane, s, speed: 13, ...(bike ? { bike: true, halfWidth: 0.5, halfLength: 1.15 } : {}) });
    this.place(u);
    // Avoid spawning a second unit inside a car already on the trail.
    for(let i=0;i<12 && [this.car,...this.streetCars].some(v=>clearance(u,v)<.05);i++){
      u.s-=5.2;
      const head=this.trail[0];
      if(u.s<head.s)this.trail.unshift({...local(head,0,head.s-u.s),yaw:head.yaw,s:u.s});
      this.place(u);
    }
    this.units.push(u);
  }
  // Where the trail puts a cruiser `s` metres along it, `lane` to the side.
  spot(s, lane) {
    const i = this.trail.findIndex((p) => p.s >= s);
    const b = this.trail.at(i),
      a = this.trail[Math.max(0, i - 1)];
    const t = Math.min(1, (s - a.s) / (b.s - a.s || 1));
    const at = {
      x: a.x + t * (b.x - a.x),
      z: a.z + t * (b.z - a.z),
      yaw: a.yaw + t * angle(b.yaw - a.yaw),
    };
    // Past the end of the trail a cruiser is in front of the player.
    const beyond = Math.min(0, this.travel - s);
    let next = local(at, lane, beyond);
    // Stay on the same carriageway when following a bend or a narrow slip road.
    if (at.x > 728 && !district(at.x, at.z)) {
      const edge = segment(at.x, at.z);
      const trunk = edge?.name ? edge : motorway;
      if (!road(next.x, next.z) || (divided(at.x, trunk) && (next.z - trunk.at(next.x)) * (at.z - trunk.at(at.x)) < 0)) next = { x: at.x, z: at.z };
    }
    return { ...next, yaw: at.yaw };
  }
  // `dt` is given while a cruiser is really driving in a chase. Without it the
  // cruiser is put exactly where the trail says, as on a stop.
  place(u, dt = 0) {
    if (!u.free) {
      const goal = this.spot(u.s, u.lane);
      if (dt && u.driven) this.motor(u, goal, dt);
      else Object.assign(u, goal);
    }
    u.vertical = upright(u.yaw);
  }
  // A cruiser in a chase drives: it turns no tighter than a car can, speeds
  // up and brakes like one, and goes where the trail goes by aiming a little
  // way along it. Knocked off its line, it drives back instead of jumping.
  motor(u, goal, dt) {
    const { car } = this;
    // In front of the player it only knows which way the player was going.
    // If they turn off, it cannot turn with them: it overshoots and brakes.
    if (u.s > this.travel + 1 && Math.abs(angle(car.yaw - u.yaw)) > 0.55) {
      if (this.plan?.name === "box_in" && u === this.unit) this.settle(false);
      u.free = true;
      u.drift = 0;
      u.speed = u.v ?? u.speed;
      return;
    }
    const v0 = u.v ?? u.speed;
    if (u.stun > 0) {
      u.v = Math.max(0, v0 - 30 * dt);
      Object.assign(u, local(u, 0, -u.v * dt));
      return;
    }
    const look = this.spot(Math.min(u.s + 4 + v0 * 0.35, Math.max(u.s, this.travel + 2)), u.lane),
      dx = look.x - u.x,
      dz = look.z - u.z;
    // Lined up with the goal itself once there, otherwise at the look-ahead point.
    const want = Math.hypot(dx, dz) > 0.8 ? Math.atan2(-dx, -dz) : goal.yaw,
      error = angle(want - u.yaw),
      rate = Math.max(1.4, v0) / (5.5 + v0 * 0.1);
    u.yaw += Math.max(-rate * dt, Math.min(rate * dt, error));
    // Keep up with the goal: faster when behind it, slower when past it.
    const behind = relative(u, goal).ahead,
      far = Math.hypot(goal.x - u.x, goal.z - u.z);
    let target = Math.max(0, Math.min(u.speed * 1.3 + 8, u.speed + behind * 1.6));
    if (Math.abs(error) > 1.1) target = Math.min(target, 5);
    // Never into the back of the car it is chasing.
    const them = relative(u, car);
    if (Math.abs(them.right) < 2 && them.ahead > 0 && them.ahead < 25)
      target = Math.min(target, Math.max(0, this.mph * MPH + (them.ahead - 5.4) * 2));
    u.v = v0 + Math.max(-24 * dt, Math.min((u.bike ? 16 : 13) * dt, target - v0));
    const next = local(u, 0, -u.v * dt);
    if (road(next.x, next.z) || !road(u.x, u.z)) Object.assign(u, next);
    else u.v *= 0.5;
    // A goal running away from the car comes back to it, so the chase picks up
    // from where the cruiser really is.
    if (far > 16) {
      u.s -= (far - 16) * 0.5;
      u.speed = Math.min(u.speed, u.v + 6);
    }
  }
  // The trail point nearest a cruiser that went its own way, or null.
  rejoin(u) {
    let best = null;
    for (const p of this.trail) {
      const d = distance(p, u);
      if (d < 45 && (!best || d < best.d)) best = { s: p.s, d };
    }
    return best;
  }
  // `prior` is the ticket count before this stop, which is what a record shows.
  start(reason, detail = reason, prior = this.ledger.state.tickets, gap = 34, parked = null) {
    this.prior = prior;
    this.phase = "stop";
    this.reason = reason;
    this.detail = detail;
    this.elapsed = this.slow = this.far = this.chased = 0;
    this.ran = false;
    this.dodged = [];
    this.cases.book.stops++;
    this.cases.save();
    if(parked){
      parked.s=Math.max(this.trail[0].s,this.travel-gap);
      const at=this.trail.find(p=>p.s>=parked.s)??this.car;
      parked.lane=relative(at,parked).right;
      this.units.push(parked);
    }else this.add(gap, -3.1);
    this.emit("siren");
    // Nobody asks somebody in a mask to pull over.
    if (this.wanted || reason === "Wanted") this.pursue(true);
  }
  pursue(recognized = false) {
    if (this.wanted && this.phase === "chase") return;
    this.phase = "chase";
    this.slow = this.far = 0;
    this.next = 5;
    if (this.units.length === 1) this.add(this.ambushed ? 134 : this.robbed && !recognized ? 130 : 48, 3);
    if (this.wanted && this.units.length === 2) this.add(this.ambushed ? 150 : 84, -3.1);
    this.emit("chase");
  }
  // A robbery alarm. Two cruisers come for the shop if the robber is on foot
  // there, and for the car if it is already on its way.
  get known() {
    return this.cases.known(this.ledger.state.tickets);
  }
  alarm() {
    const repeat = this.known;
    this.cases.book.alarms++;
    this.cases.save();
    return repeat;
  }
  raid(crime, walker = null, recognized = false) {
    if (this.custody) return;
    this.robbed = crime;
    this.docket.add(crime.burglary ? "Burglary" : "Robbery", crime.name);
    const detail = (crime.burglary ? "Breaking into " : "Robbing ") + crime.name;
    if (this.scene) {
      this.scene.reason = this.reason = this.detail = detail;
      return;
    }
    if (!this.unit) {
      const { car } = this;
      if (walker && distance(walker, car) > 40) this.approachShop(crime.shop);
      this.start("Robbery", detail, undefined, recognized ? 30 : 92);
    } else this.reason = this.detail = detail;
    if (this.phase !== "chase") this.pursue(recognized);
    if (recognized) this.announce("Recognised at the scene · Police in pursuit");
  }
  // The player has gone into the river with cruisers behind. Returns what
  // the river police need to know about it.
  overboard() {
    const story = { robbed: this.robbed, seconds: this.chased, detail: this.unit ? this.detail : "" };
    this.boarding = null;
    for (const post of this.posts) post.unit.active = false;
    if (this.unit) {
      this.settle(false, true);
      this.finish();
      this.cooldown = 0;
    }
    return story;
  }
  // Ashore with the river police still looking: two cruisers come along the
  // riverside road.
  landed(car, { robbed = null, seconds = 0 } = {}) {
    if (this.unit || this.custody) return;
    const way = car.z > 0 ? -1 : 1,
      yaw = way > 0 ? 0 : Math.PI;
    this.car = car;
    this.trail = [
      { x: car.x, z: car.z + way * 112, yaw, s: this.travel - 112 },
      { x: car.x, z: car.z, yaw, s: this.travel },
    ];
    this.robbed = robbed;
    this.start("Evading police", "Evading police on the river", undefined, 70);
    this.pursue();
    this.chased = seconds;
    this.announce("Back on land · Police in pursuit");
  }
  // Pulled out of the water: there is no talk at a window, only the station.
  seize(detail, { robbed = null, seconds = 0 } = {}) {
    if (this.custody) return;
    this.cases.book.busts++;
    this.docket.add("Evading police", Math.max(5, seconds) + " seconds");
    Object.assign(this, { detail, reason: detail, robbed, chased: Math.max(1, seconds), ran: false, dodged: [], wreck: null, prior: this.ledger.state.tickets });
    this.scene = { stage: "ride", t: 0, hold: 0, reason: detail, chased: true, water: true };
    this.emit("arrest", detail);
    if (this.walker) this.walker.hidden = true;
    this.emit("ride");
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
  // A red light, a stop sign or the wrong side of the road, from rules.js.
  // Like speeding it always costs a fine, and a patrol always comes for it.
  violation({ title, detail, fine }) {
    if (this.custody || this.scene || this.wanted || this.lenient || this.afloat) return "";
    if (this.unit) {
      // One more for the list. The people behind have other things to do.
      this.docket.add(title, detail);
      this.announce(title + " · The police saw it");
      return this.message;
    }
    const prior = this.ledger.state.tickets,
      event = title + this.charge(fine, title, detail);
    if (!this.cooldown) this.start(title, detail, prior);
    this.announce(event + (this.unit ? " · Pull over" : ""));
    return this.message;
  }
  // No mask, but a judge is waiting for them.
  get warrant() {
    return !!this.cases.book.warrant;
  }
  // A crash the player caused, reported by whoever saw it. It always costs a
  // fine and a patrol always comes. Nothing happens for being hit.
  collision({ other = null, mph, closing, at }) {
    if (this.custody || this.scene || (this.truce && !this.unit)) return "";
    const police = !!other?.police,
      impact = Math.max(1, Math.round(closing / MPH));
    // A second bump in the same crash is the same crash.
    if (this.wreck && distance(at, this.wreck) < 45 && (!police || this.wreck.police)) {
      this.wreck.impact = Math.max(this.wreck.impact, impact);
      return "";
    }
    const prior = this.ledger.state.tickets;
    this.cases.book.crashes++;
    this.cases.save();
    this.wreck = { x: at.x, z: at.z, police, car: !!other, hurt: !!other && closing >= HURT, impact, mph: Math.round(mph) };
    const name = police ? "Hit a police car" : other ? "Collision" : "Crash";
    const event = name + " at " + impact + " mph" + this.charge(police ? 80 : 40, police ? "Hitting a police car" : "Careless driving");
    const detail = (police ? "Hitting a police car" : other ? "Collision with another car" : "Crashing off the road") + ", impact at " + impact;
    if (this.unit) {
      // They saw it happen. On a normal stop that is one more thing to explain.
      if (this.phase === "stop") this.reason = this.detail = detail;
    } else if (police || !this.crashDelay || this.nearby(at)) {
      this.start(name, detail, prior, 95);
    } else {
      this.pendingCrash = { t: this.crashDelay, name, detail, prior };
    }
    this.emit("collision", this.wreck);
    this.announce(event + (this.phase === "stop" || this.pendingCrash ? " · Stay at the scene" : ""));
    return this.message;
  }
  charge(amount, title, detail = "") {
    // Nobody sends a fine to a mask. The court collects later.
    if (this.wanted && title !== "Court fine") {
      this.docket.add(title, detail);
      return "";
    }
    const paid = this.ledger.ticket(amount, title);
    if (title !== "Court fine") this.docket.add(title, detail, paid);
    return paid ? " · −" + currency + paid : " · Wallet empty";
  }

  // ---- Driving -------------------------------------------------------------
  follow(dt, mph) {
    const chase = this.phase === "chase",
      // `catchUp` (City Chase) lets them keep up with that share of the
      // player's speed, so a fast car pulls away slowly instead of vanishing.
      top = chase ? Math.max(this.top ?? 62, (this.catchUp ?? 0) * mph * MPH) : 34;
    this.units.forEach((u, index) => {
      if (u.wrecked) return;
      if (u.free) {
        // Cutting in: slide across to the player's line while braking.
        u.speed = Math.max(0, u.speed - 7.5 * dt);
        const slide = u.drift * Math.min(1, dt * 1.6);
        u.drift -= slide;
        const next = local(u, slide, -u.speed * dt);
        if (road(next.x, next.z)) Object.assign(u, next);
        else u.speed = 0;
        // Once the player is past it, it joins the pursuit from behind, from
        // the nearest bit of the player's path. One that overshot a turn
        // drives back to it.
        const { right, ahead } = relative(this.car, u);
        u.loose = (u.loose ?? 0) + dt;
        // In a chase it brakes first: a car cannot turn round at speed.
        if (chase ? u.speed < 3 && u.loose > 0.8 : ahead < -5) {
          const back = chase ? this.rejoin(u) : { s: this.travel + ahead };
          if (back) {
            u.free = false;
            u.loose = 0;
            u.lane = chase ? 0 : right;
            u.s = Math.max(this.trail[0].s, Math.min(this.travel - 2, back.s));
            u.v = u.speed;
          } else if (u.loose > 8 && distance(u, this.car) > 70) {
            // Lost: it goes home, and another car is called in.
            this.units = this.units.filter((v) => v !== u);
            u.active = false;
            this.leaving.push({ unit: u, t: 2 });
            this.call(1, 6);
            return;
          }
        }
        return this.place(u);
      }
      u.driven = chase;
      // Stopped to pick up officers whose own car is wrecked.
      if (u.pickup) {
        u.speed = Math.max(0, u.speed - 16 * dt);
        this.place(u, dt);
        return this.board(u, dt);
      }
      if (u.stun > 0) {
        u.stun -= dt;
        u.speed = 0;
        return this.place(u, dt);
      }
      // On a stop the cruiser parks behind; in a chase the two flank the car.
      const hold = u.hold ?? (chase ? 4.5 + index * 2.5 : 8.4);
      // On the way to a crash, pull out around whatever is in the way.
      if (this.wreck && !chase && u.blocked > 0.5) {
        u.detour = u.detour ? -u.detour : -laneSign * 3.2;
        u.blocked = 0;
      }
      if (this.travel - u.s < 13) u.detour = 0;
      // Stuck behind somebody in a chase: pull out to the other side and
      // go round them.
      if (chase && u.blocked > 0.5 && !(u.dodge > 0)) {
        u.dodge = 3;
        u.swap = (u.want ?? (index ? 3 : -3.1)) > 0 ? -3.1 : 3;
        u.blocked = 0;
      }
      if (u.dodge > 0) u.dodge -= dt;
      const lane = u.dodge > 0 ? u.swap : u.want ?? (chase ? (index ? 3 : -3.1) : u.detour || laneSign * 0.3);
      const gap = this.travel - u.s;
      // Bikes are a little quicker than the cars.
      const desired = Math.min(
        u.bike ? top * 1.12 + 2 : top,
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
        (lane - u.lane) * Math.min(1, dt * 1.5) * Math.max(u.detour || u.dodge > 0 ? 0.5 : 0, Math.min(1, u.speed / 4));
      this.place(u, dt);
      if (chase && !u.bike) this.spotCrew(u);
    });
    const { unit } = this;
    if (!unit) return;
    this.range = unit.free
      ? Math.round(distance(unit, this.car))
      : Math.max(0, Math.round(this.travel - unit.s));
  }
  closest(p) {
    return Math.min(
      ...[...this.units, ...this.props].map((u) => distance(u, p)),
    );
  }

  // ---- Wrecked cruisers -------------------------------------------------------
  // The player hit a cruiser. A knock stuns it for a moment; a hard one, or
  // enough knocks, wrecks it. A wreck stays where it is, dented, and its two
  // officers get out and come after the player on foot.
  rammed(u, closing) {
    if (!this.units.includes(u) || u.wrecked) return false;
    // A bike goes down from a much smaller knock than a car.
    u.health = (u.health ?? 1) - closing / (u.bike ? 6 : 15);
    u.stun = Math.min(2.4, 0.5 + closing * 0.11);
    u.speed = u.v = 0;
    if (closing >= (u.bike ? 5 : 12) || u.health <= 0) return this.disable(u), true;
    return false;
  }
  disable(u) {
    const lead = u === this.unit;
    this.units = this.units.filter((v) => v !== u);
    if (lead && this.plan) this.settle(false, true);
    Object.assign(u, { wrecked: true, active: false, speed: 0, v: 0, free: false, driven: false, pickup: null });
    delete u.hold;
    delete u.want;
    this.wrecks.push(u);
    // A car has two officers. A bike has its rider, who lands beside it.
    // The bike falls to its left, so its rider lands on the right.
    for (const side of u.bike ? [1] : [-laneSign, laneSign]) {
      const o = { unit: u, side, yaw: u.yaw, steps: 0, progress: 0, remaining: 0, offset: 0, bob: 0, stage: "run", t: 0, ...local(u, side * (u.bike ? 1.25 : 1.5), u.bike ? 0.5 : -0.2) };
      this.stranded.push(o);
      this.emit("door", o);
    }
    this.emit("wrecked", u);
    // Every car taken out of a chase is replaced, a little later.
    if (this.phase === "chase") this.call(1, this.units.length ? 7 : 4);
    this.announce(u.bike ? "Bike down · Rider on foot" : "Cruiser wrecked · Officers on foot");
  }
  // Ask for `count` more cars, the first in `delay` seconds.
  call(count, delay) {
    this.calls += count;
    this.backup = this.backup > 0 ? Math.min(this.backup, delay) : delay;
  }
  // Cars that were called in arrive from behind, along the player's path,
  // and pass the stranded officers on the way so they can pick them up.
  reinforce(dt) {
    if (!this.calls || this.phase !== "chase" || this.walker) return;
    if ((this.backup -= dt) > 0) return;
    const length = this.travel - this.trail[0].s,
      waiting = this.stranded.filter((o) => o.stage === "wait" || o.stage === "radio"),
      spots = waiting.map((o) => this.rejoin(o)).filter(Boolean),
      past = spots.length ? this.travel - Math.min(...spots.map((p) => p.s)) + 35 : 0;
    const gap = Math.max(70, Math.min(length - 4, past || 90));
    this.add(Math.max(40, gap), this.units.length % 2 ? 3 : -3.1);
    this.calls--;
    this.backup = 6;
    this.emit("backup");
  }
  // A cruiser that drives past officers waiting at the roadside stops for them.
  spotCrew(u) {
    if (u.picked) return;
    const near = this.stranded.filter((o) => o.stage !== "run" && distance(o, u) < 11);
    if (!near.length) return;
    // Both officers of that wreck: nobody is left behind.
    const crew = this.stranded.filter((o) => o.unit === near[0].unit && distance(o, u) < 45);
    for (const o of crew) o.stage = "wait";
    u.pickup = { crew, t: 0 };
  }
  board(u, dt) {
    const { pickup } = u;
    pickup.t += dt;
    if ((u.v ?? 0) > 1.2 && pickup.t < 6) return;
    pickup.crew = pickup.crew.filter((o) => {
      const door = local(u, o.side * 1.5, -0.2);
      if (!this.walk(o, door, dt, 4.4) && pickup.t < 12) return true;
      this.emit("door", o);
      this.stranded = this.stranded.filter((x) => x !== o);
      return false;
    });
    if (pickup.crew.length) return;
    u.pickup = null;
    u.picked = true;
    this.announce("Officers picked up · Back in the chase");
  }
  // What the officers of a wrecked cruiser do. They run at a car that is
  // slow enough to catch, give up on one that gets away, radio it in and
  // wait at the roadside for a lift.
  strand(dt, mph) {
    const { car, walker } = this;
    if (walker && this.phase === "chase" && this.stranded.length && !this.scene) {
      // On foot, they join the foot chase with their own car as the one
      // they will put the suspect in.
      for (const o of this.stranded.splice(0)) {
        o.unit.empty = false;
        if (!this.units.includes(o.unit)) this.units.push(o.unit);
        this.officers.push(o);
      }
      return;
    }
    let close = null;
    for (const o of this.stranded) {
      o.t += dt;
      const door = local(car, o.side * 1.6, -0.4),
        away = distance(o, car);
      if (o.stage === "run") {
        o.pose = "";
        if (this.phase === "chase" && mph < 9 && away < 45) {
          this.walk(o, door, dt, mph < 2 ? 5 : 4.2);
          if (distance(o, door) < 1.1 && mph < 2) close = o;
          o.t = Math.min(o.t, 1);
        } else {
          o.remaining = 0;
          o.yaw += angle(bearing(o, car) - o.yaw) * Math.min(1, dt * 4);
          if (o.t > 2.5) Object.assign(o, { stage: "radio", t: 0 });
        }
      } else if (o.stage === "radio") {
        o.remaining = 0;
        o.pose = o.side > 0 ? "phone" : "";
        if (o.t > 2.5) Object.assign(o, { stage: "wait", t: 0 });
        if (o.t > 0 && o.t - dt <= 0 && o.side > 0) this.emit("radio");
      } else {
        o.pose = "waiting";
        o.remaining = 0;
        if (this.phase === "chase" && mph < 2 && away < 14) o.stage = "run";
      }
    }
    if (close) {
      this.slowFoot = (this.slowFoot ?? 0) + dt;
      if (this.slowFoot > 0.8 && this.phase === "chase") {
        this.slowFoot = 0;
        // The arrest is made with the car they came in, wrecked or not.
        const crew = this.stranded.filter((o) => o.unit === close.unit);
        this.stranded = this.stranded.filter((o) => o.unit !== close.unit);
        this.units.unshift(close.unit);
        for (const o of crew) o.pose = "";
        this.officers.push(...crew);
        return this.bust();
      }
    } else this.slowFoot = 0;
  }
  // Wrecks and stranded officers are left behind once nobody can see them.
  tidy(player) {
    const near = (p) => distance(p, player) < 160;
    this.stranded = this.stranded.filter((o) => near(o) || this.units.some((u) => u.pickup?.crew.includes(o)));
    this.wrecks = this.wrecks.filter((u) => near(u) || this.stranded.some((o) => o.unit === u) || this.units.includes(u));
    if (this.phase !== "chase") for (const o of this.stranded) if (o.stage === "run") Object.assign(o, { stage: "wait", t: 0 });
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
  // The second officer looks after whoever got hurt until the medics are
  // there, while the first one talks to the player.
  assist(dt) {
    let { helper: o } = this;
    if (!o) {
      const { unit } = this;
      if (!unit || !this.wreck || !this.scene || this.phase !== "stop" || unit.speed > 0.5) return;
      const victim = this.victims().find((v) => v.hurt !== false && v.stage === "shaken" && distance(v, unit) < 60);
      if (!victim) return;
      o = this.helper = {
        unit,
        victim,
        side: laneSign,
        yaw: unit.yaw,
        steps: 0,
        progress: 0,
        remaining: 0,
        offset: 0,
        t: 0,
        ...local(unit, laneSign * 1.5, -0.2),
      };
      this.emit("door", o);
    }
    const { victim, unit } = o,
      here = this.units.includes(unit) && this.phase === "stop";
    o.pose = "";
    o.reach = null;
    if (here && ["shaken", "care", "walk"].includes(victim.stage)) {
      o.t += dt;
      const { post, hands, watch } = o.care ??= this.aid(victim);
      if (victim.stage === "shaken" && !o.relieved) {
        if (!this.walk(o, post, dt, 3.1) && distance(o, post) > 0.6) return;
        // The medics are taking over.
        if (victim.medicNear) return void (o.relieved = true);
        o.remaining = 0;
        this.face(o, post, dt);
        o.pose = "steady";
        o.reach = hands(o.t);
        victim.helped = true;
      } else if (this.walk(o, watch, dt, 1.4)) {
        o.pose = "waiting";
        this.face(o, { yaw: bearing(o, victim) }, dt);
      }
      return;
    }
    if (this.walk(o, local(unit, o.side * 1.5, -0.2), dt, here ? 1.6 : 3.6) || (o.late = (o.late ?? 0) + dt) > 20) {
      this.emit("door", o);
      this.helper = null;
    }
  }
  // Every vehicle somebody on foot has to walk around.
  get blockers() {
    return [this.car, ...this.streetCars, ...(this.traffic?.() ?? [])].filter((c) => c && Number.isFinite(c.x));
  }
  // Walk there, around cars and along walls.
  walk(o, target, dt, pace) {
    const left = distance(o, target);
    o.run = pace > 2;
    if (left < 0.22) {
      o.remaining = 0;
      o.way = null;
      return true;
    }
    const talking = this.scene && ["out", "talk"].includes(this.scene.stage);
    const cars = this.blockers.filter((c) => Math.abs(c.x - o.x) + Math.abs(c.z - o.z) < 60);
    // Plan again when the target moves, and now and then because cars do.
    if (!o.way || distance(o.way.to, target) > 0.35 || (o.way.age += dt) > 0.7)
      o.way = { to: { x: target.x, z: target.z }, age: 0, points: detour(o, target, cars, this.walkable) };
    const { points } = o.way;
    while (points.length > 1 && distance(o, points[0]) < 0.2) points.shift();
    const next = points.length > 1 ? points[0] : target;
    const step = Math.min(distance(o, next), pace * dt);
    const beside = cars.filter((c) => gap(c, o) < 1);
    const clear = (x, z) => {
      if (!this.walkable(x, z)) return false;
      // Step around the person being talked to.
      const { walker } = this;
      if (
        walker &&
        Math.hypot(x - walker.x, z - walker.z) < Math.min(talking ? .9 : .72, distance(o, walker))
      )
        return false;
      return beside.every((c) => {
        const room = gap(c, { x, z });
        return room > 0.12 || room > gap(c, o);
      });
    };
    const ideal = bearing(o, next);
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
      pace = scene.chased || (this.wreck && distance(this.officers[0] ?? scene.at, scene.at) > 12) ? 3.1 : 1.6;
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
      // There is nothing to discuss with a mask.
      if (this.wanted || this.warrant) this.arrest(this.robbed ? "robbery" : "record");
      else this.emit("talk", scene);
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
    return ["cuff", "escort", "ride", "cell", "summons", "court", "booked", "jail", "free"].includes(stage) ? stage : "";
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
    if (walker) walker.held = true;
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
      lead.hold = walker;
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
      // Whichever cruiser is closer, by the rear door on the pavement side.
      const side = laneSign,
        unit = (scene.car ??= [...this.units].sort((a, b) => distance(a, walker) - distance(b, walker))[0]);
      if (partner) {
        const post = { ...local(partner.unit, partner.side * 1.5, -0.2), yaw: partner.unit.yaw + (partner.side * Math.PI) / 2 };
        if (this.walk(partner, post, dt, 1.6)) this.face(partner, post, dt);
      }
      if (!scene.load) {
        const there = this.walk(walker, local(unit, side * 1.62, 0.78), dt, 1.5);
        walker.offset = 0;
        this.steer(lead, walker, dt);
        if (there) {
          scene.load = 0.001;
          const door = local(unit, side * 1.62, 0.78);
          scene.off = { x: walker.x - door.x, z: walker.z - door.z };
        }
        // After a foot chase the cruiser can be far away. Nobody has to watch that.
        else if (scene.t > (distance(walker, unit) > 9 ? 9 : 22)) this.drive(lead);
        return;
      }
      // At the car: the door opens, a hand on their head, in, and it shuts.
      const before = scene.load,
        at = (scene.load += dt),
        ease = (from, to) => {
          const t = Math.max(0, Math.min(1, (at - from) / (to - from)));
          return t * t * (3 - 2 * t);
        };
      unit.door = { side, open: ease(0.15, 0.75) * (1 - ease(2.5, 2.95)) };
      if (before <= 0.15 && at > 0.15) this.emit("door", unit);
      walker.remaining = lead.remaining = 0;
      const into = ease(1, 2.1),
        seat = local(unit, side * (1.62 - 1.12 * into), 0.78);
      // The last few centimetres to the door, without a jump.
      walker.x = seat.x + scene.off.x * (1 - ease(0, 0.6));
      walker.z = seat.z + scene.off.z * (1 - ease(0, 0.6));
      walker.yaw += angle(unit.yaw + (side * Math.PI) / 2 - walker.yaw) * Math.min(1, dt * 7);
      walker.duck = ease(0.8, 1.6);
      walker.hidden = at > 2.15;
      const stand = { ...(at < 2.2 ? local(unit, side * 1.86, 1.28) : local(unit, side * 1.98, 1.55)), yaw: 0 };
      stand.yaw = bearing(stand, at < 2.2 ? walker : local(unit, side * 1.1, 0.4));
      const reach = Math.min(1, dt * 5);
      lead.x += (stand.x - lead.x) * reach;
      lead.z += (stand.z - lead.z) * reach;
      this.face(lead, stand, dt);
      lead.pose = at < 2.2 ? "guide" : "shut";
      if (before <= 2.85 && at > 2.85) this.emit("door", unit);
      if (at > 3.3) this.drive(lead);
      return;
    }
    if (scene.stage === "ride" && scene.t > 3.4) {
      scene.stage = "cell";
      scene.t = 0;
      this.emit("cell", scene);
    } else if (scene.stage === "summons" && scene.t > 3.4) {
      Object.assign(scene, { stage: "court", t: 0 });
      this.emit("court", scene);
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
      return how + (amount ? this.charge(amount, this.court ? "Court fine" : "Police charges") : " · No fine");
    }
  }
  // Half a step behind the person in cuffs, with a hand on their arm. Where
  // there is no room beside them, right behind.
  steer(o, walker, dt) {
    const cars = this.blockers,
      free = (p) => this.walkable(p.x, p.z) && cars.every((c) => gap(c, p) > 0.16);
    const spot = [local(walker, -0.5, 0.3), local(walker, 0, 0.74)].find(free) ?? local(walker, 0, 0.74);
    const far = distance(o, spot);
    if (far > 1.4) return void this.walk(o, spot, dt, 2.4);
    const step = Math.min(far, Math.max(1.35, far * 5) * dt),
      yaw = bearing(o, spot);
    const next = { x: o.x - Math.sin(yaw) * step, z: o.z - Math.cos(yaw) * step };
    if (far > 0.01 && (free(next) || !free(o))) Object.assign(o, next);
    o.yaw += angle(walker.yaw - o.yaw) * Math.min(1, dt * 7);
    // In step with each other.
    Object.assign(o, { remaining: walker.remaining, run: false, steps: walker.steps, progress: walker.progress, way: null });
  }
  drive(lead) {
    const { scene, walker } = this;
    walker.remaining = lead.remaining = 0;
    walker.hidden = true;
    lead.pose = "";
    lead.hold = null;
    if (!scene.load) this.emit("door", lead);
    delete scene.car.door;
    scene.stage = "ride";
    scene.t = 0;
    this.emit("ride");
  }
  // The interrogation is over: so much to pay, so many nights to serve.
  discharge(amount, nights = 1) {
    if (this.scene?.stage !== "cell") return;
    if (this.court) {
      // A judge has the last word, and hears what was said in here.
      Object.assign(this.scene, { stage: "summons", t: 0, extra: { amount, nights } });
      this.emit("summons");
      return;
    }
    Object.assign(this.scene, { stage: "booked", t: 0, amount, nights });
    this.emit("verdict", nights);
  }
  // Walking into the court and asking for it.
  // `hour` is the time it is now, because a hearing only takes the morning.
  surrender(reason = "surrender", hour = 10.5) {
    if (this.unit || this.custody || !this.docket.count) return false;
    this.scene = { stage: "summons", t: 0, hold: 0, extra: { amount: 0, nights: 1 }, reason, hours: (hour + 1.5 - BOOKED + 24) % 24 };
    this.emit("summons");
    return true;
  }
  // The trial is over, and everything it dealt with is off the list.
  sentenced({ nights, amount, free, refund = 0 }) {
    if (this.scene?.stage !== "court") return;
    const { book } = this.cases;
    book.trials = (book.trials ?? 0) + 1;
    if (free) book.acquitted = (book.acquitted ?? 0) + 1;
    this.docket.clear();
    book.hearing = null;
    book.warrant = false;
    this.cases.save();
    if (refund) this.ledger.earn("Fine paid back", refund);
    this.emit("sentenced", { nights, amount, free });
    Object.assign(this.scene, { stage: "booked", t: 0, amount, nights });
    if (nights) this.emit("verdict", nights);
    else {
      this.scene.hours ??= 16; // out by noon
      this.unlock(free ? "Not guilty" : "Free to go");
    }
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
      crash: this.wreck && !this.robbed ? { ...this.wreck } : null,
      mph: Number(this.detail?.match(/(\d+) mph/)?.[1] ?? 0),
      limit: Number(this.detail?.match(/(\d+) zone/)?.[1] ?? this.limit),
      chased: this.chased > 0,
      seconds: Math.max(5, Math.round(this.chased)),
      // Half a minute of running, or any running on foot, means the station.
      long: this.chased > 28 || this.ran || !!this.robbed,
      robbed: this.robbed,
      water: !!this.scene?.water,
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
          ? (forgive && this.ledger.forgive() ? (this.docket.drop("speeding"), "Warning given · Fine cancelled") : "Warning given · Free to go")
          : "Check complete · Free to go";
    this.finish();
    this.announce(event);
    return event;
  }
  // The stop is over. Officers walk back, get in and drive off in their own
  // time while the player is free to go.
  finish() {
    this.wreck = this.pendingCrash = null;
    this.collect();
    this.waves = this.fighting = 0;
    this.ambushed = this.provoked = false;
    for (const post of this.posts) post.unit.active = false;
    for (const unit of this.units) {
      unit.active = false;
      const officer = this.officers.find((o) => o.unit === unit);
      this.leaving.push({ unit, officer, t: 0 });
    }
    this.wrecks = this.wrecks.filter((u) => !this.leaving.some((l) => l.unit === u));
    this.units = [];
    this.calls = this.backup = 0;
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
    for (const o of this.fallen) o.t += dt;
    this.fallen = this.fallen.filter((o) => o.t < 45 && distance(o, player) < 140);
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
      // Not without the other officer.
      if (this.helper?.unit === unit) l.t = 0;
      if (l.t > 22) return false;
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
        const pull = around ? (right>0?-1:1) * 3.2 * dt : 0;
        const next = local(unit, pull, around && ahead>0 && ahead<6 ? 0 : -unit.speed * dt);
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
    if(car.x>728 && !district(car.x,car.z)){
      const edge=segment(car.x,car.z),dir=-Math.sign(Math.sin(car.yaw));
      if(!edge || edge.dir || !dir || from>to)return;
      const x=car.x+dir*from;
      if(!divided(x,edge) || !divided(car.x,edge))return;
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
      unit.hold = 4.45;
      unit.want = -2.24;
      if (this.travel - unit.s < 4.8 && clearance(unit,this.car)<.2 && plan.t > 1.3) {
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
  update(dt,car,mph,walker=null,indoors=false){
    const previous=new Map(this.streetCars.map(u=>[u,{...pose(u),s:u.s,lane:u.lane}]));
    const event=this.advance(dt,car,mph,walker,indoors);
    this.assist(dt);
    // Each moving car reserves its old position until its turn. This also
    // protects the player when braking, reversing or cutting across a bend.
    const cars=this.streetCars;
    const settled=[car,...(this.traffic?.()??[])];
    for(const unit of cars){
      const old=previous.get(unit);
      if(old){
        if(old.x===unit.x && old.z===unit.z && old.yaw===unit.yaw){settled.push(unit);continue;}
        const others=[...settled,...cars.filter(v=>v!==unit&&!settled.includes(v)).map(v=>previous.get(v)??v)];
        const hit=sweep(old,unit,others);
        const dist=distance(old,unit);
        const t=Math.min(hit?.fraction??1,(Math.max(unit.speed,12)+5)*dt/Math.max(.001,dist));
        if(t<1){
          Object.assign(unit,between(old,unit,t));
          if(Number.isFinite(old.s))unit.s=old.s+(unit.s-old.s)*t;
          if(Number.isFinite(old.lane))unit.lane=old.lane+(unit.lane-old.lane)*t;
          // A driving cruiser that touches something drops to its speed
          // instead of stopping dead.
          if(hit&&unit.driven)unit.speed=unit.v=Math.min(unit.v??unit.speed,unit.speed,this.mph*MPH);
          else if(hit)unit.speed=0;
          unit.blocked=hit?(unit.blocked??0)+dt:0;
          unit.vertical=upright(unit.yaw);
        }
      }
      settled.push(unit);
    }
    return event;
  }
  advance(dt, car, mph, walker = null, indoors = false) {
    this.walker = walker || null;
    if (this.custody) {
      this.messageTime = 0;
      const event = this.detain(dt) ?? "";
      if (event) this.announce(event);
      return event;
    }
    this.mph = mph;
    this.messageTime -= dt;
    // On the water there are no speed limits and no cruisers.
    if (this.afloat) {
      this.car = car;
      this.trail = [];
      this.over = this.overTotal = this.limit = 0;
      this.speedEpisode = null;
      this.depart(dt, car);
      return "";
    }
    this.cooldown = Math.max(0, this.cooldown - dt);
    this.record(car);
    this.depart(dt, walker || car);
    this.tidy(walker || car);
    const caught = this.strand(dt, mph);
    if (caught) {
      this.announce(caught);
      return caught;
    }
    this.reinforce(dt);
    if (this.pendingCrash && !this.unit && !this.scene) {
      this.pendingCrash.t -= dt;
      if (this.pendingCrash.t <= 0) {
        const { name, detail, prior } = this.pendingCrash;
        this.pendingCrash = null;
        this.start(name, detail, prior, 115);
      }
    }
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
    if (this.wanted) {
      // No tickets for somebody without a face. Every police car is enough.
      this.over = this.overTotal = 0;
      const seen = !this.unit && !this.scene && !this.cooldown && !indoors && !this.lenient && !this.truce && this.sighted(walker || car, !!walker);
      if (seen) event = this.recognise(seen);
    } else if (this.warrant && !this.unit && !this.scene && !this.cooldown && !this.boarding && !indoors && !this.lenient) {
      const seen = this.sighted(walker || car, !!walker);
      if (seen) event = this.recognise(seen);
    } else if (this.lenient) event = this.waive(dt) || event;
    else if(this.speedChecks)event=this.checkSpeed(dt,allowed,mph,walker)||event;
    if (this.wanted || this.lenient || Math.round(mph) <= allowed || walker) {
      this.over = this.overTotal = 0;
      this.speedEpisode = null;
    } else {
      // Snapshot the record before issuing a fine. Escaping while still over
      // the limit cannot cause another dispatch for the same continuous run.
      const episode = this.speedEpisode ??= { repeat: this.known, responded: !!this.unit };
      if (episode.repeat && !episode.responded && !this.unit && this.nearby(car)) {
        episode.responded = true;
        this.start("Speeding", "Speeding, " + Math.round(mph) + " mph in " + inZone(limit));
        this.pursue();
        event = "Recognised by a patrol · Police in pursuit";
      }
      const first = this.overTotal < this.patience;
      this.overTotal += dt;
      this.over += dt;
      if (!this.boarding && (first && !episode.radarFine ? this.overTotal >= this.patience : this.over >= repeatCharge)) {
        this.over = 0;
        const reading = Math.round(mph) + " mph",
          prior = this.ledger.state.tickets;
        event =
          "Speeding · " +
          reading +
          this.charge(mph > limit + 30 ? 60 : 25, "Speeding fine", reading + " in " + inZone(limit));
        if (!episode.repeat && !episode.responded && !this.unit && !this.cooldown) {
          episode.responded=true;
          this.start(
            "Speeding",
            "Speeding, " + reading + " in " + inZone(limit),
            prior,
          );
        }
      }
    }
    if (this.unit) event = this.enforce(dt, mph, indoors) || event;
    // Every cruiser wrecked and nobody else on the way: they lost you.
    else if (this.phase === "chase" && !this.calls && !this.scene) event = this.escape();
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
    if (this.helper && this.phase === "chase" && !walker) {
      this.officers.push(this.helper);
      this.helper = null;
    }
    if (this.fighting && !walker) {
      // The gun stays in the car, and whoever is still on their feet runs back
      // to theirs.
      this.collect();
      this.fighting = this.waves = 0;
      if (!this.units.length) return this.routed();
      for (const u of this.units) {
        delete u.hold;
        u.empty = false;
        u.out = 0;
      }
    }
    // Officers from a wrecked car have no car to go back to.
    if (!walker && this.officers.some((o) => o.unit.wrecked) && !scene) {
      for (const o of this.officers) if (o.unit.wrecked) this.stranded.push(Object.assign(o, { stage: "run", t: 0, aim: null }));
      this.officers = this.officers.filter((o) => !o.unit.wrecked);
      this.units = this.units.filter((u) => !u.wrecked);
      if (!this.unit) return;
    }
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
    // With a queue behind the crash, the officer walks the rest.
    const near = this.closest(walker ?? car) < (this.wreck && this.elapsed > 18 ? 75 : 24);
    this.slow = mph < 2 && near ? this.slow + dt : 0;
    if (this.phase === "stop") {
      if (this.slow > 1) this.approach(this.detail);
      else if (this.wreck && distance(walker ?? car, this.wreck) > 60) {
        this.detail = "Leaving the scene of a crash";
        const fine = this.charge(60, "Leaving the scene");
        this.emit("leaving");
        this.pursue();
        return "Left the scene of a crash" + fine + " · Police in pursuit";
      }
      else if (!this.wreck && this.elapsed >= 9 && mph > 8) {
        this.detail = "Failing to stop, long chase";
        this.pursue();
        return "Failing to stop · Police in pursuit";
      }
      return;
    }
    this.far = this.range > this.lead ? this.far + dt : 0;
    if (this.far > 5) return this.escape();
    if (this.slow >= 3) return this.bust();
  }
  // The driver bailed out, so the officers do too.
  onFoot(dt, indoors) {
    const { walker } = this;
    if (this.armed() && this.provoked && !indoors) return this.firefight(dt);
    for (const o of this.officers) o.aim = null;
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
  // Against somebody with a gun they keep their distance, take cover behind
  // nothing at all, and shoot. Two get out of every car. Once all of them are
  // down, one more lot arrives, and after that nobody is left to send.
  firefight(dt) {
    const { walker } = this;
    this.settle(false, true);
    this.fighting += dt;
    if (!this.ran) {
      this.ran = true;
      this.emit("foot");
    }
    const driving = this.units.filter((u) => !u.empty);
    if (driving.length) {
      this.follow(dt, 0);
      for (const u of driving) {
        u.out = u.speed < 1.5 || distance(u, walker) < 13 ? (u.out ?? 0) + dt : 0;
        if (u.out < 0.35) continue;
        u.speed = 0;
        u.hold = this.travel - u.s;
        u.empty = true;
        const crew = this.officers.filter((o) => o.unit === u).length;
        for (const side of [-laneSign, laneSign].slice(crew)) this.deploy(u, side);
      }
    }
    let gap = Infinity;
    this.officers.forEach((o, i) => {
      o.hp ??= 100;
      if (o.down) return;
      const away = distance(o, walker),
        sees = this.sees(o, walker);
      gap = Math.min(gap, away);
      // A half circle of them, each at their own distance.
      const keep = 9 + (i % 3) * 2.6;
      if (away > keep || !sees) {
        const a = bearing(walker, o) + ((i % 3) - 1) * 0.5;
        const spot = { x: walker.x - Math.sin(a) * (keep - 1), z: walker.z - Math.cos(a) * (keep - 1) };
        this.walk(o, sees && this.walkable(spot.x, spot.z) ? spot : walker, dt, 3.5);
      } else {
        o.remaining = 0;
        this.face(o, { yaw: bearing(o, walker) }, dt);
      }
      o.armed = true;
      o.aim = sees && away < 34 ? walker : null;
    });
    this.range = Number.isFinite(gap) ? Math.round(gap) : Math.round(this.closest(walker));
    const standing = this.officers.some((o) => !o.down);
    if (!standing && this.units.every((u) => u.empty)) {
      if (this.waves-- > 0) {
        for (const [i, lane] of [-3.1, 3].entries()) this.add(105 + i * 26, lane);
        this.announce("More of them on the way");
        this.emit("backup");
        return;
      }
      return this.routed();
    }
    this.far = standing && gap > 60 ? this.far + dt : 0;
    if (this.far > 5) return this.escape();
  }
  // Nothing solid between two people.
  sees(a, b) {
    const d = distance(a, b);
    for (let s = 1.2; s < d - 1; s += 1.2) {
      const x = a.x + ((b.x - a.x) * s) / d,
        z = a.z + ((b.z - a.z) * s) / d;
      if (!this.walkable(x, z) && !road(x, z)) return false;
    }
    return true;
  }
  // A round found an officer. Three of those and they are out of it.
  wound(o, power) {
    if (o.down || !this.officers.includes(o)) return;
    o.hp = (o.hp ?? 100) - power;
    if (o.hp > 0) return;
    Object.assign(o, { down: true, pose: "hurt", aim: null, remaining: 0, way: null, talking: false });
    this.emit("down", o);
  }
  // Whoever is hurt stays where they are, and so does the car they came in,
  // until somebody comes for them.
  collect() {
    for (const o of this.officers) if (o.down) this.fallen.push(Object.assign(o, { t: 0, armed: false }));
    this.officers = this.officers.filter((o) => !o.down);
    for (const o of this.officers) Object.assign(o, { aim: null, armed: false });
    this.units = this.units.filter((unit) => {
      if (!unit.empty || this.officers.some((o) => o.unit === unit)) return true;
      unit.active = false;
      delete unit.hold;
      this.leaving.push({ unit, t: -30 });
      return false;
    });
  }
  get shooters() {
    return this.officers.filter((o) => o.aim && !o.down && this.fighting > 1.5);
  }
  routed() {
    const { ambushed } = this,
      down = this.officers.length;
    this.settle(false);
    this.cases.book.escapes++;
    this.cases.save();
    this.docket.add("Shooting at officers", down + " injured");
    this.finish();
    this.emit("lost", { fought: down, ambushed });
    return "You fought them off";
  }
  bust() {
    this.settle(true);
    if (this.arcade) {
      this.cases.book.busts++;
      this.cases.save();
      this.emit("bust");
      this.finish();
      this.stranded = [];
      // City Chase says how long the run lasted instead.
      return "";
    }
    if (this.fighting) {
      this.docket.add("Shooting at officers", Math.round(this.fighting) + " seconds");
      const [unit] = this.units;
      this.collect();
      // Everybody is down, and still somebody has to make the arrest.
      if (!this.units.length) this.units.push(unit);
      this.officers.sort((a, b) => distance(a, this.walker ?? this.car) - distance(b, this.walker ?? this.car));
      this.fighting = 0;
    }
    this.cases.book.busts++;
    this.cases.save();
    const event = "Busted" + this.charge(45, "Failure to stop", Math.max(5, Math.round(this.chased)) + " seconds");
    this.approach(this.detail);
    this.emit("bust");
    return event;
  }
  escape() {
    const { ambushed } = this;
    this.settle(false);
    this.cases.book.escapes++;
    this.cases.save();
    this.docket.add("Evading police", Math.max(5, Math.round(this.chased)) + " seconds");
    this.finish();
    this.emit("lost", { ambushed });
    return "Police lost you";
  }
  get history() {
    return this.cases.history(this.prior ?? this.ledger.state.tickets);
  }
  get instruction() {
    if (!this.unit && this.pendingCrash) return this.pendingCrash.name + " · Police on the way · " + Math.ceil(this.pendingCrash.t) + "s";
    if (!this.unit) return this.messageTime > 0 ? this.message : "";
    if (this.custody) return "";
    if (this.scene?.stage === "talk") return "";
    if (this.messageTime > 2 && /^(?:Radar|Recognised|Busted|Tyres|Hit a|Collision|Crash|Left)/.test(this.message))
      return this.message;
    if (this.scene) return "Stay put · Officer approaching";
    // Steps of five keep the readout calm while the gap closes.
    const gap =
      (this.range > 10 ? Math.round(this.range / 5) * 5 : this.range) + " m";
    if (this.phase === "stop") return this.reason + (this.wreck ? " · Stay at the scene · " : " · Pull over · ") + gap;
    if (this.siege) return "Police at the door · " + Math.ceil(6 - this.siege) + "s";
    if (this.walker && this.ambushed && !this.officers.length) return "Get in the car · Police " + gap;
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
