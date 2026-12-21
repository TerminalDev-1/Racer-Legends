// Bodies and clothes, standing with the arms a little out and the feet apart,
// in metres above the ground. The same numbers are in people.js, where the
// joints are.
import { box, clamp, cone, crease, cut, ellipsoid, join, meet, mix, noise, step, turn } from "./sdf.js";

export const HIP = 0.955,
  BODY = 0.98,
  SHOULDER = { x: 0.18, y: 0.42 },
  THIGH = { x: 0.094, length: 0.43 },
  SHIN = 0.417,
  UPPER = 0.292;
export const ARMS = 0.44, // how far out the arms are while it is sculpted
  LEGS = 0.075;
export const shoulderX = (woman) => (woman ? 0.156 : SHOULDER.x);

// A point in the frame of the right arm: out from the body, down the arm, and
// z as it was. The elbow is at v = -UPPER.
export function inArm(ax, y, woman) {
  const x = ax - shoulderX(woman),
    v = y - BODY - SHOULDER.y;
  return turn(x, v, -ARMS);
}
export function inLeg(ax, y) {
  return turn(ax - THIGH.x, y - HIP, -LEGS);
}
const WAIST = 1.085;
// The body under the clothes. `fat` pushes it out, as cloth does.
export function torso(ax, y, z, woman, fat = 0) {
  const f = -z,
    k = woman ? 0.87 : 1;
  let d = ellipsoid(ax, y - 1.275, f + 0.004, 0.153 * k + fat, 0.175 + fat, (woman ? 0.096 : 0.108) + fat);
  d = join(d, ellipsoid(ax, y - 1.09, f - 0.002, (woman ? 0.118 : 0.139) + fat, 0.15 + fat, (woman ? 0.084 : 0.097) + fat), 0.06);
  d = join(d, ellipsoid(ax, y - 0.957, f + 0.006, (woman ? 0.163 : 0.157) + fat, 0.105 + fat, 0.103 + fat), 0.07);
  if (woman) d = join(d, ellipsoid(ax - 0.062, y - 1.262, f - 0.072, 0.056 + fat, 0.054 + fat, 0.041 + fat), 0.045);
  else d = join(d, ellipsoid(ax - 0.07, y - 1.315, f - 0.052, 0.081 + fat, 0.062 + fat, 0.044 + fat), 0.05);
  // Seat, shoulder blades and the slope from the neck to the shoulder.
  d = join(d, ellipsoid(ax - 0.07, y - 0.905, f + 0.058, 0.083 + fat, 0.085 + fat, 0.074 + fat), 0.04);
  d = join(d, ellipsoid(ax - 0.075, y - 1.33, f + 0.068, 0.07 + fat, 0.09 + fat, 0.042 + fat), 0.04);
  const s = shoulderX(woman);
  d = join(d, cone(ax, y, f, 0, 1.43, -0.024, s - 0.008, 1.388, -0.01, 0.052 * k + fat, 0.045 * k + fat), 0.04);
  d = join(d, cone(ax, y, f, 0.026, 1.474, -0.042, s * 0.76, 1.405, -0.022, 0.033 + fat, 0.031 + fat), 0.04);
  return d;
}
export function arm(u, v, z, woman, fat = 0, thin = 1) {
  const k = (woman ? 0.83 : 1) * thin;
  let d = cone(u, v, z, -0.002, -0.014, 0, 0, -0.27, 0, 0.0485 * k + fat, 0.0415 * k + fat);
  d = join(d, ellipsoid(u - 0.0015, v + 0.07, z, 0.0475 * k + fat, 0.075, 0.0495 * k + fat), 0.02); // deltoid
  d = join(d, ellipsoid(u - 0.002, v + 0.15, z + 0.016, 0.038 * k + fat, 0.085, 0.04 * k + fat), 0.03); // biceps
  d = join(d, cone(u, v, z, 0, -0.28, 0.004, 0, -0.375, -0.002, 0.0425 * k + fat, 0.0415 * k + fat), 0.03);
  d = join(d, cone(u, v, z, 0, -0.375, -0.002, 0, -0.54, 0, 0.041 * k + fat, 0.0275 * k + fat), 0.03);
  return d;
}
export function leg(u, v, z, woman, fat = 0) {
  const k = woman ? 0.95 : 1;
  let d = cone(u, v, z, -0.002, 0.0, 0, 0, -0.4, 0.002, 0.089 * k + fat, 0.054 * k + fat);
  d = join(d, ellipsoid(u, v + 0.43, z + 0.014, 0.05 * k + fat, 0.058 + fat, 0.046 + fat), 0.03); // knee
  d = join(d, cone(u, v, z, 0, -0.43, 0.004, 0, -0.83, 0.008, 0.052 * k + fat, 0.035 * k + fat), 0.03);
  d = join(d, ellipsoid(u, v + 0.555, z - 0.032, 0.046 * k + fat, 0.105, 0.04 * k + fat), 0.04); // calf
  return d;
}

// ---- Cloth ----------------------------------------------------------------------
// Creases run across a sleeve and bunch up where it bends.
const sleeve = (u, v, z, side, deep, cuff) => {
  const a = Math.atan2(z, u) + side * 2.1;
  const bend = Math.exp(-(((v + 0.292) / 0.055) ** 2)),
    end = Math.exp(-(((v - cuff - 0.05) / 0.05) ** 2)),
    top = Math.exp(-(((v + 0.07) / 0.06) ** 2));
  const twist = v * 34 + 1.5 * noise(a * 0.9, v * 8, side * 3 + 1) + 0.9 * Math.sin(a + side);
  return deep * (0.28 + 1.05 * bend + 0.85 * end + 0.35 * top) * crease(Math.cos(a) * 1.1 + 5, twist, Math.sin(a) * 1.1 + side * 4);
};
// Pulled from under the arms to the waist, and loose above the hem.
const drape = (x, y, z, deep, hem) => {
  const f = -z,
    side = Math.sign(x) || 1,
    ax = Math.abs(x);
  const low = Math.exp(-(((y - hem - 0.08) / 0.07) ** 2)),
    pit = Math.exp(-(((ax - 0.13) / 0.05) ** 2) - ((y - 1.27) / 0.1) ** 2);
  const warp = noise(x * 7, y * 6, f * 7);
  return (
    deep * (0.22 + 0.95 * low) * crease(x * 6 + 2 * warp, y * 27 + 1.6 * warp + ax * 9, f * 6 + side) +
    deep * 1.0 * pit * crease(x * 13 + y * 22 * side, y * 7, f * 16) +
    deep * 0.3 * noise(x * 15, y * 15, f * 15)
  );
};
// A top of any kind. Returns the distance, for a point anywhere.
export function top(o) {
  const { woman = false, fat = 0.012, deep = 0.004, hem = 0.955, cuff = -0.505, loose = 1, short = false, collar = "band", waist = 0, ribs = false, flare = 0, open = false, tuck = false, hood = false, quilt = 0 } = o;
  const end = short ? -0.205 : cuff;
  return (x, y, z) => {
    const ax = Math.abs(x),
      side = x < 0 ? -1 : 1,
      f = -z;
    // From the hips on it just hangs.
    const py = tuck ? y : Math.max(y, 0.962);
    let body = torso(ax, py, z, woman, tuck ? mix(0.002, fat, step(1.0, 1.06, y)) : fat + flare * step(1.13, 0.94, y));
    // Cloth hangs straight from the chest instead of following the waist.
    if (waist) body = join(body, ellipsoid(ax, py - (tuck ? 1.17 : 1.07), f + 0.002, (woman ? 0.132 : 0.152) + fat + waist, tuck ? 0.14 : 0.2, (woman ? 0.094 : 0.104) + fat + waist), 0.06);
    body -= drape(x, y, z, deep * loose, tuck ? 1.0 : hem) * (tuck ? step(1.01, 1.06, y) : 1);
    const [u, v] = inArm(ax, y, woman);
    let a = arm(u, v, z, woman, fat * (short ? 0.85 : 0.86), 1);
    if (short) a = join(a, cone(u, v, z, 0, -0.05, 0, 0, -0.24, 0, 0.056 * (woman ? 0.85 : 1) + fat, 0.0575 * (woman ? 0.85 : 1) + fat), 0.02);
    if (quilt) {
      // Tubes of down, sewn off from each other.
      body -= quilt * Math.sqrt(Math.abs(Math.sin(Math.PI * (y * 15.5 + 0.25)))) * step(1.47, 1.42, y);
      a -= quilt * 0.85 * Math.sqrt(Math.abs(Math.sin(Math.PI * (v * 15.5 + 0.25)))) * step(end + 0.02, end + 0.06, v);
    }
    a -= sleeve(u, v, z, side, deep * loose * (short ? 0.7 : 1), end);
    if (ribs) {
      // Knitted cuffs, pulled tight.
      const r = cone(u, v, z, 0, end + 0.05, 0, 0, end, 0, 0.0385 * (woman ? 0.87 : 1), 0.0345 * (woman ? 0.87 : 1)) + 0.0011 * Math.cos(Math.atan2(z, u) * 34);
      a = join(Math.max(a, end + 0.052 - v), Math.max(r, v - end - 0.06), 0.008);
    }
    a = Math.max(a, end - v);
    a = cut(a, Math.max(cone(u, v, z, 0, end + 0.03, 0, 0, end - 0.05, 0, short ? (woman ? 0.043 : 0.052) : woman ? 0.0265 : 0.032, short ? (woman ? 0.043 : 0.052) : woman ? 0.0265 : 0.032), v - end - 0.03), 0.003);
    // Below the hem there is nothing, and the edge is folded over.
    body = meet(body, hem - y, ribs ? 0.02 : 0.006);
    let d = join(body, a, mix(0.004, 0.03, step(-0.17, -0.06, v)));
    if (ribs) {
      const t = torso(ax, y, z, woman, fat * 0.35) + 0.0012 * Math.cos(Math.atan2(x, f) * 60);
      d = join(d, meet(t, Math.max(hem - 0.012 - y, y - hem - 0.045), 0.006), 0.01);
    }
    const cloth = d;
    // Room for the neck, and the collar round it.
    const cx = ax / 1.06,
      cf = f + 0.018 + (y - 1.5) * 0.12;
    d = cut(d, Math.max(Math.hypot(cx, cf) - (woman ? 0.0605 : 0.067), 1.44 - y), 0.008);
    const R = woman ? 0.0655 : 0.0725,
      ring = Math.hypot(cx, cf);
    if (collar === "band") {
      // Ribbed and standing up, a little lower in front.
      const top = 1.537 - 0.16 * Math.max(0, f + 0.01);
      const c = Math.max(Math.abs(ring - R - 0.002 - 0.1 * Math.max(0, y - 1.505)) - 0.0042, y - top, 1.452 - y);
      d = join(d, c - 0.002, 0.008);
    } else if (collar === "crew") d = join(d, Math.hypot(ring - R, cloth + 0.001) - 0.0058, 0.004);
    else if (collar === "shirt") {
      // Stands up at the back and folds down into two points in front.
      const rim = (woman ? 1.521 : 1.529) - 0.26 * Math.max(0, f + 0.01);
      const gap = f > 0 ? 0.0035 + 0.3 * Math.max(0, y - 1.45) - ax : -1;
      const stand = meet(meet(Math.abs(ring - R + 0.001) - 0.0042, y - rim, 0.004), Math.max(1.446 - y, gap), 0.004);
      const down = rim - y;
      const leaf = meet(meet(Math.abs(ring - R - 0.0062 - 0.3 * down) - 0.0046, Math.max(-down - 0.0015, down - 0.029 - 0.2 * Math.max(0, f)), 0.005), f > 0.0 ? 0.014 + 0.42 * down - ax : -1, 0.005);
      d = Math.min(d, join(stand, leaf, 0.004) - 0.0006);
    }
    if (hood) {
      // Lying on the shoulders behind the neck, with a soft edge in front.
      const hy = y - 1.508,
        hf = f + 0.018;
      const roll = 0.003 * noise(x * 20, hy * 34, hf * 24);
      let h = ellipsoid(ax, hy + 0.022, hf + 0.058, 0.108 * (woman ? 0.92 : 1), 0.052, 0.068) - roll;
      h = join(h, cone(ax, y, f, 0.082 * (woman ? 0.92 : 1), 1.49, -0.05, 0.03, 1.448, 0.066, 0.021, 0.0135), 0.03);
      h = cut(h, ellipsoid(ax, hy - 0.022, hf + 0.012, 0.074, 0.062, 0.082), 0.014);
      d = join(d, h, 0.01);
    }
    if (open) {
      // A jacket that is open down to the button, with a shirt behind it.
      const v0 = clamp((y - 1.17) / 0.3),
        wide = 0.004 + 0.062 * v0;
      const inside = torso(ax, y, z, woman, fat * 0.35);
      const slot = Math.max(ax - wide, 1.165 - y, 0.02 - f);
      d = cut(d, Math.max(slot, -inside), 0.004);
      // Lapels, with the notch.
      if (y > 1.17 && f > 0.01) {
        const notch = 0.018 * step(0.004, 0.0, Math.abs(y - 1.4 - 0.4 * (ax - wide)) - 0.004);
        const leaf = Math.max(Math.abs(ax - wide - 0.021 - 0.006 * v0) - 0.02 - 0.006 * v0 + notch, 1.172 - y, y - 1.5);
        d = join(d, Math.max(Math.abs(torso(ax, y, z, woman, fat + 0.0035)) - 0.003, leaf), 0.0025);
      }
      d = Math.min(d, Math.max(inside, slot - 0.012, y - 1.5));
    }
    return d;
  };
}
// Trousers, with the cloth piling up on the shoe.
export function trousers(o = {}) {
  const { woman = false, fat = 0.009, deep = 0.0042, slim = 0, boots = false } = o;
  return (x, y, z) => {
    const ax = Math.abs(x),
      side = x < 0 ? -1 : 1,
      f = -z,
      [u, v] = inLeg(ax, y);
    let d = leg(u, v, z, woman, fat);
    d = join(d, cone(u, v, z, 0, -0.45, 0.004, 0, boots ? -0.7 : -0.83, 0.004, 0.062 - slim + fat, (boots ? 0.064 : 0.052) - slim + fat), 0.03);
    const a = Math.atan2(z, u) + side;
    const knee = Math.exp(-(((v + 0.43) / 0.06) ** 2)),
      foot = Math.exp(-(((v + (boots ? 0.67 : 0.775)) / 0.06) ** 2)),
      hip = Math.exp(-(((v + 0.06) / 0.07) ** 2)) * step(-0.02, 0.06, f);
    const back = 0.6 + 0.4 * Math.sin(Math.atan2(z, u));
    d -= deep * (0.2 + 0.95 * knee * back + 1.15 * foot + 0.75 * hip) * crease(Math.cos(a) * 1.2 + 8, v * 30 + 1.8 * noise(a, v * 7, side + 4) + (hip > 0.2 ? ax * 24 : 0), Math.sin(a) * 1.2 + side * 5);
    d -= deep * 0.35 * noise(x * 16, y * 11, z * 16);
    let pelvis = torso(ax, y, z, woman, fat);
    pelvis = Math.max(pelvis, y - 1.04);
    d = join(d, pelvis, 0.035);
    // Seams down the middle and the waistband.
    d = join(d, Math.max(torso(ax, y, z, woman, fat + 0.004), Math.abs(y - 1.018) - 0.02), 0.004);
    d += 0.0016 * Math.exp(-((ax / 0.003) ** 2)) * step(1.0, 0.96, y);
    d = Math.max(d, (boots ? -0.735 : -0.845 + 0.12 * Math.max(0, f - 0.02)) - v);
    return cut(d, Math.max(cone(u, v, z, 0, -0.75, 0.006, 0, -0.95, 0.006, boots ? 0.05 : 0.046), v + (boots ? 0.71 : 0.815)), 0.004);
  };
}
// Long gown, from the shoulders to the calves.
export function gown(o = {}) {
  const { hem = 0.3, wide = 0.1, fat = 0.016, woman = false, sleeves = true } = o;
  const shirt = top({ woman, fat, deep: 0.004, hem: 1.06, cuff: sleeves ? -0.47 : -0.5, waist: o.bell ? 0.02 : 0.004, collar: o.collar ?? "band", loose: o.bell ? 1.2 : 0.55 });
  return (x, y, z) => {
    // The top half ends inside the skirt, so there is no edge at the waist.
    let d = shirt(x, y, z) + 0.034 * step(1.17, 1.06, y) * (1 - step(0.2, 0.25, Math.abs(x)));
    const f = -z,
      t = clamp((1.2 - y) / (1.2 - hem)),
      a = Math.atan2(x, f);
    // Heavy folds that get deeper on the way down.
    const s = step(1.28, 1.1, y),
      px = (woman ? 0.134 : 0.148) + 0.03 * s + fat,
      pf = (woman ? 0.092 : 0.1) + 0.024 * s + fat;
    const pleat = 0.013 * t * crease(a * 2.6 + 0.5 * noise(a, y * 3, 2), y * 1.2, 5) + 0.004 * t * noise(a * 9, y * 4, 1);
    let skirt = Math.hypot(x / (px + wide * t), f / (pf + wide * 0.8 * t)) * 0.14 - 0.14 - pleat;
    skirt = Math.max(skirt, y - 1.27, hem - y);
    skirt = cut(skirt, Math.max(Math.hypot(x / (px - 0.01 + wide * t), f / (pf - 0.01 + wide * 0.8 * t)) * 0.14 - 0.14 - pleat + 0.004, y - hem - 0.2), 0.002);
    d = join(d, skirt, 0.085);
    if (sleeves && o.bell) {
      const [u, v] = inArm(Math.abs(x), y, woman);
      const b = Math.max(cone(u, v, z, 0, -0.2, 0, 0, -0.47, 0.02, 0.062, 0.105) - 0.004 * crease(Math.atan2(z, u) * 2, v * 3, 2), -0.47 - v, v + 0.12);
      d = join(d, cut(b, Math.max(cone(u, v, z, 0, -0.3, 0, 0, -0.5, 0.02, 0.055, 0.098), v + 0.36), 0.003), 0.03);
    }
    return d;
  };
}
// The bare arm, from under a short sleeve to where the hand begins.
export function bareArm(woman) {
  return (x, y, z) => {
    const [u, v] = inArm(Math.abs(x), y, woman);
    let d = arm(u, v, z, woman);
    d = join(d, ellipsoid(u + 0.002, v + 0.285, z - 0.034, 0.016, 0.022, 0.014), 0.02); // the elbow
    return Math.max(d, -0.565 - v, v + 0.12);
  };
}

// ---- Things to wear on top ----------------------------------------------------------
const vestLine = (ax, y, z, woman, fat = 0.019) => join(torso(ax, y, z, woman, fat), ellipsoid(ax, y - 1.15, -z + 0.002, (woman ? 0.124 : 0.147) + fat, 0.2, (woman ? 0.091 : 0.106) + fat), 0.06);
// The stab vest: plates with rounded edges, pockets and straps over the shoulder.
export function vest(woman, style = "uk") {
  return (x, y, z) => {
    const ax = Math.abs(x),
      f = -z;
    const skin = vestLine(ax, y, z, woman);
    const low = 1.05;
    const base = skin + 0.0008 * noise(x * 40, y * 40, f * 40);
    // Armholes, neck and the lower edge.
    const [u, v] = inArm(ax, y, woman);
    const hole = Math.hypot(u + 0.004, z) - 0.088 * (woman ? 0.9 : 1);
    let edge = Math.max(low - y, y - 1.455, mix(-0.1, -hole, step(1.17, 1.26, y)));
    edge = Math.max(edge, (woman ? 0.085 : 0.094) - Math.hypot(ax, (f + 0.012) * (f > 0 ? 0.86 : 1.0), Math.max(0, 1.49 - y) * (f > 0 ? 0.62 : 1.3)));
    let d = meet(Math.abs(base - 0.004) - 0.0125, edge, 0.012);
    // Side panels are thinner than the plates.
    d += 0.0035 * step(0.035, 0.0, Math.abs(f + 0.004));
    const front = f > 0.02;
    const on = (cx, cy, w, h, thick) => {
      const lift = base - 0.0165 - thick;
      return meet(Math.max(lift, -lift - 0.03), box(ax - cx, y - cy, 0, w, h, 1, 0.006), 0.006);
    };
    if (front) {
      d = join(d, on(0.078, 1.145, 0.04, 0.036, 0.018), 0.004); // pockets
      d = join(d, on(0.078, 1.171, 0.0425, 0.013, 0.021), 0.002);
      d = cut(d, Math.hypot(ax, base - 0.018) - 0.0022, 0.002); // the zip
      for (const sx of [1]) void sx;
      for (let i = 0; i < 3; i++) d = join(d, on(0.078, 1.224 + i * 0.027, 0.043, 0.0085, 0.0028), 0.002); // webbing
    } else if (f < -0.02) d = join(d, on(0, 1.39, 0.03, 0.006, 0.006), 0.003); // the grab handle
    void style;
    return d;
  };
}
export function belt(woman) {
  return (x, y, z) => {
    const ax = Math.abs(x),
      f = -z;
    const t = torso(ax, y, z, woman, 0.0165);
    let d = meet(Math.abs(t - 0.002) - 0.0055, Math.abs(y - 1.0) - 0.026, 0.003);
    const a = Math.atan2(x, f); // 0 in front, positive to the right
    const pouch = (at, w, h, deep, drop = 0) => {
      const da = Math.atan2(Math.sin(a - at), Math.cos(a - at)) * 0.165;
      return box(da, y - 1.0 + drop, t - 0.012 - deep / 2, w, h, deep / 2 + 0.004, 0.0065);
    };
    d = join(d, pouch(0, 0.029, 0.021, 0.007), 0.002); // buckle
    d = join(d, pouch(0.62, 0.019, 0.036, 0.032, 0.005), 0.003); // cuffs
    d = join(d, pouch(0.96, 0.015, 0.043, 0.03, 0.012), 0.003); // torch
    d = join(d, pouch(-0.62, 0.021, 0.04, 0.034, 0.008), 0.003); // spray
    d = join(d, pouch(-1.0, 0.017, 0.032, 0.028, 0.002), 0.003);
    d = join(d, pouch(-1.95, 0.034, 0.032, 0.036, 0.0), 0.003); // first aid
    // The holster sits lower, on the right hip.
    d = join(d, pouch(1.62, 0.024, 0.072, 0.04, 0.055), 0.004);
    d = join(d, pouch(1.62, 0.0135, 0.026, 0.03, -0.026), 0.004);
    return d;
  };
}
// Radio and its lead, a body camera: hard black things on the chest.
export function radio(woman) {
  return (x, y, z) => {
    const ax = Math.abs(x),
      f = -z;
    if (f < 0) return 0.1;
    const t = vestLine(ax, y, z, woman) - 0.0165;
    let d = box(x - 0.092, y - 1.348, t - 0.011, 0.0225, 0.046, 0.0145, 0.005);
    d = join(d, cone(x, y, t, 0.105, 1.39, 0.012, 0.107, 1.452, 0.016, 0.0058, 0.0042), 0.003);
    d = cut(d, box(x - 0.092, y - 1.366, t - 0.027, 0.0155, 0.0105, 0.0016, 0.001), 0.0006);
    d = join(d, cone(x, y, t, 0.087, 1.3, 0.013, 0.086, 1.21, 0.004, 0.0026), 0.002);
    // The camera, in the middle.
    d = Math.min(d, box(x + 0.0, y - 1.302, t - 0.009, 0.0225, 0.0315, 0.0115, 0.006));
    d = join(d, Math.max(Math.hypot(x, y - 1.315) - 0.0115, Math.abs(t - 0.02) - 0.006), 0.0015);
    d = cut(d, Math.hypot(x, y - 1.315, t - 0.029) - 0.0085, 0.0008);
    return d;
  };
}
export function backpack() {
  return (x, y, z) => {
    const ax = Math.abs(x),
      f = -z,
      wob = 0.0035 * noise(x * 18, y * 16, f * 18) + 0.0015 * crease(x * 9, y * 22, f * 9);
    let d = box(x, y - 1.235, f + 0.205, 0.142 - 0.03 * step(1.3, 1.44, y), 0.205, 0.07, 0.058) - wob;
    d = join(d, box(x, y - 1.15, f + 0.278, 0.112, 0.092, 0.028, 0.024) - wob * 0.6, 0.006);
    for (const s of [-1, 1]) d = join(d, box(x - s * 0.142, y - 1.12, f + 0.2, 0.016, 0.07, 0.045, 0.014), 0.006);
    d = join(d, Math.hypot(Math.hypot(x, (y - 1.452) * 1.1) - 0.03, f + 0.16) - 0.0065, 0.004);
    // Straps over the shoulders and back under the arms.
    const t = torso(ax, y, z, false, 0.021);
    const lane = ax - 0.098 - 0.075 * step(1.32, 1.1, y) + 0.02 * step(1.38, 1.5, y);
    const strap = Math.max(Math.abs(t - 0.004) - 0.0065, Math.abs(lane) - 0.0215, 1.115 - y, f < -0.13 ? 1 : -1);
    return join(d, strap - 0.001, 0.006);
  };
}
export function apron() {
  return (x, y, z) => {
    const ax = Math.abs(x),
      f = -z,
      t = vestLine(ax, y, z, false, 0.031) - 0.0035 * crease(x * 9, y * 5, 3);
    const wide = y > 1.12 ? 0.105 : 0.15,
      low = 0.62;
    let d = Math.max(Math.abs(t) - 0.0036, ax - mix(wide, 0.105, step(1.1, 1.2, y)), y - 1.36, 0.0 - f, 0.93 - y);
    const hang = Math.max(Math.abs(f - 0.14 - 0.012 * crease(x * 8, y * 3, 2) + 1.6 * ax * ax) - 0.0036, ax - 0.15, y - 0.95, low - y);
    d = join(d, hang, 0.02);
    d = Math.min(d, Math.max(Math.abs(torso(ax, y, z, false, 0.026)) - 0.0034, Math.abs(y - 1.07) - 0.009)); // strings
    return Math.min(d, Math.max(Math.abs(torso(ax, y, z, false, 0.0185)) - 0.0034, Math.abs(ax - 0.095 + 0.35 * Math.max(0, y - 1.38)) - 0.009, 1.34 - y));
  };
}

// ---- Shoes, in the frame of the foot: the ankle is the origin ------------------------
const last = (z) => {
  // Half the width of a foot from heel (z = 0.07) to toe (z = -0.2).
  const t = clamp((0.075 - z) / 0.28);
  return 0.034 + 0.016 * step(0.25, 0.7, t) - 0.026 * step(0.78, 1.02, t) ** 1.6;
};
export function shoe(boot = false) {
  return (x, y, z) => {
    const inner = x + 0.006 * step(-0.02, -0.16, z); // toes point a little outwards
    const wide = last(z),
      along = Math.max(z - 0.07, -0.2 - z);
    const flat = meet(Math.abs(inner) - wide, along, 0.05);
    const lift = 0.016 * step(-0.12, -0.21, z) ** 2;
    let sole = Math.max(flat + (boot ? -0.0045 : -0.004), y + 0.072 - lift * 0.5, -0.1 + lift - y);
    if (boot) sole = Math.max(sole, 0.003 - Math.abs(Math.sin(z * 210)) * 0.004 - (y + 0.1 - lift) + (z > 0.0 || z < -0.05 ? 0 : 0.008));
    const height = boot ? 0.052 : 0.04;
    // The upper: high at the ankle, low at the toes.
    const roof = mix(0.058, -0.03, step(0.0, -0.14, z));
    let d = ellipsoid(inner, y + 0.078, z + 0.063, wide + 0.006, 0.062 + 0.4 * Math.max(0, roof) * 0, 0.142);
    d = join(d, ellipsoid(inner, y + 0.045, z - 0.018, 0.037, 0.07, 0.056), 0.03);
    d = join(d, cone(inner, y, z, 0, -0.03, 0.01, 0, height, 0.006, 0.0395, boot ? 0.0445 : 0.041), 0.02);
    d = Math.max(d, flat - 0.0015, -0.08 - y);
    // Tongue and laces.
    const tongue = y - mix(0.04, -0.036, step(-0.01, -0.115, z));
    if (z < 0 && z > -0.12) d -= 0.0022 * step(0.016, 0.008, Math.abs(inner)) * (0.5 + 0.5 * Math.sin(z * 520)) * step(-0.03, 0.0, tongue + 0.02);
    if (boot) {
      d = join(d, cone(inner, y, z, 0, 0.0, 0.008, 0, 0.16, 0.012, 0.0455, 0.052) - 0.002 * crease(inner * 12, y * 40, z * 12), 0.012);
      d = Math.max(d, y - 0.165);
      if (z < -0.02 && y > -0.02) d -= 0.0026 * step(0.018, 0.01, Math.abs(inner)) * (0.5 + 0.5 * Math.sin(y * 420));
      d = cut(d, Math.max(cone(inner, y, z, 0, 0.12, 0.01, 0, 0.2, 0.012, 0.044), 0.12 - y), 0.002);
    } else d = cut(d, Math.max(Math.hypot(inner, z - 0.008) - 0.0365, 0.0 - y), 0.003);
    return join(d, sole, 0.003);
  };
}

// ---- Which bone moves what --------------------------------------------------------------
// hip 0, body 1, then thigh, shin, foot, arm, forearm for each side from 2 on.
export function rig(woman) {
  return (x, y, z) => {
    const ax = Math.abs(x),
      first = x < 0 ? 2 : 7;
    const [u, v] = inArm(ax, y, woman),
      [p, q] = inLeg(ax, y);
    const limb = arm(u, v, z, woman, 0.012),
      trunk = torso(ax, y, z, woman, 0.005);
    // Sleeves follow the arm, and the shoulder shares the work with the chest.
    let a = y > 0.9 ? step(-0.045, 0.045, trunk - limb) * step(0.05, -0.055, v) : 0;
    if (y > 0.75 && (ax > shoulderX(woman) + 0.06 || (v < -0.2 && limb < trunk))) a = 1;
    const fore = step(-UPPER + 0.045, -UPPER - 0.045, v);
    const left = 1 - a;
    const low = step(HIP + 0.085, HIP - 0.1, y + 0.18 * z * 0); // the pelvis takes over from the chest
    const waist = step(HIP + 0.13, HIP + 0.0, y);
    // A thigh takes the cloth with it from just below the belt.
    const t = step(0.015, -0.115, q + 0.22 * Math.max(0, z) * 0) * step(-0.012, 0.03, ax + Math.max(0, -q - 0.1)),
      knee = step(-THIGH.length + 0.055, -THIGH.length - 0.055, q),
      ankle = step(-THIGH.length - SHIN + 0.05, -THIGH.length - SHIN - 0.02, q) * 0.6;
    void low;
    void p;
    const legs = y < HIP + 0.06 ? t : 0;
    return [
      [first + 3, a * (1 - fore)],
      [first + 4, a * fore],
      [1, left * (1 - waist) * (1 - legs)],
      [0, left * waist * (1 - legs)],
      [first, left * legs * (1 - knee)],
      [first + 1, left * legs * knee * (1 - ankle)],
      [first + 2, left * legs * knee * ankle],
    ];
  };
}
// Long coats hang from both thighs at once, so the front never tears.
export function sway(woman) {
  const usual = rig(woman);
  return (x, y, z) => {
    const w = 0.84 * step(HIP + 0.05, HIP - 0.2, y),
      list = usual(x, y, z);
    if (!w || list[0][1] + list[1][1] > 0.02) return list;
    const right = step(-0.085, 0.085, x);
    return [
      [2, w * (1 - right)],
      [7, w * right],
      [0, (1 - w) * step(HIP + 0.13, HIP, y)],
      [1, (1 - w) * (1 - step(HIP + 0.13, HIP, y))],
    ];
  };
}
void WAIST;
