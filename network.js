import { names, onEstate } from "./districts.js";
import { laneSign, world, region } from "./world.js";

// Kingston's street grid is wider than the other cities', so everything
// east of it (the motorway, the bypasses and the towns they lead to) starts
// SHIFT metres further out.
export const cityEast = region === "uk" ? 1440 : 1080,
  SHIFT = cityEast - 720;
export const junction = { x: cityEast, z: 0 },
  motorwayEnd = { x: 4320 + SHIFT, z: 0 },
  // Kingston's Terminal 1 stands in the middle of the new east side, on
  // Terminal Way, a few minutes from the High Street.
  airport = region === "uk" ? { x: 847, z: 60 } : { x: motorwayEnd.x, z: laneSign * 7 };
const variant = { uk: 1, pk: -1.2, in: 0.63, us: -0.83 }[region];
const wave = (x) => Math.sin(Math.PI * Math.max(0, Math.min(1, x))) ** 2;
const spine = (x) => variant * (118 * wave((x - SHIFT - 880) / 1440) - 86 * wave((x - SHIFT - 2380) / 1560));
// The two one-way slip roads diverge on the outside of each carriageway.
// Sample once so rendering, collision, steering and the phone draw identical bends.
function link(start, end, dir, width, lanes, curve) {
  const nodes = [];
  for (let x = start; x <= end; x += 20) nodes.push({ x, z: curve(x) });
  function at(x) {
    const t = Math.max(0, Math.min(nodes.length - 1, (x - start) / 20));
    const a = nodes[Math.floor(t)],
      b = nodes[Math.ceil(t)];
    return a.z + (b.z - a.z) * (t % 1);
  }
  return { start, end, dir, width, lanes, nodes, at };
}
export const motorway = link(cityEast, motorwayEnd.x, 0, 12, [2.6, 6.2, 9.8], spine);
// Both bypasses meet the outer district at grade, with room to turn before the divider.
export const bypasses =
  region === "uk"
    ? [
        ["A3 Kingston Bypass", -960, -125],
        ["M3 Richmond Link", -1920, 165],
      ].map(([name, z, bend]) => ({
        ...link(
          cityEast,
          2400 + SHIFT,
          0,
          12,
          motorway.lanes,
          (x) => z + bend * wave((x - SHIFT - 840) / 1440) + 42 * wave((x - SHIFT - 880) / 680),
        ),
        name,
        west: { x: cityEast, z },
        east: { x: 2400 + SHIFT, z },
      }))
    : [];
export const links = [
  motorway,
  ...[1, -1].map((dir) =>
    link(
      1080 + SHIFT,
      3660 + SHIFT,
      dir,
      4,
      [0],
      (x) => spine(x) + dir * laneSign * (10 + 245 * wave((x - SHIFT - 1080) / 2580) + 58 * wave((x - SHIFT - 1480) / 900)),
    ),
  ),
  ...bypasses,
];
export const divided = (x, edge = motorway) => x > 860 + SHIFT && x < (edge.name ? edge.end - 140 : 4080 + SHIFT);
export function segment(x, z, margin = 0) {
  for (const edge of links) {
    if (x < edge.start || x > edge.end + (!edge.dir ? 6 : 0)) continue;
    const offset = z - edge.at(x);
    if (Math.abs(offset) > edge.width - margin) continue;
    if (!edge.dir && divided(x, edge) && Math.abs(offset) < 0.38 + margin) continue;
    return edge;
  }
}
export function roadInfo(x, z) {
  const edge = segment(x, z);
  if (edge?.dir) return { name: "Country Road", limit: 60 };
  if (!edge && onEstate(x, z)) return { name: names.speedway, limit: 200 };
  if (edge?.name) return { name: edge.name, limit: divided(x, edge) ? 70 : 30 };
  return divided(x)
    ? { name: world.road, limit: 70 }
    : { name: region === "uk" ? "M25 Approach" : "Airport Approach", limit: 30 };
}
export function expressNodes(start, goal, trunk = motorway) {
  const dir = Math.sign(goal.x - start.x);
  if (!dir) return [start, goal];
  const branch = segment(start.x, start.z);
  // A route change on a divided stretch must reach a break in the median.
  if (divided(start.x, trunk)) {
    const heading = branch?.dir || Math.sign(start.z - trunk.at(start.x)) * laneSign;
    if (heading && heading !== dir) {
      const x = heading > 0 ? trunk.end - (trunk.name ? 100 : 200) : 820 + SHIFT;
      const turn = { x, z: trunk.at(x) + heading * laneSign * 6 };
      return [...expressNodes(start, turn, trunk), ...expressNodes(turn, goal, trunk).slice(1)];
    }
  }
  const path = [start];
  const lane = laneSign * dir * motorway.lanes[1];
  for (let x = start.x + dir * 20; (goal.x - x) * dir > 8; x += dir * 20) {
    const onBranch = branch?.dir && x >= branch.start && x <= branch.end;
    path.push({ x, z: onBranch ? branch.at(x) : trunk.at(x) + lane });
  }
  path.push(goal);
  return path;
}
