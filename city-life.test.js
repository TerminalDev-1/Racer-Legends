import test from "node:test";
import assert from "node:assert/strict";
import { businesses, shopStyle, economy, nearestShop } from "./career.js";
import { advanceTraffic, fleet, signal } from "./traffic.js";
import { shortlist, shortcut } from "./intent.js";
import { road } from "./navigation.js";

test("all employers have reachable shop rows and the starting café is across the street", () => {
  const shops = [];
  for (let avenue = 0; avenue <= 720; avenue += 120)
    for (let z = -2340; z < 360; z += 120)
      for (const offset of [-30, 0, 30])
        for (const side of [1, -1]) {
          const style = shopStyle(avenue, z + offset, side);
          shops.push({ x: avenue - side * 16, z: z + offset, style });
        }
  for (let i = 0; i < businesses.length; i++) {
    const n = nearestShop(shops, { x: 122, z: 60 }, i);
    assert.equal(n.style, i);
  }
  assert.equal(shopStyle(120, 60, 1), 0);
  assert.equal(shopStyle(120, 60, -1), 2);
});
test("job income, fines, and completed shifts persist without duplicate pay", () => {
  let store;
  const storage = { getItem: () => store, setItem: (k, v) => (store = v) };
  const ledger = economy(storage);
  ledger.accept(0);
  assert.equal(ledger.finish(1), false);
  assert.equal(ledger.finish(0), true);
  assert.equal(ledger.finish(0), false);
  assert.equal(ledger.state.cash, 185);
  assert.equal(ledger.ticket(), 25);
  assert.equal(economy(storage).state.cash, 160);
  assert.equal(economy(storage).state.shifts, 1);
  for (let i = 0; i < 9; i++) ledger.ticket();
  assert.equal(ledger.state.cash, 0);
});
test("patrol cars move with traffic and stop behind a stationary player", () => {
  const car = {
    vertical: true,
    dir: 1,
    lane: 5.95,
    s: 13,
    lo: 0,
    hi: 240,
    speed: 10,
    id: 4,
    police: true,
  };
  for (let i = 0; i < 100; i++)
    assert.ok(advanceTraffic([car], 0.05, i * 0.05, { x: 5.95, z: 43 }, null));
  assert.ok(car.s <= 37.91 && car.s > 35);
  const cars = fleet();
  assert.ok(cars.some((c) => c.police));
  for (let i = 0; i < 90; i++)
    advanceTraffic(cars, 0.1, i * 0.1, { x: 122, z: 60 }, null);
  assert.ok(cars.every((c) => road(c.x, c.z)));
  for (let i = 0; i < 160; i++)
    assert.ok(
      signal(i * 0.1, true) === "red" || signal(i * 0.1, false) === "red",
    );
});
test("Nova limits candidates and distinguishes answers from game requests", () => {
  assert.equal(shortcut("find me a job"), "open jobs");
  assert.equal(shortcut("work as a barista"), "work as barista");
  const tools = [
    "open maps",
    "go to pacific coffee",
    "work as barista",
    "make it rain",
    "stop",
  ];
  assert.deepEqual(shortlist("Take me somewhere for a latte", tools), [
    "go to pacific coffee",
  ]);
  assert.deepEqual(shortlist("What is my current job?", tools), []);
  assert.deepEqual(shortlist("I wish it was raining", tools), ["make it rain"]);
});
import { shopRoute } from "./life.js";
import { places } from "./navigation.js";
test("shop navigation stays on roads up to the curb", () => {
  for (const start of Object.values(places)) {
    for (const avenue of [0, 120, 480, 720]) {
      for (const z of [-2370, -180, -30, 60, 330]) {
        const plan = shopRoute(
          { ...start, yaw: 0 },
          { avenue, z, side: avenue === 0 ? -1 : 1, style: 0 },
        );
        for (const p of plan.path)
          assert.ok(road(p.x, p.z), JSON.stringify({ start, avenue, z, p }));
      }
    }
  }
});
