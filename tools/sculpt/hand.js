// A right hand hanging down in the frame of the forearm: the wrist is at
// y = -0.245, the palm faces the body (-x) and the thumb is in front (-z).
import { box, clamp, cone, cut, ellipsoid, join, mix, sphere, step } from "./sdf.js";
const fingers = [
  // z of the knuckle, length, thickness
  [-0.0305, 0.071, 0.0084],
  [-0.0105, 0.079, 0.0087],
  [0.0095, 0.073, 0.0082],
  [0.0275, 0.057, 0.0072],
];
export const grips = {
  relaxed: { curl: [0.28, 0.46, 0.34], more: 0.07, thumb: [0.35, 0.3] },
  flat: { curl: [0.06, 0.1, 0.07], more: 0.015, thumb: [0.5, 0.1] },
  grip: { curl: [1.15, 1.45, 0.75], more: 0.03, thumb: [0.15, 0.75] },
};
export function hand(grip, size = 1) {
  const { curl, more, thumb } = grips[grip];
  const bones = [],
    tips = [];
  fingers.forEach(([z, length, r], i) => {
    let x = 0.0035,
      y = -0.3335 + Math.abs(i - 1) * 0.0035,
      a = 0;
    const knuckle = [x, y, z * 0.96];
    let from = knuckle;
    [0.46, 0.3, 0.24].forEach((part, j) => {
      a += curl[j] + more * i * (j ? 1.2 : 0.8);
      const to = [from[0] - Math.sin(a) * part * length, from[1] - Math.cos(a) * part * length, z * (1 + 0.1 * (j + 1) * (grip === "flat" ? 1 : 0.2))];
      bones.push([from, to, r * [1, 0.93, 0.85][j], r * [0.93, 0.86, 0.74][j], i]);
      if (j === 2) tips.push({ at: to, a, r: r * 0.74 });
      from = to;
    });
  });
  // The thumb comes off the side of the palm.
  const t0 = [-0.004, -0.268, -0.026],
    [spread, bend] = thumb;
  const t1 = [t0[0] - 0.012, t0[1] - 0.036, t0[2] - 0.012 - 0.026 * spread],
    t2 = [t1[0] - 0.007 - 0.01 * bend, t1[1] - 0.031, t1[2] - 0.012 * spread + 0.012 * bend],
    t3 = [t2[0] - 0.004 - 0.008 * bend, t2[1] - 0.022, t2[2] + 0.002 + 0.01 * bend];
  bones.push([t0, t1, 0.0135, 0.0108, 4], [t1, t2, 0.0105, 0.0094, 4], [t2, t3, 0.0094, 0.0076, 4]);
  tips.push({ at: t3, a: 0.2, r: 0.0078, thumb: true });
  const d = (X, Y, Z) => {
    const x = X / size,
      y = (Y + 0.245) / size - 0.245,
      z = Z / size;
    // Wrist, the flat of the hand, and the two pads of the palm.
    let d = cone(x / 0.8, y, z / 1.12, 0, -0.17, 0, 0, -0.262, 0, 0.032, 0.0265);
    d = join(d, box(x - 0.0005, y + 0.297, z + 0.0005, 0.0125, 0.041, 0.0395 - 0.004 * step(-0.3, -0.26, y), 0.0118), 0.026);
    d = join(d, ellipsoid(x + 0.0085, y + 0.283, z + 0.018, 0.0115, 0.028, 0.0155), 0.012);
    d = join(d, ellipsoid(x + 0.007, y + 0.293, z - 0.0215, 0.0105, 0.031, 0.012), 0.012);
    d = cut(d, sphere(x + 0.028, y + 0.305, z - 0.002, 0.0165), 0.014);
    for (const [a, b, r, q, i] of bones) {
      const c = cone(x, y, z, ...a, ...b, r, q);
      if (c < 0.03) d = join(d, c, i === 4 ? 0.011 : a[1] > -0.336 ? 0.0075 : 0.0035);
    }
    // Knuckles and the tendons that lead to them.
    for (const [i, [z0]] of fingers.entries()) {
      d = join(d, sphere(x - 0.006, y + 0.332 - Math.abs(i - 1) * 0.0035, z - z0 * 0.96, 0.0078), 0.007);
      d = join(d, cone(x, y, z, 0.0125, -0.325, z0 * 0.9, 0.0115, -0.265, z0 * 0.35, 0.0026, 0.0014), 0.006);
    }
    // Nails sit in the back of each fingertip.
    for (const t of tips) {
      if (Math.abs(y - t.at[1]) > 0.02 || Math.abs(z - t.at[2]) > 0.02) continue;
      const n = nail(t, x, y, z);
      d = cut(d, n - 0.0002, 0.0008);
      d = Math.min(d, n + 0.0007);
    }
    return d * size;
  };
  function nail(t, x, y, z) {
    const c = Math.cos(t.a),
      s = Math.sin(t.a),
      px = x - t.at[0],
      py = y - t.at[1];
    const out = px * c - py * s,
      along = -(px * s + py * c);
    return t.thumb
      ? ellipsoid(px * 0.6 + 0.002 - 0.0, py - 0.001, z - t.at[2] + 0.0068, 0.0058, 0.0075, 0.0022)
      : ellipsoid(out - t.r * 0.86, along - 0.0015, z - t.at[2], 0.0018, 0.0068, t.r * 0.72);
  }
  const mask = (X, Y, Z) => {
    const x = X / size,
      y = (Y + 0.245) / size - 0.245,
      z = Z / size;
    let nails = 0,
      blush = 0;
    for (const t of tips) {
      nails = Math.max(nails, step(0.0005, -0.0004, nail(t, x, y, z)));
      blush = Math.max(blush, 0.55 * step(0.02, 0.004, Math.hypot(x - t.at[0], y - t.at[1], z - t.at[2])));
    }
    for (const [z0] of fingers) blush = Math.max(blush, 0.5 * step(0.014, 0.004, Math.hypot(x - 0.012, y + 0.332, z - z0)));
    return [0, nails, 0, blush];
  };
  return { d, mask };
}
void clamp, mix;
