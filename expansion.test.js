import { test } from "node:test";
import assert from "node:assert/strict";
import { bypasses, divided, segment, SHIFT } from "./network.js";
import { places, road, route, zone, grids, parkAt } from "./navigation.js";
import { siteAt, buildSite } from "./sites.js";
import { command } from "./commands.js";
import { fleet, advanceTraffic } from "./traffic.js";

test("both Kingston bypasses carry through traffic to a signed destination", () => {
  const start = { x: 117.8, z: 60, yaw: 0 };
  const cars = fleet();
  advanceTraffic(cars, 0.016, 0, start);
  assert.equal(bypasses.length, 2);
  for (const [i, name] of ["Hampton Court", "Twickenham Stadium"].entries()) {
    const edge = bypasses[i];
    assert.equal(command("drive to " + name.toLowerCase()).destination, name);
    const plan = route(start, name);
    assert.ok(plan.path.some((p) => zone(p).name === edge.name));
    assert.ok(plan.path.every((p) => road(p.x, p.z)));
    for (const dir of [-1, 1]) {
      assert.ok(cars.some((c) => c.edge === edge && c.dir === dir && road(c.x, c.z)));
      for (const x of [900, 1230, 1650, 2210].map((x) => x + SHIFT)) {
        const z = edge.at(x) - dir * 6;
        assert.equal(segment(x, z), edge);
        assert.ok(divided(x, edge));
        assert.ok(!road(x, edge.at(x)));
        for (const dest of [name, "Garage", "Airport"]) {
          const trip = route({ x, z }, dest);
          assert.ok(
            trip.path.every((p) => road(p.x, p.z)),
            dest,
          );
        }
      }
    }
  }
  assert.ok(cars.some((c) => c.x > 2400 + SHIFT && c.z < -900 && !c.edge));
});
test("outer district roads are named, connected, and do not cut across parks", () => {
  const g = grids[1];
  const names = new Set();
  for (let x = g.west; x <= g.east; x += 120)
    for (let z = g.north; z <= g.south; z += 120) {
      if (x < g.east) names.add(zone({ x: x + 30, z }).name);
      if (z < g.south) names.add(zone({ x, z: z + 30 }).name);
      assert.ok(road(x, z));
      assert.ok(!road(x + 60, z + 60));
    }
  assert.equal(names.size, 17);
  assert.ok(!names.has(undefined));
  assert.ok(parkAt(2700 + SHIFT, -1500));
  for (const name of ["Hampton Court", "Twickenham Stadium", "Richmond Green", "Kingston University"]) {
    const { x, z } = places[name];
    assert.ok(siteAt(x + 60, z - 60));
  }
});
test("landmarks have visible geometry and solid footprints inside their blocks", () => {
  for (const site of [
    "station",
    "lodge",
    "market",
    "museum",
    "court",
    "stadium",
    "campus",
    "green",
    "minar",
    "mosque",
    "hotel",
    "clock",
  ]) {
    let count = 0,
      solids = 0;
    buildSite(
      site,
      (color, x, y, z, w, h, l) => {
        assert.ok([color, x, y, z, w, h, l].every(Number.isFinite));
        assert.ok(w > 0 && h > 0 && l > 0);
        assert.ok(Math.abs(x) + w / 2 < 51 && Math.abs(z) + l / 2 < 51, site);
        count++;
      },
      null,
      () => solids++,
    );
    assert.ok(solids && count > 10, site);
  }
});
