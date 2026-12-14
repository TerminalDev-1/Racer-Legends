import test from "node:test";
import assert from "node:assert/strict";
import { RoadRules, ahead } from "./rules.js";
import { Summons, NOTICE, DOORS } from "./summons.js";
import { Patrol } from "./patrol.js";
import { Trial } from "./trial.js";
import { advanceTraffic, signal } from "./traffic.js";
import { autopilot, route, stopSigned } from "./navigation.js";
import { economy } from "./career.js";
import { laneSign } from "./world.js";

// Heading north on the first avenue, on the correct side.
const x = 120 + laneSign * 2.2;
// Drive from one z to another. `pace` gives the speed in mph at every z.
function run(rules, from, to, pace, time = 0, lane = x) {
  const found = [],
    car = { x: lane, z: from, yaw: 0 };
  for (let t = 0; t < 120 && car.z > to; t += 1 / 30) {
    const mph = pace(car.z, t);
    car.z -= (mph * 0.447) / 30;
    found.push(...rules.update(1 / 30, car, mph, time));
  }
  return found.map((o) => o.kind);
}
test("a stop sign wants a full stop, every time", () => {
  assert.ok(stopSigned(120, -240) && !stopSigned(120, -120));
  assert.equal(ahead({ x, z: -200, yaw: 0 }).stop, true);
  assert.deepEqual(run(new RoadRules(), -190, -265, () => 25), ["sign"]);
  // Slowing down to walking pace is not stopping.
  assert.deepEqual(run(new RoadRules(), -190, -265, () => 6), ["sign"]);
  let waited = 0;
  const careful = (z) => (z < -227 && waited < 30 ? (waited++, 0) : 14);
  assert.deepEqual(run(new RoadRules(), -190, -265, careful), []);
});
test("red means stop, green and amber do not", () => {
  const at = (color) => Array.from({ length: 160 }, (_, i) => i / 10).find((t) => signal(t, true) === color);
  for (let n = 0; n < 3; n++) assert.deepEqual(run(new RoadRules(), -80, -145, () => 25, at("red")), ["light"]);
  assert.deepEqual(run(new RoadRules(), -80, -145, () => 25, at("green")), []);
  assert.deepEqual(run(new RoadRules(), -80, -145, () => 25, at("amber")), []);
  // A bonnet over the line is not a crossing.
  assert.deepEqual(run(new RoadRules(), -80, -145, (z, t) => (z < -111.5 ? 0 : 25), at("red")), []);
});
test("overtaking is fine, living on the wrong side is not", () => {
  const other = 120 - laneSign * 3;
  assert.deepEqual(run(new RoadRules(), -25, -75, () => 30, 0, other), []);
  assert.deepEqual(run(new RoadRules(), -25, -95, () => 20, 0, other), ["wrong"]);
});
test("nova stops at red lights and stop signs by herself", () => {
  const rules = new RoadRules(),
    car = { x, z: 60, yaw: 0 },
    plan = route(car, "Marina"),
    found = [];
  let speed = 0,
    waited = 0;
  for (let t = 0; t < 400 && plan.s < plan.length; t += 1 / 30) {
    const room = rules.room(car, speed / 1.609, t);
    plan.limit = room === Infinity ? undefined : room < 0.3 ? 0 : Math.sqrt(8 * room);
    speed = autopilot(car, plan, speed, 1 / 30);
    found.push(...rules.update(1 / 30, car, speed / 1.609, t));
    if (speed < 0.1) waited++;
  }
  assert.ok(plan.s >= plan.length - 0.1, "arrives at " + plan.s + " of " + plan.length);
  assert.ok(waited > 10);
  assert.deepEqual(found, []);
});
test("everybody else stops at a stop sign too, and goes on", () => {
  const car = { id: 1, vertical: true, dir: -1, lane: 120 + laneSign * 5.2, s: -180, lo: -2400, hi: 360, speed: 9, yaw: 0 };
  let slowest = 99;
  for (let t = 0; t < 45; t += 1 / 30) {
    advanceTraffic([car], 1 / 30, t, { x: 600, z: 300 }, null);
    if (car.s < -224 && car.s > -231) slowest = Math.min(slowest, car.speed);
  }
  assert.ok(slowest < 0.6);
  assert.ok(car.s < -260, "still at " + car.s);
});
function offender(cash = 500) {
  const storage = { data: {}, getItem(k) { return this.data[k] ?? null; }, setItem(k, v) { this.data[k] = v; } };
  const ledger = economy(storage);
  ledger.state.cash = cash;
  const seen = { on: null },
    said = [];
  const police = new Patrol(ledger, { storage, court: true, sighted: () => seen.on });
  return { storage, ledger, police, seen, said, summons: new Summons(police, (name) => said.push(name)) };
}
const stopSign = { kind: "sign", title: "Ran a stop sign", detail: "Ignoring a stop sign on the avenues", fine: 30 };
test("a ticket brings a patrol, then a letter from the court", () => {
  const { ledger, police, summons, said, storage } = offender();
  const car = { x, z: 60, yaw: 0 };
  for (let z = 260; z > 60; z -= 2) police.update(1 / 30, { ...car, z }, 30);
  assert.match(police.violation(stopSign), /Ran a stop sign · −.30 · Pull over/);
  assert.equal(ledger.state.cash, 470);
  assert.equal(police.phase, "stop");
  summons.update(0.1);
  assert.equal(summons.due, null);
  police.settle(false, true);
  police.finish();
  summons.update(0.1);
  assert.deepEqual(said, ["summoned"]);
  assert.equal(JSON.parse(storage.data["pacific-police-v1"]).hearing.hours, NOTICE);
  summons.update(NOTICE);
  assert.ok(summons.open);
  // Turning up in time ends it.
  assert.equal(police.surrender("hearing", 12.5), true);
  for (let t = 0; t < 4; t += 1 / 30) police.update(1 / 30, car, 0);
  assert.equal(police.custody, "court");
  const trial = new Trial({ charges: police.docket.charges });
  assert.ok(trial.minor);
  assert.match(trial.count.evidence, /the avenues/);
  trial.plead(false);
  assert.ok(trial.argue(trial.count.gap));
  assert.match(trial.remark, /30 you already paid goes back/);
  police.sentenced(trial.sentence());
  for (let t = 0; t < 4; t += 1 / 30) police.update(1 / 30, car, 0);
  assert.equal(ledger.state.cash, 500);
  assert.equal(police.docket.count, 0);
  assert.equal(summons.due, null);
  assert.equal(police.custody, "");
});
test("whoever stays away from court is hunted until a judge has seen them", () => {
  const { police, summons, said, seen } = offender();
  const car = { x, z: 60, yaw: 0 };
  police.docket.add("Ran a red light");
  for (let i = 0; i < (NOTICE + DOORS) * 10 + 3; i++) summons.update(0.1);
  assert.deepEqual(said, ["summoned", "called", "warrant"]);
  assert.ok(police.warrant);
  assert.ok(police.docket.list.some((o) => o.kind === "absent"));
  for (let z = 260; z > 60; z -= 2) police.update(1 / 30, { ...car, z }, 30);
  assert.equal(police.phase, "clear");
  seen.on = { x: car.x, z: 90, yaw: 0, speed: 8 };
  police.update(1 / 30, car, 30);
  assert.equal(police.phase, "chase");
  seen.on = null;
  police.finish();
  police.surrender();
  for (let t = 0; t < 4; t += 1 / 30) police.update(1 / 30, car, 0);
  police.sentenced({ nights: 0, amount: 20, free: false });
  assert.equal(police.warrant, false);
});
test("traffic court never sends anybody to prison, unless they insult the judge", () => {
  const charges = ["speeding", "light", "sign", "wrong"].map((kind) => ({ kind, times: 5, detail: "", paid: 25 }));
  const t = new Trial({ charges });
  do {
    t.plead(false);
    t.argue(t.count.options.find((o) => o !== t.count.gap));
  } while (t.next());
  assert.equal(t.sentence().nights, 0);
  assert.ok(t.sentence().amount > 300);
  t.speak("insult");
  assert.ok(t.sentence().nights > 0);
  assert.equal(new Trial({ charges: [...charges, { kind: "robbery", times: 1 }] }).minor, false);
});
