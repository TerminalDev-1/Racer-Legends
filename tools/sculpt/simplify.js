// Edge collapse with quadric errors: flat parts end up with few triangles and
// a nose keeps all of its own. Works on plain arrays of positions and indices.
// `rough` is for people in the distance, where a fold or two goes unseen.
export function simplify(pos, tris, target, rough = false) {
  const n = pos.length / 3,
    m = tris.length / 3;
  if (m <= target) return;
  const Q = new Float64Array(n * 10),
    faces = Int32Array.from(tris),
    dead = new Uint8Array(m),
    at = Array.from({ length: n }, () => []);
  const P = Float64Array.from(pos);
  const plane = (a, b, c) => {
    const ux = P[b] - P[a], uy = P[b + 1] - P[a + 1], uz = P[b + 2] - P[a + 2], vx = P[c] - P[a], vy = P[c + 1] - P[a + 1], vz = P[c + 2] - P[a + 2];
    const x = uy * vz - uz * vy, y = uz * vx - ux * vz, z = ux * vy - uy * vx,
      l = Math.hypot(x, y, z) || 1e-12;
    return [x / l, y / l, z / l, l];
  };
  const edgesOf = new Map();
  for (let f = 0; f < m; f++) {
    const [a, b, c] = [faces[f * 3], faces[f * 3 + 1], faces[f * 3 + 2]];
    const [x, y, z, l] = plane(a * 3, b * 3, c * 3),
      d = -(x * P[a * 3] + y * P[a * 3 + 1] + z * P[a * 3 + 2]),
      w = l;
    for (const v of [a, b, c]) {
      at[v].push(f);
      const q = v * 10;
      Q[q] += w * x * x; Q[q + 1] += w * x * y; Q[q + 2] += w * x * z; Q[q + 3] += w * x * d;
      Q[q + 4] += w * y * y; Q[q + 5] += w * y * z; Q[q + 6] += w * y * d;
      Q[q + 7] += w * z * z; Q[q + 8] += w * z * d; Q[q + 9] += w * d * d;
    }
    for (const [i, j] of [[a, b], [b, c], [c, a]]) {
      const k = i < j ? i * n + j : j * n + i;
      edgesOf.set(k, (edgesOf.get(k) ?? 0) + 1);
    }
  }
  // Open edges stay where they are.
  const fixed = new Uint8Array(n);
  for (const [k, c] of edgesOf) if (c === 1) fixed[Math.floor(k / n)] = fixed[k % n] = 1;
  const err = (a, b, x, y, z) => {
    const q = new Float64Array(10);
    for (let i = 0; i < 10; i++) q[i] = Q[a * 10 + i] + Q[b * 10 + i];
    return q[0] * x * x + 2 * q[1] * x * y + 2 * q[2] * x * z + 2 * q[3] * x + q[4] * y * y + 2 * q[5] * y * z + 2 * q[6] * y + q[7] * z * z + 2 * q[8] * z + q[9];
  };
  const stamp = new Uint32Array(n);
  // A plain binary heap of candidate collapses.
  const heap = [];
  const push = (e) => {
    let i = heap.push(e) - 1;
    while (i) {
      const p = (i - 1) >> 1;
      if (heap[p].c <= e.c) break;
      heap[i] = heap[p];
      i = p;
    }
    heap[i] = e;
  };
  const pop = () => {
    const top = heap[0],
      e = heap.pop();
    if (heap.length) {
      let i = 0;
      for (;;) {
        let k = 2 * i + 1;
        if (k >= heap.length) break;
        if (k + 1 < heap.length && heap[k + 1].c < heap[k].c) k++;
        if (heap[k].c >= e.c) break;
        heap[i] = heap[k];
        i = k;
      }
      heap[i] = e;
    }
    return top;
  };
  const offer = (a, b) => {
    if (fixed[a] && fixed[b]) return;
    const p = [0, 1, 2].map((i) => (fixed[a] ? P[a * 3 + i] : fixed[b] ? P[b * 3 + i] : (P[a * 3 + i] + P[b * 3 + i]) / 2));
    let best = err(a, b, ...p) , spot = p;
    if (!fixed[a] && !fixed[b])
      for (const v of [a, b]) {
        const q = [P[v * 3], P[v * 3 + 1], P[v * 3 + 2]],
          c = err(a, b, ...q);
        if (c < best) [best, spot] = [c, q];
      }
    const len = Math.hypot(P[a * 3] - P[b * 3], P[a * 3 + 1] - P[b * 3 + 1], P[a * 3 + 2] - P[b * 3 + 2]);
    push({ c: Math.max(0, best) + 1e-9 * len * len * len, a, b, s: stamp[a] + stamp[b], p: spot });
  };
  for (const k of edgesOf.keys()) offer(Math.floor(k / n), k % n);
  edgesOf.clear();
  let left = m;
  while (left > target && heap.length) {
    const e = pop(),
      { a, b, p } = e;
    if (stamp[a] + stamp[b] !== e.s || !at[a] || !at[b]) continue;
    // Not if that would fold the surface over or tie a knot in it.
    const ring = (v) => new Set(at[v].filter((f) => !dead[f]).flatMap((f) => [faces[f * 3], faces[f * 3 + 1], faces[f * 3 + 2]]));
    const ra = ring(a),
      rb = ring(b);
    let shared = 0;
    for (const v of ra) if (v !== a && v !== b && rb.has(v)) shared++;
    if (shared !== 2 && !rough && !(fixed[a] || fixed[b])) continue;
    let flips = false;
    for (const [v, o] of [[a, b], [b, a]])
      for (const f of at[v]) {
        if (dead[f]) continue;
        const t = [faces[f * 3], faces[f * 3 + 1], faces[f * 3 + 2]];
        if (t.includes(o)) continue;
        const was = plane(t[0] * 3, t[1] * 3, t[2] * 3),
          keep = [P[v * 3], P[v * 3 + 1], P[v * 3 + 2]];
        P.set(p, v * 3);
        const now = plane(t[0] * 3, t[1] * 3, t[2] * 3);
        P.set(keep, v * 3);
        if (was[0] * now[0] + was[1] * now[1] + was[2] * now[2] < (rough ? -0.3 : 0.35)) flips = true;
        if (flips) break;
      }
    if (flips) continue;
    P.set(p, a * 3);
    for (let i = 0; i < 10; i++) Q[a * 10 + i] += Q[b * 10 + i];
    if (fixed[b]) fixed[a] = 1;
    for (const f of at[b]) {
      if (dead[f]) continue;
      let has = false;
      for (let i = 0; i < 3; i++) if (faces[f * 3 + i] === a) has = true;
      if (has) {
        dead[f] = 1;
        left--;
        continue;
      }
      for (let i = 0; i < 3; i++) if (faces[f * 3 + i] === b) faces[f * 3 + i] = a;
      at[a].push(f);
    }
    at[a] = at[a].filter((f) => !dead[f]);
    at[b] = null;
    stamp[a]++;
    stamp[b] += 1e6;
    for (const v of ring(a)) if (v !== a) offer(a, v);
  }
  const to = new Int32Array(n).fill(-1);
  pos.length = 0;
  tris.length = 0;
  for (let f = 0; f < m; f++) {
    if (dead[f]) continue;
    for (let i = 0; i < 3; i++) {
      const v = faces[f * 3 + i];
      if (to[v] < 0) {
        to[v] = pos.length / 3;
        pos.push(P[v * 3], P[v * 3 + 1], P[v * 3 + 2]);
      }
      tris.push(to[v]);
    }
  }
}
