import test from "node:test";
import assert from "node:assert/strict";
import { ARRIVAL, PARK, PULL, alleys, depth, vanAt } from "./alley.js";
import { BROTHER, Escape, STRANGER, names } from "./escape.js";
import { economy } from "./career.js";
import { worlds } from "./world.js";

const shops = [
  { avenue: 120, side: 1, z: 30, x: 103 },
  { avenue: 120, side: 1, z: 60, x: 103 },
  { avenue: 120, side: 1, z: 90, x: 103 },
];
const buildings = [
  { x: 90, z: 30, w: 12, l: 12 },
  { x: 90, z: 60, w: 12.5, l: 12.5 },
  { x: 90, z: 90, w: 12, l: 15 },
];
const start = (region = "uk") => {
  const ledger = economy(),
    heard = [],
    escape = new Escape(ledger, region, worlds, (name, data) => heard.push([name, data]));
  return { ledger, escape, heard };
};
const run = (escape, seconds, around = {}) => {
  for (let t = 0; t < seconds; t += 0.1) escape.update(0.1, around);
};

test("an alley is a gap between two buildings that a van fits into", () => {
  const list = alleys(shops, buildings);
  assert.equal(list.length, 1);
  const [a] = list;
  assert.equal(a.front, 102);
  assert.equal(a.wide, 5.5);
  assert.equal(depth(a, { x: 90, z: a.z }), 12);
  assert.equal(depth(a, { x: 104, z: a.z }), -1);
  assert.equal(depth(a, { x: 90, z: a.z + 5 }), -1);
});
test("the van drives past and backs in without a jump", () => {
  for (const side of [1, -1]) {
    const alley = { avenue: 120, side, z: 45, front: 120 - side * 18, wide: 5 };
    let last = vanAt(alley, 0);
    for (let t = 0; t <= ARRIVAL; t += 1 / 60) {
      const p = vanAt(alley, t);
      assert.ok(Math.hypot(p.x - last.x, p.z - last.z) < 0.6, "position at " + t);
      const turn = Math.atan2(Math.sin(p.yaw - last.yaw), Math.cos(p.yaw - last.yaw));
      assert.ok(Math.abs(turn) < 0.06, "heading at " + t);
      // It goes where it points, or straight away from there.
      const gone = Math.hypot(p.x - last.x, p.z - last.z);
      if (gone > 0.02) {
        const along = (-(p.x - last.x) * Math.sin(p.yaw) - (p.z - last.z) * Math.cos(p.yaw)) / gone;
        assert.ok(p.reversing ? along < -0.95 : along > 0.95, "direction at " + t + ": " + along);
      }
      last = p;
    }
    assert.ok(Math.abs(last.x - (alley.front - side * PARK)) < 0.01);
    assert.equal(last.z, 45);
    // The nose points out to the street.
    assert.ok(-Math.sin(last.yaw) * side > 0.99);
  }
});
test("a stranger texts, you pick a place, and the van comes to the alley", () => {
  const { escape, heard } = start();
  escape.tempt();
  run(escape, 10);
  assert.equal(escape.log.length, 2);
  assert.ok(escape.log.every((m) => m.from === STRANGER));
  assert.ok(escape.send("yes"));
  run(escape, 4);
  assert.deepEqual(escape.replies.map(([, t]) => t), ["Lahore", "Mumbai", "New York"]);
  escape.send("go pk");
  run(escape, 10);
  const [alley] = alleys(shops, buildings);
  run(escape, 3, { alley, walker: { x: 100, z: alley.z } });
  assert.equal(escape.stage, "alley");
  assert.equal(escape.instruction, "Deeper into the alley");
  const walker = { x: alley.front - PULL - 1, z: alley.z };
  // Not with the police behind you.
  run(escape, 5, { alley, walker, hunted: true });
  assert.equal(escape.stage, "alley");
  run(escape, 5, { alley, walker });
  assert.equal(escape.stage, "coming");
  run(escape, ARRIVAL, { alley, walker });
  assert.ok(escape.ready);
  assert.equal(heard.filter(([n]) => n === "van").length, 1);
  escape.board();
  escape.fly();
  escape.land("air");
  assert.equal(escape.ledger.state.region, "pk");
  assert.equal(escape.stage, "taxi");
});
test("he writes by himself after a while, and only once", () => {
  const { escape } = start();
  run(escape, 90);
  assert.equal(escape.stage, "asked");
  escape.send("no");
  run(escape, 200);
  assert.equal(escape.stage, "");
  assert.equal(escape.replies[0][0], "hey");
});
test("by sea, then the taxi, the brother, a new name, a gun and freedom", () => {
  const { escape, ledger, heard } = start();
  assert.ok(!escape.sail("uk"));
  assert.ok(escape.sail("in"));
  escape.land("sea");
  // The page loads again, in Mumbai.
  const next = new Escape(ledger, "in", worlds, (name, data) => heard.push([name, data]));
  assert.equal(next.stage, "landing");
  assert.equal(next.log.at(-1).from, BROTHER);
  next.ashore();
  next.ride();
  next.arrived();
  next.briefed();
  next.passport();
  next.pistol();
  next.go();
  assert.equal(next.stage, "armed");
  assert.equal(ledger.state.alias, names.in[0]);
  assert.ok(ledger.state.gun);
  next.settled();
  assert.equal(next.stage, "free");
  run(next, 12);
  assert.ok(next.replies.length);
});
test("a reload in the middle of it does not lose the way out", () => {
  const { escape, ledger } = start();
  Object.assign(escape.state, { stage: "coming", to: "pk" });
  assert.equal(new Escape(ledger, "uk", worlds).stage, "alley");
  escape.state.stage = "ride";
  assert.equal(new Escape(ledger, "pk", worlds).stage, "taxi");
});
test("the pickup cab with the contact comes straight to you and takes you to the meet", () => {
  const { escape, heard } = start();
  assert.ok(escape.send("hey"));
  run(escape, 4);
  assert.ok(escape.send("go pk"));
  run(escape, 10);
  assert.ok(escape.send("pickup"));
  assert.equal(escape.stage, "pickup");
  run(escape, 6);
  assert.ok(escape.ready);
  assert.ok(escape.pickupLeft > 45 && escape.pickupLeft <= 50);
  assert.ok(heard.some(([n]) => n === "pickupReady"));
  escape.board();
  assert.equal(escape.stage, "hangar");
});
test("waiting over 50 seconds makes the pickup cab drive off", () => {
  const { escape, heard } = start();
  assert.ok(escape.send("hey"));
  run(escape, 4);
  assert.ok(escape.send("go pk"));
  run(escape, 10);
  assert.ok(escape.send("pickup"));
  run(escape, 56);
  assert.equal(escape.stage, "alley");
  assert.ok(heard.some(([n]) => n === "pickupMissed"));
});
