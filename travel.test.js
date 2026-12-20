import { test } from "node:test";
import assert from "node:assert/strict";
import { economy } from "./career.js";
import { departures, fare, terminalFloor, aisle, entrance, desk, gate } from "./travel.js";
import { links, motorway, SHIFT } from "./network.js";
import { places, route, road, limitAt } from "./navigation.js";
import { routeRequest } from "./copilot.js";
import { command } from "./commands.js";

test("ticket purchase, boarding, and arrival share a single charge across saves", () => {
  let json;
  const store = { getItem: () => json, setItem: (k, v) => (json = v) };
  const account = economy(store);
  const desk = departures(account);
  assert.equal(desk.buy("uk"), false);
  assert.equal(desk.buy("zz"), false);
  assert.equal(desk.buy("pk", true), false);
  account.state.cash = fare - 1;
  assert.equal(desk.buy("pk"), false);
  account.state.cash = fare;
  assert.ok(desk.buy("pk"));
  assert.equal(account.state.cash, 0);
  assert.equal(desk.buy("in"), false);
  const gate = departures(economy(store));
  assert.equal(gate.board(true), undefined);
  assert.equal(gate.board(false), "pk");
  assert.equal(gate.land("us"), false);
  assert.ok(gate.land("pk"));
  assert.equal(departures(economy(store)).destination, undefined);
  assert.equal(economy(store).state.history.length, 1);
});
test("walk straight to Gate A1 and back to the car", () => {
  for (let x = places.Airport.x; x < gate + 3; x += 0.1) assert.ok(terminalFloor(x, aisle));
  assert.ok(!terminalFloor(desk, aisle - 2));
  assert.ok(!terminalFloor(gate + 5, aisle));
});
test("Ara and voice driving know the terminal", () => {
  assert.equal(routeRequest("take me to the airport").order.destination, "Airport");
  assert.equal(command("go to airport").destination, "Airport");
  assert.equal(command("go to high street").destination, "High Street");
});
test("left lanes and slip roads support rerouting without crossing the median", () => {
  const start = { x: 117.8, z: 60, yaw: 0 };
  const trip = route(start, "Hounslow");
  assert.ok(trip.path.some((p) => p.x > 3500));
  assert.ok(trip.path.filter((p) => p.x > 880 + SHIFT && p.x < 4050 + SHIFT).every((p) => p.z < motorway.at(p.x)));
  for (const edge of links)
    for (const dir of edge.dir ? [edge.dir] : [-1, 1]) {
      const x = 2190 + SHIFT,
        z = edge.at(x) + (edge.dir ? 0 : -6 * dir);
      assert.equal(limitAt({ x, z }), edge.dir ? 60 : 70);
      assert.ok(!road(x, motorway.at(x)));
      for (const dest of ["Garage", "Airport"]) {
        const r = route({ x, z, yaw: 0 }, dest);
        assert.ok(r.path.every((p) => road(p.x, p.z)));
      }
    }
});

import { nearby } from "./directions.js";
import { shopRoute } from "./life.js";
import { fleet } from "./traffic.js";
test("turning onto the slip road and parking follow the bend", () => {
  const car = { x: 950 + SHIFT, z: motorway.at(950 + SHIFT) - 6, yaw: -Math.PI / 2 };
  const turn = nearby(car, { mode: "Turn", side: "left" }, [], 45);
  assert.ok(turn.path.every((p) => road(p.x, p.z)));
  assert.equal(limitAt(turn.goal), 60);
  const stop = nearby({ ...turn.goal, yaw: car.yaw }, { mode: "Park", side: "left" }, [], 50);
  assert.ok(stop.path.every((p) => road(p.x, p.z)));
});
test("parked getaway car faces with traffic and leaves room for passing cars", () => {
  for (const side of [-1, 1]) {
    const plan = shopRoute({ x: 117.8, z: 60, yaw: 0 }, { style: 8, avenue: 120, z: 30, side });
    assert.equal(Math.sign(plan.goal.z - plan.path.at(-2).z), -side);
    for (const car of fleet().filter((c) => c.vertical)) assert.ok(Math.abs(car.lane - plan.goal.x) > 2.2);
  }
});

test("Terminal 1 on Terminal Way is reached on city streets from all over town", () => {
  for (const start of [
    places.Garage,
    places["City Center"],
    places["Aviation Museum"],
    places["South Station"],
  ]) {
    const r = route({ ...start, yaw: 0 }, "Airport");
    assert.ok(r.path.every((p) => p.x <= 1440 && road(p.x, p.z)));
    assert.equal(r.goal.x, entrance - 8);
    assert.equal(r.goal.z, aisle);
  }
  for (let z = -2400; z <= 960; z++) assert.ok(road(840, z));
  assert.ok(route({ x: 117.8, z: 60, yaw: 0 }, "Airport").length < 950);
});
