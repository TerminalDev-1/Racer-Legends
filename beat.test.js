import test from "node:test";
import assert from "node:assert/strict";
import { Beat, wander } from "./beat.js";
import { economy } from "./career.js";
import { district, road } from "./navigation.js";
import { relative } from "./patrol.js";
import { advanceTraffic, fleet } from "./traffic.js";
import { laneSign } from "./world.js";

const far = (a, b) => Math.hypot(a.x - b.x, a.z - b.z);
// Straight to the goal, which is enough without buildings in the way.
const walk = (o, to, dt, pace) => {
  const left = far(o, to),
    step = Math.min(left, pace * dt);
  if (left < 0.22) return true;
  o.x += ((to.x - o.x) / left) * step;
  o.z += ((to.z - o.z) / left) * step;
  return false;
};
const shift = (options = {}) => {
  const ledger = economy(),
    heard = [];
  const beat = new Beat(ledger, { walk, emit: (name, data) => heard.push([name, data]), ...options });
  // Nobody jumps from one place to another.
  const update = beat.update.bind(beat);
  beat.update = (dt, ...rest) => {
    const was = new Map(beat.cars.map((c) => [c, { x: c.x, z: c.z, yaw: c.yaw }]));
    update(dt, ...rest);
    for (const [c, old] of was) {
      assert.ok(far(c, old) < 45 * dt, c.state + " jumped " + far(c, old));
      assert.ok(Math.cos(c.yaw - old.yaw) > 0.97, c.state + " snapped round");
    }
  };
  return { ledger, beat, heard, names: () => heard.map(([n]) => n) };
};
const start = () => ({ x: 120 + laneSign * 2.2, z: 60, yaw: 0, speed: 0 });
// Drive the police car right behind somebody, as a good driver would.
function chase(beat, car, c, until, seconds = 90, gap = 11) {
  let t = 0;
  for (; t < seconds && !until(); t += 1 / 30) {
    const to = { x: c.x + gap * Math.sin(c.yaw), z: c.z + gap * Math.cos(c.yaw) };
    if (far(car, to) < 40 || t === 0) Object.assign(car, to, { yaw: c.yaw });
    beat.update(1 / 30, car, c.speed / 0.447);
  }
  return t;
}
test("somebody who drives through town stays on the road and in their lane", () => {
  for (let n = 0; n < 12; n++) {
    const plan = wander({ x: 600 + laneSign * 2.2, z: -900, yaw: 0 }, n);
    assert.ok(plan.length > 400, "only " + plan.length);
    for (let s = 0; s < plan.length; s += 3) {
      const p = plan.at(s),
        q = plan.at(Math.min(plan.length, s + 1));
      assert.ok(road(p.x, p.z) && district(p.x, p.z), n + " leaves the road at " + p.x + "," + p.z);
      const yaw = Math.atan2(p.x - q.x, p.z - q.z),
        mid = (v) => v - Math.round(v / 120) * 120;
      // On a straight, away from the junctions, on the correct side.
      if (Math.abs(mid(p.z)) > 20 && Math.abs(mid(p.x)) < 8) assert.ok(mid(p.x) * Math.cos(yaw) * laneSign > 0);
      if (Math.abs(mid(p.x)) > 20 && Math.abs(mid(p.z)) < 8) assert.ok(-mid(p.z) * Math.sin(yaw) * laneSign > 0);
    }
  }
});
test("there is always somebody speeding and somebody wanted", () => {
  const { beat } = shift(),
    car = start();
  for (let t = 0; t < 200; t += 1 / 30) {
    beat.update(1 / 30, car, 0);
    if (t < 1) continue;
    assert.ok(beat.suspects.some((c) => c.kind === "speeding"), "nobody speeding after " + t);
    if (Math.abs((t % 20) - 10) < 0.02) assert.ok(beat.suspects.length >= 2);
    for (const c of beat.cars) assert.ok(road(c.x, c.z), c.x + "," + c.z);
  }
  assert.ok(beat.target);
  const first = beat.target;
  assert.notEqual(beat.next(), first);
});
test("a speeder with a siren behind them pulls over at the kerb, and gets a ticket", () => {
  const { beat, ledger, names } = shift(),
    car = start();
  for (let t = 0; t < 2; t += 1 / 30) beat.update(1 / 30, car, 0);
  const c = beat.suspects.find((s) => s.kind === "speeding" && !s.bold);
  assert.ok(c.clocked > c.zone + 10);
  // Without the siren nobody stops.
  chase(beat, car, c, () => c.state !== "cruise", 8);
  assert.equal(c.state, "cruise");
  beat.siren = true;
  const took = chase(beat, car, c, () => c.state === "stopped");
  assert.ok(took < 25, "took " + took);
  assert.equal(beat.stop, c);
  assert.ok(Math.abs(c.offset - laneSign * 3.55) < 0.6, "offset " + c.offset);
  const walker = { ...beat.window(c), yaw: 0 };
  assert.ok(road(walker.x, walker.z));
  // The driver gets out first.
  assert.ok(!beat.canTalk(walker));
  for (let t = 0; t < 1; t += 1 / 30) beat.update(1 / 30, car, 0, walker);
  assert.ok(beat.canTalk(walker));
  assert.match(beat.check(), /Licence valid/);
  const cash = ledger.state.cash;
  assert.equal(beat.decide("ticket").right, true);
  assert.ok(ledger.state.cash > cash);
  assert.equal(beat.state.tickets, 1);
  assert.equal(beat.stop, null);
  // And they drive on, in their own lane.
  for (let t = 0; t < 8; t += 1 / 30) beat.update(1 / 30, { ...car, x: car.x + 60 }, 0);
  assert.ok(Math.abs(c.offset) < 0.1 && far(c, car) > 25, c.offset + " " + far(c, car));
  assert.ok(names().includes("release"));
});
test("somebody who runs gives up for certain when you stay on them", () => {
  for (const ram of [false, true]) {
    const { beat } = shift(),
      car = start();
    beat.siren = true;
    const c = beat.spawn("speeding", car);
    c.bold = true;
    let hits = 0;
    const took = chase(beat, car, c, () => {
      if (ram && c.state === "flee" && hits < 3 && c.speed > 12) hits++, beat.rammed(c, 5);
      return c.state === "stopped";
    });
    assert.ok(c.fled);
    assert.ok(took < (ram ? 16 : 34), "took " + took);
    assert.equal(Beat.judge(c, "arrest").right, true);
    // Straight from the window into handcuffs.
    const walker = { ...beat.window(c), yaw: c.yaw };
    for (let t = 0; t < 1; t += 1 / 30) beat.update(1 / 30, car, 0, walker);
    assert.ok(beat.canTalk(walker));
    beat.decide("arrest");
    assert.ok(beat.runner.cuffed && c.empty && !c.driver);
  }
});
test("left alone, they get away", () => {
  const { beat, names } = shift(),
    car = start();
  const c = beat.spawn("wanted", car);
  beat.bolt(c);
  for (let t = 0; t < 120 && !names().includes("escaped"); t += 1 / 30) beat.update(1 / 30, car, 0);
  assert.ok(names().includes("escaped"));
  assert.ok(!beat.cars.includes(c));
});
test("the wanted one bails out, can be run down, and goes in the back of the car", () => {
  const { beat, ledger } = shift(),
    car = start();
  beat.siren = true;
  const c = beat.spawn("wanted", car);
  chase(beat, car, c, () => !!beat.runner);
  assert.ok(c.empty && beat.runner && !beat.runner.cuffed);
  const walker = { x: car.x + 2, z: car.z, yaw: 0, run: true };
  // A sprint is 6 m/s.
  let t = 0;
  for (; t < 40 && !beat.canCuff(walker); t += 1 / 30) {
    walk(walker, beat.runner, 1 / 30, 5.96);
    beat.update(1 / 30, car, 0, walker);
  }
  assert.ok(t < 30, "took " + t);
  assert.ok(beat.cuff(walker));
  for (t = 0; t < 120 && !beat.canLoad(walker, car); t += 1 / 30) {
    walk(walker, { x: car.x + 2.4, z: car.z }, 1 / 30, 3);
    beat.update(1 / 30, car, 0, walker);
  }
  assert.ok(beat.canLoad(walker, car));
  const { cash } = ledger.state;
  beat.load();
  assert.equal(ledger.state.cash, cash + 150);
  assert.equal(beat.state.arrests, 1);
  assert.equal(beat.runner, null);
});
test("decisions are judged on the facts, and the same ones always the same way", () => {
  const j = (c, a) => Beat.judge({ over: 0, prior: 0, ...c }, a);
  assert.equal(j({}, "ticket").right, false);
  assert.ok(j({}, "ticket").pay < 0);
  assert.equal(j({}, "warn").right, true);
  assert.equal(j({ over: 14 }, "warn").right, true);
  assert.equal(j({ over: 31 }, "warn").right, false);
  assert.equal(j({ over: 31 }, "court").right, true);
  assert.equal(j({ over: 14 }, "arrest").right, false);
  // What the computer knows only counts after asking it.
  assert.equal(j({ uninsured: true }, "ticket").right, false);
  assert.equal(j({ uninsured: true, checked: true }, "ticket").right, true);
  assert.equal(j({ hidden: "fraud", checked: true }, "arrest").right, true);
  assert.equal(j({ hidden: "fraud", checked: true }, "warn").right, false);
});
test("ordinary traffic makes way for the siren, and can be stopped", () => {
  const c = fleet().find((f) => f.vertical && f.dir === -1 && !f.police && f.lane === 120 + laneSign * 5.2 && f.s > -1000 && f.s < -100);
  const cars = [c],
    { beat } = shift({ traffic: () => cars }),
    car = { x: c.lane, z: c.s + 20, yaw: 0, speed: 0 };
  c.x = c.lane;
  c.z = c.s;
  beat.siren = true;
  for (let t = 0; t < 20 && !beat.stop; t += 1 / 30) {
    const mph = c.speed < 0.3 ? 0 : 20;
    car.z = c.z + 12;
    advanceTraffic(cars, 1 / 30, 0.1, { ...car, z: car.z + 60 }, null);
    beat.update(1 / 30, car, mph);
  }
  assert.equal(beat.stop, c);
  beat.siren = false;
  const { ahead } = relative(car, c);
  assert.ok(ahead > 0);
  const walker = { ...beat.window(c), yaw: 0 };
  for (let t = 0; t < 2; t += 1 / 30) beat.update(1 / 30, car, 0, walker);
  assert.ok(beat.canTalk(walker));
  beat.check();
  beat.decide("warn");
  // Off they go, with the officer still standing there.
  for (let t = 0; t < 1; t += 1 / 30) beat.update(1 / 30, car, 0, walker);
  assert.ok(!c.halt && !c.ajar);
});
