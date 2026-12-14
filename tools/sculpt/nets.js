import { simplify } from "./simplify.js";
// Surface nets: one vertex in every cell the surface passes through, pulled
// onto the surface afterwards. Gives even, smooth meshes without hard edges.
const BLOCK = 8;
// `warp` can stretch the grid: it maps grid coordinates to metres on each axis,
// so that a face gets many small cells and the back of the head a few big ones.
export function mesh(real, { min, max, cell, warp }, { weights, mask, keep, budget, levels, fine = cell * 0.25, ao = 0.03 } = {}) {
  const d = warp ? (x, y, z) => real(warp[0](x), warp[1](y), warp[2](z)) : real;
  const n = min.map((m, i) => Math.ceil((max[i] - m) / cell / BLOCK) * BLOCK + 1);
  const [nx, ny, nz] = n,
    at = (i, j, k) => i + nx * (j + ny * k);
  const field = new Float32Array(nx * ny * nz).fill(1);
  const near = (cell * BLOCK * Math.sqrt(3)) / 2;
  for (let k = 0; k < nz; k += BLOCK)
    for (let j = 0; j < ny; j += BLOCK)
      for (let i = 0; i < nx; i += BLOCK) {
        const mid = d(min[0] + (i + BLOCK / 2) * cell, min[1] + (j + BLOCK / 2) * cell, min[2] + (k + BLOCK / 2) * cell);
        const far = Math.abs(mid) > near * (warp ? 2.2 : 1.7) + 0.012;
        for (let c = k; c < Math.min(nz, k + BLOCK); c++)
          for (let b = j; b < Math.min(ny, j + BLOCK); b++)
            for (let a = i; a < Math.min(nx, i + BLOCK); a++) field[at(a, b, c)] = far ? mid : d(min[0] + a * cell, min[1] + b * cell, min[2] + c * cell);
      }
  const index = new Int32Array(nx * ny * nz).fill(-1),
    pos = [],
    tris = [];
  const corners = [];
  for (let c = 0; c < 8; c++) corners.push([c & 1, (c >> 1) & 1, (c >> 2) & 1]);
  const edges = [];
  for (let a = 0; a < 8; a++) for (const bit of [1, 2, 4]) if (!(a & bit)) edges.push([a, a | bit]);
  const v = new Float64Array(8);
  for (let k = 0; k < nz - 1; k++)
    for (let j = 0; j < ny - 1; j++)
      for (let i = 0; i < nx - 1; i++) {
        let inside = 0;
        for (let c = 0; c < 8; c++) {
          const [a, b, e] = corners[c];
          v[c] = field[at(i + a, j + b, k + e)];
          if (v[c] < 0) inside++;
        }
        if (!inside || inside === 8) continue;
        let x = 0,
          y = 0,
          z = 0,
          m = 0;
        for (const [a, b] of edges) {
          if (v[a] < 0 === v[b] < 0) continue;
          const t = v[a] / (v[a] - v[b]),
            p = corners[a],
            q = corners[b];
          x += p[0] + (q[0] - p[0]) * t;
          y += p[1] + (q[1] - p[1]) * t;
          z += p[2] + (q[2] - p[2]) * t;
          m++;
        }
        index[at(i, j, k)] = pos.length / 3;
        pos.push(min[0] + (i + x / m) * cell, min[1] + (j + y / m) * cell, min[2] + (k + z / m) * cell);
      }
  const quad = (a, b, c, e, flip) => {
    if (a < 0 || b < 0 || c < 0 || e < 0) return;
    if (flip) tris.push(a, c, b, b, c, e);
    else tris.push(a, b, c, b, e, c);
  };
  for (let k = 1; k < nz - 1; k++)
    for (let j = 1; j < ny - 1; j++)
      for (let i = 1; i < nx - 1; i++) {
        const s = field[at(i, j, k)] < 0;
        if (s !== field[at(i + 1, j, k)] < 0) quad(index[at(i, j - 1, k - 1)], index[at(i, j, k - 1)], index[at(i, j - 1, k)], index[at(i, j, k)], !s);
        if (s !== field[at(i, j + 1, k)] < 0) quad(index[at(i - 1, j, k - 1)], index[at(i - 1, j, k)], index[at(i, j, k - 1)], index[at(i, j, k)], !s);
        if (s !== field[at(i, j, k + 1)] < 0) quad(index[at(i - 1, j - 1, k)], index[at(i, j - 1, k)], index[at(i - 1, j, k)], index[at(i, j, k)], !s);
      }
  if (warp) for (let i = 0; i < pos.length; i++) pos[i] = warp[i % 3](pos[i]);
  if (keep) prune();
  if (budget) simplify(pos, tris, budget);
  // Several levels of detail, each one made from the one before.
  if (levels)
    return levels.map((budget) => {
      simplify(pos, tris, budget, budget < 100 || budget === levels[3]);
      return finish(real);
    });
  return finish(real);
  // Leave out every triangle that has a corner nobody wants.
  function prune() {
    const old = pos.splice(0),
      faces = tris.splice(0),
      to = new Int32Array(old.length / 3).fill(-1);
    const good = to.map((_, i) => (keep(old[i * 3], old[i * 3 + 1], old[i * 3 + 2]) ? 1 : 0));
    for (let i = 0; i < faces.length; i += 3) {
      const t = [faces[i], faces[i + 1], faces[i + 2]];
      if (!t.some((v) => good[v])) continue;
      for (const v of t) {
        if (to[v] < 0) {
          to[v] = pos.length / 3;
          pos.push(old[v * 3], old[v * 3 + 1], old[v * 3 + 2]);
        }
        tris.push(to[v]);
      }
    }
  }
  function finish(d) {
  const reach = cell * 0.7;
  const count = pos.length / 3,
    position = new Float32Array(pos),
    normal = new Float32Array(count * 3),
    shade = new Float32Array(count);
  const grad = (x, y, z, e) => {
    const gx = d(x + e, y, z) - d(x - e, y, z),
      gy = d(x, y + e, z) - d(x, y - e, z),
      gz = d(x, y, z + e) - d(x, y, z - e),
      l = Math.hypot(gx, gy, gz) || 1;
    return [gx / l, gy / l, gz / l, l / (2 * e)];
  };
  const snap = (i, pull) => {
    let [x, y, z] = position.subarray(i * 3, i * 3 + 3);
    if (pull) for (let r = 0; r < 3; r++) {
      const [gx, gy, gz, l] = grad(x, y, z, fine),
        far = Math.max(-reach, Math.min(reach, d(x, y, z) / Math.max(0.5, l)));
      x -= gx * far;
      y -= gy * far;
      z -= gz * far;
    }
    position.set([x, y, z], i * 3);
    normal.set(grad(x, y, z, fine).slice(0, 3), i * 3);
  };
  for (let i = 0; i < count; i++) snap(i, true);
  // Where that folded a triangle over, its corners go back to where they were.
  const faces = new Uint32Array(tris);
  const facing = (t) => {
    const [a, b, c] = [faces[t] * 3, faces[t + 1] * 3, faces[t + 2] * 3];
    const u = [0, 1, 2].map((k) => position[b + k] - position[a + k]),
      v = [0, 1, 2].map((k) => position[c + k] - position[a + k]);
    const n = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]];
    return n.reduce((s, q, k) => s + q * (normal[a + k] + normal[b + k] + normal[c + k]), 0) / (3 * Math.hypot(...n) || 1);
  };
  for (let round = 0; round < 3; round++)
    for (let t = 0; t < faces.length; t += 3)
      if (facing(t) < 0.15)
        for (let k = 0; k < 3; k++) {
          const i = faces[t + k];
          position.set(pos.slice(i * 3, i * 3 + 3), i * 3);
          snap(i, false);
        }
  for (let t = 0; t < faces.length; t += 3) if (facing(t) < 0) [faces[t + 1], faces[t + 2]] = [faces[t + 2], faces[t + 1]];
  for (let i = 0; i < count; i++) {
    const [x, y, z] = position.subarray(i * 3, i * 3 + 3),
      [gx, gy, gz] = normal.subarray(i * 3, i * 3 + 3);
    // How closed in this spot is, from how quickly open space opens up.
    let dark = 0,
      k = 1;
    for (let s = 1; s <= 5; s++) {
      const h = (ao * s) / 5;
      dark += (h - Math.max(0, d(x + gx * h, y + gy * h, z + gz * h))) * k;
      k *= 0.8;
    }
    shade[i] = Math.max(0, Math.min(1, 1 - (dark / ao) * 0.62));
  }
  const out = { position, normal, shade, index: faces };
  if (weights) {
    out.bones = new Uint8Array(count * 4);
    out.weights = new Uint8Array(count * 4);
  }
  out.mask = new Uint8Array(count * 4);
  for (let i = 0; i < count; i++) {
    const p = position.subarray(i * 3, i * 3 + 3);
    if (mask) out.mask.set(mask(...p, normal.subarray(i * 3, i * 3 + 3)).map((v) => Math.round(Math.max(0, Math.min(1, v)) * 255)), i * 4);
    if (!weights) continue;
    // Four bones at most, adding up to exactly 255.
    const list = weights(...p)
      .filter(([, w]) => w > 0.004)
      .sort((a, b) => b[1] - a[1])
      .slice(0, 4);
    const sum = list.reduce((s, [, w]) => s + w, 0);
    let left = 255;
    list.forEach(([bone, w], k) => {
      const part = k === list.length - 1 ? left : Math.min(left, Math.round((255 * w) / sum));
      left -= part;
      out.bones[i * 4 + k] = bone;
      out.weights[i * 4 + k] = part;
    });
  }
  return out;
  }
}
