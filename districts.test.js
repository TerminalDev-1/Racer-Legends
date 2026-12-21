import test from "node:test";
import assert from "node:assert/strict";
import { SOUTH, TRACK, circuit, newPlaces, paddock, speedway, wayOut, yardAt, yards } from "./districts.js";
import { places, road, route } from "./navigation.js";

test("the circuit is a closed lap wide enough to race on", () => {
  assert.ok(circuit.length > 1500);
  const a = circuit.at(0),
    b = circuit.at(circuit.length);
  assert.ok(Math.hypot(a.x - b.x, a.z - b.z) < 0.5);
  for (let s = 0; s < circuit.length; s += 5) {
    const p = circuit.at(s);
    for (const side of [-TRACK, 0, TRACK]) assert.ok(speedway(p.x + Math.cos(p.yaw) * side, p.z - Math.sin(p.yaw) * side, 1), "tarmac at " + s);
    assert.ok(Math.abs(circuit.bend(s)) < 1 / 18, "no corner is tighter than 18 m");
  }
});
test("every new place can be driven to from every other, on the road all the way", () => {
  const names = Object.keys(newPlaces);
  assert.ok(names.length >= 9);
  for (const from of names)
    for (const to of names) {
      if (from === to) continue;
      const plan = route({ ...places[from], yaw: 0 }, to);
      assert.ok(plan && plan.length > 0, from + " to " + to);
      for (let s = 0; s <= plan.length; s += 6) {
        const p = plan.at(s);
        assert.ok(road(p.x, p.z), from + " to " + to + " leaves the road at " + Math.round(p.x) + "," + Math.round(p.z));
      }
    }
});
test("the autopilot finds its way out of the Speedway", () => {
  for (let s = 0; s < circuit.length; s += 60) {
    const p = circuit.at(s),
      out = wayOut(p);
    assert.ok(Math.abs(out.at(-1).x - 360) < 1 && Math.abs(out.at(-1).z - SOUTH) < 1);
  }
  assert.ok(wayOut({ x: (paddock.west + paddock.east) / 2, z: (paddock.north + paddock.south) / 2 }).length > 1);
});
test("every yard has a gate a car fits through and a middle to drive in", () => {
  for (const y of yards) {
    let open = 0;
    for (let u = -44; u <= 44; u += 4) for (let v = -44; v <= 44; v += 4) if (yardAt(y.x + u, y.z + v, 1.4)) open++;
    assert.ok(open > 60, y.kind + " has room");
  }
});
