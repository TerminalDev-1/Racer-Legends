import test from "node:test";
import assert from "node:assert/strict";
import { WATER, EAST, WEST, afloat, bridges, landing, launch, obstacles, slipAt, slipHeight, slips, surface, wick } from "./river.js";
import { district, road, route, zone, places } from "./navigation.js";

test("every bridge joins a street on both banks", () => {
  assert.equal(bridges.length, 3);
  for (const { z, name } of bridges) {
    for (let x = -250; x <= 10; x += 2) for (const side of [-5, 0, 5]) assert.ok(road(x, z + side), name + " " + x);
    assert.ok(!road(-120, z + 9) && !road(-120, z + 60));
    assert.equal(zone({ x: -120, z, yaw: Math.PI / 2 }).name, name);
  }
  assert.equal(district(-480, -360), wick);
});
test("the GPS crosses the river on a bridge", () => {
  for (const [from, to] of [[{ x: 117.8, z: 60, yaw: 0 }, "Hampton Wick"], [{ x: -480, z: -360, yaw: 0 }, "Marina"], [{ ...places.Hounslow, yaw: 1.5 }, "Home Park"]]) {
    const way = route(from, to);
    for (let s = 0; s < way.length; s += 1) {
      const p = way.at(s);
      assert.ok(road(p.x, p.z), to + " " + JSON.stringify(p));
    }
    assert.ok(Math.hypot(way.goal.x - places[to].x, way.goal.z - places[to].z) < 0.01);
  }
});
test("driving at the railing goes through it, and along it does not", () => {
  const at = { x: -7.6, z: -500, yaw: Math.PI / 2 };
  const go = launch(at, 14);
  assert.deepEqual(go.normal, { x: -1, z: 0 });
  assert.equal(go.hit.x, EAST);
  assert.equal(launch(at, 2), null);
  assert.equal(launch({ ...at, yaw: 0 }, 30), null);
  assert.equal(launch({ ...at, yaw: -Math.PI / 2 }, 30), null);
  assert.ok(launch({ ...at, yaw: -Math.PI / 2 }, 8, true), "backwards counts too");
  assert.equal(launch({ x: 112, z: -500, yaw: Math.PI / 2 }, 30), null);
  // From the far bank, and over the side of a bridge.
  assert.equal(launch({ x: -232, z: 0, yaw: -Math.PI / 2 }, 14).normal.x, 1);
  const side = launch({ x: -100, z: -367, yaw: 0 }, 14);
  assert.equal(side.normal.z, -1);
  assert.ok(side.bridge);
});
test("boats keep to the water and can always get ashore", () => {
  assert.ok(afloat(-100, 0));
  assert.ok(!afloat(EAST, 0) && !afloat(WEST, 0) && !afloat(20, 0) && !afloat(-100, -5000));
  for (const o of obstacles) assert.ok(!afloat(o.x, o.z));
  for (const s of slips) {
    // Open water in front of every ramp, with nothing moored across it.
    for (let along = 18; along < 30; along += 1) assert.ok(afloat(s.x + s.out * along, s.z, 1.4), JSON.stringify(s));
    assert.ok(!slipAt(s.x, s.z).along);
    assert.ok(slipHeight(20) < WATER - 0.8 && slipHeight(0) === 0);
  }
  assert.equal(landing({ x: -20, z: -300 }).z, -282);
  // Under each bridge there is a way through.
  for (const b of bridges) assert.ok(afloat(-36, b.z) && afloat(-120, b.z));
});
test("the swell stays small and the same everywhere it is asked for", () => {
  for (let i = 0; i < 400; i++) {
    const s = surface(-i * 1.7, i * 3.1, i * 0.4, 1);
    assert.ok(Math.abs(s.y - WATER) < 0.4 && Math.hypot(s.sx, s.sz) < 0.5);
  }
});
