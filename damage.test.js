import test from "node:test";
import assert from "node:assert/strict";
import { contact, rebound, slide, velocity } from "./collisions.js";
import { Damage, bend } from "./damage.js";

const store = () => {
  const map = new Map();
  return { getItem: (k) => map.get(k) ?? null, setItem: (k, v) => map.set(k, v) };
};
test("contact finds the bumper that was hit and pushes the cars apart", () => {
  const me = { x: 0, z: 0, yaw: 0 };
  const ahead = contact(me, { x: 0.6, z: -4.86, yaw: Math.PI });
  assert.ok(ahead.normal.z > 0.99 && Math.abs(ahead.at.x - 0.3) < 0.01 && Math.abs(ahead.at.z + 2.43) < 0.01);
  const side = contact(me, { x: 2.2, z: 0.4, yaw: 0 });
  assert.ok(side.normal.x < -0.99 && Math.abs(side.at.x - 1.1) < 0.01);
});
test("a head-on stops both cars and an offset hit spins them", () => {
  const me = { x: 0, z: 0, yaw: 0 },
    them = { x: 0, z: -4.86, yaw: Math.PI };
  const hit = rebound(me, them, velocity(0, 15), velocity(Math.PI, 15), contact(me, them));
  assert.equal(Math.round(hit.closing), 30);
  assert.ok(hit.a.vz > 0 && hit.a.vz < 5 && hit.b.vz < 0 && Math.abs(hit.a.spin) < 0.01);
  const off = { ...them, x: 1.4 };
  const glance = rebound(me, off, velocity(0, 15), velocity(Math.PI, 15), contact(me, off));
  // Hit on the right front corner, the nose turns right.
  assert.ok(glance.a.spin < -0.5);
  const motion = { ...glance.a };
  let car = me;
  for (let i = 0; i < 90; i++) car = slide(car, motion, 1 / 30);
  assert.ok(motion.still && Math.hypot(car.x, car.z) < 4);
});
test("dents add up, survive a reload and are gone after a repair", () => {
  const storage = store(),
    damage = new Damage(storage);
  assert.equal(damage.condition, 100);
  assert.equal(damage.cost, 0);
  const front = { at: { x: 10, z: -2.43 }, normal: { x: 0, z: 1 } };
  damage.hit({ x: 10, z: 0, yaw: 0 }, front, 16);
  const once = damage.total;
  assert.ok(once > 0.3 && damage.front > 0.5 && damage.zones.tailLeft === 0);
  damage.hit({ x: 10, z: 0, yaw: 0 }, front, 16);
  assert.equal(damage.dents.length, 1);
  assert.ok(damage.total > once && damage.pace < 1);
  assert.deepEqual(new Damage(storage).dents, damage.dents);
  damage.repair();
  assert.equal(new Damage(storage).total, 0);
  for (let i = 0; i < 40; i++)
    damage.hit({ x: 0, z: 0, yaw: 0 }, { at: { x: Math.cos(i) * 1.1, z: Math.sin(i * 2) * 2.4 }, normal: { x: -1, z: 0 } }, 9);
  assert.ok(damage.dents.length <= 10 && damage.total < 1);
});
test("the condition shown is the state the car is in", () => {
  const me = { x: 0, z: 0, yaw: 0 },
    nose = { at: { x: 0, z: -2.43 }, normal: { x: 0, z: 1 } },
    after = (...hits) => {
      const damage = new Damage(store());
      for (const [touch, closing] of hits) damage.hit(me, touch, closing);
      return damage;
    };
  // A scratch leaves a car that is as good as new, a flattened front does not.
  assert.equal(after([nose, 2.6]).condition, 99);
  assert.ok(after([nose, 8]).condition > 75);
  assert.ok(after([nose, 25]).condition <= 20);
  const wing = after([{ at: { x: -1.1, z: -1.4 }, normal: { x: 1, z: 0 } }, 14]).zones;
  assert.ok(wing.leftAhead > 0.6 && wing.rightAhead < 0.05 && wing.rightBehind < 0.02 && wing.tailRight < 0.02);
  // However often it is hit, it never recovers by itself.
  const damage = new Damage(store());
  let last = 100;
  for (let i = 0; i < 40; i++) {
    damage.hit(me, { at: { x: i % 2 ? 1.1 : -1.1, z: ((i * 1.7) % 4.6) - 2.3 }, normal: { x: i % 2 ? -1 : 1, z: 0 } }, 3 + (i % 5));
    assert.ok(damage.condition <= last);
    last = damage.condition;
  }
  damage.repair();
  assert.equal(damage.condition, 100);
});
test("metal folds inwards at the hit and nowhere else", () => {
  const dents = [{ x: 0, z: -2.43, nx: 0, nz: 1, power: 0.8 }];
  const nose = bend({ x: 0, y: 0.6, z: -2.4 }, dents),
    tail = bend({ x: 0, y: 0.6, z: 2.2 }, dents);
  assert.ok(nose.z > -2.25 && nose.z < -1.7);
  assert.deepEqual(tail, { x: 0, y: 0.6, z: 2.2 });
});
