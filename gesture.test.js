import test from "node:test";
import assert from "node:assert/strict";
import { Driver, measure, RightHand } from "./gesture.js";
function sequence(steps) {
  const d = new Driver();
  let now = 0;
  return steps.map(([pose, size]) => {
    for (let frame = 0; frame < 5; frame++)
      d.sample({ pose, size }, (now += 50));
    return d.action;
  });
}
test("normal push and open withdrawal", () => {
  assert.deepEqual(
    sequence([
      ["open", 1],
      ["open", 1.13],
      ["open", 1.22],
      ["open", 1.07],
    ]),
    ["Coast", "Drive", "Drive", "Brake"],
  );
});
test("fist thrust boosts, opening overrides motion", () => {
  assert.deepEqual(
    sequence([
      ["fist", 1],
      ["fist", 1.3],
      ["open", 1.5],
      ["open", 1.5],
    ]),
    ["Drive", "Boost", "Brake", "Brake"],
  );
});
test("slow fist push drives and stays on the throttle", () => {
  assert.deepEqual(
    sequence([
      ["fist", 1],
      ["fist", 1.13],
      ["fist", 1.12],
    ]),
    ["Drive", "Drive", "Drive"],
  );
});
test("tracking loss recalibrates", () => {
  const d = new Driver();
  d.sample({ pose: "open", size: 1 }, 0);
  assert.equal(d.sample({ pose: "fist", size: 1.3 }, 600), "Coast");
  assert.equal(d.sample({ pose: "fist", size: 1.3 }, 650), "Drive");
});
test("palm scale is stable when opening fingers", () => {
  let p = Array.from({ length: 21 }, () => ({ x: 0, y: 1 }));
  p[0].y = 0;
  const closed = measure(p, 1);
  for (const i of [8, 12, 16, 20]) p[i].y = 2;
  const open = measure(p, 1);
  assert.equal(closed.pose, "fist");
  assert.equal(open.pose, "open");
  assert.equal(open.size, closed.size);
});

test("closing in place drives even if palm size shrinks", () => {
  assert.deepEqual(
    sequence([
      ["open", 1],
      ["fist", 0.91],
      ["fist", 0.91],
    ]),
    ["Coast", "Drive", "Drive"],
  );
});
test("withdrawal stops boost and holding a withdrawn fist keeps braking", () => {
  assert.deepEqual(
    sequence([
      ["fist", 1],
      ["fist", 1.32],
      ["fist", 1.21],
      ["fist", 1.19],
      ["fist", 1.2],
    ]),
    ["Drive", "Boost", "Boost", "Brake", "Brake"],
  );
});
test("slow open pullback brakes even above the initial hand size", () => {
  const d = new Driver();
  for (let t = -300; t <= 0; t += 50) d.sample({ pose: "open", size: 1 }, t);
  for (let t = 25; t <= 100; t += 25) d.sample({ pose: "open", size: 1.4 }, t);
  for (let i = 1; i <= 12; i++)
    d.sample({ pose: "open", size: 1.4 - i * 0.013 }, 100 + i * 100);
  assert.equal(d.action, "Brake");
  d.sample({ pose: "open", size: 1.46 }, 1350);
  assert.equal(d.sample({ pose: "open", size: 1.46 }, 1400), "Drive");
});
test("opening brakes through uncertain frames and a fresh fist restarts", () => {
  assert.deepEqual(
    sequence([
      ["fist", 1],
      ["relaxed", 1.05],
      ["open", 1.09],
      ["fist", 1],
      ["fist", 1],
    ]),
    ["Drive", "Drive", "Brake", "Drive", "Drive"],
  );
});
test("one finger misread still counts as a fist", () => {
  const points = Array.from({ length: 21 }, () => ({ x: 0, y: 1, z: 0 }));
  points[0].y = 0;
  points[8].y = 2;
  assert.equal(measure(points, 1, points).pose, "fist");
});
test("opening in stages cannot trigger a new push from palm expansion", () => {
  assert.deepEqual(
    sequence([
      ["fist", 1],
      ["relaxed", 1.01],
      ["open", 1.2],
      ["open", 1.21],
    ]),
    ["Drive", "Drive", "Brake", "Brake"],
  );
});

test("steady fist tolerates isolated open labels, partial curls and depth spikes", () => {
  const d = new Driver();
  for (let i = 0; i < 300; i++) {
    const pose = i % 17 === 6 ? "open" : i % 5 === 4 ? "relaxed" : "fist";
    const size =
      i % 31 === 8 ? 1.29 : i % 31 === 20 ? 0.78 : 1 + 0.035 * Math.sin(i);
    const action = d.sample({ pose, size }, i * 50);
    if (i > 1) assert.equal(action, "Drive", String(i));
  }
});
test("pulling back cancels boost, survives occlusion and stays braked until a push", () => {
  const d = new Driver();
  let time = 0;
  function hold(size, pose = "fist") {
    for (let i = 0; i < 5; i++) d.sample({ pose, size }, (time += 50));
    return d.action;
  }
  assert.equal(hold(1), "Drive");
  assert.equal(hold(1.4), "Boost");
  assert.equal(hold(1.22), "Brake");
  assert.equal(d.output(time + 300), "Coast");
  time += 500;
  assert.equal(hold(1.16), "Brake");
  assert.equal(hold(1.17, "relaxed"), "Brake");
  assert.equal(hold(1.18), "Brake");
  assert.equal(hold(1.4), "Drive");
});
test("hand label flips preserve nearby right hand only briefly", () => {
  const tracker = new RightHand();
  const result = (x, name) => ({
    landmarks: [Array(21).fill({ x, y: 0.5 })],
    handedness: [[{ categoryName: name }]],
  });
  assert.equal(tracker.select(result(0.3, "Left"), 0), -1);
  assert.equal(tracker.select(result(0.7, "Right"), 50), 0);
  assert.equal(tracker.select(result(0.71, "Left"), 150), 0);
  assert.equal(tracker.select(result(0.2, "Left"), 200), -1);
  assert.equal(tracker.select(result(0.72, "Left"), 950), -1);
});
test("tilting palm without changing distance preserves size", () => {
  const palm = (a) =>
    Array.from({ length: 21 }, (_, i) => ({
      x: i * 0.01,
      y: i * 0.02 * Math.cos(a),
      z: i * 0.02 * Math.sin(a),
    }));
  assert.ok(
    Math.abs(measure(palm(0), 1).size - measure(palm(1), 1).size) < 1e-6,
  );
});
test("a folding palm settles without latching the brakes", () => {
  const d = new Driver();
  const sizes = [1, 1, 0.99, 0.94, 0.87, 0.85, 0.85, 0.85];
  sizes.forEach((size, i) => d.sample({ pose: "fist", size }, i * 50));
  assert.equal(d.action, "Drive");
});
test("closing during a fast push still boosts", () => {
  const d = new Driver();
  for (let i = 0; i < 6; i++) d.sample({ pose: "open", size: 1 }, i * 50);
  for (let i = 0; i < 5; i++)
    d.sample({ pose: "fist", size: 1.35 }, 300 + i * 50);
  assert.equal(d.action, "Boost");
});
