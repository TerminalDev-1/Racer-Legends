import { region } from "./world.js";
import { SOUTH as TOWN, blockOf } from "./districts.js";

// The river next to town: where the water is, what stands in it, and the ways
// in and out. Drawing, driving, boating and the police all read it from here.
export const WATER = -2.6, // how far the surface lies below the street
  BED = -9.5,
  EAST = -14.6, // the railing on the town side
  WEST = { uk: -225.4, us: -167, pk: -167, in: -900 }[region],
  NORTH = -2392,
  SOUTH = TOWN - 8;
// Across the river, on the far bank.
export const wick = region === "uk" ? { west: -960, east: -240, north: -1800, south: 600 } : null;
// Each one carries an ordinary street over the water.
export const bridges =
  region === "uk"
    ? [
        { z: -360, name: "Kingston Bridge" },
        { z: -1200, name: "Teddington Bridge" },
        { z: 480, name: "Seething Wells Bridge" },
      ]
    : [];
export const SPAN = 42; // metres between the piers of a bridge
export const bridgeAt = (x, z, r = 0) => (x < -7 && x > -233 ? bridges.find((b) => Math.abs(z - b.z) <= 10.6 - r) : undefined);

// Ramps down to the water, wide enough for a car, with a gap in the railing.
export const SLIP = 4, // half the width
  RUN = 20; // metres from the railing to the foot
export const slips = [
  ...[78, -282, -882, -1482, -2082, ...(region === "uk" ? [558] : []), TOWN - 162].map((z) => ({ z, x: EAST, out: -1 })),
  ...(region === "uk" ? [78, -882, -1482].map((z) => ({ z, x: WEST, out: 1 })) : []),
];
// How far along a ramp a point is: 0 at the railing, 1 at its foot.
export function slipAt(x, z, r = 0) {
  for (const s of slips) {
    const along = (x - s.x) * s.out;
    if (Math.abs(z - s.z) <= SLIP - r && along > -7.2 && along < RUN) return { slip: s, along };
  }
}
const FOOT = WATER - 1.1;
export const slipHeight = (along) => (along <= 0 ? 0 : (FOOT * Math.min(RUN, along)) / RUN);

// Everything solid that stands in the water, as boxes { x, z, w, l } of half sizes.
export const obstacles = [];
const box = (x, z, w, l) => obstacles.push({ x, z, w: w / 2, l: l / 2 });
for (const z of [-780, -660]) {
  box(-38, z - 39, 46, 5);
  for (const x of [-24, -34, -44, -54]) for (const side of [-1, 1]) box(x, z - 39 + side * 10, 3.4, 11.2);
}
box(-61, -2220 - 39, 92, 5);
// The container ship on its berth beside the docks.
export const berth = { x: -33, z: blockOf("docks").z + 52, w: 20, l: 128 };
box(berth.x, berth.z, berth.w, berth.l);
for (const b of bridges) for (let x = EAST - SPAN; x > WEST + 10; x -= SPAN) box(x, b.z, 3.4, 23.5);

// Whether a round hull of radius r floats freely there.
export function afloat(x, z, r = 1.6) {
  if (z < NORTH + r || z > SOUTH - r) return false;
  if (x > EAST - 0.5 - r || x < WEST + 0.5 + r) return false;
  return !obstacles.some((o) => Math.abs(x - o.x) < o.w + r && Math.abs(z - o.z) < o.l + r);
}

// The railing in front of a car, if it is heading for the water fast enough to
// go through. `v` is metres per second along `yaw`.
export const BREAK = 4;
export function launch({ x, z, yaw }, v, reverse = false) {
  const way = reverse ? -1 : 1,
    vx = -Math.sin(yaw) * v * way,
    vz = -Math.cos(yaw) * v * way;
  const over = bridgeAt(x, z);
  const edge = over
    ? { nx: 0, nz: Math.sign(z - over.z || vz) || 1, at: over.z, reach: 10.9 }
    : x > EAST && x < -4 && z > NORTH && z < SOUTH
      ? { nx: -1, nz: 0, at: EAST }
      : region === "uk" && x < WEST && x > -236 && z > wick.north - 9 && z < wick.south + 9
        ? { nx: 1, nz: 0, at: WEST }
        : null;
  if (!edge) return null;
  const toward = vx * edge.nx + vz * edge.nz;
  if (toward < BREAK) return null;
  // Where it meets the railing, carrying straight on.
  const left = edge.nx ? (edge.at - x) * edge.nx : edge.reach - (z - edge.at) * edge.nz;
  if (left < -1) return null;
  const t = Math.max(0, left) / toward;
  const hit = { x: edge.nx ? edge.at : x + vx * t, z: edge.nx ? z + vz * t : edge.at + edge.reach * edge.nz };
  return { normal: { x: edge.nx, z: edge.nz }, hit, toward, bridge: over ?? null };
}

// ---- The surface ------------------------------------------------------------
// The very same swell that the shader draws, so a hull rides what you see.
const salt = region === "in" ? 1.9 : 1;
export const waves = [
  { x: 0.28, z: 0.96, length: 17, amp: 0.05 * salt, speed: 2.1 },
  { x: -0.62, z: 0.78, length: 9.3, amp: 0.034 * salt, speed: 1.7 },
  { x: 0.91, z: 0.41, length: 5.6, amp: 0.02 * salt, speed: 1.5 },
  { x: -0.25, z: -0.97, length: 3.4, amp: 0.011 * salt, speed: 1.25 },
].map((w) => ({ ...w, k: (2 * Math.PI) / w.length }));
export function surface(x, z, t, rough = 0) {
  let y = 0,
    sx = 0,
    sz = 0;
  for (const w of waves) {
    const a = w.amp * (1 + 1.6 * rough),
      p = (w.x * x + w.z * z) * w.k + t * w.speed;
    y += a * Math.sin(p);
    const d = a * w.k * Math.cos(p);
    sx += d * w.x;
    sz += d * w.z;
  }
  return { y: WATER + y, sx, sz };
}
// The nearest place to drive ashore.
export function landing(p) {
  return slips.reduce((a, b) => (Math.hypot(a.x - p.x, a.z - p.z) <= Math.hypot(b.x - p.x, b.z - p.z) ? a : b));
}
