import { airport, junction, segment, expressNodes, roadInfo } from "./network.js";
import { laneSign, world, region } from "./world.js";
export const block = 120,
  east = 720,
  north = -2400,
  south = 360;
// Block centres, shared by the city mesh and the phone.
export function parkAt(x, z) {
  return (
    (x === 420 && z === -300) ||
    (region === "pk" && x === 180 && z === -420) ||
    (region === "in" && x === 300 && z === -660) ||
    (region === "us" && x === 420 && z === -420)
  );
}
export const places = {
  Airport: airport,
  [world.sights[0]]: { x: 240, z: 0 },
  [world.sights[1]]: { x: 0, z: -360 },
  [world.sights[2]]: { x: 360, z: -240 },
  [world.sights[3]]: { x: 480, z: -1080 },
  [world.sights[4]]: { x: 120, z: 0 },
  Garage: { x: 127, z: -60 },
  "City Center": { x: 360, z: -360 },
  Marina: { x: 0, z: -720 },
  "Central Park": { x: 480, z: -240 },
  "Old Town": { x: 600, z: 120 },
  "North Pier": { x: 0, z: -2280 },
  [world.river]: { x: 0, z: 0 },
};
export const snap = (n) => Math.round(n / block) * block;
export function inside(x, z, r = 0) {
  if (x > east + 8 && segment(x, z, r)) return true;
  return x >= -9 + r && x <= east + 9 - r && z >= north - 9 + r && z <= south + 9 - r;
}
export function road(x, z) {
  if (x > east + 7.6 && segment(x, z, 1.05)) return true;
  return inside(x, z, 1.2) && Math.min(Math.abs(x - snap(x)), Math.abs(z - snap(z))) <= 7.7;
}
// The speed limit where a car is, and what people call that road. Signs along
// the street, the police, Nova and the dashboard all read it from here.
export function zone({ x, z, yaw = 0 }) {
  if (x > east + 8) return roadInfo(x, z);
  const near = (n) => Math.abs(n - snap(n)) <= 7.7;
  // At a junction the direction of travel decides which road counts.
  const avenue = near(x) ? !near(z) || Math.abs(Math.cos(yaw)) > 0.7 : !near(z);
  if (x > 472 && z > -8) return { limit: 20, name: "Old Town" };
  if (x > 232 && x < 488 && z > -488 && z < -232) return { limit: 20, name: "City Center" };
  if (!avenue) return { limit: 30, name: "the cross streets" };
  if (x < 60) return { limit: 40, name: world.river };
  return z < -1200 ? { limit: 50, name: "the northern avenues" } : { limit: 30, name: "the avenues" };
}
export const limitAt = (car) => zone(car).limit;
export const distance = (a, b) => Math.hypot(b.x - a.x, b.z - a.z);
const mix = (a, b, t) => ({
  x: a.x + (b.x - a.x) * t,
  z: a.z + (b.z - a.z) * t,
});
export const bearing = (a, b) => Math.atan2(a.x - b.x, a.z - b.z);
export const angle = (a) => Math.atan2(Math.sin(a), Math.cos(a));

// Join the nearest street, then round the corners of the two-axis route.
export function route(start, name) {
  if (start.x > east + 8 && name !== "Airport") {
    const local = route({ ...junction, yaw: Math.PI / 2 }, name);
    return followRoad(name, [...expressNodes(start, junction), ...local.nodes]);
  }
  if (name === "Garage") {
    const goal = places.Garage;
    if (distance(start, goal) < 0.01) return followRoad(name, [start]);
    const entry = { x: 120, z: start.z < goal.z ? -120 : 0 };
    const direct = Math.abs(start.x - 120) <= 7.7;
    const points = direct ? [start] : streetNodes(start, entry);
    const from = points.at(-1);
    if (Math.abs(from.z - goal.z) > 25)
      points.push({
        x: 120 + laneSign * Math.sign(from.z - goal.z) * 2.2,
        z: goal.z + Math.sign(from.z - goal.z) * 20,
      });
    return followRoad(name, [...points, goal]);
  }
  return followRoad(name, streetNodes(start, places[name]));
}
export function streetNodes(start, goal) {
  if (goal === airport) {
    if (start.x > east + 8) return expressNodes(start, goal);
    return [...streetNodes(start, junction), ...expressNodes(junction, goal).slice(1)];
  }
  if (start.x > east + 8)
    return [
      ...expressNodes(start, junction),
      ...streetNodes({ ...junction, yaw: Math.PI / 2 }, goal).slice(1),
    ];
  const x = snap(start.x),
    z = snap(start.z);
  const dx = goal.x - start.x,
    dz = goal.z - start.z;
  const vertical =
    Math.abs(start.x - x) <= 7.7 &&
    (Math.abs(start.z - z) > 7.7 || (goal.z !== z && (goal.x === x || Math.abs(Math.cos(start.yaw)) > 0.7)));
  const nodes = [{ x: start.x, z: start.z }];
  // Follow the local lane on long straights, merging gently from a manual start.
  const laneX = x - Math.sign(dz) * laneSign * 2.2,
    laneZ = z + Math.sign(dx) * laneSign * 2.2;
  const via = [];
  if (vertical) {
    if (Math.abs(dz) > 80) via.push({ x: laneX, z: start.z + Math.sign(dz) * 35 });
    if (goal.x !== x) via.push({ x: laneX, z: goal.z + Math.sign(dx) * laneSign * 2.2 });
    else if (Math.abs(dz) > 80) via.push({ x: laneX, z: goal.z - Math.sign(dz) * 35 });
    if (Math.abs(dx) > 80)
      via.push({
        x: goal.x - Math.sign(dx) * 35,
        z: goal.z + Math.sign(dx) * laneSign * 2.2,
      });
  } else {
    if (Math.abs(dx) > 80) via.push({ x: start.x + Math.sign(dx) * 35, z: laneZ });
    if (goal.z !== z) via.push({ x: goal.x - Math.sign(dz) * laneSign * 2.2, z: laneZ });
    else if (Math.abs(dx) > 80) via.push({ x: goal.x - Math.sign(dx) * 35, z: laneZ });
    if (Math.abs(dz) > 80)
      via.push({
        x: goal.x - Math.sign(dz) * laneSign * 2.2,
        z: goal.z - Math.sign(dz) * 35,
      });
  }
  for (const point of [...via, goal]) {
    if (distance(nodes.at(-1), point) > 0.001) nodes.push(point);
  }
  return nodes;
}
export function followRoad(name, waypoints) {
  const nodes = [];
  for (const { x, z } of waypoints)
    if (!nodes.length || distance(nodes.at(-1), { x, z }) > 0.001) nodes.push({ x, z });
  const points = [nodes[0]];
  for (let i = 1; i < nodes.length - 1; i++) {
    const a = nodes[i - 1],
      b = nodes[i],
      c = nodes[i + 1];
    const radius = Math.min(13, distance(a, b) * 0.48, distance(b, c) * 0.48);
    const p = mix(b, a, radius / distance(a, b)),
      q = mix(b, c, radius / distance(b, c));
    for (let j = 0; j <= 12; j++) {
      const t = j / 12;
      points.push(mix(mix(p, b, t), mix(b, q, t), t));
    }
  }
  if (nodes.length > 1) points.push(nodes.at(-1));
  let length = 0;
  const path = points.map((p, i) => ({
    ...p,
    s: (length += i ? distance(points[i - 1], p) : 0),
  }));
  function at(s) {
    let i = 1,
      hi = path.length;
    while (i < hi) {
      const mid = (i + hi) >>> 1;
      if (path[mid].s < s) i = mid + 1;
      else hi = mid;
    }
    if (i === path.length) return path.at(-1);
    const a = path[i - 1],
      b = path[i];
    return mix(a, b, (s - a.s) / (b.s - a.s));
  }
  const bends = path
    .slice(1, -1)
    .filter(
      (p, i) =>
        Math.abs(angle(bearing(path[i], p) - bearing(p, path[i + 2]))) > (p.x <= east + 15 ? 0.01 : 0.13),
    );
  return { name, goal: path.at(-1), nodes, path, length, s: 0, at, bends };
}
export function autopilot(car, nav, speed, dt) {
  const remaining = nav.length - nav.s;
  if (nav.s === 0 && remaining > 0.01) {
    const delta = angle(bearing(car, nav.at(3)) - car.yaw);
    if (Math.abs(delta) > 0.12) {
      car.yaw += Math.sign(delta) * Math.min(Math.abs(delta), dt * 1.6);
      return Math.max(0, speed - 25 * dt);
    }
  }
  const next = nav.bends.find((p) => p.s >= nav.s);
  const turnLimit = next ? Math.sqrt(36 + 7 * (next.s - nav.s)) : Infinity;
  const target = Math.min(
    nav.limit ?? limitAt(car) * 0.443,
    turnLimit,
    nav.through ? Infinity : Math.sqrt(7 * remaining),
  );
  const v = Math.max(speed / 3.6 - 6 * dt, Math.min(speed / 3.6 + 3.6 * dt, target));
  nav.s = Math.min(nav.length, nav.s + v * dt);
  const pos = nav.at(nav.s);
  const yaw = bearing(nav.at(Math.max(0, nav.s - 0.1)), nav.at(Math.min(nav.length, nav.s + 3)));
  if (remaining > 0.001) car.yaw += Math.max(-2.6 * dt, Math.min(2.6 * dt, angle(yaw - car.yaw)));
  car.x = pos.x;
  car.z = pos.z;
  return nav.s === nav.length && !nav.through ? 0 : v * 3.6;
}
