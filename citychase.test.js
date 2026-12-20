import test from "node:test";
import assert from "node:assert/strict";
import { Patrol } from "./patrol.js";
import { economy } from "./career.js";
import { CityChase, HEAT, topSpeed, crew, clock, catchUp } from "./citychase.js";

const memory = () => {
  const data = {};
  return { getItem: (k) => data[k] ?? null, setItem: (k, v) => (data[k] = String(v)), data };
};
function setup() {
  const storage = memory(),
    heard = [];
  let run;
  const police = new Patrol(economy(), {
    storage,
    wanted: true,
    arcade: true,
    limit: () => 55,
    emit: (name) => {
      heard.push(name);
      const line = run?.hear(name);
      if (line) heard.push(line);
    },
  });
  run = new CityChase(police, storage);
  return { police, run, heard, storage, car: { x: 122, z: 340, yaw: 0 } };
}
// Drive up the avenue at `mph`, ticking the run as the game does.
function play(s, seconds, mph) {
  const dt = 1 / 30,
    log = [];
  for (let t = 0; t < seconds; t += dt) {
    s.car.z -= mph * 0.44704 * dt;
    const a = s.police.update(dt, s.car, mph),
      b = s.run.update(dt, true);
    if (a) log.push(a);
    if (b) log.push(b);
  }
  return log;
}

test("the chase starts after the head start and the heat climbs with time", () => {
  const s = setup();
  play(s, 5, 30);
  assert.equal(s.run.stage, "ready");
  assert.equal(s.police.unit, null, "nobody before the head start is up");
  play(s, 4, 30);
  assert.equal(s.run.stage, "chase");
  assert.equal(s.police.phase, "chase");
  // Keep just ahead of them for a couple of minutes.
  const log = play(s, 120, 45);
  assert.ok(s.run.heat >= 3, "heat " + s.run.heat);
  assert.ok(log.some((m) => m.startsWith("Heat ")));
  assert.ok(s.police.units.length + s.police.calls >= crew(s.run.heat) - 1, "more units at higher heat");
});
test("heat makes cruisers faster, but a fast car outruns low heat", () => {
  assert.ok(topSpeed(1) < 69 && topSpeed(HEAT) > topSpeed(1));
  assert.ok(crew(HEAT) > crew(1));
  assert.ok(catchUp(1) < catchUp(HEAT) && catchUp(HEAT) < 1, "a faster car always pulls away");
  const s = setup();
  play(s, 9, 30);
  assert.equal(s.run.stage, "chase");
  assert.equal(s.police.top, topSpeed(1));
  // Flat out at about 150 mph: level 1 cruisers top out near 90.
  for (let i = 0; i < 30 * 30 && s.run.stage === "chase"; i++) play(s, 1 / 30, 150);
  assert.ok(s.heard.some((m) => String(m).startsWith("Lost them")), s.heard.join(" | "));
  assert.equal(s.run.stage, "cool");
  assert.equal(s.run.escapes, 1);
});
test("after a breather they come back at the same heat", () => {
  const s = setup();
  play(s, 9, 30);
  for (let i = 0; i < 30 * 30 && s.run.stage === "chase"; i++) play(s, 1 / 30, 150);
  assert.equal(s.run.stage, "cool");
  const heat = s.run.heat;
  play(s, 20, 20);
  assert.equal(s.run.stage, "chase");
  assert.equal(s.run.heat, heat);
});
test("being caught ends the run with no arrest, keeps the best time and starts again", () => {
  const s = setup();
  play(s, 9, 30);
  play(s, 20, 45);
  for (let i = 0; i < 15 * 30 && s.run.stage !== "over"; i++) play(s, 1 / 30, 0);
  assert.ok(s.heard.some((m) => String(m).startsWith("Busted · You lasted")), s.heard.join(" | "));
  assert.equal(s.run.stage, "over");
  assert.ok(!s.police.custody, "no custody");
  assert.equal(s.police.scene, null, "no arrest scene");
  assert.ok(s.run.best > 0);
  const best = s.run.best;
  play(s, 7, 0);
  assert.equal(s.run.stage, "ready", "a new run");
  assert.equal(s.run.time, 0);
  assert.equal(new CityChase(s.police, s.storage).best, best, "the best time is saved");
});
test("the clock reads minutes and seconds", () => {
  assert.equal(clock(0), "0:00");
  assert.equal(clock(65.9), "1:05");
  assert.equal(clock(600), "10:00");
});
test("nothing starts a chase during the head start or after being caught", () => {
  const s = setup();
  play(s, 2, 30);
  // A crash into a police car during the head start is ignored.
  s.police.collision({ other: { police: true }, mph: 20, closing: 6, at: { ...s.car } });
  assert.equal(s.police.unit, null);
  play(s, 7, 30);
  assert.equal(s.run.stage, "chase");
  play(s, 20, 45);
  for (let i = 0; i < 15 * 30 && s.run.stage !== "over"; i++) play(s, 1 / 30, 0);
  assert.equal(s.run.stage, "over");
  s.police.collision({ other: { police: true }, mph: 20, closing: 6, at: { ...s.car } });
  assert.equal(s.police.phase, "clear", "no chase on the Busted screen");
  play(s, 7, 0);
  assert.equal(s.run.stage, "ready");
  assert.equal(s.run.time, 0);
  assert.equal(s.police.unit, null, "a new run starts on clear streets");
});
