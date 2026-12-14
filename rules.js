import { block, district, road, snap, stopSigned, zone } from "./navigation.js";
import { bridgeAt } from "./river.js";
import { laneSign, region } from "./world.js";
import { signal } from "./traffic.js";

// The rules of the road, apart from the speed limit: red lights, stop signs
// and which side to drive on. Everything here is measured, and the same thing
// always has the same result.
const LINE = 10, // metres from the middle of a junction to where a car must wait
  ROLLING = 3, // mph that still count as having stopped
  WRONG = 5; // seconds on the wrong side before it is more than overtaking

// The junction in front of a car on a street in town, and how far it is.
export function ahead({ x, z, yaw }) {
  if (!district(x, z) || bridgeAt(x, z)) return null;
  const vertical = Math.abs(Math.cos(yaw)) > 0.7;
  const street = snap(vertical ? x : z);
  if (Math.abs((vertical ? x : z) - street) > 8) return null;
  const dir = vertical ? -Math.sign(Math.cos(yaw)) : -Math.sign(Math.sin(yaw)),
    s = vertical ? z : x;
  // The one being crossed still counts until the car is past its middle.
  const next = (dir > 0 ? Math.ceil((s - 0.01) / block) : Math.floor((s + 0.01) / block)) * block;
  const at = vertical ? { x: street, z: next } : { x: next, z: street };
  if (!district(at.x, at.z) || !road(at.x, at.z)) return null;
  return {
    ...at,
    vertical,
    dir,
    until: (next - s) * dir,
    stop: stopSigned(at.x, at.z),
    // How far right of the middle of the road, seen from the driver's seat.
    right: vertical ? (x - street) * -dir : (z - street) * dir,
    key: at.x + "," + at.z + "," + vertical + "," + dir,
  };
}

export class RoadRules {
  constructor() {
    this.reset();
  }
  reset() {
    this.junction = null; // the approach being watched
    this.slowest = Infinity;
    this.entered = null; // past the line, and what was wrong with that
    this.astray = 0;
    this.sign = null; // what is coming up, for the dashboard
    this.cleared = "";
  }
  // Every offence that was completed in this frame.
  update(dt, car, mph, time) {
    const found = [],
      here = ahead(car);
    this.sign = here && here.until < 60 && here.until > 2 ? (here.stop ? "stop" : signal(time, here.vertical)) : null;
    if (this.entered) this.follow(car, mph, found);
    if (!here) {
      this.junction = null;
      this.astray = 0;
      return found;
    }
    if (this.junction?.key !== here.key) {
      this.junction = here;
      this.slowest = Infinity;
    }
    // Waiting anywhere near the line is fine, also behind another car.
    if (here.until > LINE - 1 && here.until < LINE + 14) this.slowest = Math.min(this.slowest, mph);
    const before = this.junction.until;
    this.junction = here;
    if (!this.entered && before > LINE && here.until <= LINE && mph > 2) {
      const kind = here.stop ? (this.slowest > ROLLING ? "sign" : "") : signal(time, here.vertical) === "red" ? "light" : "";
      if (kind) this.entered = { kind, x: car.x, z: car.z, yaw: car.yaw, at: here, stopped: this.slowest <= ROLLING };
    }
    // Overtaking is fine, living over there is not.
    const wrong = here.until > 20 && here.until < block - 20 && mph > 10 && here.right * laneSign < -1.2;
    this.astray = wrong ? this.astray + dt : 0;
    if (this.astray > WRONG) {
      this.astray = -25;
      found.push(offence("wrong", car));
    }
    return found;
  }
  // Over the line by a metre is nothing yet. Into the junction is.
  follow(car, mph, found) {
    const { entered } = this,
      gone = Math.hypot(car.x - entered.x, car.z - entered.z),
      forward = (car.x - entered.x) * -Math.sin(entered.yaw) + (car.z - entered.z) * -Math.cos(entered.yaw);
    if (forward < -1) return void (this.entered = null); // backed out again
    // Turning right on red is legal in New York State after a full stop.
    const turns = region === "us" && entered.kind === "light" && entered.stopped;
    if (turns && gone < 12) return;
    if (gone < 4.5) return;
    this.entered = null;
    if (turns && Math.sin(entered.yaw - car.yaw) > 0.7) return;
    found.push(offence(entered.kind, entered.at));
  }
  // How many metres a careful driver still has before waiting at a line, or
  // Infinity when the way is free. `time` is the clock of the lights.
  room(car, mph, time) {
    const here = ahead(car);
    if (!here) return Infinity;
    const left = here.until - LINE - 1.6;
    if (left < -1.2 || left > 70) return Infinity;
    if (here.stop) {
      if (this.cleared === here.key) return Infinity;
      if (left < 1.2 && mph < 1.5) {
        this.cleared = here.key;
        return Infinity;
      }
      return Math.max(0, left);
    }
    this.cleared = "";
    const light = signal(time, here.vertical);
    if (light === "green") return Infinity;
    // Too close to stop for amber without standing on the brakes.
    if (light === "amber" && left < (mph * 0.447) ** 2 / 11) return Infinity;
    return Math.max(0, left);
  }
}

export function offence(kind, at) {
  const { name } = zone({ ...at, yaw: at.vertical === false ? Math.PI / 2 : at.yaw ?? 0 });
  return {
    sign: { kind, title: "Ran a stop sign", detail: "Ignoring a stop sign on " + name, fine: 30 },
    light: { kind, title: "Ran a red light", detail: "Running a red light on " + name, fine: 40 },
    wrong: { kind, title: "Wrong side of the road", detail: "Driving on the wrong side of " + name, fine: 40 },
  }[kind];
}
