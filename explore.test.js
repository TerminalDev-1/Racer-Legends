import { test } from "node:test";
import assert from "node:assert/strict";
import { Walker, STEP } from "./explore.js";
import { command } from "./commands.js";
test("exact walking distances at different render rates", () => {
  for (const dt of [1 / 120, 1 / 30, 0.1]) {
    const w = new Walker(0, 0, 0);
    w.start(command("move two steps"));
    for (let i = 0; i < 500; i++) w.update(dt, () => true);
    assert.equal(w.steps, 2);
    assert.ok(Math.abs(w.z + 2 * STEP) < 1e-8);
    assert.equal(w.remaining, 0);
  }
});
test("directions and blocking", () => {
  const w = new Walker(0, 0, 0);
  w.start(command("take five steps back"));
  for (let i = 0; i < 60; i++) w.update(0.1, () => true);
  assert.equal(w.steps, 5);
  assert.ok(Math.abs(w.z - 5 * STEP) < 1e-8);
  w.start(command("move left three steps"));
  for (let i = 0; i < 60; i++) w.update(0.1, (x) => x > -1);
  assert.ok(w.x >= -1);
  assert.equal(w.remaining, 0);
  assert.equal(w.steps, 6);
});
test("exploration commands do not fire on incomplete speech", () => {
  for (const [phrase, mode] of Object.entries({
    "get out": "Exit",
    "move two steps": "Steps",
    "get in": "Enter",
    "first person": "First",
    "look at the car": "Car",
    "look at the sea": "Sea",
    "turn around": "Around",
    night: "Night",
    "headlights on": "Lights",
    walk: "Walk",
    run: "Run",
    help: "Help",
  })) {
    assert.equal(command(phrase, false), undefined);
    assert.equal(command(phrase).mode, mode);
  }
  assert.equal(command("turn right forty five degrees").degrees, 45);
  assert.equal(command("move zero steps"), undefined);
});
test("stop cancels continuous walking", () => {
  const w = new Walker(0, 0, 0);
  w.start(command("walk"));
  w.update(0.1, () => true);
  w.stop();
  const z = w.z;
  w.update(0.1, () => true);
  assert.equal(w.z, z);
});
import { MovementKeys } from "./movement.js";

test("taps between frames are sampled once; clearing discards all input", () => {
  const k = new MovementKeys();
  k.press("ArrowUp");
  k.release("ArrowUp");
  k.press("ArrowLeft");
  k.release("ArrowLeft");
  assert.deepEqual(k.sample(), { move: 1, turn: 1, pressed: true });
  assert.deepEqual(k.sample(), { move: 0, turn: 0, pressed: false });
  k.press("KeyW");
  k.press("ShiftRight");
  k.clear();
  assert.ok(!k.sprint && !k.moving);
});

test("opposite arrows take priority until released, aliases stay held", () => {
  const k = new MovementKeys();
  k.press("KeyW");
  k.press("ArrowUp");
  k.press("KeyD");
  k.sample();
  k.press("ArrowDown");
  k.press("ArrowLeft");
  assert.deepEqual(k.sample(), { move: -1, turn: 1, pressed: true });
  k.release("ArrowDown");
  k.release("ArrowLeft");
  k.release("ArrowUp");
  assert.deepEqual(k.sample(), { move: 1, turn: -1, pressed: false });
});

test("walking covers three metres a second; releasing Shift restores walking", () => {
  for (const fps of [10, 30, 60, 144]) {
    const w = new Walker(0, 0, 0);
    w.start({ manual: true, sprint: true });
    assert.equal(w.jog, false);
    w.sprint = w.run = false;
    for (let i = 0; i < fps; i++) w.update(1 / fps, () => true);
    assert.ok(Math.abs(w.z + 3) < 1e-8);
    w.steer(0);
    assert.equal(w.remaining, 0);
  }
});

test("holding forward slides along a wall and turns away without pressing again", () => {
  const w = new Walker(0, 0, 0);
  const free = (x, z) => z >= 0;
  w.start({ manual: true });
  w.update(0.1, free);
  assert.equal(w.remaining, 0);
  w.yaw = Math.PI / 4;
  w.steer(1);
  w.update(0.1, free);
  assert.ok(w.x < -0.2 && w.z === 0);
  w.yaw = Math.PI;
  w.steer(1);
  w.update(0.1, free);
  assert.ok(w.z > 0.29);
});

test("a long frame cannot carry a sprint through a narrow obstacle", () => {
  const w = new Walker(0, 0, 0);
  w.start({ manual: true, sprint: true });
  w.update(0.18, (x, z) => z > -0.3 || z < -0.55);
  assert.ok(w.z > -0.3);
});

test("releasing movement keys leaves a spoken step count intact", () => {
  const w = new Walker(0, 0, 0);
  w.start({ count: 4, sprint: true });
  w.steer(0);
  for (let i = 0; i < 10; i++) w.update(0.1, () => true);
  assert.equal(w.steps, 4);
  assert.ok(Math.abs(w.z + 4 * STEP) < 1e-8);
});
