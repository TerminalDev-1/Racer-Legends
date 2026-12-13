import test from "node:test";
import assert from "node:assert/strict";
import { Dash, doorways, shelterFromCar, shelterOnFoot } from "./shelter.js";
import { advanceTraffic, fleet, knock } from "./traffic.js";
import { Patrol } from "./patrol.js";
import { economy } from "./career.js";
import { grids, block, road, snap } from "./navigation.js";
import { lapPoint } from "./crowd.js";
import { Twister, stages } from "./tornado.js";

// The same rows of street doors that the city builds.
const shops = [];
for (const { west, east, north, south } of grids)
  for (let x = west + 60; x < east; x += block)
    for (let z = north + 60; z < south; z += block)
      for (const side of [-1, 1]) for (const j of [-30, 0, 30]) shops.push({ avenue: x + side * 60, x: x + side * 43.5, z: z + j, side });
const doors = doorways(shops);
const beside = { x: 122, z: 60 };

test("everybody on the pavement can reach a door before the tornado lands", () => {
  for (let s = 0; s < 368; s += 3) {
    const p = lapPoint(s),
      from = { x: 180 + p.x, z: 60 + p.z };
    const dash = new Dash(shelterOnFoot(doors, from, 180, 60), 4.6);
    assert.ok(dash.door, "a door from " + JSON.stringify(from));
    // Nobody cuts through a building: they stay out on the pavement.
    for (let d = 0; d < dash.length - 4; d += 0.5) {
      const at = dash.spot(d);
      assert.ok(Math.max(Math.abs(at.x - 180), Math.abs(at.z - 60)) > 45, JSON.stringify(at));
    }
    for (let t = stages.alarm + 2.6; t < stages.touchdown + 1; t += 0.1) dash.flee(0.1);
    assert.ok(dash.hidden);
    while (!dash.home(0.1));
    assert.ok(Math.hypot(dash.spot(dash.s).x - from.x, dash.spot(dash.s).z - from.z) < 0.01);
  }
});
test("the alarm starts when the funnel comes down and ends with the tornado", () => {
  const t = new Twister();
  assert.equal(t.alarm, false);
  t.start({ x: 0, z: 0, yaw: 0 });
  assert.equal(t.alarm, false);
  for (let i = 0; i < 40; i++) t.update(0.1, true);
  assert.equal(t.alarm, true);
  for (let i = 0; i < 1000; i++) t.update(0.1, true);
  assert.equal(t.alarm, false);
});
test("drivers leave every car outside a junction, hide, come back and drive on", () => {
  const cars = fleet();
  let time = 0;
  const run = (seconds, alarm) => {
    for (let t = 0; t < seconds; t += 1 / 20) advanceTraffic(cars, 1 / 20, (time += 1 / 20), beside, null, alarm, doors);
  };
  run(10, false);
  // One of them has already been in an accident.
  const wreck = cars.find((c) => !c.police && !c.edge);
  knock(wreck, { vx: 2, vz: 1, spin: 1 });
  run(25, true);
  const town = cars.filter((c) => !c.police && !c.edge);
  for (const c of town) {
    assert.ok(c.left, "still driving");
    assert.equal(c.speed, 0);
    assert.ok(c.left.dash && c.left.open === 1);
    assert.ok(road(c.x, c.z));
    if (c !== wreck) assert.ok(Math.abs(c.s - snap(c.s)) > 10, "in a junction");
  }
  const away = town.filter((c) => c.left.dash.door);
  assert.ok(away.length > town.length * 0.95);
  assert.ok(away.filter((c) => c.left.dash.hidden).length > away.length * 0.9);
  run(130, false);
  for (const c of cars) {
    assert.ok(!c.left, "never came back");
    assert.ok(road(c.x, c.z));
    if (!c.edge && !c.stray) assert.ok(Math.abs((c.vertical ? c.x : c.z) - c.lane) < 0.01, "not back in lane");
  }
  assert.ok(cars.filter((c) => c.speed > 3).length > cars.length / 3);
});
test("a driver's way to the door never crosses the car they left", () => {
  for (const c of fleet()) {
    advanceTraffic([c], 0.01, 0, beside, null);
    const dash = new Dash(shelterFromCar(doors, c));
    for (let s = 0; s < dash.length; s += 0.2) {
      const p = dash.spot(s),
        dx = p.x - c.x,
        dz = p.z - c.z,
        right = dx * Math.cos(c.yaw) - dz * Math.sin(c.yaw),
        back = dx * Math.sin(c.yaw) + dz * Math.cos(c.yaw);
      assert.ok(Math.abs(right) > 1 || Math.abs(back) > 2.4, "through the car");
    }
  }
});
test("nobody is stopped or fined for speeding while a tornado is about", () => {
  const ledger = economy(),
    patrol = new Patrol(ledger, { limit: () => 30, speedChecks: true });
  const car = { x: 122, z: 340, yaw: 0 };
  const drive = (seconds, mph) => {
    for (let t = 0; t < seconds; t += 1 / 30) {
      car.z -= (mph * 0.447) / 30;
      patrol.update(1 / 30, car, mph, null, false);
    }
  };
  patrol.lenient = true;
  drive(30, 120);
  assert.equal(ledger.state.tickets, 0);
  assert.equal(patrol.unit, null);
  // It has gone, so the limit counts again.
  patrol.lenient = false;
  drive(6, 120);
  assert.ok(ledger.state.tickets > 0);
  assert.ok(patrol.unit);
  // A stop for speeding is dropped as soon as the next one comes.
  patrol.lenient = true;
  drive(0.1, 120);
  assert.equal(patrol.unit, null);
  assert.match(patrol.message, /let you go/);
});
test("a tornado does not excuse a robbery or a crash", () => {
  const patrol = new Patrol(economy(), { limit: () => 30 });
  const car = { x: 122, z: 340, yaw: 0 };
  patrol.update(1 / 30, car, 0, null, false);
  patrol.start("Speeding");
  patrol.wreck = { x: 122, z: 340 };
  patrol.lenient = true;
  patrol.update(1 / 30, car, 0, null, false);
  assert.ok(patrol.unit);
});
