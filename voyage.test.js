import test from "node:test";
import assert from "node:assert/strict";
import { EAST, WATER, WEST, slips } from "./river.js";
import { Voyage, wet } from "./voyage.js";
import { Marine, RIFLE } from "./marine.js";
import { Gunfire } from "./gunfire.js";

const craft = { top: 26, go: 1, grip: 1 },
  idle = { move: 0, turn: 0 };
function dive(car, v) {
  const seen = [],
    sea = new Voyage((name) => seen.push(name));
  assert.ok(sea.dive(car, v));
  return { sea, seen };
}
test("straight into the railing always ends up as a boat", () => {
  for (const [x, z, yaw] of [[-5, -100, Math.PI / 2], [-6, 40, 1.2], [-5, -700, Math.PI / 2], [-5, -780, Math.PI / 2], [-5, 78, Math.PI / 2], [-100, -355, Math.PI]])
    for (const v of [5, 14, 60]) {
      const car = { x, z, yaw },
        { sea, seen } = dive(car, v);
      let lowest = 0;
      for (let t = 0; t < 12 && !sea.boat; t += 1 / 30) {
        sea.update(1 / 30, car, idle, craft);
        lowest = Math.min(lowest, sea.y);
      }
      assert.ok(sea.boat, [x, z, v].join());
      assert.ok(lowest < WATER - 3 && lowest > -9, "goes under, not through the bottom");
      assert.deepEqual(seen, ["glide", "rail", "splash", "unfold", "rise", "breach", "boat"]);
      assert.ok(wet(car.x, car.z), "floats freely at " + car.x + ", " + car.z);
    }
});
test("along the kerb, or slowly, nothing happens", () => {
  const sea = new Voyage();
  assert.equal(sea.dive({ x: -5, z: -100, yaw: 0 }, 20), false);
  assert.equal(sea.dive({ x: -5, z: -100, yaw: Math.PI / 2 }, 3), false);
  assert.equal(sea.dive({ x: 120, z: -100, yaw: Math.PI / 2 }, 30), false);
});
test("the film can be skipped at any moment", () => {
  for (const wait of [0.05, 1, 2, 4, 6]) {
    const car = { x: -5, z: -100, yaw: Math.PI / 2 },
      { sea, seen } = dive(car, 15);
    for (let t = 0; t < wait; t += 1 / 30) sea.update(1 / 30, car, idle, craft);
    sea.skip(car);
    assert.ok(sea.boat && wet(car.x, car.z));
    assert.equal(seen.filter((n) => n === "rail").length, 1);
  }
});
test("a boat accelerates to its top speed, turns, and stays on the river", () => {
  const sea = new Voyage(),
    car = { x: -100, z: 200, yaw: 0 };
  sea.settle();
  for (let t = 0; t < 12; t += 1 / 30) sea.update(1 / 30, car, { move: 1, turn: 0 }, craft);
  assert.ok(sea.speed > 22 && sea.speed <= 26.5, "" + sea.speed);
  const was = car.yaw;
  for (let t = 0; t < 1; t += 1 / 30) sea.update(1 / 30, car, { move: 1, turn: 1 }, craft);
  assert.ok(car.yaw > was + 0.3);
  // Two minutes of wild steering never leaves the water.
  for (let t = 0; t < 120; t += 1 / 30) {
    sea.update(1 / 30, car, { move: 1, turn: Math.sign(Math.sin(t * 0.7)) }, craft);
    if (!sea.boat) return assert.ok(slips.some((s) => Math.abs(s.z - car.z) < 5));
    assert.ok(car.x < EAST && car.x > WEST, "x " + car.x);
    assert.ok(Math.abs(sea.y - WATER) < 1.2, "y " + sea.y);
  }
});
test("a slipway turns it back into a car, and a car into a boat", () => {
  const [slip] = slips,
    seen = [],
    sea = new Voyage((name) => seen.push(name)),
    car = { x: slip.x - 60, z: slip.z, yaw: -Math.PI / 2 };
  sea.settle();
  for (let t = 0; t < 30 && sea.boat; t += 1 / 30) sea.update(1 / 30, car, { move: 1, turn: 0 }, craft);
  assert.equal(seen.at(-1), "land");
  assert.ok(car.x > slip.x - 15 && car.x < slip.x);
  for (let t = 0; t < 2; t += 1 / 30) {
    car.x += 0.3;
    sea.update(1 / 30, car, idle, craft);
  }
  assert.equal(sea.k, 0);
  assert.ok(Math.abs(sea.y) < 0.01);
  sea.float({ ...car, yaw: Math.PI / 2 }, 5);
  assert.ok(sea.boat);
});
test("police boats always come, catch whoever stops and lose whoever outruns them", () => {
  const run = (move) => {
    const seen = [],
      police = new Marine((name) => seen.push(name)),
      sea = new Voyage(),
      car = { x: -100, z: 600, yaw: 0 };
    sea.settle();
    police.call(2);
    for (let t = 0; t < 200 && !seen.includes("bust") && !seen.includes("lost"); t += 1 / 30) {
      // Keep to the middle, between the bridge piers.
      const lane = -103.6 + 42 * 0.5;
      sea.update(1 / 30, car, { move, turn: move ? Math.max(-1, Math.min(1, (car.x - lane) * 0.05 - car.yaw * 2)) : 0 }, craft);
      const push = police.update(1 / 30, { ...car, v: sea.v }, craft.top);
      if (push) {
        sea.v.x += push.x;
        sea.v.z += push.z;
      }
    }
    return seen.filter((n) => n !== "bump");
  };
  assert.deepEqual(run(0), ["called", "chase", "bust"]);
  assert.deepEqual(run(1), ["called", "chase", "fire", "lost"]);
});
test("under fire at sea, weaving dodges sloppy shots that hit a straight run", () => {
  const flight = (weave) => {
    const seen = [],
      police = new Marine((name) => seen.push(name)),
      sea = new Voyage(),
      guns = new Gunfire(),
      car = { x: -82, z: 800, yaw: 0 };
    sea.settle();
    police.call(2);
    const dt = 1 / 30;
    for (let t = 0; t < 200 && !seen.includes("bust") && !seen.includes("lost"); t += dt) {
      // Between two bridge piers, swerving as long as they are in range.
      const way = weave && police.range && police.range < 50 ? (Math.floor(t / 1.5) % 2 ? 0.45 : -0.45) : 0,
        turn = Math.max(-1, Math.min(1, ((car.x + 82) * 0.02 + way - car.yaw) * 4));
      sea.update(dt, car, { move: 1, turn }, { ...craft, top: craft.top * (police.hull ? 1 : 0.06) });
      const me = { ...car, v: sea.v },
        push = police.update(dt, me, craft.top);
      if (push) {
        sea.v.x += push.x;
        sea.v.z += push.z;
      }
      const target = { x: car.x, y: 0, z: car.z, vx: sea.v.x, vz: sea.v.z, r: 1.7, team: "player", hit: ({ power }) => police.struck(power) };
      for (const b of police.shooters(me)) guns.aim(b.id, { x: b.x, y: 1, z: b.z }, target, RIFLE, dt);
      guns.update(dt, [target]);
    }
    return [seen.at(-1), police.hull, car];
  };
  const straight = flight(false),
    weaving = flight(true);
  assert.ok(straight[1] < weaving[1], JSON.stringify([straight, weaving]));
  assert.equal(weaving[0], "lost", JSON.stringify([straight, weaving]));
});
