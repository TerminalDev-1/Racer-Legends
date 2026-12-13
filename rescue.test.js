import test from "node:test";
import assert from "node:assert/strict";
import { approach, Rescue } from "./rescue.js";
import { links, motorway } from "./network.js";
import { clearance } from "./collisions.js";
import { distance, road, bearing, angle } from "./navigation.js";
import { advanceTraffic } from "./traffic.js";
import { Patrol } from "./patrol.js";

const places = [
  { x: 114.8, z: 60, yaw: 0 }, // avenue
  { x: 125.2, z: -700, yaw: Math.PI },
  { x: 300, z: 5.2, yaw: Math.PI / 2 }, // cross street
  { x: 5.2, z: -2380, yaw: 0 }, // the corner of the map
  { x: 715, z: 950, yaw: 0 },
  // Out of town: both carriageways, a slip road and a bypass.
  { x: 2000, z: motorway.at(2000) + 9.8, yaw: Math.PI / 2 },
  { x: 2000, z: motorway.at(2000) - 2.6, yaw: -Math.PI / 2 },
  { x: 4000, z: motorway.at(4000) + 6.2, yaw: Math.PI / 2 },
  { x: 760, z: motorway.at(760) + 6.2, yaw: Math.PI / 2 },
  { x: 2300, z: links[1].at(2300), yaw: Math.PI / 2 },
  { x: 1500, z: links[3].at(1500) + 9.8, yaw: Math.PI / 2 },
];
test("an ambulance finds a road to every crash and stays on it", () => {
  for (const at of places) {
    const path = approach(at, at.yaw);
    let least = Infinity;
    for (let s = 0; s <= path.length; s += 2) {
      const p = path.at(s);
      assert.ok(road(p.x, p.z), JSON.stringify({ at, p }));
      least = Math.min(least, distance(p, at));
    }
    assert.ok(least < 8, JSON.stringify({ at, least }));
    assert.ok(distance(path.at(0), at) > 45);
  }
});

// A small street: one other car, the player, and people who walk straight.
function scene({ closing = 12, at = places[0], blocked = [] } = {}) {
  const player = { x: at.x, z: at.z, yaw: at.yaw };
  const car = { id: 4, x: at.x, z: at.z - 6, yaw: 0, stalled: 20 };
  const events = [];
  const rescue = new Rescue({
    walk(o, to, dt, pace) {
      const left = distance(o, to);
      if (left < 0.22) return true;
      o.yaw += angle(bearing(o, to) - o.yaw) * Math.min(1, dt * 9);
      const k = Math.min(1, (pace * dt) / left);
      o.x += (to.x - o.x) * k;
      o.z += (to.z - o.z) * k;
      return false;
    },
    cars: () => [car, ...blocked],
    player: () => ({ car: player, walker: null, still: true }),
    emit: (name) => events.push(name),
  });
  rescue.crash({ car, closing });
  return { rescue, car, player, events };
}
const run = (rescue, seconds, each = () => {}) => {
  for (let t = 0; t < seconds; t += 1 / 30) {
    rescue.update(1 / 30);
    each(t);
  }
};
test("somebody badly hurt is treated, helped into the ambulance and taken away", () => {
  const { rescue, car, player, events } = scene();
  const [v] = rescue.victims,
    seen = new Set();
  run(rescue, 120, () => {
    seen.add(v.stage);
    // On their feet from start to finish.
    assert.ok(!["lying", "sitting", "asleep"].includes(v.pose), v.pose);
    if (rescue.van) assert.ok(clearance(rescue.van, player) > 0 && clearance(rescue.van, car) > 0);
    for (const p of rescue.people) assert.ok(Number.isFinite(p.x + p.z + p.yaw));
  });
  assert.deepEqual([...seen], ["inside", "out", "shaken", "care", "walk", "climb", "aboard", "gone"]);
  assert.ok(car.empty && !car.casualty);
  assert.ok(events.includes("ambulance") && events.includes("examine"));
  assert.ok(!rescue.van && !rescue.victims.length && !rescue.medics.length);
});
test("the ambulance also gets to a crash out of town", () => {
  for (const at of places.slice(5)) {
    const { rescue, car } = scene({ at });
    Object.assign(car, { x: at.x + 4, z: at.z });
    run(rescue, 200);
    assert.ok(car.empty && !rescue.van, JSON.stringify(at));
  }
});
test("somebody who is only shaken gets a bandage and drives on", () => {
  const { rescue, car } = scene({ closing: 6 });
  const [v] = rescue.victims,
    seen = new Set();
  run(rescue, 90, () => seen.add(v.stage));
  assert.deepEqual([...seen], ["inside", "out", "shaken", "care", "up", "home", "gone"]);
  assert.ok(v.bandage && !car.empty && !car.casualty && !car.ajar && !rescue.van);
});
test("a parking bump brings nobody, and a blocked street does not keep the medics away", () => {
  const bump = scene({ closing: 3 });
  run(bump.rescue, 10);
  assert.ok(!bump.rescue.victims.length && !bump.rescue.van);
  // A wall of cars between the side street and the crash.
  const wall = [-6, -3, 0, 3, 6].flatMap((x) => [-40, 100].map((z) => ({ id: 90 + x, x: 120 + x, z, yaw: 0 })));
  const { rescue, car } = scene({ blocked: wall });
  run(rescue, 200);
  assert.ok(car.empty && !rescue.victims.length);
});
test("two cars, one after the other, and everybody is looked after", () => {
  const { rescue, car } = scene();
  const second = { id: 9, x: car.x + 10.4, z: car.z + 3, yaw: Math.PI, stalled: 20 };
  rescue.crash({ car: second, closing: 12 });
  run(rescue, 200);
  assert.ok(car.empty && second.empty && !rescue.van);
});
test("traffic lets an ambulance through and stops for people in the road", () => {
  const make = () => ({ id: 1, vertical: true, dir: 1, lane: 114.8, s: 80, lo: 0, hi: 700, speed: 9, x: 114.8, z: 80, yaw: Math.PI });
  const far = { x: 600, z: -900 };
  const at = (van, people) => {
    const car = make();
    // The light is green for this car the whole time.
    for (let t = 0; t < 4; t += 1 / 30) advanceTraffic([car], 1 / 30, 0.1, far, null, false, new Map(), van, people);
    return car.s;
  };
  assert.ok(at(null, []) > 112);
  assert.ok(at({ x: 130, z: 120 }, []) < 110);
  assert.ok(at(null, [{ x: 114.5, z: 98 }]) < 95.5);
});
test("the second officer looks after them until the medics come", () => {
  const ledger = { state: { tickets: 0 }, ticket: () => 0 };
  let victims = [];
  const aid = () => ({ post: { x: 122, z: 50, yaw: 0 }, hands: () => [], watch: { x: 125, z: 50 } });
  const police = new Patrol(ledger, { victims: () => victims, aid, nearby: () => false });
  const car = { x: 120, z: 60, yaw: 0 };
  for (let z = 260; z > 60; z -= 2) police.update(1 / 30, { ...car, z }, 30);
  police.collision({ other: { id: 3 }, mph: 30, closing: 13, at: { x: 120, z: 56 } });
  assert.equal(police.wreck.hurt, true);
  const v = { x: 121.3, z: 50, stage: "shaken" };
  victims = [v];
  let helped = false;
  for (let t = 0; t < 40 && !helped; t += 1 / 30) {
    police.update(1 / 30, car, 0);
    helped = police.helper?.pose === "steady";
  }
  assert.ok(helped && police.agents.includes(police.helper));
  v.medicNear = true;
  for (let t = 0; t < 8; t += 1 / 30) police.update(1 / 30, car, 0);
  assert.equal(police.helper?.pose, "waiting");
  v.stage = "aboard";
  for (let t = 0; t < 30; t += 1 / 30) police.update(1 / 30, car, 0);
  assert.equal(police.helper, null);
});
test("a shaken driver looks at the damage, complains, films it and calls somebody", () => {
  const { rescue, events } = scene({ closing: 6 });
  const [v] = rescue.victims,
    seen = new Set();
  // No ambulance this time, so they have all the time in the world.
  rescue.dispatch = () => {};
  run(rescue, 70, () => seen.add(v.pose));
  for (const pose of ["inspect", "rant", "film", "phone"]) assert.ok(seen.has(pose), pose);
  assert.ok(events.includes("rant"));
});
