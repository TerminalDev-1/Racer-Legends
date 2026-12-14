import test from "node:test";
import assert from "node:assert/strict";
import { bend, clearway, guard, settle } from "./clearway.js";
import { clearance } from "./collisions.js";
import { road } from "./navigation.js";
import { Walker } from "./explore.js";
import { advanceTraffic, fleet } from "./traffic.js";

const dt = 1 / 60;
// Drives flat out for a while with `wheel(t)` as the player's hands.
function drive(seconds, start, wheel, { cars = [], solid = [], kmh = 130 } = {}) {
  const me = { ...start },
    seen = { off: 0, hit: 0, closest: 9, far: 0 };
  let steer = 0,
    v = kmh * 0.6;
  for (let t = 0; t < seconds; t += dt) {
    settle(cars);
    const lead = { ...me, speed: v / 3.6, curve: steer * bend(v), reach: 42 + v * 0.5 };
    advanceTraffic(cars, dt, t, me, null, [null, lead]);
    clearway(cars, lead, dt);
    for (const c of cars) if (Math.hypot(c.x - me.x, c.z - me.z) < 9) seen.closest = Math.min(seen.closest, clearance(c, me));
    steer += (wheel(t) - steer) * (1 - Math.exp(-9 * dt));
    v = Math.min(kmh, v + 18 * dt);
    const safe = guard(me, v, steer, { drivable: road, solid, soft: cars });
    steer = safe.steer;
    v = Math.max(safe.kmh, v - 60 * dt);
    const step = (v / 3.6) * dt;
    me.yaw += steer * bend(v) * step;
    const to = { x: me.x - Math.sin(me.yaw) * step, z: me.z - Math.cos(me.yaw) * step, yaw: me.yaw };
    // Bumpers hold as well. What counts is how fast they meet.
    if (solid.some((o) => clearance(to, o) < 0)) seen.hit = Math.max(seen.hit, v);
    else if (!road(to.x, to.z)) {
      // The kerb holds, and pushes back a little.
      seen.off++;
      for (const [x, z] of [[0.02, 0], [-0.02, 0], [0, 0.02], [0, -0.02]]) if (road(me.x + x * 20, me.z + z * 20)) Object.assign(me, { x: me.x + x, z: me.z + z });
    } else Object.assign(me, to);
    seen.far += step;
  }
  return { ...seen, me, v };
}
test("in a pursuit the car keeps going and off the kerb, whatever the player does", () => {
  const hands = [() => 0, () => 1, () => -1, (t) => Math.sign(Math.sin(t * 2.3)), (t) => [0, 1, 0, -1, 0, 0, 1, -1][Math.floor(t / 0.9) % 8]];
  for (const wheel of hands)
    for (const yaw of [0, Math.PI, Math.PI / 2]) {
      const run = drive(25, { x: 122, z: yaw === Math.PI / 2 ? 2 : -60, yaw }, wheel);
      assert.ok(run.off < 6, "at the edge " + run.off);
      assert.ok(run.far > 90, "only got " + run.far);
    }
});
test("it goes around what cannot move, and stops when there is no way past", () => {
  const start = { x: 122, z: -60, yaw: 0 };
  const parked = drive(5, start, () => 0, { solid: [{ x: 122.3, z: -160, yaw: 0.2 }] });
  assert.equal(parked.hit, 0);
  assert.ok(parked.me.z < -175, "never got past");
  const wall = [-6, -3, 0, 3, 6].map((x) => ({ x: 120 + x, z: -160, yaw: 0 }));
  const shut = drive(8, start, () => 0, { solid: wall });
  assert.ok(shut.hit < 14, "drove into it at " + shut.hit);
  assert.ok(shut.me.z > -158);
});
test("steering that is fine is left alone", () => {
  const car = { x: 122, z: -60, yaw: 0 };
  assert.deepEqual(guard(car, 80, 0, { drivable: road }), { steer: 0, kmh: 80 });
});
test("everybody gets out of the way, also when the police car swerves at them", () => {
  for (const wheel of [() => 0, (t) => 0.5 * Math.sign(Math.sin(t * 1.4))])
    for (const x of [114.8, 117.8, 122.2, 125.2]) {
      const run = drive(14, { x, z: 260, yaw: 0 }, wheel, { cars: fleet() });
      assert.ok(run.closest > -0.02, "touched by " + run.closest);
      assert.ok(run.far > 250);
    }
});
test("cars go back to their lane once it has passed", () => {
  const c = fleet().find((f) => f.vertical && !f.police),
    cars = [c];
  c.shy = { x: 2, z: 0 };
  for (let t = 0; t < 8; t += dt) {
    settle(cars);
    advanceTraffic(cars, dt, 0.1, { x: 900, z: 900 }, null);
    clearway(cars, null, dt);
  }
  assert.equal(c.shy, null);
  assert.equal(c.x, c.lane);
});
test("an officer after somebody runs at nine metres a second", () => {
  const w = new Walker(0, 0, 0);
  w.start({ manual: true, sprint: true });
  w.dash = true;
  for (let i = 0; i < 60; i++) w.update(1 / 60, () => true);
  assert.ok(w.z < -8.8 && w.z > -9.2);
});
