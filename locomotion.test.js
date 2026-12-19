import test from "node:test";
import assert from "node:assert/strict";
import * as T from "three";
import { locomote, THIGH, SHIN, SOLE } from "./locomotion.js";
import { Walker, JUMP, GRAVITY } from "./explore.js";

// The joints of one person, as pedestrian.js and crowd.js build them.
function rig() {
  const joint = (parent, x, y, z) => {
    const o = new T.Object3D();
    o.position.set(x, y, z);
    parent?.add(o);
    return o;
  };
  const root = joint(null, 0, 0, 0),
    hip = joint(root, 0, 0.955, 0),
    body = joint(hip, 0, 0.025, 0),
    head = joint(body, 0, 0.528, -0.018),
    limbs = [-1, 1].map((s) => {
      const thigh = joint(hip, s * 0.094, 0, 0),
        shin = joint(thigh, 0, -THIGH, 0),
        foot = joint(shin, 0, -SHIN, 0),
        arm = joint(body, s * 0.18, 0.42, 0);
      return { s, thigh, shin, foot, arm, forearm: joint(arm, 0, -0.292, 0) };
    });
  return { root, hip, body, head, limbs };
}
// The lowest point of each sole: heel or ball of the foot.
const point = new T.Vector3();
function soles(r) {
  r.root.updateMatrixWorld(true);
  return r.limbs.map(({ foot }) =>
    Math.min(foot.localToWorld(point.set(0, -SOLE, 0.05)).y, foot.localToWorld(point.set(0, -SOLE, -0.15)).y),
  );
}
const pose = (r, options) => {
  r.hip.position.y = locomote(r, options);
  return soles(r);
};

for (const [name, pace] of [["walk", 0], ["run", 1], ["sprint", 2]])
  test(`a ${name} never puts a foot through the pavement`, () => {
    const r = rig();
    for (let cycle = 0; cycle < 4; cycle += 1 / 64) {
      const low = Math.min(...pose(r, { cycle, pace }));
      assert.ok(low > -0.015, `${name} at ${cycle.toFixed(3)}: a sole is ${(-low * 100).toFixed(1)} cm under the ground`);
    }
  });

test("walking always has a foot on the ground", () => {
  const r = rig();
  for (let cycle = 0; cycle < 2; cycle += 1 / 64) {
    const low = Math.min(...pose(r, { cycle, pace: 0 }));
    assert.ok(low < 0.02, `at ${cycle.toFixed(3)} both feet are ${(low * 100).toFixed(1)} cm up`);
  }
});

test("runners leave the ground between steps, walkers do not", () => {
  const r = rig(),
    air = (pace) => {
      let most = 0;
      for (let cycle = 0; cycle < 2; cycle += 1 / 64) most = Math.max(most, Math.min(...pose(r, { cycle, pace })));
      return most;
    };
  assert.ok(air(1) > 0.025, "a run has a moment with both feet off the ground");
  assert.ok(air(2) > air(1) * 0.9, "a sprint flies at least as far");
  assert.ok(air(0) < 0.02);
});

test("the body rises and falls smoothly", () => {
  const r = rig();
  for (const pace of [0, 0.5, 1, 1.5, 2]) {
    let last = null;
    for (let cycle = 0; cycle < 4; cycle += 1 / 96) {
      const height = locomote(r, { cycle, pace });
      assert.ok(Number.isFinite(height));
      if (last !== null) assert.ok(Math.abs(height - last) < 0.02, `pace ${pace}: the hip jumps ${((height - last) * 100).toFixed(1)} cm`);
      last = height;
    }
  }
});

test("standing still is standing up straight", () => {
  const r = rig();
  for (let time = 0; time < 20; time += 0.7) {
    const feet = pose(r, { go: 0, time });
    for (const y of feet) assert.ok(Math.abs(y) < 0.012, `a foot is ${(y * 100).toFixed(1)} cm off the ground`);
    assert.ok(r.hip.position.y > 0.93);
  }
});

test("a jump goes about half a metre up and comes back down", () => {
  const w = new Walker(0, 0, 0);
  assert.equal(w.jump(), true);
  assert.equal(w.jump(), false, "no second jump in the air");
  let top = 0,
    time = 0,
    landed = false;
  while (time < 2 && !landed) {
    landed = w.fall(1 / 60) === "Landed";
    top = Math.max(top, w.air);
    time += 1 / 60;
  }
  assert.ok(landed);
  assert.ok(Math.abs(top - (JUMP * JUMP) / (2 * GRAVITY)) < 0.03, `peak ${top.toFixed(2)} m`);
  assert.ok(time > 0.5 && time < 0.7, `in the air for ${time.toFixed(2)} s`);
  assert.equal(w.air, 0);
  assert.equal(w.land, 1, "the knees take the landing");
  assert.equal(w.jump(), false, "not straight back up off a landing");
  for (let i = 0; i < 30; i++) w.fall(1 / 60);
  assert.equal(w.land, 0);
  assert.equal(w.jump(), true);
});
