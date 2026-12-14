import test from "node:test";
import assert from "node:assert/strict";
import { Climate, daySeconds, weatherSeconds } from "./weather.js";
import { Walker } from "./explore.js";
import { command } from "./commands.js";
import { sky as skyWish } from "./intent.js";
import { Lightning } from "./storm.js";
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
  for (const condition of ["Rain", "Storm", "Fog", "Sunny", "Cloudy"])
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
  sky.update(weatherSeconds * 2);
  assert.ok(sky.rain < 0.01);
});
test("a thunderstorm rains, strikes on a fixed rhythm and is heard after it is seen", () => {
  for (const text of ["storm", "thunderstorm", "start a storm"]) assert.equal(command(text).mode, "Storm");
  assert.equal(skyWish("i want a thunderstorm"), "storm");
  assert.equal(command("stop the storm").mode, "Sunny");
  const sky = new Climate(),
    sparks = new Lightning();
  sky.set("Storm");
  const strikes = [],
    claps = [];
  for (let t = 0; t < 80; t += 0.05) {
    sky.update(0.05);
    const { strike, thunder } = sparks.update(0.05, sky.storm);
    if (strike) strikes.push({ ...strike, t });
    if (thunder) claps.push({ ...thunder, t });
    assert.ok(sparks.flash >= 0 && sparks.flash <= 1);
  }
  assert.ok(sky.rain > 0.98 && sky.storm > 0.98);
  assert.ok(strikes.length >= 7 && strikes.length <= 10, strikes.length + " strikes");
  for (const clap of claps) {
    const strike = strikes.find((s) => s.n === clap.n);
    assert.ok(Math.abs(clap.t - strike.t - strike.far / 343) < 0.11);
  }
  // Clear skies end it, and nothing strikes out of the blue.
  sky.set("Sunny");
  for (let t = 0; t < 12; t += 0.05) sky.update(0.05), sparks.update(0.05, sky.storm);
  for (let t = 0; t < 60; t += 0.05) assert.equal(sparks.update(0.05, sky.storm).strike, undefined);
  assert.equal(sparks.flash, 0);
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
