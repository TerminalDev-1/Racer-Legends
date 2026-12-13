import test from "node:test";
import assert from "node:assert/strict";
import { accident, clearance, pose, sweep } from "./collisions.js";
import { economy } from "./career.js";
import { Patrol } from "./patrol.js";
import { autopilot, route } from "./navigation.js";
import { traffic } from "./traffic.js";
import * as T from "three";

test("high-speed sweeps stop at the first bumper and allow reversing away", () => {
  const start = { x: 0, z: 18, yaw: 0 };
  const first = { x: 0, z: 0, yaw: Math.PI / 2 },
    second = { ...first, z: -5 };
  const hit = sweep(start, { ...start, z: -18 }, [second, first]);
  assert.equal(hit.other, first);
  assert.ok(clearance(hit.at, first) > 0 && clearance(hit.at, first) < 0.01);
  assert.ok(!sweep(hit.at, start, [first]));
  assert.ok(!sweep(start, { ...start, z: -18 }, [{ ...first, x: 4 }]));
  assert.ok(sweep({ x: 0, z: 0, yaw: 0 }, { x: 0, z: 0, yaw: Math.PI / 2 }, [{ x: 3.3, z: 0, yaw: 0 }]));
});
test("impact severity accounts for the other vehicle's motion", () => {
  const player = { x: 0, z: 0, yaw: 0 },
    other = { speed: 10, yaw: 0 };
  assert.equal(accident(36, player, other), undefined);
  const headOn = accident(36, player, { ...other, yaw: Math.PI });
  assert.ok(headOn.severe);
  assert.ok(headOn.delay > accident(16, player, null).delay);
  assert.equal(accident(36, player, other, true).severe, true);
});
test("the radar officer boards the original parked vehicle and issues exactly one fine", () => {
  for (const repeat of [false, true]) {
    const ledger = economy(),
      events = [];
    const p = new Patrol(ledger, { speedChecks: true, emit: (e) => events.push(e) });
    if (repeat) p.cases.book.escapes = 1;
    const parked = p.posts[0].unit;
    const car = { x: 117.8, z: -38, yaw: 0 };
    let running = false;
    for (let i = 0; i < 150; i++) {
      car.z -= 0.6;
      p.update(1 / 30, car, 40);
      if (p.boarding) {
        assert.equal(parked.speed, 0);
        assert.ok(p.posts[0].officer.run);
        running = true;
      }
      for (const other of p.streetCars) assert.ok(clearance(car, other) >= 0);
    }
    assert.ok(running);
    assert.ok(events.indexOf("door") >= 0 && events.indexOf("door") < events.indexOf("siren"));
    assert.equal(parked, p.unit);
    assert.ok(parked.z < -54);
    assert.equal(p.phase, repeat ? "chase" : "stop");
    assert.equal(ledger.state.tickets, 1);
  }
});
test("radar ignores lawful speed and the opposite carriageway", () => {
  for (const [x, mph, yaw] of [
    [117.8, 30, 0],
    [122.2, 41, Math.PI],
  ]) {
    const p = new Patrol(economy(), { speedChecks: true });
    for (let i = 0; i < 50; i++) p.update(0.04, { x, z: yaw ? -70 + i * 0.7 : -35 - i * 0.7, yaw }, mph);
    assert.ok(!p.unit && !p.boarding);
  }
});
test("pursuit cars cannot pass through the player during a cut-in or sharp braking", () => {
  for (const tactic of ["box_in", "pit_maneuver"]) {
    for (const dt of [1 / 60, 0.15]) {
      const car = { x: 117.8, z: 60, yaw: 0 };
      const p = new Patrol(economy());
      p.record(car);
      p.start("Speeding");
      p.pursue();
      p.launch(tactic);
      for (let t = 0; t < 9; t += dt) {
        const next = { ...car, z: car.z - (t < 4 ? 20 : 0) * dt };
        const hit = sweep(car, next, p.cruisers);
        Object.assign(car, hit?.at ?? next);
        p.update(dt, car, t < 4 && !hit ? 45 : 0);
        const all = [car, ...p.cruisers];
        for (const [i, a] of all.entries())
          for (const b of all.slice(i + 1)) assert.ok(clearance(a, b) >= -1e-6, tactic + " at " + t + "s");
      }
    }
  }
});
test("GPS clears the turn onto the A3 with crossing traffic and parked patrols", () => {
  // The fleet paint is generated on a canvas. No WebGL context is needed here.
  const oldDocument = globalThis.document;
  globalThis.document = {
    createElement: () => ({ getContext: () => new Proxy({}, { get: () => () => {} }) }),
  };
  let sim;
  try {
    sim = traffic(new T.Scene());
  } finally {
    if (!oldDocument) delete globalThis.document;
    else globalThis.document = oldDocument;
  }
  const car = { x: 117.8, z: 60, yaw: 0 },
    nav = route(car, "Hampton Court"),
    dt = 0.1;
  const p = new Patrol(economy(), { speedChecks: true });
  let speed = 0;
  for (let i = 0; i < 2200 && car.x < 750; i++) {
    p.update(dt, car, speed / 1.609344);
    sim.update(dt, i * dt, car, null, 1, p.streetCars);
    const start = pose(car),
      progress = nav.s;
    speed = autopilot(car, nav, speed, dt);
    if (sim.yieldAtJunction(start, car) || sim.contact(start, car)) {
      Object.assign(car, start);
      speed = 0;
      nav.s = progress;
    }
  }
  assert.ok(car.x >= 750);
  assert.equal(p.phase, "clear");
});
test("brushing the kerb is judged by how hard it was hit, not by speed", () => {
  const car = { x: 0, z: 0, yaw: 0.15 };
  const brush = accident(64, car, null, false, { x: 1, z: 0 });
  assert.ok(brush === undefined || (!brush.severe && !brush.reported));
  const wall = accident(64, { ...car, yaw: Math.PI / 2 }, null, false, { x: 1, z: 0 });
  assert.ok(wall.severe && wall.reported);
});
