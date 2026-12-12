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
