import { laneSign } from "./world.js";

// The gaps between buildings that run from the pavement into the middle of a
// block, wide enough for a van. `buildings` are { x, z, w, l } of half sizes,
// `shops` the doors on the avenues. An alley is { avenue, side, z, front, wide }:
// `side` is the way its mouth faces, `front` the x of the house fronts.
export function alleys(shops, buildings) {
  const found = [];
  const behind = (s) => buildings.find((b) => Math.abs(b.z - s.z) < 1 && Math.abs(b.x - (s.avenue - s.side * 30)) < 3);
  const rows = new Map();
  for (const s of shops) {
    const key = s.avenue + " " + s.side;
    if (!rows.has(key)) rows.set(key, []);
    rows.get(key).push(s);
  }
  for (const row of rows.values()) {
    row.sort((a, b) => a.z - b.z);
    for (let i = 1; i < row.length; i++) {
      const [a, b] = [row[i - 1], row[i]];
      if (b.z - a.z > 31) continue; // that is a street
      const [p, q] = [behind(a), behind(b)];
      if (!p || !q) continue;
      const from = p.z + p.l,
        to = q.z - q.l,
        wide = to - from;
      if (wide < 3.5) continue;
      const front = a.side > 0 ? Math.min(p.x + p.w, q.x + q.w) : Math.max(p.x - p.w, q.x - q.w);
      found.push({ avenue: a.avenue, side: a.side, z: (from + to) / 2, front, wide });
    }
  }
  return found;
}
// Metres into an alley from the house fronts, or -1 when not in it.
export function depth(alley, p) {
  if (Math.abs(p.z - alley.z) > alley.wide / 2 + 0.4) return -1;
  const d = (alley.front - p.x) * alley.side;
  return d > 0 && d < 26 ? d : -1;
}
export const PULL = 11, // how far in somebody has to be
  PARK = 4.6; // how far in the middle of the van ends up
// Where the van is `t` seconds after it was called: along the avenue, past the
// mouth of the alley, and then in, backwards. `out` plays the way it leaves.
const LANE = 3.2,
  ARRIVE = 4.2,
  REVERSE = 5.2;
const ease = (t) => t * t * (3 - 2 * t);
export const ARRIVAL = ARRIVE + REVERSE + 0.5;
export function vanAt(alley, t) {
  const { avenue, side, z, front } = alley,
    d = side * laneSign, // the way traffic goes on this side of the road
    x0 = avenue - side * LANE,
    past = z + d * 8.5,
    x1 = front - side * PARK;
  const still = (z, reversing = false) => ({ x: x0, z, yaw: d > 0 ? Math.PI : 0, speed: 0, reversing });
  if (t < ARRIVE) {
    const u = Math.max(0, t / ARRIVE),
      e = 1 - (1 - u) ** 2;
    return { ...still(past - d * 62 * (1 - e)), speed: (124 * (1 - u)) / ARRIVE };
  }
  const u = Math.min(1, Math.max(0, (t - ARRIVE - 0.4) / REVERSE));
  if (!u) return still(past, true);
  if (u >= 1) return { x: x1, z, yaw: (-side * Math.PI) / 2, speed: 0, reversing: false };
  // Back along the lane, round the corner, and straight in.
  const corner = 5.4,
    a = past - (z + d * corner),
    straight = Math.abs(a),
    bend = (corner * Math.PI) / 2,
    last = Math.abs(x1 - (x0 - side * corner)),
    total = straight + bend + last,
    s = ease(u) * total,
    speed = (6 * u * (1 - u) * total) / REVERSE;
  if (s < straight) return { ...still(past - d * s, true), speed };
  if (s < straight + bend) {
    const q = (s - straight) / corner; // 0 to a quarter turn
    const from = d > 0 ? Math.PI : 0,
      turn = Math.atan2(Math.sin((-side * Math.PI) / 2 - from), Math.cos((-side * Math.PI) / 2 - from));
    return {
      x: x0 - side * corner * (1 - Math.cos(q)),
      z: z + d * corner * (1 - Math.sin(q)),
      yaw: from + turn * ((q * 2) / Math.PI),
      speed,
      reversing: true,
    };
  }
  return { x: x0 - side * (corner + s - straight - bend), z, yaw: (-side * Math.PI) / 2, speed, reversing: true };
}
