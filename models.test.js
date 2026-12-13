import test from "node:test";
import assert from "node:assert/strict";
import { economy } from "./career.js";
import { garage, modelOf, models } from "./models.js";

const store = (value) => ({ getItem: () => value, setItem: (_, v) => (value = v) });
test("every car drives differently and fits the lanes", () => {
  assert.ok(models.length >= 7);
  assert.equal(new Set(models.map((m) => [m.top, m.go, m.grip].join())).size, models.length);
  for (const { spec, name } of models) {
    if (!spec) continue;
    assert.ok(spec.rows[0][0] >= -2.43 && spec.rows.at(-1)[0] <= 2.43, name);
    assert.ok(spec.rows.every((r) => r[1] <= 1.1), name);
    for (const rows of [spec.rows, spec.cabin]) assert.ok(rows.every((r, i) => !i || r[0] > rows[i - 1][0]), name);
  }
});
test("a new car is a gift, also for somebody with an old save", () => {
  const old = economy(store(JSON.stringify({ cash: 777, shifts: 4 }))),
    cars = garage(old);
  assert.equal(cars.current.id, "vantor");
  assert.deepEqual(cars.owned, ["vantor", "legend"]);
  assert.equal(old.state.cash, 777);
  assert.ok(cars.gift && !garage(old).gift);
});
test("buying a car costs its price once, and only when there is enough", () => {
  const disk = store(),
    ledger = economy(disk),
    cars = garage(ledger);
  assert.equal(cars.buy("pike"), false);
  assert.equal(ledger.state.cash, 120);
  ledger.earn("Robbery", 400);
  assert.equal(cars.buy("pike"), true);
  assert.equal(ledger.state.cash, 520 - modelOf("pike").price);
  assert.equal(cars.buy("pike"), false);
  assert.equal(cars.take("apex"), false);
  cars.color("pike", 2);
  // It is all still there after a reload.
  const again = garage(economy(disk));
  assert.equal(again.current.id, "pike");
  assert.equal(again.paint()[0], modelOf("pike").colors[2][0]);
  assert.equal(again.take("legend"), true);
  assert.equal(again.current.id, "legend");
});
