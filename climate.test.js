import test from "node:test";
import assert from "node:assert/strict";
import { Climate, daySeconds, weatherSeconds } from "./weather.js";
import { Walker } from "./explore.js";
import { command } from "./commands.js";
import { sky as skyWish } from "./intent.js";
import { CORE, REACH, Twister } from "./tornado.js";
import { Conversation } from "./directions.js";
import { footpath, followFootpath } from "./footpath.js";
import { grids, places, distance, south, inside } from "./navigation.js";

test("daylight start, automatic weather, night and daylight return", () => {
  const sky = new Climate();
  sky.update(0);
  assert.equal(sky.hour, 10);
  assert.equal(sky.day, 1);
  const observed = new Set();
  for (let i = 0; i < daySeconds; i++) {
    sky.update(1);
    observed.add(sky.label.split(" ").at(-1));
    if (i === daySeconds / 2 - 1) assert.equal(sky.day, 0);
  }
  for (const condition of ["Rain", "Fog", "Sunny", "Cloudy"])
    assert.ok(observed.has(condition));
  assert.equal(sky.day, 1);
  assert.ok(Math.abs(sky.hour - 10) < 1e-7);
  sky.set(command("make it rain").mode);
  sky.update(15);
  assert.ok(sky.rain > 0.98);
  assert.equal(command("make it clear").mode, "Sunny");
  sky.set("Night");
  sky.update(0);
  assert.equal(sky.day, 0);
  sky.set("Day");
  sky.update(0);
  assert.equal(sky.day, 1);
  sky.update(weatherSeconds);
  assert.ok(sky.rain < 0.01);
});
test("a tornado always forms, lands, passes by and leaves", () => {
  for (const text of ["tornado", "start a tornado", "make a tornado"]) assert.equal(command(text).mode, "Tornado");
  assert.equal(skyWish("i want a tornado"), "tornado");
  assert.equal(skyWish("give me a big twister"), "tornado");
  assert.equal(command("stop the tornado").mode, "Sunny");
  for (const [x, z, yaw] of [[0, 0, 0], [120, 40, 2], [-60, 300, -1.2]]) {
    const t = new Twister(),
      seen = [];
    let nearest = Infinity;
    t.start({ x, z, yaw });
    for (let i = 0; i < 100 * 30; i++) {
      const stage = t.update(1 / 30, true);
      if (stage) seen.push(stage);
      if (t.grip > 0.5) nearest = Math.min(nearest, Math.hypot(t.x - x, t.z - z));
    }
    assert.deepEqual(seen, ["start", "funnel", "touchdown", "gone"]);
    // Close enough to feel, never on top of somebody who stays put.
    assert.ok(nearest > CORE + 10 && nearest < 75, "passed at " + nearest);
    assert.equal(t.alive, false);
  }
  const t = new Twister();
  t.start({ x: 0, z: 0, yaw: 0 });
  for (let i = 0; i < 300; i++) t.update(0.1, true);
  assert.ok(t.wind({ x: t.x + 5, z: t.z }).inside);
  assert.equal(t.wind({ x: t.x + REACH + 1, z: t.z }).force, 0);
  // Clearing the sky ends it early.
  for (let i = 0; i < 80; i++) t.update(0.1, false);
  assert.equal(t.alive, false);
});
test("walking requests preserve action order and destination", () => {
  const chat = new Conversation();
  const first = chat.resolve(
    command("walk out and open your phone to get to the garage"),
  );
  assert.equal(first.mode, "Exit");
  assert.deepEqual(chat.queue, [
    { mode: "Phone" },
    { mode: "Navigate", destination: "Garage", travel: "auto" },
  ]);
  chat.clear();
  chat.last = "Garage";
  assert.equal(chat.resolve(command("how far is it")).mode, "TripStatus");
  assert.deepEqual(chat.resolve(command("run there")), {
    mode: "Navigate",
    destination: "Garage",
    travel: "run",
  });
  chat.question = command("walk to");
  assert.equal(chat.resolve(command("the garage")).travel, "walk");
  assert.equal(command("walk out and open your phone", false), undefined);
});
test("pedestrian paths clear obstacles, animate steps and leave the car behind", () => {
  const allowed = (x, z) =>
    (x >= -10 || inside(x, z)) &&
    x < Math.max(...grids.map(g=>g.east))+10 &&
    z > -2400 &&
    z < south+10 &&
    !(x > 116 && x < 134 && z < 43 && z > 18);
  for (const name in places) {
    const w = new Walker(119.6, 60, 0);
    const nav = footpath(w, name, allowed);
    assert.ok(nav);
    w.startSteps = 0;
    w.start({ run: true });
    let result;
    for (let i = 0; i < 25000 && !result; i++) {
      result = followFootpath(w, nav, 0.1);
      assert.ok(allowed(w.x, w.z));
    }
    assert.equal(result, "Arrived");
    assert.ok(w.steps > 0);
    assert.equal(w.remaining, 0);
    assert.ok(distance(w, places[name]) < 9);
  }
});
