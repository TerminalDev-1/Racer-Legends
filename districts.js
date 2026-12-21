import { region } from "./world.js";

// The South Quarter: six new rows of blocks below the old edge of town, in
// every country, with a race circuit in the fields beyond it. This file knows
// where everything stands; quarter.js and speedway.js draw it.
export const EDGE = region === "uk" ? 960 : 360, // where the city used to end
  SOUTH = EDGE + 720;

const local = {
  uk: {
    docks: "Thames Docks", market: "Surbiton Night Market", bus: "Cromwell Road Bus Station", hospital: "Kingston Hospital",
    police: "Kingston Police Station", scrap: "Vic’s Scrapyard", fair: "Riverside Funfair", coaster: "Thunder Mile",
    fire: "Surbiton Fire Station", stadium: "Kingsmeadow Stadium", lake: "Tolworth Lake", speedway: "Thames Speedway",
    ship: "THAMES TRADER",
  },
  pk: {
    docks: "Ravi Dry Port", market: "Food Street", bus: "Lari Adda", hospital: "Mayo Hospital",
    police: "Civil Lines Police Station", scrap: "Bilal Ganj Scrapyard", fair: "Joyland", coaster: "Toofan",
    fire: "Rescue Station", stadium: "Gaddafi Stadium", lake: "Greater Iqbal Lake", speedway: "Ravi Speedway",
    ship: "RAVI STAR",
  },
  in: {
    docks: "Sassoon Docks", market: "Chor Bazaar", bus: "Dadar Bus Depot", hospital: "KEM Hospital",
    police: "Colaba Police Station", scrap: "Kurla Scrapyard", fair: "Juhu Funfair", coaster: "Monsoon",
    fire: "Byculla Fire Station", stadium: "Wankhede Stadium", lake: "Powai Lake", speedway: "Marine Speedway",
    ship: "KONKAN QUEEN",
  },
  us: {
    docks: "Red Hook Terminal", market: "Canal Street Market", bus: "Port Authority", hospital: "Bellevue Hospital",
    police: "One Police Plaza", scrap: "Willets Point Scrapyard", fair: "Coney Island", coaster: "Cyclone",
    fire: "Engine 54 Firehouse", stadium: "Yankee Stadium", lake: "Prospect Lake", speedway: "Hudson Speedway",
    ship: "HUDSON TRADER",
  },
}[region];
export const names = local;

// Streets in the new quarter, from the river inland and from the old edge down.
const streets = {
  uk: [["Thames Walk", "Garden Lane", "Station Road", "Hotel Drive", "Museum Lane", "Hangar Lane", "South Circular"],
    ["Dock Road", "Ewell Road", "Hook Road", "Lakeside", "Fairfield Way", "Speedway Road"]],
  pk: [["Ravi Road", "Circular Road", "Mall Road", "Jail Road", "Ferozepur Road", "Canal Bank Road", "Multan Road", "Raiwind Road", "Defence Road", "Ring Road"],
    ["Port Road", "Gowalmandi Road", "Abbot Road", "Lake Road", "Joyland Road", "Speedway Road"]],
  in: [["Marine Drive", "Colaba Causeway", "MG Road", "Hill Road", "Linking Road", "SV Road", "LBS Marg", "Link Road", "Eastern Express", "Palm Beach Road"],
    ["Dock Road", "Mohammed Ali Road", "Tilak Road", "Powai Road", "Juhu Tara Road", "Speedway Road"]],
  us: [["West Street", "Broadway", "Hudson Street", "Canal Street", "Bowery", "Lafayette Street", "Flatbush Avenue", "Ocean Parkway", "Bedford Avenue", "Atlantic Avenue"],
    ["Van Brunt Street", "Grand Street", "Delancey Street", "Prospect Drive", "Surf Avenue", "Speedway Road"]],
}[region];
export const streetName = (vertical, i, z) => (vertical ? streets[0][i] : streets[1][Math.round((z - EDGE) / 120) - 1]);

// Each block by its middle, with the point on the street its name leads to.
const at = (row) => EDGE + 60 + 120 * row;
export const quarter = [
  { kind: "docks", x: 60, z: at(1), stop: { x: 120, z: at(1) } },
  { kind: "docks2", x: 60, z: at(2) },
  { kind: "market", x: 300, z: at(0), stop: { x: 360, z: at(0) } },
  { kind: "bus", x: 540, z: at(0), stop: { x: 480, z: at(0) } },
  { kind: "hospital", x: 420, z: at(1), stop: { x: 480, z: at(1) } },
  { kind: "police", x: 660, z: at(1), stop: { x: 600, z: at(1) } },
  { kind: "scrap", x: 180, z: at(2), stop: { x: 240, z: at(2) } },
  { kind: "fair", x: 420, z: at(3), stop: { x: 360, z: at(3) } },
  { kind: "coaster", x: 540, z: at(3), stop: { x: 600, z: at(3) } },
  { kind: "fire", x: 660, z: at(3), stop: { x: 720, z: at(3) } },
  { kind: "stadium", x: 180, z: at(4), stop: { x: 240, z: at(4) } },
].map((q) => ({
  ...q,
  name: names[q.kind],
  // By the kerb on their own side of the avenue.
  ...(q.stop && { stop: { x: q.stop.x + Math.sign(q.x - q.stop.x) * 4.6, z: q.stop.z } }),
}));
export const blockOf = (kind) => quarter.find((q) => q.kind === kind);
export const quarterAt = (x, z) => quarter.find((q) => q.x === x && q.z === z)?.kind;
export const lakes = [{ x: 420, z: at(2) }, { x: 540, z: at(2) }];
export const newPlaces = {
  ...Object.fromEntries(quarter.filter((q) => q.stop).map((q) => [q.name, q.stop])),
  [names.lake]: { x: 480, z: at(2) },
  [names.speedway]: { x: 360, z: SOUTH },
};

// ---- Yards -----------------------------------------------------------------
// Blocks you can drive into. `gates` open onto the streets around the block,
// `solid` is [u, v, w, l] of whatever stands in the way, in metres from the
// middle. The meshes are built from the very same lists.
export const HALF = 46; // from the middle of a yard to its fence
const GATE = 7;
const stacks = (list) => list.map(([u, v, w, l, h]) => [u, v, w, l, h]);
export const yards = [
  {
    kind: "docks", gates: [["e", 0], ["s", 8]],
    // Containers are 12.2 by 2.44 m; h counts how many are piled up.
    solid: stacks([[-20, -41, 38, 5, 3], [26, -41, 26, 5, 2], [-43.4, -8, 5, 38, 4], [-43.4, 32, 5, 26, 2], [-14, 41, 26, 5, 3], [36, 41, 13, 5, 2], [40, -24, 5, 13, 1]]),
  },
  {
    kind: "docks2", gates: [["n", 8], ["e", 0]],
    solid: stacks([[-26, 34, 38, 18, 0], [-43.4, -22, 5, 38, 3], [-22, -18, 13, 5, 2], [-22, -4, 26, 5, 3], [16, 20, 26, 5, 2], [27, -30, 13, 5, 3], [34, 36, 13, 5, 1]]),
  },
  {
    kind: "scrap", gates: [["e", 0], ["w", 0]],
    solid: [[-25, -34, 34, 16], [22, -36, 24, 12], [-30, 32, 22, 20], [6, 36, 18, 12], [34, 30, 14, 18], [-4, -8, 7, 7]],
  },
  { kind: "bus", gates: [["w", 0], ["e", 0]], solid: [[0, -36, 80, 16], [0, 20, 60, 5], [0, 36, 60, 5], [0, -14, 60, 5], [-14, -18.2, 11.4, 2.8], [12, -18.2, 11.4, 2.8], [-6, 24.4, 11.4, 2.8], [14, 15.8, 11.4, 2.8]] },
  { kind: "police", gates: [["w", 0]], solid: [[14, 0, 56, 74], [-14.8, -30, 3, 6], [-36, -36.9, 4.9, 2.1], [-36, -33.5, 4.9, 2.1], [-36, -26.7, 4.9, 2.1], [-36, -19.9, 4.9, 2.1]] },
  { kind: "hospital", gates: [["e", 0]], solid: [[-14, 0, 58, 78], [34, -34, 2.2, 5], [34, 32, 2.2, 5]] },
  { kind: "fire", gates: [["e", 0]], solid: [[-16, 0, 52, 66], [27, -24, 9, 2.8], [27, -36, 9, 2.8]] },
].map((y) => {
  const { x, z } = blockOf(y.kind);
  return { ...y, x, z };
});
const yardOf = new Map(yards.map((y) => [y.x + "," + y.z, y]));
// Whether a point is on open ground inside a yard or on the ramp of a gate.
export function yardAt(x, z, r = 0.9) {
  const y = yardOf.get((Math.floor(x / 120) * 120 + 60) + "," + (Math.floor(z / 120) * 120 + 60));
  if (!y) return null;
  const u = x - y.x,
    v = z - y.z;
  if (Math.abs(u) > HALF - r || Math.abs(v) > HALF - r) {
    const gate = y.gates.some(([side, at]) => {
      const out = side === "e" ? u : side === "w" ? -u : side === "s" ? v : -v,
        along = side === "e" || side === "w" ? v : u;
      return out > 0 && Math.abs(along - at) < GATE - r;
    });
    return gate ? y : null;
  }
  return y.solid.some(([a, b, w, l]) => Math.abs(u - a) < w / 2 + r && Math.abs(v - b) < l / 2 + r) ? null : y;
}

// ---- The circuit -----------------------------------------------------------
export const TRACK = 7.5, // half the tarmac
  VERGE = 12, // how far a car can stray before the barrier
  gate = { x: 360, z: SOUTH }; // where Hotel Drive runs into it
// Control points in metres from the old city corner, clockwise from the line.
const outline = [
  [250, 130], [340, 130], [440, 130], [540, 130], [640, 137], [716, 176], [728, 248], [676, 300],
  [596, 290], [530, 246], [456, 232], [404, 272], [424, 336], [508, 366], [556, 420], [512, 478],
  [408, 492], [296, 486], [190, 470], [104, 420], [82, 346], [116, 290], [150, 242], [132, 192], [168, 144],
].map(([x, z]) => ({ x, z: SOUTH + z }));
const mix4 = (a, b, c, d, t) => 0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t * t * t);
export const circuit = (() => {
  const raw = [],
    n = outline.length;
  for (let i = 0; i < n; i++) {
    const [a, b, c, d] = [-1, 0, 1, 2].map((k) => outline[(i + k + n) % n]);
    for (let j = 0; j < 40; j++) raw.push({ x: mix4(a.x, b.x, c.x, d.x, j / 40), z: mix4(a.z, b.z, c.z, d.z, j / 40) });
  }
  // Even steps of about four metres.
  let total = 0;
  const reach = raw.map((p, i) => {
    const q = raw[(i + 1) % raw.length],
      here = total;
    total += Math.hypot(q.x - p.x, q.z - p.z);
    return here;
  });
  const count = Math.round(total / 4),
    nodes = [];
  for (let k = 0, i = 0; k < count; k++) {
    const s = (k * total) / count;
    while (i < raw.length - 1 && reach[i + 1] <= s) i++;
    const p = raw[i],
      q = raw[(i + 1) % raw.length],
      t = (s - reach[i]) / ((reach[i + 1] ?? total) - reach[i]);
    nodes.push({ x: p.x + (q.x - p.x) * t, z: p.z + (q.z - p.z) * t, s });
  }
  const step = total / count;
  const at = (s) => {
    const t = ((((s % total) + total) % total) / step) % count,
      i = Math.floor(t),
      p = nodes[i],
      q = nodes[(i + 1) % count];
    return { x: p.x + (q.x - p.x) * (t - i), z: p.z + (q.z - p.z) * (t - i), yaw: Math.atan2(p.x - q.x, p.z - q.z) };
  };
  // How sharp it is there, as one over the radius. Positive to the left.
  const bend = (s) => {
    const a = at(s - 6).yaw,
      b = at(s + 6).yaw;
    return Math.atan2(Math.sin(b - a), Math.cos(b - a)) / 12;
  };
  const cells = new Map(),
    SIZE = 24;
  nodes.forEach((p, i) => {
    for (let u = -1; u <= 1; u++)
      for (let v = -1; v <= 1; v++) {
        const key = (Math.floor(p.x / SIZE) + u) * 10000 + Math.floor(p.z / SIZE) + v;
        if (!cells.has(key)) cells.set(key, []);
        cells.get(key).push(i);
      }
  });
  // The closest point of the centre line, within a cell or so of it.
  function nearest(x, z) {
    let best = null;
    for (const i of cells.get(Math.floor(x / SIZE) * 10000 + Math.floor(z / SIZE)) ?? []) {
      const p = nodes[i],
        q = nodes[(i + 1) % count],
        ux = q.x - p.x,
        uz = q.z - p.z,
        t = Math.max(0, Math.min(1, ((x - p.x) * ux + (z - p.z) * uz) / (ux * ux + uz * uz))),
        dx = x - p.x - ux * t,
        dz = z - p.z - uz * t,
        d = Math.hypot(dx, dz);
      if (!best || d < best.d) best = { d, s: p.s + t * step, side: Math.sign(ux * dz - uz * dx) || 1 };
    }
    return best;
  }
  return { nodes, length: total, step, at, bend, nearest };
})();
const entry = { x: 360, from: SOUTH, to: SOUTH + 130 };
export const paddock = { west: 372.7, east: 452, north: SOUTH + 34, south: SOUTH + 98 };
// Where a car can go: the track and its verge, the road in and the paddock.
export function speedway(x, z, r = 0) {
  if (z < SOUTH + 5 || z > SOUTH + 540 || x < 20 || x > 800) return false;
  if (Math.abs(x - entry.x) < 7.7 - r && z < entry.to) return true;
  if (x > entry.x && x < paddock.east - r && z > paddock.north + r && z < paddock.south - r && x < paddock.east) {
    if (x > paddock.west + r) return true;
    if (Math.abs(z - (paddock.north + paddock.south) / 2) < 8 - r) return true;
  }
  const near = circuit.nearest(x, z);
  return !!near && near.d < VERGE - r;
}
// The whole estate, for walking about, the terrain and the map.
export const estate = { west: 30, east: 790, north: SOUTH + 9, south: SOUTH + 540 };
export const onEstate = (x, z, r = 0) => x > estate.west + r && x < estate.east - r && z >= estate.north - 1 && z < estate.south - r;
// Back to the gate from anywhere on the circuit, the way the cars go round.
export function wayOut({ x, z }) {
  if (Math.abs(x - entry.x) < 7.7 && z < entry.to - 14) return [{ x, z }, { x: 360, z: SOUTH }];
  if (x > entry.x && x < paddock.east + 1 && z < paddock.south + 1 && z > paddock.north - 1) {
    const mid = (paddock.north + paddock.south) / 2;
    return [{ x, z }, { x: 382, z: mid }, { x: 360, z: mid }, { x: 360, z: SOUTH }];
  }
  const near = circuit.nearest(x, z),
    home = circuit.nearest(entry.x, entry.to).s,
    path = [{ x, z }];
  const left = (((home - (near?.s ?? home)) % circuit.length) + circuit.length) % circuit.length;
  for (let d = 24; d < left - 12; d += 12) path.push(circuit.at((near?.s ?? home) + d));
  path.push({ x: 360, z: entry.to - 16 }, { x: 360, z: SOUTH });
  return path.map(({ x, z }) => ({ x, z }));
}
