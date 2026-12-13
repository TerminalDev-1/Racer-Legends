import test from "node:test";
import assert from "node:assert/strict";
import { height, clearance, CLEAR } from "./terrain.js";
import { links } from "./network.js";
import { grids, road } from "./navigation.js";

test("no hill ever reaches a road, its verge or a town", () => {
  for (const edge of links)
    for (let x = edge.start; x <= edge.end; x += 5)
      for (let off = -edge.width - CLEAR + 1; off <= edge.width + CLEAR - 1; off += 4) {
        const z = edge.at(x) + off;
        assert.equal(height(x, z), 0, JSON.stringify({ x, z }));
      }
  for (const g of grids)
    for (let x = g.west - 9; x <= g.east + 9; x += 30)
      for (let z = g.north - 9; z <= g.south + 9; z += 30) assert.equal(height(x, z), 0);
  // Anywhere at all that counts as road.
  for (let x = 700; x < 4700; x += 13) for (let z = -2450; z < 1000; z += 13) if (road(x, z)) assert.equal(height(x, z), 0);
});
test("there is still land to look at between the roads", () => {
  let top = 0;
  for (let x = 900; x < 5000; x += 40) for (let z = -2800; z < 1500; z += 40) top = Math.max(top, height(x, z));
  assert.ok(top > 30 && top < 75, String(top));
  assert.ok(clearance(1600, -600) > 100);
});
