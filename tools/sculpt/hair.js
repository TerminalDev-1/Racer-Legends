// Hair, beards and everything worn on a head, in the same frame as the head.
import { box, clamp, cone, cut, ellipsoid, join, meet, mix, noise, sphere, step, turn } from "./sdf.js";

// Strands run out from the crown. `g` is which strand, `l` how far along it.
export const strand = (x, y, f) => {
  const a = Math.atan2(x, f + 0.032),
    l = Math.hypot(x, f + 0.032, y - 0.262);
  return { a, l };
};
const locks = (x, y, f, depth, size = 1) => {
  const { a, l } = strand(x, y, f);
  const bend = a * 9 * size + 1.2 * noise(a * 3, l * 16, 1.7);
  return depth * (0.62 * noise(bend, l * 22, 4.1) + 0.38 * noise(bend * 2.7, l * 34, 9.2));
};
export const styles = {
  crop: { side: 0.0065, top: 0.0175, quiff: 0.011, depth: 0.0034 },
  side: { side: 0.0095, top: 0.023, quiff: 0.014, part: true, depth: 0.004 },
  under: { side: 0.0068, top: 0.0015, quiff: 0, depth: 0.0022 }, // beneath a hat
  underBun: { side: 0.0068, top: 0.0015, quiff: 0, depth: 0.0018, bun: true },
  buzz: { side: 0.0026, top: 0.0042, quiff: 0, depth: 0.0006 },
  curls: { side: 0.012, top: 0.026, quiff: 0.006, depth: 0.006, curl: true },
  thin: { side: 0.0075, top: 0.0055, quiff: 0, depth: 0.0022 },
  bun: { side: 0.0075, top: 0.0125, quiff: 0.002, depth: 0.0022, bun: true },
  long: { side: 0.017, top: 0.0185, quiff: 0.004, depth: 0.0036, long: 0.22, part: true },
  bob: { side: 0.02, top: 0.021, quiff: 0.004, depth: 0.0036, long: 0.085, part: true },
};
// Whatever lies under the skin does not need a mesh.
export const above = (h, d) => (x, y, z) => h.solid(x, y, -z) > -0.0026 || d(x, y, z) < -0.004;
export function hair(h, name) {
  const s = styles[name];
  return (x, y, z) => {
    const f = -z,
      ax = Math.abs(x);
    const edge = h.scalp(x, y, f),
      up = step(0.19, 0.235, y + 0.12 * f);
    let t = mix(s.side * step(0.07, 0.15, y) + 0.0018, s.top, up);
    t += s.quiff * step(0.0, 0.06, f) * step(0.218, 0.25, y) * (1 - 0.35 * step(0.02, 0.06, ax));
    if (s.part) {
      const line = x - 0.031 + 0.1 * (f - 0.05);
      t *= 1 - 0.5 * Math.exp(-((line / 0.0035) ** 2)) * up;
      t += 0.005 * step(0.01, -0.03, line) * up;
    }
    if (name === "thin") t *= 1 - 0.85 * step(0.225, 0.25, y) * step(-0.08, -0.02, f);
    // It lies flat at the hairline and only then gets its full height.
    const tuck = step(-0.003, 0.008, edge);
    t = Math.min(t, 0.0014 + t * step(0, name === "buzz" ? 0.02 : 0.045, edge));
    const wild = s.curl ? 0.006 * noise(x * 95, y * 95, f * 95) + 0.003 * noise(x * 190, y * 190, f * 190) : locks(x, y, f, s.depth * (0.5 + 0.5 * up));
    let d = h.solid(x, y, f) - mix(-0.004, t + wild * tuck, tuck);
    // Keep clear of the ears.
    if (!s.long) d = cut(d, ellipsoid(ax - 0.086, y - 0.134, f + 0.008, 0.02, 0.034, 0.021), 0.006);
    if (s.bun) {
      const swirl = 0.0022 * noise(Math.atan2(x, y - 0.197) * 4 + 26 * Math.hypot(x, y - 0.197) * 3, 3, f * 60);
      d = join(d, ellipsoid(x, y - 0.197, f + 0.118, 0.034, 0.031, 0.026) - swirl, 0.008);
    }
    if (s.long) {
      // A curtain round the back and both sides, open at the face.
      const low = 0.15 - s.long,
        k = clamp((0.17 - y) / s.long),
        wave = 0.005 * noise(Math.atan2(x, f + 0.03) * 13 + 1.5 * noise(x * 9, y * 14, 2), y * 9, 6.6) + 0.003 * noise(Math.atan2(x, f + 0.03) * 34, y * 14, 2.2);
      const ring = Math.hypot(x / (0.099 + 0.012 * Math.sin(k * 2.6)), (f + 0.026) / (0.094 + 0.006 * k)) - 1;
      let c = ring * 0.094 - wave;
      c = Math.max(c, -c - 0.03 - 0.02 * (1 - k));
      c = meet(c, low - y + 0.01 * noise(x * 30, 1, f * 30), 0.02);
      c = meet(c, y - 0.2, 0.03);
      c = meet(c, f - 0.047 + 0.02 * k + 0.35 * Math.max(0, 0.085 - ax), 0.016);
      d = join(d, c, 0.018);
    }
    return d;
  };
}
// How far from the hairline, so that the last few millimetres can thin out.
export const fringe = (h) => (x, y, z) => [Math.max(clamp(h.scalp(x, y, -z) / 0.008), clamp((h.solid(x, y, -z) - 0.006) / 0.004)), 0, 0, 0];
// Full beard and moustache, or short ones.
export function beard(h, length = 0.011) {
  return (x, y, z) => {
    const f = -z,
      ax = Math.abs(x);
    const line = 0.086 + 0.024 * step(0.032, 0.064, ax) + 0.04 * step(0.058, 0.078, ax);
    let edge = line - y;
    edge = Math.min(edge, y - 0.018 - 0.25 * Math.max(0, 0.05 - f), f - 0.002);
    // The moustache, and clear lips.
    const lipTop = 0.0885 + 0.0006 - 6 * ax * ax;
    const tash = Math.min(y - lipTop, 0.1005 - y, 0.032 - ax, f - 0.07);
    const lips = Math.max((ax / 0.0275) ** 2 + ((y - 0.0795) / 0.0105) ** 2 - 1, 0) * 0.012;
    edge = Math.max(Math.min(edge, f > 0.075 ? lips - 0.001 : 1), tash * 2);
    const tuck = step(-0.003, 0.012, edge + 0.0025 * noise(x * 260, y * 200, f * 260));
    const grain = 0.0022 * noise(ax * 130, y * 45, f * 90) + 0.0012 * noise(ax * 300, y * 90, f * 200);
    const grow = length * (0.55 + 0.6 * step(0.07, 0.04, y) * step(0.05, 0.08, f));
    return h.solid(x, y, f) - mix(-0.004, grow + grain * tuck, tuck);
  };
}
// Knitted mask with an opening for the eyes.
export function balaclava(h) {
  return (x, y, z) => {
    const f = -z,
      ax = Math.abs(x);
    let d = h.solid(x, y, f);
    // Thick wool rounds everything off.
    d = join(d, ellipsoid(ax, y - 0.1, f - 0.052, 0.056, 0.06, 0.058), 0.03);
    d = join(d, ellipsoid(ax - 0.074, y - 0.135, f + 0.012, 0.0125, 0.033, 0.019), 0.02);
    const fold = 0.0017 * noise(x * 20, y * 85 + 2 * noise(x * 14, y * 8, f * 14), f * 22) * step(0.11, 0.04, y) + 0.0006 * noise(x * 60, y * 130, f * 60);
    d -= 0.0052 + fold;
    d = cut(d, box(x, y - 0.1515, f - 0.11, 0.0545, 0.0165, 0.07, 0.0155), 0.004);
    // A hem round the opening.
    const hole = box(x, y - 0.1515, f - 0.11, 0.0545, 0.0165, 0.07, 0.0155);
    d = join(d, Math.hypot(hole - 0.002, h.solid(x, y, f) - 0.0058) - 0.0027, 0.002);
    return d;
  };
}

// ---- Hats ---------------------------------------------------------------------
// The band every hat sits on: an oval round the head, tilted back a little.
const brim = (x, y, f) => {
  const [v, w] = turn(y - 0.2, f - 0.0, 0.09);
  return { u: x, v, w, r: Math.hypot(x / 0.0865, (w - 0.002) / 0.1065) };
};
export function cap(x, y, z) {
  const { u, v, w, r } = brim(x, y, -z);
  // Six panels, pulled together at a button.
  const a = Math.atan2(u, w),
    panel = 0.0011 * Math.exp(-((Math.sin(a * 3) / 0.09) ** 2));
  let d = ellipsoid(u, v + 0.004, w - 0.002, 0.0895, 0.084, 0.1095) + panel;
  d = Math.max(d, -(v + 0.012));
  d = cut(d, ellipsoid(u, v + 0.008, w - 0.002, 0.0848, 0.079, 0.1048), 0.001);
  d = join(d, ellipsoid(u, v - 0.08, w - 0.002, 0.006, 0.003, 0.006), 0.002);
  // The peak, curved down at the sides.
  const drop = 4.2 * u * u + 0.1 * Math.max(0, w - 0.1);
  const flat = Math.hypot(u / 0.073, (w - 0.092) / 0.083) - 1;
  const peak = Math.max(Math.abs(v + 0.006 + drop) - 0.0028, flat * 0.073, 0.075 - w);
  return join(d, peak, 0.004);
}
export function peaked(x, y, z) {
  const { u, v, w, r } = brim(x, y, -z);
  let d = Math.max(Math.abs((r - 1.03) * 0.09) - 0.0018, Math.abs(v - 0.004) - 0.021); // band
  // The crown flares out and is higher at the front.
  const lift = 0.02 * step(-0.1, 0.1, w),
    out = mix(1.03, 1.3, step(0.02, 0.06, v));
  const wall = (r - out) * 0.09,
    roof = v - 0.058 - lift + 0.006 * (1 - Math.min(1, r) ** 2) * -1;
  d = join(d, meet(Math.max(wall, 0.02 - v), roof, 0.014), 0.004);
  d = cut(d, Math.max((r - 0.98) * 0.09, v - 0.015), 0.001);
  const drop = 3.4 * u * u + 0.42 * (w - 0.1);
  const flat = Math.hypot(u / 0.079, (w - 0.088) / 0.068) - 1;
  const peak = Math.max(Math.abs(v + 0.013 + drop) - 0.0027, flat * 0.068, 0.08 - w);
  return join(d, peak, 0.002);
}
// The eight-cornered cap of New York.
export function corners(x, y, z) {
  const { u, v, w, r } = brim(x, y, -z);
  const a = Math.atan2(u, w),
    eight = 1 + 0.045 * Math.cos(a * 8);
  let d = Math.max(Math.abs((r - 1.03) * 0.09) - 0.0018, Math.abs(v - 0.004) - 0.02);
  const out = mix(1.03, 1.27, step(0.018, 0.05, v)) * mix(1, eight, step(0.02, 0.05, v));
  d = join(d, meet(Math.max((r - out) * 0.09, 0.018 - v), v - 0.056 - 0.012 * step(-0.1, 0.1, w), 0.008), 0.003);
  d = cut(d, Math.max((r - 0.98) * 0.09, v - 0.014), 0.001);
  const drop = 3.4 * u * u + 0.4 * (w - 0.1);
  const peak = Math.max(Math.abs(v + 0.013 + drop) - 0.0027, (Math.hypot(u / 0.078, (w - 0.088) / 0.066) - 1) * 0.066, 0.08 - w);
  return join(d, peak, 0.002);
}
export function hood(x, y, z) {
  // Pushed back, lying on the shoulders.
  const f = -z;
  const roll = 0.004 * noise(x * 22, y * 40, f * 30);
  let d = ellipsoid(x, y + 0.03, f + 0.062, 0.118, 0.062, 0.075) - roll;
  d = cut(d, ellipsoid(x, y - 0.02, f + 0.022, 0.082, 0.07, 0.078), 0.016);
  return d;
}
// Horsehair: rows of rolled curls.
export function wig(h) {
  return (x, y, z) => {
    const f = -z,
      ax = Math.abs(x);
    const edge = h.scalp(x, y, f),
      tuck = step(-0.002, 0.008, edge);
    const rows = 0.0032 * Math.cos(Math.hypot(x, f + 0.02) * 420) * step(0.2, 0.24, y);
    let d = h.solid(x, y, f) - mix(-0.004, 0.016 + rows, tuck);
    for (let i = 0; i < 4; i++) d = join(d, cone(ax, y, f, 0.094, 0.2 - i * 0.029, 0.028, 0.097, 0.2 - i * 0.029, -0.04, 0.0155), 0.004);
    for (let i = 0; i < 3; i++) d = join(d, cone(ax, y, f, 0, 0.165 - i * 0.03, -0.115, 0.05, 0.165 - i * 0.03, -0.1, 0.0155), 0.004);
    return d + 0.0007 * noise(x * 300, y * 300, f * 300);
  };
}
void sphere;
