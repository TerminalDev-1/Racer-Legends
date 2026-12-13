// All dimensions are half extents in metres, including the bumpers.
// Positive values are separation on at least one of the four vehicle axes.
export function clearance(a, b) {
  const dx = b.x - a.x,
    dz = b.z - a.z;
  const ay = a.yaw ?? 0,
    by = b.yaw ?? 0;
  const c = Math.abs(Math.cos(ay - by)),
    s = Math.abs(Math.sin(ay - by));
  const aw = a.halfWidth ?? 1.1,
    bw = b.halfWidth ?? 1.1;
  const al = a.halfLength ?? 2.43,
    bl = b.halfLength ?? 2.43;
  const ac = Math.cos(ay),
    as = Math.sin(ay),
    bc = Math.cos(by),
    bs = Math.sin(by);
  return Math.max(
    Math.abs(dx * ac - dz * as) - aw - c * bw - s * bl,
    Math.abs(dx * as + dz * ac) - al - s * bw - c * bl,
    Math.abs(dx * bc - dz * bs) - bw - c * aw - s * al,
    Math.abs(dx * bs + dz * bc) - bl - s * aw - c * al,
  );
}
export const pose = ({ x, z, yaw = 0 }) => ({ x, z, yaw });
export function between(a, b, t) {
  const angle = b.yaw - a.yaw;
  return {
    x: a.x + (b.x - a.x) * t,
    z: a.z + (b.z - a.z) * t,
    yaw: a.yaw + Math.atan2(Math.sin(angle), Math.cos(angle)) * t,
  };
}

// Advance by at most the gap on the current separating axis. Even a fast
// pass between frames, or a rotating rear corner, cannot skip a blocker.
export function sweep(from, to, others, ignore) {
  const dx = to.x - from.x,
    dz = to.z - from.z,
    da = to.yaw - from.yaw;
  const travel = Math.hypot(dx, dz) + 2.7 * Math.abs(Math.atan2(Math.sin(da), Math.cos(da)));
  if (travel < 1e-8) return;
  let hit,
    fraction = 1;
  for (const other of others) {
    if (other === ignore || other === from || !Number.isFinite(other.x + other.z)) continue;
    if (Math.abs(other.x - from.x) > 6 + Math.abs(dx) || Math.abs(other.z - from.z) > 6 + Math.abs(dz))
      continue;
    if (Math.abs(da) < 1e-8) {
      // Exact swept intervals for translation (also allows sliding parallel).
      const a = from.yaw,
        b = other.yaw ?? 0;
      const c = Math.abs(Math.cos(a - b)),
        s = Math.abs(Math.sin(a - b));
      const w = other.halfWidth ?? 1.1,
        l = other.halfLength ?? 2.43;
      let enter = 0,
        leave = fraction;
      for (const [theta, r] of [
        [a, 1.1 + c * w + s * l],
        [a + Math.PI / 2, 2.43 + s * w + c * l],
        [b, w + 1.1 * c + 2.43 * s],
        [b + Math.PI / 2, l + 1.1 * s + 2.43 * c],
      ]) {
        const co = Math.cos(theta),
          si = Math.sin(theta);
        const pos = (from.x - other.x) * co - (from.z - other.z) * si,
          vel = dx * co - dz * si;
        if (Math.abs(vel) < 1e-9) {
          if (Math.abs(pos) >= r - 0.00001) {
            leave = 0;
            break;
          }
        } else {
          const mid = -pos / vel,
            half = r / Math.abs(vel);
          enter = Math.max(enter, mid - half);
          leave = Math.min(leave, mid + half);
        }
      }
      if (leave > enter && !(enter === 0 && clearance(to, other) > clearance(from, other) && travel < 1.5)) {
        fraction = Math.max(0, enter - 0.001 / travel);
        hit = other;
      }
      continue;
    }
    let t = 0,
      gap = clearance(from, other);
    if (gap <= 0.001 && clearance(to, other) > gap && travel < 1.5) continue;
    for (let i = 0; t < fraction; i++) {
      if (gap <= 0.001 || i >= 40) {
        hit = other;
        fraction = t;
        break;
      }
      t += gap / travel;
      if (t <= fraction) gap = clearance(between(from, to, t), other);
    }
  }
  if (hit) return { other: hit, fraction, at: between(from, to, fraction) };
}

// Where two cars touch, and the direction that pushes `a` away from `b`.
export function contact(a, b) {
  const axes = [a, b].flatMap(({ yaw = 0 }) => [
    { x: Math.cos(yaw), z: -Math.sin(yaw) },
    { x: Math.sin(yaw), z: Math.cos(yaw) },
  ]);
  const reach = (car, n) => {
    const { yaw = 0, halfWidth = 1.1, halfLength = 2.43 } = car;
    return (
      halfWidth * Math.abs(Math.cos(yaw) * n.x - Math.sin(yaw) * n.z) +
      halfLength * Math.abs(Math.sin(yaw) * n.x + Math.cos(yaw) * n.z)
    );
  };
  let normal,
    widest = -Infinity;
  for (const n of axes) {
    const off = (a.x - b.x) * n.x + (a.z - b.z) * n.z,
      gap = Math.abs(off) - reach(a, n) - reach(b, n);
    if (gap <= widest) continue;
    widest = gap;
    normal = { x: n.x * (Math.sign(off) || 1), z: n.z * (Math.sign(off) || 1) };
  }
  // Each centre clamped to the other car. Halfway between is the overlap.
  const nearest = (car, p) => {
    const { yaw = 0, halfWidth = 1.1, halfLength = 2.43 } = car,
      dx = p.x - car.x,
      dz = p.z - car.z,
      c = Math.cos(yaw),
      s = Math.sin(yaw);
    const right = Math.max(-halfWidth, Math.min(halfWidth, dx * c - dz * s)),
      back = Math.max(-halfLength, Math.min(halfLength, dx * s + dz * c));
    return { x: car.x + right * c + back * s, z: car.z - right * s + back * c };
  };
  const p = nearest(a, b),
    q = nearest(b, a);
  return { normal, at: { x: (p.x + q.x) / 2, z: (p.z + q.z) / 2 } };
}
const turning = 2.4; // how hard a car is to spin, in square metres
// Velocities after a hit, in metres per second. `share` is the part of the
// impulse `a` takes: half against another car, all of it against a kerb.
export function rebound(a, b, va, vb, { normal, at }, share = 0.5) {
  const closing = Math.max(0, (vb.x - va.x) * normal.x + (vb.z - va.z) * normal.z),
    push = 1.2 * closing;
  const after = (car, v, k) => {
    const jx = normal.x * push * k,
      jz = normal.z * push * k;
    const spin = (0.55 * ((at.z - car.z) * jx - (at.x - car.x) * jz)) / turning;
    return { vx: v.x + jx, vz: v.z + jz, spin: Math.max(-2.6, Math.min(2.6, spin)) };
  };
  return { closing, a: after(a, va, share), b: b && after(b, vb, share - 1) };
}
export const velocity = (yaw, metres) => ({ x: -Math.sin(yaw) * metres, z: -Math.cos(yaw) * metres });
// Slide after a hit. Tyres dragged sideways take the speed out quickly.
export function slide(car, motion, dt) {
  const v = Math.hypot(motion.vx, motion.vz),
    left = v && Math.max(0, v - 8.5 * dt) / v;
  const next = {
    x: car.x + motion.vx * dt,
    z: car.z + motion.vz * dt,
    yaw: car.yaw + motion.spin * dt,
  };
  motion.vx *= left;
  motion.vz *= left;
  motion.spin *= Math.exp(-3.4 * dt);
  motion.still = v * left < 0.15 && Math.abs(motion.spin) < 0.08;
  return next;
}

// `normal` is where the hit came from. Without it, it counts as head-on.
export function accident(speed, vehicle, other, reverse = false, normal = null) {
  const way = reverse ? -1 : 1,
    v = velocity(vehicle.yaw, (speed / 3.6) * way),
    w = other ? velocity(other.yaw, other.speed || 0) : { x: 0, z: 0 };
  const closing = normal
    ? Math.max(0, (w.x - v.x) * normal.x + (w.z - v.z) * normal.z)
    : Math.hypot(v.x - w.x, v.z - w.z);
  if (closing < 2.5) return;
  const severe = closing >= 14;
  return {
    severe,
    closing,
    // Somebody calls the police about anything harder than a parking bump.
    reported: other ? closing >= 5 || !!other.police : closing >= 10,
    shake: Math.min(1, closing / 21),
    delay: severe ? 1.8 : 0.45,
    label: severe ? "Heavy crash" : "Collision",
  };
}
