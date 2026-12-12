import { laneSign, world, region } from "./world.js";

export const junction = { x: 720, z: 0 },
  airport = { x: 4320, z: laneSign * 7 };
const variant = { uk: 1, pk: -1.2, in: 0.63, us: -0.83 }[region];
const wave = (x) => Math.sin(Math.PI * Math.max(0, Math.min(1, x))) ** 2;
const spine = (x) => variant * (118 * wave((x - 880) / 1440) - 86 * wave((x - 2380) / 1560));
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
export const motorway = link(720, 4320, 0, 12, [2.6, 6.2, 9.8], spine);
export const links = [
  motorway,
  ...[1, -1].map((dir) =>
    link(
      1080,
      3660,
      dir,
      4,
      [0],
      (x) => spine(x) + dir * laneSign * (10 + 245 * wave((x - 1080) / 2580) + 58 * wave((x - 1480) / 900)),
    ),
  ),
];
export const divided = (x) => x > 860 && x < 4080;
export function segment(x, z, margin = 0) {
  for (const edge of links) {
    if (x < edge.start || x > edge.end + (!edge.dir ? 6 : 0)) continue;
    const offset = z - edge.at(x);
    if (Math.abs(offset) > edge.width - margin) continue;
    if (!edge.dir && divided(x) && Math.abs(offset) < 0.38 + margin) continue;
    return edge;
  }
}
export function roadInfo(x, z) {
  const edge = segment(x, z);
  if (edge?.dir) return { name: "Country Road", limit: 60 };
  return divided(x) ? { name: world.road, limit: 70 } : { name: "Airport Approach", limit: 30 };
}
export function expressNodes(start, goal) {
  const dir = Math.sign(goal.x - start.x);
  if (!dir) return [start, goal];
  const branch = segment(start.x, start.z);
  // A route change on a divided stretch must reach a break in the median.
  if (divided(start.x)) {
    const heading = branch?.dir || Math.sign(start.z - motorway.at(start.x)) * laneSign;
    if (heading && heading !== dir) {
      const turn = { x: heading > 0 ? 4120 : 820, z: heading * laneSign * 6 };
      return [...expressNodes(start, turn), ...expressNodes(turn, goal).slice(1)];
    }
  }
  const path = [start];
  const lane = laneSign * dir * motorway.lanes[1];
  for (let x = start.x + dir * 20; (goal.x - x) * dir > 8; x += dir * 20) {
    const onBranch = branch?.dir && x >= branch.start && x <= branch.end;
    path.push({ x, z: onBranch ? branch.at(x) : motorway.at(x) + lane });
  }
  path.push(goal);
  return path;
}
