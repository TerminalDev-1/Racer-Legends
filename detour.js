// Finds a way on foot around parked cars. People keep `room` metres off the
// bodywork and cut corners as tightly as that allows.
const half = (car) => ({ w: car.halfWidth ?? 1.1, l: car.halfLength ?? 2.43 });
function frame(car, p) {
  const c = Math.cos(car.yaw ?? 0),
    s = Math.sin(car.yaw ?? 0),
    dx = p.x - car.x,
    dz = p.z - car.z;
  return { x: dx * c - dz * s, z: dx * s + dz * c };
}
// Metres between a point and the car's side. Negative inside.
export function gap(car, p) {
  const { x, z } = frame(car, p),
    { w, l } = half(car);
  const a = Math.abs(x) - w,
    b = Math.abs(z) - l;
  return Math.max(a, b) < 0 ? Math.max(a, b) : Math.hypot(Math.max(0, a), Math.max(0, b));
}
function crosses(car, a, b, room) {
  const p = frame(car, a),
    q = frame(car, b),
    { w, l } = half(car);
  let from = 0,
    to = 1;
  for (const [u, v, r] of [
    [p.x, q.x, w + room],
    [p.z, q.z, l + room],
  ]) {
    const d = v - u;
    if (Math.abs(d) < 1e-9) {
      if (Math.abs(u) >= r) return false;
      continue;
    }
    const t = (-r - u) / d,
      k = (r - u) / d;
    from = Math.max(from, Math.min(t, k));
    to = Math.min(to, Math.max(t, k));
  }
  return to - from > 1e-6;
}
export function detour(from, to, cars, walkable = () => true, room = 0.24) {
  const near = cars.filter((c) => Math.hypot(c.x - from.x, c.z - from.z) < 45);
  // Somebody already standing closer than that may step away from the car.
  const margins = near.map((c) => Math.max(-0.6, Math.min(room, gap(c, from) - 0.02, gap(c, to) - 0.02)));
  const open = (a, b) => {
    if (near.some((c, i) => crosses(c, a, b, margins[i]))) return false;
    const n = Math.ceil(Math.hypot(b.x - a.x, b.z - a.z) / 0.8);
    for (let i = 1; i < n; i++) if (!walkable(a.x + ((b.x - a.x) * i) / n, a.z + ((b.z - a.z) * i) / n)) return false;
    return true;
  };
  if (open(from, to)) return [to];
  const points = [from, to];
  for (const car of near) {
    const c = Math.cos(car.yaw ?? 0),
      s = Math.sin(car.yaw ?? 0),
      { w, l } = half(car);
    for (const a of [-1, 1])
      for (const b of [-1, 1]) {
        const r = a * (w + room + 0.1),
          k = b * (l + room + 0.1);
        const p = { x: car.x + r * c + k * s, z: car.z - r * s + k * c };
        if (walkable(p.x, p.z) && !near.some((o) => gap(o, p) < room)) points.push(p);
      }
  }
  // Dijkstra. There are never more than a few dozen corners.
  const cost = points.map(() => Infinity),
    back = [],
    done = new Set();
  cost[0] = 0;
  for (;;) {
    let i = -1;
    for (let k = 0; k < points.length; k++) if (!done.has(k) && cost[k] < Infinity && (i < 0 || cost[k] < cost[i])) i = k;
    if (i < 0) return [to];
    if (i === 1) break;
    done.add(i);
    for (let k = 1; k < points.length; k++) {
      if (done.has(k)) continue;
      const d = cost[i] + Math.hypot(points[k].x - points[i].x, points[k].z - points[i].z);
      if (d < cost[k] && open(points[i], points[k])) {
        cost[k] = d;
        back[k] = i;
      }
    }
  }
  const path = [];
  for (let i = 1; i; i = back[i]) path.unshift(points[i]);
  return path;
}
