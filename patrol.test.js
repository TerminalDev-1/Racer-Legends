import test from "node:test";
import assert from "node:assert/strict";
import { Patrol } from "./patrol.js";
import { economy } from "./career.js";

function drive(patrol, car, seconds, mph, log = []) {
  const dt = 1 / 30;
  for (let t = 0; t < seconds; t += dt) {
    const v = typeof mph === "function" ? mph(t) : mph;
    car.z -= v * 0.44704 * dt;
    const event = patrol.update(dt, car, v, false);
    if (event) log.push(event);
    if (patrol.unit)
      for (const u of patrol.units)
        assert.ok(Number.isFinite(u.x + u.z + u.yaw), "cruiser position");
  }
  return log;
}
const setup = () => {
  const ledger = economy();
  return { ledger, patrol: new Patrol(ledger), car: { x: 122, z: 0, yaw: 0 } };
};

test("speeding is always fined and always brings the police", () => {
  for (let i = 0; i < 40; i++) {
    const { ledger, patrol, car } = setup();
    drive(patrol, car, 2.5, 70);
    assert.equal(ledger.state.cash, 95);
    assert.ok(patrol.unit);
    assert.equal(patrol.phase, "stop");
  }
  const legal = setup();
  drive(legal.patrol, legal.car, 20, 54);
  assert.equal(legal.ledger.state.tickets, 0);
});
test("staying over the limit keeps costing money", () => {
  const { ledger, patrol, car } = setup();
  drive(patrol, car, 45, 100);
  assert.ok(ledger.state.tickets >= 3);
});
test("pulling over clears the stop, refusing starts a pursuit", () => {
  const a = setup();
  const log = drive(a.patrol, a.car, 16, (t) => (t < 3 ? 70 : 0));
  assert.ok(log.some((m) => m.startsWith("Check complete")));
  assert.equal(a.patrol.unit, null);

  const b = setup();
  drive(b.patrol, b.car, 14, 70);
  assert.equal(b.patrol.phase, "chase");
  assert.equal(b.patrol.units.length, 2);
  const caught = drive(b.patrol, b.car, 14, 0);
  assert.ok(caught.some((m) => m.startsWith("Busted")));
});
test("lawful driving still meets a surprise check and then a surprise pursuit", () => {
  for (let i = 0; i < 10; i++) {
    const { patrol, car } = setup();
    const seen = [];
    for (let t = 0; t < 420 && seen.length < 2; t++) {
      const before = patrol.phase;
      drive(patrol, car, 1, patrol.unit ? 0 : 40);
      if (before === "clear" && patrol.phase !== "clear") seen.push(patrol.phase);
    }
    assert.deepEqual(seen, ["stop", "chase"]);
  }
});
test("a fast enough car can lose the police", () => {
  const { patrol, car } = setup();
  const log = drive(patrol, car, 40, 240);
  assert.ok(log.some((m) => m.startsWith("Police lost you")));
});
