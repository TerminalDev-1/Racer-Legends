import * as T from "three";
import { mergeGeometries, mergeVertices } from "three/addons/utils/BufferGeometryUtils.js";

// Car bodies are lofted from a table of cross-sections. `rows` holds
// [z, halfWidth, shoulderHeight, deckHeight]; everything between is a smooth
// monotone curve, so a panel never bulges past its control points.
export function curve(rows, column) {
  const x = rows.map((r) => r[0]),
    y = rows.map((r) => r[column]);
  const d = x.slice(1).map((v, i) => (y[i + 1] - y[i]) / (v - x[i]));
  const m = x.map((_, i) =>
    i === 0
      ? d[0]
      : i === d.length
        ? d[i - 1]
        : d[i - 1] * d[i] <= 0
          ? 0
          : (2 * d[i - 1] * d[i]) / (d[i - 1] + d[i]),
  );
  return (v) => {
    if (v <= x[0]) return y[0];
    let i = 0;
    while (i < d.length - 1 && v > x[i + 1]) i++;
    const h = x[i + 1] - x[i],
      t = Math.min(1, (v - x[i]) / h);
    return (
      (1 + 2 * t) * (1 - t) ** 2 * y[i] +
      t * (1 - t) ** 2 * h * m[i] +
      t * t * (3 - 2 * t) * y[i + 1] +
      t * t * (t - 1) * h * m[i + 1]
    );
  };
}
function sheet(cols, rows, at, flip = false) {
  const pts = [],
    idx = [];
  for (let i = 0; i <= rows; i++)
    for (let j = 0; j <= cols; j++) pts.push(...at(i / rows, j / cols));
  for (let i = 0; i < rows; i++)
    for (let j = 0; j < cols; j++) {
      const a = i * (cols + 1) + j,
        b = a + cols + 1;
      if (flip) idx.push(a, b, a + 1, b, b + 1, a + 1);
      else idx.push(a, a + 1, b, b, a + 1, b + 1);
    }
  const g = new T.BufferGeometry();
  g.setAttribute("position", new T.Float32BufferAttribute(pts, 3));
  g.setIndex(idx);
  g.computeVertexNormals();
  return g;
}
export function lower(spec, detail = 1) {
  const { rows, floor, arches, radius, hub } = spec;
  const width = curve(rows, 1),
    shoulder = curve(rows, 2),
    deck = curve(rows, 3);
  const z0 = rows[0][0],
    z1 = rows.at(-1)[0];
  // Extra stations around each arch keep the opening round.
  const stations = new Set();
  for (let i = 0; i <= 26 * detail; i++)
    stations.add(z0 + ((z1 - z0) * i) / (26 * detail));
  for (const a of arches)
    for (let i = 0; i <= 14 * detail; i++)
      stations.add(a - radius * Math.cos((i * Math.PI) / (14 * detail)));
  const zs = [...stations].sort((a, b) => a - b).filter((z, i, all) => !i || z - all[i - 1] > 0.004);
  const bottom = (z) => {
    let y = floor;
    for (const a of arches) {
      const d = Math.abs(z - a);
      if (d < radius) y = Math.max(y, hub + Math.sqrt(radius * radius - d * d));
    }
    return y;
  };
  const side = Math.round(8 * detail),
    top = Math.round(7 * detail);
  const at = (row, col) => {
    const z = zs[Math.round(row * (zs.length - 1))];
    const w = width(z),
      sh = shoulder(z),
      dk = deck(z),
      lip = Math.min(bottom(z), sh - 0.05);
    const n = side * 2 + top * 2;
    const k = Math.round(col * n);
    const s = k <= n / 2 ? 1 : -1;
    const q = k <= n / 2 ? k : n - k;
    if (q <= side) {
      const y = lip + ((sh - lip) * q) / side;
      // Tucked sill, a crease at two thirds and a tumblehome above it.
      const u = (y - floor) / (sh - floor);
      const bulge = 1 - 0.085 * (1 - Math.min(1, u / 0.62)) ** 2 - 0.055 * Math.max(0, (u - 0.62) / 0.38) ** 2;
      return [s * w * bulge, y, z];
    }
    const t = (q - side) / top;
    const c = Math.cos((t * Math.PI) / 2);
    const x = 0.945 * w * (0.22 * c + 0.78 * (1 - t));
    return [s * x, sh + (dk - sh) * Math.sin((t * Math.PI) / 2) ** 0.8, z];
  };
  const skin = sheet(side * 2 + top * 2, zs.length - 1, at);
  // Close the nose and tail.
  const caps = [0, 1].map((end) => {
    const n = side * 2 + top * 2,
      ring = Array.from({ length: n + 1 }, (_, j) => at(end, j / n));
    // Fan from the sill, so the lower edge closes straight across.
    const y = ring[0][1];
    return sheet(n, 1, (i, j) => (i ? ring[Math.round(j * n)] : [0, y, ring[0][2]]), end === 1);
  });
  return mergeGeometries([skin, ...caps]);
}
// Height of the bonnet or boot lid at a point, for parts that sit flush on it.
export function deckAt(spec, x, z) {
  const w = curve(spec.rows, 1)(z),
    sh = curve(spec.rows, 2)(z),
    dk = curve(spec.rows, 3)(z);
  let lo = 0,
    hi = 1;
  for (let i = 0; i < 20; i++) {
    const t = (lo + hi) / 2;
    if (0.945 * w * (0.22 * Math.cos((t * Math.PI) / 2) + 0.78 * (1 - t)) > Math.abs(x)) lo = t;
    else hi = t;
  }
  return sh + (dk - sh) * Math.sin((lo * Math.PI) / 2) ** 0.8;
}
// The greenhouse: glass wraps the cabin and painted panels sit a few
// millimetres proud of it for the roof and pillars.
export function greenhouse(spec, detail = 1) {
  const base = curve(spec.cabin, 1),
    roof = curve(spec.cabin, 2),
    low = curve(spec.cabin, 3),
    high = curve(spec.cabin, 4);
  const z0 = spec.cabin[0][0],
    z1 = spec.cabin.at(-1)[0];
  const surface = (z, v, out = 0) => {
    const s = v < 0.5 ? 1 : -1,
      q = 1 - Math.abs(v - 0.5) * 2;
    const b = base(z),
      r = Math.max(roof(z), b + 0.002);
    const bend = 0.62;
    let x, y;
    if (q < bend) {
      const t = q / bend;
      const round = t ** 3 * 0.12;
      x = low(z) + (high(z) - low(z)) * (t - round * 0.3);
      y = b + (r - b) * (0.93 * t - round * 0.1);
    } else {
      const t = (q - bend) / (1 - bend);
      x = (high(z) + 0.036 * (low(z) - high(z)) * 0.3) * (1 - t);
      y = b + (r - b) * (0.918 + 0.082 * Math.sin((t * Math.PI) / 2));
    }
    return [s * (x + out * (q < bend ? 1 : 0.2)), y + out * (q < bend ? 0.3 : 1), z];
  };
  const patch = (a, b, v0, v1, n, m, out = 0) =>
    sheet(m * detail, n * detail, (i, j) => surface(a + (b - a) * i, v0 + (v1 - v0) * j, out));
  const glass = patch(z0, z1, 0, 1, 22, 20);
  const panels = [];
  const [ra, rb] = spec.roof;
  panels.push(patch(ra, rb, 0.29, 0.71, 8, 10, 0.012));
  for (const mirror of [0, 1]) {
    const V = (a, b) => (mirror ? [1 - b, 1 - a] : [a, b]);
    panels.push(patch(ra, rb, ...V(0.255, 0.3), 8, 2, 0.013));
    for (const [a, b] of spec.pillars) panels.push(patch(a, b, ...V(0.004, 0.29), 2, 6, 0.011));
    // Slanted rails join the roof to the bonnet and the tail.
    for (const [from, to] of [
      [z0 + 0.02, ra],
      [rb, z1 - 0.02],
    ])
      panels.push(
        sheet(2, 8 * detail, (i, j) => {
          const v = 0.262 + 0.05 * j;
          return surface(from + (to - from) * i, mirror ? 1 - v : v, 0.012);
        }, !!mirror),
      );
  }
  return { glass, panels: mergeGeometries(panels) };
}
export function box(w, h, d, x, y, z, rx = 0, rz = 0) {
  const g = new T.BoxGeometry(w, h, d);
  if (rx) g.rotateX(rx);
  if (rz) g.rotateZ(rz);
  return g.translate(x, y, z);
}
export function tube(r, length, x, y, z, segments = 20, axis = "x", r2 = r) {
  const g = new T.CylinderGeometry(r, r2, length, segments);
  if (axis === "x") g.rotateZ(Math.PI / 2);
  if (axis === "z") g.rotateX(Math.PI / 2);
  return g.translate(x, y, z);
}
export const merge = (list) =>
  mergeGeometries(
    list.map((g) => {
      const c = g.index ? g : mergeVertices(g);
      for (const key of Object.keys(c.attributes))
        if (key !== "position" && key !== "normal") c.deleteAttribute(key);
      return c;
    }),
  );
// Dark half-barrels behind every arch hide the hollow body.
export const liners = (spec, inner) =>
  spec.arches.flatMap((a) =>
    [-1, 1].map((s) => tube(spec.radius - 0.004, 0.42, s * inner, spec.hub + 0.02, a, 20)),
  );
export function wheel(r, width, spokes = 10) {
  const tire = new T.LatheGeometry(
    [
      [r * 0.7, -width / 2],
      [r * 0.93, -width / 2],
      [r, -width * 0.36],
      [r, width * 0.36],
      [r * 0.93, width / 2],
      [r * 0.7, width / 2],
    ].map(([x, y]) => new T.Vector2(x, y)),
    28,
  ).rotateZ(Math.PI / 2);
  const rim = [
    new T.TorusGeometry(r * 0.69, r * 0.035, 6, 28).rotateY(Math.PI / 2).translate(width / 2 - 0.006, 0, 0),
    new T.TorusGeometry(r * 0.69, r * 0.035, 6, 28).rotateY(Math.PI / 2).translate(-width / 2 + 0.006, 0, 0),
    tube(r * 0.14, width * 0.9, 0, 0, 0, 14),
  ];
  for (let i = 0; i < spokes; i++)
    for (const s of [-1, 1])
      rim.push(
        new T.BoxGeometry(0.022, r * 0.6, r * 0.085)
          .translate(s * (width / 2 - 0.028), r * 0.37, 0)
          .rotateX((i * Math.PI * 2) / spokes),
      );
  const disc = tube(r * 0.66, width * 0.5, 0, 0, 0, 24);
  return { tire: merge([tire]), rim: merge(rim), disc: merge([disc]) };
}
