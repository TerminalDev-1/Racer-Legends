// Solid shapes as distances: negative inside, positive outside, in metres.
// Everything takes plain numbers, because the mesher asks millions of times.
export const clamp = (v, a = 0, b = 1) => (v < a ? a : v > b ? b : v);
export const step = (a, b, v) => {
  const t = clamp((v - a) / (b - a));
  return t * t * (3 - 2 * t);
};
export const mix = (a, b, t) => a + (b - a) * t;
export const sphere = (x, y, z, r) => Math.hypot(x, y, z) - r;
export function ellipsoid(x, y, z, a, b, c) {
  const k = Math.sqrt((x / a) ** 2 + (y / b) ** 2 + (z / c) ** 2);
  if (k < 1e-6) return -Math.min(a, b, c);
  const g = Math.sqrt((x / (a * a)) ** 2 + (y / (b * b)) ** 2 + (z / (c * c)) ** 2);
  return (k * (k - 1)) / g;
}
// From one point to another, with a radius at each end.
export function cone(x, y, z, ax, ay, az, bx, by, bz, ra, rb = ra) {
  const dx = bx - ax,
    dy = by - ay,
    dz = bz - az;
  const t = clamp(((x - ax) * dx + (y - ay) * dy + (z - az) * dz) / (dx * dx + dy * dy + dz * dz));
  return Math.hypot(x - ax - dx * t, y - ay - dy * t, z - az - dz * t) - mix(ra, rb, t);
}
export function box(x, y, z, a, b, c, r = 0) {
  const u = Math.abs(x) - a + r,
    v = Math.abs(y) - b + r,
    w = Math.abs(z) - c + r;
  return Math.hypot(Math.max(u, 0), Math.max(v, 0), Math.max(w, 0)) + Math.min(Math.max(u, v, w), 0) - r;
}
export const torus = (x, y, z, R, r) => Math.hypot(Math.hypot(x, y) - R, z) - r;
export const join = (a, b, k) => {
  if (!k) return Math.min(a, b);
  const h = Math.max(k - Math.abs(a - b), 0) / k;
  return Math.min(a, b) - h * h * k * 0.25;
};
export const cut = (a, b, k) => -join(-a, b, k); // a without b
export const meet = (a, b, k) => -join(-a, -b, k);
export function turn(u, v, a) {
  const c = Math.cos(a),
    s = Math.sin(a);
  return [u * c - v * s, u * s + v * c];
}

const hash = (x, y, z) => {
  let h = (Math.imul(x, 374761393) + Math.imul(y, 668265263) + Math.imul(z, 2147483647)) | 0;
  h = Math.imul(h ^ (h >>> 13), 1274126177);
  return ((h ^ (h >>> 16)) >>> 0) / 4294967295;
};
// Smooth noise between -1 and 1.
export function noise(x, y, z) {
  const i = Math.floor(x),
    j = Math.floor(y),
    k = Math.floor(z);
  let u = x - i,
    v = y - j,
    w = z - k;
  u = u * u * (3 - 2 * u);
  v = v * v * (3 - 2 * v);
  w = w * w * (3 - 2 * w);
  const n = (a, b, c) => hash(i + a, j + b, k + c);
  return (
    2 *
      mix(
        mix(mix(n(0, 0, 0), n(1, 0, 0), u), mix(n(0, 1, 0), n(1, 1, 0), u), v),
        mix(mix(n(0, 0, 1), n(1, 0, 1), u), mix(n(0, 1, 1), n(1, 1, 1), u), v),
        w,
      ) -
    1
  );
}
// Cloth does not wave, it creases: round backs with sharp valleys in between.
export const crease = (x, y, z) => 1 - 2 * Math.abs(noise(x, y, z)) ** 0.8;
