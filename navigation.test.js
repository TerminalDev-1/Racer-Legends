import { test } from "node:test";
import assert from "node:assert/strict";
import { autopilot, route, places, road, distance } from "./navigation.js";
import { command, stepVoice, KM } from "./commands.js";
import { Walker, STEP } from "./explore.js";

test("spoken targets wait for the complete instruction and hold exact mph", () => {
  for (const partial of [
    "accelerate",
    "accelerate to one",
    "drive",
    "open g p s and drive",
  ])
    assert.equal(command(partial, false), undefined);
  for (const [phrase, mph] of [
    ["accelerate to one hundred and sixty miles per hour", 160],
    ["accelerate to 70", 70],
    ["accelerate to seventy", 70],
    ["drive at ninety", 90],
    ["speed up to 105 mph", 105],
  ]) {
    const order = command(phrase);
    assert.equal(order.mph, mph);
    let speed = 0;
    for (let i = 0; i < 500; i++) speed = stepVoice(speed, order, 0.1).speed;
    assert.equal(speed, mph * KM);
  }
});
test("walk each requested number of steps", () => {
  for (const [phrase, count] of [
    ["walk fifteen steps", 15],
    ["walk 15 steps", 15],
    ["walk for twenty seven steps", 27],
    ["walk three hundred steps", 300],
    ["walk one thousand and five steps", 1005],
  ]) {
    const w = new Walker(0, 0, 0);
    w.start(command(phrase));
    for (let i = 0; i < count * 10; i++) w.update(0.1, () => true);
    assert.equal(w.steps, count);
    assert.ok(Math.abs(w.z + STEP * count) < 1e-7);
  }
});
test("GPS vocabulary includes spelled letters and alternate spelling", () => {
  for (const phrase of [
    "open GPS and drive to the city center",
    "open g p s and drive to the city centre",
    "take me downtown",
    "navigate to city center",
  ])
    assert.deepEqual(command(phrase), {
      mode: "Navigate",
      destination: "City Center",
    });
  assert.equal(command("open GPS").mode, "Phone");
  assert.equal(command("cancel route").mode, "Cancel");
  assert.equal(command("drive to nowhere"), undefined);
});
test("all destinations reached on streets from every other destination and manual starts", () => {
  for (const start of [
    ...Object.values(places),
    { x: 2.2, z: 0 },
    { x: 6, z: -214 },
    { x: 375, z: -355 },
    { x: 719, z: 340 },
  ]) {
    for (const name in places) {
      const car = { ...start, yaw: 0 };
      const nav = route(car, name);
      let speed = 0;
      for (let i = 0; i < 12000 && nav.s < nav.length; i++) {
        speed = autopilot(car, nav, speed, 0.08);
        assert.ok(road(car.x, car.z), JSON.stringify({ start, car, name }));
      }
      assert.equal(speed, 0);
      assert.ok(distance(car, places[name]) < 1e-6, name);
    }
  }
});
