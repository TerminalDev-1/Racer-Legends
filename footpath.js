import { places, distance, bearing } from "./navigation.js";
import { gait } from "./explore.js";

// Search a pedestrian grid, keeping the car and building footprints solid.
// A small heuristic weight favors progress along the long avenues.
export function footpath(
  from,
  name,
  allowed,
  goal = name === "Garage" ? { x: 133, z: -60 } : places[name],
) {
  const free = (a, b) => {
    const n = Math.ceil(distance(a, b) / 0.65);
    for (let i = 1; i <= n; i++)
      if (!allowed(a.x + ((b.x - a.x) * i) / n, a.z + ((b.z - a.z) * i) / n))
        return false;
    return true;
  };
  const open = [],
    cost = new Map();
  function add(p, parent, g) {
    const key = p.x * 10000 + p.z;
    if (cost.get(key) <= g) return;
    cost.set(key, g);
    const f = g + 1.14 * (Math.abs(goal.x - p.x) + Math.abs(goal.z - p.z));
    let lo = 0,
      hi = open.length;
    while (lo < hi) {
      const mid = (lo + hi) >> 1;
      if (open[mid].f > f) lo = mid + 1;
      else hi = mid;
    }
    open.splice(lo, 0, { ...p, key, g, f, parent });
  }
  const start = { x: from.x, z: from.z };
  if (distance(start, goal) < 3) return;
  for (let x = Math.round(from.x / 2) * 2 - 2; x <= from.x + 3; x += 2)
    for (let z = Math.round(from.z / 2) * 2 - 2; z <= from.z + 3; z += 2)
      if (free(from, { x, z })) add({ x, z }, start, distance(from, { x, z }));
  while (open.length) {
    const p = open.pop();
    if (cost.get(p.key) < p.g) continue;
    if (distance(p, goal) < 3) {
      const stops = [p];
      for (let v = p.parent; v; v = v.parent) stops.push(v);
      stops.reverse();
      const path = [{ ...start, s: 0 }];
      let length = 0;
      for (let i = 0; i < stops.length - 1;) {
        let j = Math.min(stops.length - 1, i + 40);
        while (j > i + 1 && !free(stops[i], stops[j])) j--;
        const { x, z } = stops[j];
        length += distance(stops[i], stops[j]);
        if (length > path.at(-1).s) path.push({ x, z, s: length });
        i = j;
      }
      return {
        name,
        foot: true,
        path,
        goal: path.at(-1),
        s: 0,
        length,
        index: 1,
      };
    }
    for (const [x, z] of [
      [p.x + 2, p.z],
      [p.x - 2, p.z],
      [p.x, p.z + 2],
      [p.x, p.z - 2],
    ]) {
      if (cost.get(x * 10000 + z) <= p.g + 2) continue;
      if (free(p, { x, z })) add({ x, z }, p, p.g + 2);
    }
  }
}
export function followFootpath(w, nav, dt) {
  const { rate, stride } = gait(w);
  const moved = Math.min(nav.length - nav.s, stride * rate * dt);
  nav.s += moved;
  while (nav.index < nav.path.length - 1 && nav.path[nav.index].s < nav.s)
    nav.index++;
  const a = nav.path[nav.index - 1],
    b = nav.path[nav.index];
  const t = (nav.s - a.s) / (b.s - a.s);
  w.x = a.x + (b.x - a.x) * t;
  w.z = a.z + (b.z - a.z) * t;
  w.yaw = bearing(a, b);
  w.progress += moved / stride;
  while (w.progress >= 1 - 1e-9) {
    w.progress = Math.max(0, w.progress - 1);
    w.steps++;
  }
  w.bob = 0.021 * Math.sin(Math.PI * w.progress);
  if (nav.length - nav.s < 1e-9) {
    w.stop();
    if (nav.name === "Garage") w.yaw = -Math.PI / 2;
    return "Arrived";
  }
}
