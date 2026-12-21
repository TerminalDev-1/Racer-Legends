import { motorwayEnd, bypasses, airport, junction, segment, expressNodes, roadInfo, cityEast, SHIFT } from "./network.js";
import { laneSign, world, region } from "./world.js";
import { bridgeAt, bridges, wick } from "./river.js";
import { EDGE, SOUTH, lakes, newPlaces, onEstate, speedway, streetName, wayOut, yardAt } from "./districts.js";
export const block = 120,
  east = cityEast,
  north = -2400,
  south = SOUTH;
export const grids = [{ west: 0, east, north, south }];
if (region === "uk") grids.push({ west: 2400 + SHIFT, east: 3000 + SHIFT, north: -2040, south: -840 });
if (region === "uk") grids.push({ west: motorwayEnd.x, east: 4680 + SHIFT, north: -240, south: 240 });
if (wick) grids.push(wick);
export const district = (x, z, r = 0) =>
  grids.find(
    (g) => x >= g.west - 9 + r && x <= g.east + 9 - r && z >= g.north - 9 + r && z <= g.south + 9 - r,
  );
// Block centres, shared by the city mesh and the phone.
export function parkAt(x, z) {
  return (
    (region === "uk" &&
      ((x === 180 && z === 660) || (x === 420 && z === 780) || (x === 4500 + SHIFT && z === -60))) ||
    (region === "uk" && x >= 2400 + SHIFT && (x === 2700 + SHIFT || z === -1500)) ||
    // Eastside Park, around the Kingston Eye, and the green at the end of Elmwood.
    (region === "uk" && ((x === 1140 && (z === -540 || z === -660)) || (x === 1020 && z === -660) || (x === 1260 && z === -540) || (x === 1380 && z === 900))) ||
    (wick && x < 0 && ((x <= -660 && z >= 60 && z <= 420) || (x === -900 && z < -900) || (x === -420 && z === -900) || (x === -300 && z === -1260))) ||
    (x === 420 && z === -300) ||
    lakes.some((l) => l.x === x && l.z === z) ||
    // Squares on the newer side of the other cities.
    (region !== "uk" && ((x === 900 && (z === -540 || z === 300)) || (x === 1020 && z === -1260))) ||
    (region === "pk" && x === 180 && z === -420) ||
    (region === "in" && x === 300 && z === -660) ||
    (region === "us" && x === 420 && z === -420)
  );
}
export const places = {
  Airport: airport,
  ...(region === "uk"
    ? {
        "Big Ben": { x: 117.8, z: -25 },
        "Airport Hotel": { x: 840, z: 120 },
        "South Station": { x: 240, z: 480 },
        "Riverside Gardens": { x: 120, z: 720 },
        "Aviation Museum": { x: 600, z: 840 },
        Hounslow: { x: 4440 + SHIFT, z: 0 },
        "Hounslow Heath": { x: 4560 + SHIFT, z: -120 },
        "West End Market": { x: 4560 + SHIFT, z: 120 },
        "Hampton Court": { x: 2520 + SHIFT, z: -960 },
        "Bushy Park": { x: 2640 + SHIFT, z: -1440 },
        "Twickenham Stadium": { x: 2760 + SHIFT, z: -1920 },
        Surbiton: { x: 2880 + SHIFT, z: -1080 },
        "Richmond Green": { x: 2520 + SHIFT, z: -1800 },
        "New Malden": { x: 2880 + SHIFT, z: -1560 },
        "Kingston Eye": { x: 960, z: -480 },
        "Eastside Park": { x: 1200, z: -600 },
        Elmwood: { x: 1200, z: 480 },
        "Coombe Hill": { x: 1200, z: -1320 },
        "Eden Walk": { x: 840, z: -240 },
        "Kingston University": { x: 360, z: 240 },
        Chessington: { x: 600, z: -2040 },
        "Hampton Wick": { x: -480, z: -360 },
        "Teddington Lock": { x: -240, z: -1200 },
        "Home Park": { x: -720, z: 240 },
      }
    : region === "pk"
      ? {
          "Minar e Pakistan": { x: 240, z: -240 },
          "Badshahi Mosque": { x: 480, z: -600 },
        }
      : region === "in"
        ? {
            "Taj Mahal Palace": { x: 120, z: -240 },
            "Rajabai Clock Tower": { x: 360, z: -480 },
          }
        : {}),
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
  ...newPlaces,
};
export const snap = (n) => Math.round(n / block) * block;
const crossNames = ["Alder Road", "Beech Grove", "Cedar Way", "Linden Road", "Maple Drive", "Oak Lane", "Rowan Road", "Willow Walk", "Hazel Close", "Laurel Road", "Poplar Way", "Sycamore Street", "Holly Lane"];
// The two neighbourhoods on Kingston's east side, where houses are for sale.
// Elmwood is family houses south of the airport, Coombe Hill big detached
// houses up north. Both are block centres.
export const hoods = region === "uk"
  ? [
      { name: "Elmwood", west: 960, east: 1440, north: 240, south: 840, big: false },
      { name: "Coombe Hill", west: 1080, east: 1440, north: -1560, south: -1200, big: true },
      { name: "Berrylands", west: 960, east: 1440, north: 1080, south: 1560, big: false },
    ]
  : [];
export const neighbourhood = (x, z) => hoods.find((h) => x > h.west - 8 && x < h.east + 8 && z > h.north - 8 && z < h.south + 8);
export const hoodBlock = (x, z) => hoods.find((h) => x > h.west && x < h.east && z > h.north && z < h.south);
// Two out of three junctions have traffic lights. The others have stop signs,
// for everybody.
export const stopSigned = (x, z) => ((((x + z) / block) % 3) + 3) % 3 === 2;
export function inside(x, z, r = 0) {
  if (bridgeAt(x, z, r)) return true;
  if (x > east && segment(x, z, r)) return true;
  return !!district(x, z, r) || onEstate(x, z, r);
}
export function road(x, z) {
  if (x < -7 && x > -233 && bridges.some((b) => Math.abs(z - b.z) <= 7.7)) return true;
  if (x > east + 7.6 && segment(x, z, 1.05)) return true;
  if (z > EDGE && (yardAt(x, z) || speedway(x, z, 0.9))) return true;
  return !!district(x, z, 1.2) && Math.min(Math.abs(x - snap(x)), Math.abs(z - snap(z))) <= 7.7;
}
// The speed limit where a car is, and what people call that road. Signs along
// the street, the police, Ara and the dashboard all read it from here.
export function zone({ x, z, yaw = 0 }) {
  const bridge = bridgeAt(x, z);
  if (z > south + 9) return roadInfo(x, z);
  if (z > EDGE + 60 && (region !== "uk" || x <= 728) && x <= east + 8) {
    const vertical = Math.abs(x - snap(x)) < Math.abs(z - snap(z)) || (Math.abs(x - snap(x)) < 8 && Math.abs(Math.cos(yaw)) > 0.7);
    return { name: streetName(vertical, Math.max(0, snap(x) / block), Math.max(EDGE + 120, snap(z))), limit: x > 60 ? 30 : 40 };
  }
  if (bridge) return { name: bridge.name, limit: 30 };
  if (wick && x < -200) {
    const vertical = Math.abs(x - snap(x)) < Math.abs(z - snap(z)) || (Math.abs(x - snap(x)) < 8 && Math.abs(Math.cos(yaw)) > 0.7);
    const i = (snap(x) + 960) / 120,
      j = (snap(z) + 1800) / 120;
    const name = vertical
      ? ["Sandy Lane", "Park Road", "Church Grove", "Station Road", "High Street, Hampton Wick", "Lower Teddington Road", "Barge Walk"][i]
      : [
          "Ferry Road", "Broom Water", "Manor Road", "Twickenham Road", "Kingston Lane", "Teddington Bridge Road", "Bushy Park Road", "Hampton Road",
          "Vicarage Road", "Seymour Road", "Glamorgan Road", "Cedars Road", "Kingston Bridge Road", "School Lane", "Cross Street", "Warner Avenue",
          "Home Park Road", "Pavilion Terrace", "Longwater Road", "Seething Wells Lane", "Portsmouth Way",
        ][j];
    return { name, limit: vertical && x > -250 ? 40 : 30 };
  }
  if (region === "uk" && district(x, z) === grids[2])
    return { name: Math.abs(z) < 8 ? "Hounslow High Street" : "Bath Road", limit: 30 };
  if (region === "uk" && x > 728 && x <= east + 8 && district(x, z) === grids[0]) {
    const vertical = Math.abs(x - snap(x)) < Math.abs(z - snap(z));
    const hood = neighbourhood(x, z);
    const name = vertical
      ? ["Eastern Avenue", "Terminal Way", "Eden Street", "Orchard Road", "Kingsway", "Elm Avenue", "Eastern Parkway"][(snap(x) - 720) / block]
      : crossNames[(((snap(z) + 2400) / block) % crossNames.length + crossNames.length) % crossNames.length];
    return { name, limit: hood ? 20 : z < -1200 ? 50 : 30 };
  }
  if (region === "uk" && x <= east + 8 && z > 360 && z <= EDGE + 60) {
    const vertical = Math.abs(x - snap(x)) < Math.abs(z - snap(z));
    const name = vertical
      ? [
          "Thames Walk",
          "Garden Lane",
          "Station Road",
          "Hotel Drive",
          "Museum Lane",
          "Hangar Lane",
          "South Circular",
        ][snap(x) / block]
      : ["South Road", "Seething Wells Road", "Lido Drive", "Riverside Road", "Museum Way", "Southern Avenue"][
          snap(z) / block - 3
        ];
    return { name, limit: 30 };
  }
  if (grids[1] && district(x, z) === grids[1]) {
    const avenue = Math.abs(x - snap(x)) < Math.abs(z - snap(z));
    const name = avenue
      ? ["Palace Road", "Station Road", "Park Lane", "Queens Road", "High Road", "London Road"][
          (snap(x) - 2400 - SHIFT) / 120
        ]
      : [
          "Whitton Road",
          "Rugby Road",
          "Richmond Road",
          "Manor Road",
          "Broad Street",
          "Park Road",
          "Chestnut Avenue",
          "Victoria Road",
          "Claremont Road",
          "Portsmouth Road",
          "South Lane",
        ][(snap(z) + 2040) / 120];
    return { name, limit: 30 };
  }
  if (x > east + 8) return roadInfo(x, z);
  const near = (n) => Math.abs(n - snap(n)) <= 7.7;
  // At a junction the direction of travel decides which road counts.
  const avenue = near(x) ? !near(z) || Math.abs(Math.cos(yaw)) > 0.7 : !near(z);
  if (x > 472 && x < 728 && z > -8) return { limit: 20, name: "Old Town" };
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
  // Places halfway along an avenue: stop at the kerb outside.
  if (places[name].z % block && district(places[name].x, places[name].z)) {
    const goal = places[name],
      avenue = snap(goal.x);
    if (distance(start, goal) < 0.01) return followRoad(name, [start]);
    const entry = { x: avenue, z: (start.z < goal.z ? Math.floor(goal.z/block) : Math.ceil(goal.z/block))*block };
    const direct = Math.abs(start.x - avenue) <= 7.7;
    const points = direct ? [start] : streetNodes(start, entry);
    const from = points.at(-1);
    if (Math.abs(from.z - goal.z) > 25)
      points.push({
        x: avenue + laneSign * Math.sign(from.z - goal.z) * 2.2,
        z: goal.z + Math.sign(from.z - goal.z) * 20,
      });
    // Straighten along the kerb before stopping at the departures doors.
    if (name === "Airport" && Math.abs(from.z - goal.z) > 25)
      points.push({ x: goal.x, z: goal.z + Math.sign(from.z - goal.z) * 6 });
    return followRoad(name, [...points, goal]);
  }
  return followRoad(name, streetNodes(start, places[name]));
}
export function streetNodes(start, goal) {
  const from = district(start.x, start.z),
    to = district(goal.x, goal.z);
  if (!from && bridgeAt(start.x, start.z)) {
    const { z } = bridgeAt(start.x, start.z),
      west = to === wick,
      way = west ? -1 : 1,
      lane = z + way * laneSign * 2.2;
    const shore = { x: west ? -240 : 0, z, yaw: Math.PI / 2 };
    const rest = streetNodes(shore, goal).slice(1),
      along = Math.abs(shore.x - start.x) > 40 ? [{ x: start.x + way * 20, z: lane }] : [];
    return [start, ...along, ...(rest.length ? [{ x: shore.x, z: lane }, ...rest] : [goal])];
  }
  if (!from) {
    if (onEstate(start.x, start.z)) {
      const path = wayOut(start);
      return [...path, ...streetNodes({ ...path.at(-1), yaw: 0 }, goal).slice(1)];
    }
    const edge = segment(start.x, start.z);
    if (!edge?.name && region !== "uk" && goal === airport) return expressNodes(start, goal);
    const exit = edge?.name
      ? to === grids[1]
        ? edge.east
        : edge.west
      : grids[2] && to === grids[2]
        ? motorwayEnd
        : junction;
    return [
      ...expressNodes(start, exit, edge?.name ? edge : undefined),
      ...streetNodes({ ...exit, yaw: Math.PI / 2 }, goal).slice(1),
    ];
  }
  // Over the river, by the bridge that costs the least driving.
  if (wick && from !== to && (from === wick || to === wick)) {
    const near = from === wick ? -240 : 0,
      far = -240 - near,
      other = from === grids[0] || from === wick ? start : junction;
    const last = to === grids[0] || to === wick ? goal : junction;
    const { z } = bridges.reduce((a, b) => {
      const cost = (e) => Math.abs(other.z - e.z) + 1.01 * Math.abs(last.z - e.z);
      return cost(a) <= cost(b) ? a : b;
    });
    const lane = z + Math.sign(far - near) * laneSign * 2.2;
    const rest = streetNodes({ x: far, z, yaw: Math.PI / 2 }, goal).slice(1);
    return [
      ...streetNodes(start, { x: near, z }).slice(0, -1),
      { x: near, z: lane },
      { x: near + Math.sign(far - near) * 30, z: lane },
      { x: far - Math.sign(far - near) * 30, z: lane },
      ...(rest.length ? [{ x: far, z: lane }, ...rest] : [goal]),
    ];
  }
  if (region !== "uk" && goal === airport)
    return [...streetNodes(start, junction), ...expressNodes(junction, goal).slice(1)];
  if (from !== to && to) {
    if (grids[2] && (from === grids[2] || to === grids[2])) {
      const [entry, exit] = from === grids[2] ? [motorwayEnd, junction] : [junction, motorwayEnd];
      return [
        ...streetNodes(start, entry),
        ...expressNodes(entry, exit).slice(1),
        ...streetNodes({ ...exit, yaw: Math.PI / 2 }, goal).slice(1),
      ];
    }
    // Break equal-distance ties in favour of the road nearest the destination.
    const cost = (e) => Math.abs(start.z - e.west.z) + 1.01 * Math.abs(goal.z - e.west.z);
    const edge = bypasses.reduce((a, b) => (cost(a) <= cost(b) ? a : b));
    const [entry, exit] = from === grids[0] ? [edge.west, edge.east] : [edge.east, edge.west];
    return [
      ...streetNodes(start, entry),
      ...expressNodes(entry, exit, edge).slice(1),
      ...streetNodes({ ...exit, yaw: Math.PI / 2 }, goal).slice(1),
    ];
  }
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
    // Start turning inside the junction, clear of the stopped outer lane.
    const corner = district(b.x,b.z) && Math.abs(b.x-snap(b.x))<8 && Math.abs(b.z-snap(b.z))<8;
    const radius = Math.min(corner?6:13, distance(a, b) * 0.48, distance(b, c) * 0.48);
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
        Math.abs(angle(bearing(path[i], p) - bearing(p, path[i + 2]))) >
        (district(p.x, p.z, -6) ? 0.01 : 0.13),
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
    nav.limit ?? Math.min(60, limitAt(car)) * 0.443,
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
