import test from "node:test";
import assert from "node:assert/strict";
import { Gunfire } from "./gunfire.js";

const gun = { range: 48, burst: 3, every: 0.16, pause: 1.3, spread: 0.035, team: "police", power: 2 };
// Twenty seconds under fire from a boat that keeps its distance.
function under(path, gap = 30) {
  let hits = 0,
    shots = 0;
  const g = new Gunfire((name) => name === "shot" && shots++),
    me = { x: 0, y: 0, z: 0, r: 1.5, team: "player", hit: () => hits++ };
  for (let t = 0; t < 20; t += 1 / 30) {
    const { x, z } = path(t),
      n = path(t + 1 / 30);
    Object.assign(me, { x, z, vx: (n.x - x) * 30, vz: (n.z - z) * 30 });
    g.aim(1, { x: x + gap * 0.6, y: 1, z: z + gap * 0.8 }, me, gun, 1 / 30);
    g.update(1 / 30, [me]);
  }
  return { hits, shots };
}
test("weaving dodges what going straight does not, the same way every time", () => {
  const straight = under((t) => ({ x: 0, z: -22 * t })),
    weaving = under((t) => ({ x: 9 * Math.sin(t * 2.1), z: -22 * t }));
  assert.ok(straight.shots > 20);
  assert.ok(straight.hits >= straight.shots / 3, JSON.stringify(straight));
  assert.ok(weaving.hits < straight.hits * 0.6, JSON.stringify([straight, weaving]));
  assert.deepEqual(under((t) => ({ x: 0, z: -22 * t })), straight);
});
test("nobody shoots from out of range, and walls stop bullets", () => {
  assert.equal(under((t) => ({ x: 0, z: -t }), 49).shots, 0);
  let wall = 0,
    hits = 0;
  const g = new Gunfire((name) => name === "wall" && wall++);
  for (let i = 0; i < 90; i++) {
    const me = { x: 0, z: 0, y: 0, vx: 0, vz: 0, r: 1, team: "player", hit: () => hits++ };
    g.aim(1, { x: 20, y: 1, z: 0 }, me, gun, 1 / 30);
    g.update(1 / 30, [me], (x) => Math.abs(x - 10) < 1);
  }
  assert.ok(wall > 2 && !hits);
});
