// A human head. The origin is where the neck meets the body, y is up and the
// face looks along -z. `f` below is how far forward something is.
import { box, clamp, cone, cut, ellipsoid, join, meet, mix, noise, sphere, step, torus, turn } from "./sdf.js";

export const EYE = { x: 0.0318, y: 0.148, f: 0.0822, r: 0.0121 };
// What makes one face different from the next.
export const faces = {
  ravi: { jaw: 0.99, chin: 1, nose: 0.98, bridge: 1, brow: 0.8, lips: 1.06, cheek: 1.05, eye: 1.02, age: 0.1, proj: 0.85 },
  reyes: { jaw: 1.03, chin: 1.12, nose: 0.98, bridge: 1.05, brow: 1, lips: 0.95, cheek: 0.95, eye: 0.98, age: 0.18, proj: 0.9 },
  omar: { jaw: 1, chin: 0.95, nose: 1.17, bridge: 0.7, brow: 0.8, lips: 1.32, cheek: 1.08, eye: 1.06, age: 0.08, proj: 0.7 },
  frank: { jaw: 1.06, chin: 1, nose: 1.12, bridge: 1.15, brow: 1.05, lips: 0.8, cheek: 1.25, eye: 0.92, age: 1, proj: 1 },
  leo: { jaw: 0.93, chin: 0.94, nose: 0.9, bridge: 0.85, brow: 0.55, lips: 1.12, cheek: 1.12, eye: 1.1, age: 0, proj: 0.6 },
  idris: { jaw: 1.03, chin: 1.08, nose: 1.1, bridge: 0.8, brow: 0.7, lips: 1.24, cheek: 0.95, eye: 1.02, age: 0.12, proj: 0.7 },
  maya: { jaw: 0.8, chin: 0.74, nose: 0.8, bridge: 0.7, brow: 0.12, lips: 1.3, cheek: 1.12, eye: 1.2, age: 0, proj: 0.25, woman: true },
  grace: { jaw: 0.84, chin: 0.8, nose: 0.9, bridge: 0.55, brow: 0.15, lips: 1.42, cheek: 1.18, eye: 1.16, age: 0.05, proj: 0.2, woman: true },
  noor: { jaw: 0.79, chin: 0.8, nose: 0.82, bridge: 0.95, brow: 0.15, lips: 1.22, cheek: 1.05, eye: 1.26, age: 0, proj: 0.4, woman: true },
  mei: { jaw: 0.86, chin: 0.7, nose: 0.86, bridge: 0.25, brow: 0, lips: 1.16, cheek: 1.25, eye: 1.04, age: 0, proj: 0.1, woman: true },
};

export function head(face) {
  const { jaw, chin, nose, bridge, brow, lips, cheek, eye, age, woman, proj } = face;
  const E = EYE,
    slim = woman ? 0.86 : 1,
    // How much of the nose sticks out, and how narrow the face gets on the way down.
    out = 0.0062 * (proj - 1),
    up = woman ? 0.0022 : 0.0008,
    narrow = woman ? 0.915 : 0.975;
  // How far the eye is open, as the curve of each lid across the eye.
  const lid = (u) => {
    const t = clamp((u + 0.0142) / 0.0288); // 0 at the nose, 1 at the temple
    return { up: 0.0046 * eye * Math.sin(Math.PI * t ** 0.86) ** 0.8 + 0.0014 * t, low: -0.0041 * eye * Math.sin(Math.PI * t ** 1.12) ** 0.85 + 0.0014 * t };
  };
  function skull(ax, y, f) {
    let d = ellipsoid(ax, y - 0.181, f - 0.002, 0.0755, 0.083, 0.094);
    d = join(d, ellipsoid(ax, y - 0.182, f - 0.037, 0.063, 0.055, 0.0605), 0.03);
    d = join(d, ellipsoid(ax, y - 0.165, f + 0.045, 0.062, 0.055, 0.05), 0.03);
    return d;
  }
  function neck(ax, x, y, f) {
    let d = cone(ax, y, f, 0, -0.07, -0.018, 0, 0.1, -0.006, 0.0585 * slim, 0.052 * slim);
    d = join(d, cone(ax, y, f, 0.05 * slim, 0.1, -0.022, 0.01, -0.11, woman ? 0.03 : 0.036, 0.0105, 0.008), 0.022);
    // The trapezius, running out into the shoulders.
    d = join(d, cone(ax, y, f, 0.024, 0.08, -0.048, 0.07, -0.075, -0.032, 0.018, 0.03), 0.03);
    if (!woman) d = join(d, ellipsoid(ax, y - 0.02, f - 0.043, 0.008, 0.013, 0.0085), 0.018);
    // The hollow between the collarbones.
    return cut(d, sphere(ax, y + 0.052, f - 0.06, 0.012), 0.02);
  }
  function solid(x, y, f) {
    const ax = Math.abs(x);
    let d = skull(ax, y, f);
    // Blend from the side of the forehead into the cheek without a notch.
    d = join(d, ellipsoid(ax - 0.045, y - 0.15, f - 0.038, 0.022, 0.044, 0.031), 0.023);
    // Middle of the face, cheekbones, jaw and chin.
    d = join(d, ellipsoid(ax, y - 0.118, f - 0.046, 0.0545 * narrow, 0.067, 0.0495), 0.022);
    // Carry the cheekbone back towards the ear and down into the jaw.
    // The narrow ridge alone leaves a hollow on either side in profile.
    d = join(d, ellipsoid(ax - 0.044 * (woman ? 0.98 : 1), y - (woman ? 0.123 : 0.12), f - 0.055, 0.023, 0.024, 0.029), 0.026);
    const wide = jaw;
    d = join(d, ellipsoid(ax - 0.039 * wide, y - 0.103, f - 0.029, 0.025, 0.043, 0.039), 0.028);
    d = join(d, cone(ax, y, f, 0.0515 * wide, 0.087, 0.004, 0.0165 * wide, 0.0455, 0.071, 0.0172, 0.0165), 0.026);
    d = join(d, ellipsoid(ax, y - 0.079, f - 0.047, 0.0475 * wide, 0.0395, 0.046), 0.024);
    d = join(d, ellipsoid(ax - 0.0055 * chin, y - 0.0485, f - 0.0845 - 0.004 * (chin - 1), 0.0155 * chin, 0.0145 * chin, 0.0155), 0.02);
    d = join(d, ellipsoid(ax - 0.033 * narrow, y - (woman ? 0.1 : 0.095), f - 0.061, woman ? 0.0235 : 0.0255, 0.031, 0.026 + 0.01 * (cheek - 1)), 0.028);
    // Under the chin it goes straight back to the throat.
    d = cut(d, ellipsoid(ax, y - 0.008, f - 0.062, 0.034, 0.0265, 0.036), 0.018);
    d = join(d, neck(ax, x, y, f), 0.022);
    // The ridge above the eyes.
    if (brow > 0) d = join(d, cone(ax, y, f, 0.0135, 0.1655, 0.0935 + 0.0012 * brow, 0.0475, 0.168, 0.0745 + 0.0012 * brow, 0.0072 + 0.0014 * brow, 0.0062), 0.016);
    // Eye sockets.
    d = cut(d, ellipsoid(ax - 0.0325, y - 0.1495, f - 0.1035 - (woman ? 0.002 : 0.0008), 0.0205, 0.0122, 0.0168), 0.016);
    d = cut(d, sphere(ax - 0.0155, y - 0.15, f - 0.1035, 0.0062), 0.012);
    // Nose: bridge, tip, wings, and the bit between the nostrils.
    const nw = nose;
    d = join(d, cone(ax, y, f, 0, 0.1585, 0.0895 + 0.0035 * bridge, 0, 0.1205 + up, 0.1105 + out + 0.003 * bridge, 0.0056 * mix(1, nw, 0.4), 0.0076 * mix(1, nw, 0.6)), 0.015);
    d = join(d, ellipsoid(ax, y - 0.1125 - up, f - 0.1135 - out - 0.0015 * bridge, 0.0089 * nw, 0.0084, 0.0094), 0.01);
    d = join(d, ellipsoid(ax - 0.0112 * nw, y - 0.1086 - 0.4 * up, f - 0.1035 - 0.6 * out, 0.0064 * nw, 0.0069, 0.0098), 0.0085);
    d = join(d, cone(ax, y, f, 0, 0.106 + 0.6 * up, 0.1155 + out, 0, 0.1035, 0.103 + 0.5 * out, 0.0036, 0.0046), 0.006);
    d = cut(d, ellipsoid(ax - 0.0062 * nw, y - 0.1027 - 0.4 * up, f - 0.1088 - 0.7 * out, 0.0034 * nw, 0.0038, 0.0056), 0.003);
    // The crease from the wing of the nose round the mouth.
    const fold = cone(ax, y, f, 0.0192 * nw, 0.11, 0.1005, 0.0335, 0.081, 0.0925, 0.0028, 0.0035);
    // Young skin has no more than a hint of it.
    if (age > 0.3) d = cut(d, fold, 0.004 + 0.004 * age);
    // Mouth: a soft mound, then the lips on top of it.
    d = join(d, ellipsoid(ax, y - 0.0805, f - 0.079, 0.0285, 0.0195, 0.0195), 0.016);
    d = cut(d, cone(ax, y, f, 0, 0.1005, 0.1075, 0, 0.0895, 0.1055, 0.0022, 0.0034), 0.006);
    const full = lips;
    let mouth = cone(ax, y, f, 0.0055, 0.08515, 0.1002, 0.0238, 0.0819, 0.0885, 0.0045 * full, 0.0016);
    mouth = join(mouth, sphere(ax, y - 0.0838, f - 0.1, 0.0043 * full), 0.004);
    let under = cone(ax, y, f, 0.004, 0.0762, 0.0992, 0.0218, 0.0802, 0.0888, 0.0056 * full, 0.0018);
    d = join(d, mouth, 0.0035);
    d = join(d, under, 0.004);
    const part = 0.0806 + 0.0009 * Math.cos(clamp(ax / 0.011) * Math.PI) + 2 * ax * ax;
    d = cut(d, Math.hypot(Math.max(0, ax - 0.023), (y - part) * 1.1, Math.max(0, 0.088 - f) * 0.4) - 0.00065, 0.002);
    d = cut(d, ellipsoid(ax, y - 0.0655, f - 0.1035, 0.015, 0.005, 0.007), 0.011);
    // Philtrum done; now a little age under the eyes and on the brow.
    if (age > 0.2) {
      d = cut(d, cone(ax, y, f, 0.02, 0.1335, 0.0985, 0.042, 0.1345, 0.0875, 0.0012, 0.0012), 0.006);
      if (f > 0.04 && y > 0.17) d += 0.0007 * age * Math.sin((y + 0.06 * ax * ax * 10) * 620) * step(0.18, 0.19, y) * step(0.222, 0.208, y) * step(0.06, 0.045, ax);
    }
    // Lids: a shell round the eyeball with the opening cut out of it.
    const ex = ax - E.x,
      ey = y - E.y,
      ef = f - E.f,
      ball = Math.hypot(ex, ey, ef);
    if (ball < 0.04) {
      const { up, low } = lid(ex);
      d = join(d, ball - (E.r + 0.0027), 0.0075);
        if (ey > 0) d += 0.0011 * Math.exp(-((ey - up - 0.0036) ** 2) / 1.3e-6) * step(0, 0.006, ef) * step(0.0205, 0.016, ball) * step(0.0155, 0.012, Math.abs(ex));
      const gap = Math.max(ey - up, low - ey, Math.abs(ex) - 0.0146);
      d = cut(d, Math.max(gap, -ef + 0.001, ball - E.r - 0.0045), 0.0016);
      d = cut(d, Math.max(ball - (E.r - 0.0002), gap - 0.0012), 0.0006);
    }
    return d;
  }
  // Ears stand off the head, so they are worked out in their own frame.
  function ear(x, y, f) {
    let u = Math.abs(x) - 0.0725,
      v = y - 0.137,
      w = f + 0.0115;
    [v, w] = turn(v, w, 0.16);
    [u, w] = turn(u, w, -0.42);
    // u: out of the head, v: up, w: forward
    const size = woman ? 0.92 : 1;
    u /= size;
    v /= size;
    w /= size;
    const yy = v / 1.62,
      ww = w / 0.95 - 0.0025 * Math.cos(v * 70);
    const r = Math.hypot(yy * 1.0, ww);
    let d = ellipsoid(u - 0.004, v, w, 0.0052, 0.029, 0.0165); // the plate
    d = cut(d, ellipsoid(u - 0.0105, v + 0.004, w - 0.002, 0.0085, 0.0125, 0.0082), 0.004); // the bowl
    d = cut(d, ellipsoid(u - 0.0105, v - 0.013, w + 0.0005, 0.005, 0.0095, 0.0095), 0.004);
    const rim = Math.hypot(r - 0.0166, u - 0.0075 - 0.0018 * step(0.01, -0.02, w)) - 0.0026;
    if (v > -0.016) d = join(d, Math.max(rim, -v - 0.017, w - 0.0135), 0.0036);
    d = join(d, cone(u, v, w, 0.0068, 0.012, 0.0035, 0.0072, -0.009, -0.0068, 0.0024, 0.0026), 0.0035); // the inner fold
    d = join(d, ellipsoid(u - 0.005, v + 0.0245, w - 0.0035, 0.0042, 0.0078, 0.0064), 0.005); // the lobe
    d = join(d, ellipsoid(u - 0.0052, v + 0.0035, w - 0.0115, 0.0036, 0.0052, 0.0036), 0.003); // the tragus
    return d * size;
  }
  const d = (x, y, z) => {
    const f = -z;
    let out = solid(x, y, f);
    if (Math.abs(Math.abs(x) - 0.08) < 0.04 && Math.abs(y - 0.135) < 0.06 && Math.abs(f) < 0.06) out = join(out, ear(x, y, f), 0.006);
    // Pores and unevenness that catch the light.
    return out + 0.00006 * noise(x * 420, y * 420, f * 420);
  };
  // Lips, eyebrows, stubble and where the blood shows.
  function mask(x, y, z) {
    const ax = Math.abs(x),
      f = -z;
    const part = 0.0806 + 2 * ax * ax;
    const w = clamp(1 - (ax / 0.0262) ** 2),
      top = part + 0.0063 * lips * w ** 0.62 * (1 - 0.16 * Math.exp(-((ax / 0.0035) ** 2))),
      bottom = part - 0.0088 * lips * w ** 0.6;
    const lip = f > 0.08 ? step(0.0012, -0.0012, Math.max(y - top, bottom - y)) * step(0.0275, 0.0245, ax) : 0;
    // Brows: thick at the nose, thin at the temple, hair by hair.
    const t = clamp((ax - 0.0125) / 0.0385),
      line = 0.1662 + 0.0052 * Math.sin(t * 2.25) - 0.0055 * t * t + (woman ? 0.0012 : 0),
      thick = mix(0.0043, 0.0014, t ** 1.4) * (woman ? 0.66 : 1) * (0.85 + 0.2 * brow);
    const hair = 0.5 + 0.5 * noise(ax * 900 + y * 1500, y * 420 - ax * 300, 3.3);
    const browed = f > 0.04 && ax > 0.009 && ax < 0.054 ? step(1.25, 0.45, Math.abs(y - line) / thick + 0.45 * hair) * step(0.0095, 0.0145, ax) * step(0.054, 0.048, ax) : 0;
    // Beard shadow, with a clean upper cheek.
    const cheekLine = 0.094 + 0.022 * step(0.03, 0.07, ax) + 0.015 * step(0.06, 0.08, ax);
    let shadow = woman ? 0 : step(cheekLine + 0.012, cheekLine - 0.006, y) * step(-0.012, 0.03, y + 0.35 * (f - 0.04)) * step(-0.012, 0.006, f) * (1 - lip);
    if (ax < 0.02 && y > 0.087 && y < 0.103 && f > 0.085) shadow *= 0.85;
    shadow *= 1 - 0.7 * step(0.0035, 0.001, Math.abs(y - 0.068)) * step(0.02, 0.01, ax) * 0;
    // Short hairs in front of the hairline, so that it never starts at a line.
    if (y > 0.1) shadow = Math.max(shadow * step(0.14, 0.12, y), age > 0.8 ? 0 : step(-0.006, 0.006, scalp(x, y, f)) * step(0.1, 0.13, y) * (1 - step(0.071, 0.075, ax) * step(0.182, 0.172, y) * step(0.034, 0.026, Math.abs(f + 0.008))));
    const blush =
      0.75 * Math.exp(-(((ax - 0.043) / 0.02) ** 2) - ((y - 0.112) / 0.017) ** 2) * step(0.03, 0.06, f) +
      0.7 * Math.exp(-((ax / 0.016) ** 2) - ((y - 0.11) / 0.011) ** 2) * step(0.095, 0.108, f) +
      0.75 * step(0.076, 0.084, ax) * step(0.03, 0.01, Math.abs(f + 0.01)) +
      0.35 * Math.exp(-(((ax - 0.032) / 0.018) ** 2) - ((y - 0.142) / 0.012) ** 2) * step(0.06, 0.08, f);
    return [lip, browed, shadow, clamp(blush)];
  }
  // The scalp: more than 0 inside the hairline, in metres from its edge. For
  // every height there is a line that hair stays behind.
  const line = woman
    ? [[0.06, -0.2], [0.078, -0.07], [0.1, -0.045], [0.128, -0.03], [0.134, 0.012], [0.165, 0.032], [0.19, 0.049], [0.207, 0.067], [0.2205, 0.084], [0.2275, 0.2]]
    : [[0.06, -0.2], [0.076, -0.072], [0.095, -0.05], [0.124, -0.034], [0.13, 0.016], [0.165, 0.032], [0.19, 0.046 - 0.02 * age], [0.21, 0.06 - 0.038 * age], [0.2205 + 0.003 * age, 0.083 - 0.022 * age], [0.2285 + 0.003 * age, 0.2]];
  function scalp(x, y, f) {
    const ax = Math.abs(x);
    const jag = 0.003 * noise(x * 90, y * 70, f * 90) + 0.0014 * noise(x * 420, y * 300, f * 420);
    const v = y + jag;
    let i = 1;
    while (i < line.length - 1 && line[i][0] < v) i++;
    const [a, p] = line[i - 1],
      [b, q] = line[i];
    const behind = p + ((q - p) * (v - a)) / (b - a) - f + jag;
    // The same line read the other way round: how far above it this is.
    let k = 1;
    while (k < line.length - 1 && line[k][1] < f) k++;
    const [c, r] = line[k - 1],
      [e, s] = line[k];
    const over = v - (c + ((e - c) * (f - r)) / (s - r));
    const far = behind > 0 && over > 0 ? (behind * over) / Math.hypot(behind, over) : Math.min(behind, over);
    return Math.min(far, 0.08);
  }
  return { d, mask, scalp, skull, solid, lid, face };
}
void box, meet, torus;

// Small cells on the face, big ones behind the ears. `bend` maps grid metres to
// real metres: dense between a and b, `far` times coarser outside.
export const bend = (a, b, far) => (v) => (v < a ? a + (v - a) * far : v > b ? b + (v - b) * far : v);
export const fold = (a, far) => (v) => Math.sign(v) * (Math.abs(v) < a ? Math.abs(v) : a + (Math.abs(v) - a) * far);
export const frame = (cell) => ({
  cell,
  min: [-0.064, 0.013, -0.137],
  max: [0.064, 0.232, 0.018],
  warp: [fold(0.05, 3.4), bend(0.066, 0.166, 2.3), bend(-0.14, -0.072, 2.2)],
});
