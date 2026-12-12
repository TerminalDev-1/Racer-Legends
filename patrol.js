import { distance, angle } from "./navigation.js";

export const speedLimit = 55;
const repeatCharge = 18; // seconds over the limit before the next fine

// Cruisers follow the actual path taken around corners. Distance along the
// trail is independent of the frame rate and the player's speed.
export class Patrol {
  // `random` only spreads out when the next stop arrives. Every fine, stop and
  // pursuit is certain once its condition is met.
  constructor(ledger, random = Math.random) {
    this.ledger = ledger;
    this.random = random;
    this.surprises = 0;
    this.reset();
  }
  reset() {
    this.phase = "clear";
    this.cooldown = this.over = this.slow = this.overTotal = 0;
    this.wait = 30 + this.random() * 45;
    this.trail = [];
    this.travel = 0;
    this.units = [];
    this.message = "";
    this.messageTime = 0;
    this.range = 0;
  }
  get unit() {
    return this.units[0] ?? null;
  }
  record(car) {
    const tail = this.trail.at(-1);
    if (tail) {
      const delta = distance(car, tail);
      if (delta < 0.75) return;
      this.travel += delta;
    }
    this.trail.push({ x: car.x, z: car.z, yaw: car.yaw, s: this.travel });
    while (this.trail.length > 2 && this.travel - this.trail[1].s > 450)
      this.trail.shift();
  }
  add(gap, side) {
    this.units.push({
      id: -1 - this.units.length,
      police: true,
      active: true,
      side,
      s: Math.max(this.trail[0].s, this.travel - gap),
      speed: 13,
    });
    this.place(this.units.at(-1));
  }
  place(u) {
    const i = this.trail.findIndex((p) => p.s >= u.s);
    const b = this.trail.at(i),
      a = this.trail[Math.max(0, i - 1)];
    const t = Math.min(1, (u.s - a.s) / (b.s - a.s || 1));
    u.yaw = a.yaw + t * angle(b.yaw - a.yaw);
    u.x = a.x + t * (b.x - a.x) + u.side * Math.cos(u.yaw);
    u.z = a.z + t * (b.z - a.z) - u.side * Math.sin(u.yaw);
    u.vertical = Math.abs(Math.cos(u.yaw)) > 0.7;
  }
  start(reason) {
    this.phase = "stop";
    this.reason = reason;
    this.elapsed = this.slow = this.far = 0;
    this.add(34, -3.1);
  }
  pursue() {
    this.phase = "chase";
    if (this.units.length === 1) this.add(48, 3);
  }
  charge(amount, title) {
    const paid = this.ledger.ticket(amount, title);
    return paid ? " · −$" + paid : " · Wallet empty";
  }
  follow(dt, mph) {
    const top = this.phase === "chase" ? 62 : 34;
    this.units.forEach((u, index) => {
      const hold = 4.5 + index * 2.5; // flank the car, in view of the chase camera
      const gap = this.travel - u.s;
      const desired = Math.min(
        top,
        mph * 0.44704 + Math.max(0, gap - hold) * 0.92,
      );
      u.speed = Math.max(
        u.speed - 14 * dt,
        Math.min(desired, u.speed + dt * 11),
      );
      u.s += Math.min(Math.max(0, gap - hold + 1), u.speed * dt);
      this.place(u);
    });
    this.range = Math.round(this.travel - this.unit.s);
  }
  update(dt, car, mph, onFoot) {
    this.messageTime -= dt;
    this.cooldown = Math.max(0, this.cooldown - dt);
    this.record(car);
    let event = "";
    if (mph <= speedLimit || onFoot) this.over = this.overTotal = 0;
    else {
      const first = this.overTotal < 1.25;
      this.overTotal += dt;
      this.over += dt;
      if (first ? this.overTotal >= 1.25 : this.over >= repeatCharge) {
        this.over = 0;
        event =
          "Speeding · " +
          Math.round(mph) +
          " mph" +
          this.charge(mph > 85 ? 60 : 25, "Speeding fine");
        if (!this.unit && !this.cooldown) this.start("Speeding");
      }
    }
    if (!onFoot && !this.unit && !this.cooldown && mph > 12) {
      this.wait -= dt;
      if (this.wait <= 0 && this.travel >= 20) {
        // Surprise stops alternate between a roadside check and an
        // immediate pursuit, so both turn up in every session.
        if (this.surprises++ % 2 === 0) {
          this.start("Random check");
          event = "Police behind you · Pull over";
        } else {
          this.start("Wanted vehicle");
          this.pursue();
          event = "Wanted vehicle · Police in pursuit";
        }
      }
    }
    if (this.unit) {
      this.follow(dt, mph);
      this.elapsed += dt;
      this.slow = mph < 2 && this.range < 24 ? this.slow + dt : 0;
      if (this.phase === "stop" && this.elapsed >= 9 && mph > 8) {
        this.pursue();
        event = "Failing to stop · Police in pursuit";
      }
      this.far = this.range > 170 ? this.far + dt : 0;
      if (this.slow >= 3 || this.far > 5) {
        const chased = this.phase === "chase",
          lost = this.far > 5;
        event = lost
          ? "Police lost you"
          : chased
            ? "Busted"
            : "Check complete · Free to go";
        if (chased && (lost || this.elapsed > 12))
          event += this.charge(45, "Failure to stop");
        this.cooldown = 20;
        this.wait = 35 + this.random() * 55;
        this.units = [];
        this.phase = "clear";
      }
    }
    if (event) {
      this.message = event;
      this.messageTime = 5;
    }
    return event;
  }
  get instruction() {
    if (!this.unit) return this.messageTime > 0 ? this.message : "";
    const task =
      this.slow > 0
        ? "Hold still · " + Math.ceil(3 - this.slow) + "s"
        : this.phase === "chase"
          ? "Pursuit · Stop now or outrun them"
          : this.reason + " · Pull over";
    // Steps of five keep the readout calm while the gap closes.
    const gap = this.range > 10 ? Math.round(this.range / 5) * 5 : this.range;
    return task + " · " + gap + " m";
  }
}
