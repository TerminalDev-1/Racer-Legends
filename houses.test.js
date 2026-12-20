import test from "node:test";
import assert from "node:assert/strict";
import { houses, STARTER, homes, houseById, forSale } from "./houses.js";
import { machines, computers } from "./computers.js";
import { APPLE, MICROSOFT, economy, venues } from "./career.js";
import { road, district, grids, zone, places } from "./navigation.js";
import { shopRoute } from "./life.js";
import { airport } from "./network.js";

const memory = () => {
  const data = new Map();
  return { getItem: (k) => data.get(k) ?? null, setItem: (k, v) => data.set(k, String(v)) };
};

test("Elmwood and Coombe Hill are full of houses with real addresses", () => {
  assert.ok(houses.length > 100);
  assert.equal(new Set(houses.map((h) => h.id)).size, houses.length);
  assert.equal(new Set(houses.map((h) => h.address)).size, houses.length, "two houses share an address");
  for (const h of houses) {
    assert.equal(district(h.door.x, h.door.z), grids[0]);
    // The car pulls up at the kerb in front of the door.
    assert.ok(road(h.door.avenue - h.side * 7.55, h.door.z), h.address);
    assert.ok(!road(h.door.x, h.door.z), h.address + " has its door in the road");
    assert.equal(zone({ x: h.door.avenue, z: h.door.z }).name, h.street);
    assert.ok(h.price >= 0 && Number.isFinite(h.price));
  }
  assert.ok(forSale().length >= 20);
  assert.ok(forSale().some((h) => h.hood === "Coombe Hill") && forSale().some((h) => h.hood === "Elmwood"));
});

test("everybody starts in the little house on Eden Street, and can buy another", () => {
  const ledger = economy(memory());
  const own = homes(ledger);
  assert.ok(STARTER);
  assert.equal(own.current.id, STARTER);
  assert.match(own.current.address, /Eden Street$/);
  assert.ok(!houseById(STARTER).forSale);
  const cheapest = forSale()[0];
  assert.equal(own.buy(cheapest.id), false, "bought a house with " + ledger.state.cash);
  ledger.state.cash = cheapest.price + 5;
  assert.equal(own.buy(cheapest.id), true);
  assert.equal(ledger.state.cash, 5);
  assert.equal(own.current.id, cheapest.id);
  assert.equal(own.buy(cheapest.id), false, "bought the same house twice");
  assert.ok(own.live(STARTER));
  assert.equal(own.current.id, STARTER);
  // It survives a reload.
  const again = homes(economy({ getItem: () => JSON.stringify(ledger.state), setItem() {} }));
  assert.ok(again.owns(cheapest.id) && again.owns(STARTER));
});

test("the drive home ends at the kerb outside the front door", () => {
  for (const id of [STARTER, forSale()[3].id, forSale().at(-1).id]) {
    const h = houseById(id);
    const plan = shopRoute({ x: 117.8, z: 60, yaw: 0 }, h.door);
    assert.ok(plan.path.every((p) => road(p.x, p.z)), h.address);
    // The front garden lies between the kerb and the door.
    assert.ok(Math.hypot(plan.goal.x - h.door.x, plan.goal.z - h.door.z) < 20);
    assert.equal(plan.name, h.address);
  }
});

test("the Apple Store and the Microsoft Store face each other on Terminal Way", () => {
  const apple = venues.find((v) => v.style === APPLE),
    microsoft = venues.find((v) => v.style === MICROSOFT);
  assert.equal(apple.x + apple.side * 60, microsoft.x + microsoft.side * 60);
  assert.equal(zone({ x: apple.x + apple.side * 60, z: apple.z }).name, "Terminal Way");
  for (const v of [apple, microsoft]) {
    const door = { avenue: v.x + v.side * 60, x: v.x + v.side * 24, z: v.z, side: v.side, style: v.style };
    assert.ok(shopRoute({ x: 117.8, z: 60, yaw: 0 }, door).path.every((p) => road(p.x, p.z)), v.name);
  }
  assert.equal(computers.filter((c) => c.store === "apple").length, 3);
  assert.equal(computers.filter((c) => c.store === "microsoft").length, 3);
});

test("a computer bought in the shop is the one on the desk", () => {
  const ledger = economy(memory());
  const pcs = machines(ledger);
  assert.equal(pcs.current, undefined);
  assert.equal(pcs.buy("macbook-air"), false);
  ledger.state.cash = 1000;
  assert.ok(pcs.buy("macbook-air"));
  assert.ok(pcs.buy("gaming-pc"));
  assert.equal(pcs.current.id, "gaming-pc");
  assert.equal(ledger.state.cash, 1000 - 190 - 420);
  assert.ok(pcs.use("macbook-air"));
  assert.equal(pcs.current.os, "mac");
  assert.equal(pcs.buy("macbook-air"), false);
});

test("the airport is in town now, a short drive from the start", () => {
  assert.equal(district(airport.x, airport.z), grids[0]);
  assert.ok(Math.hypot(airport.x - 117.8, airport.z - 60) < 800);
  assert.ok(grids[0].east >= 1440, "Kingston is not any wider");
  for (const name of ["Kingston Eye", "Eastside Park", "Elmwood", "Coombe Hill", "Eden Walk"]) assert.ok(places[name], name);
});
