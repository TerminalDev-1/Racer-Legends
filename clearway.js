import { clearance } from "./collisions.js";
import { road } from "./navigation.js";

// What keeps a pursuit free of crashes. Everybody else gets out of the way of
// the police car, and the police car never drives into what cannot move.
const WIDE = 1.1,
  LONG = 2.43, // half the size of a car
  ROOM = 0.6; // metres of air between two cars that pass each other
const frame = (yaw) => ({ fx: -Math.sin(yaw), fz: -Math.cos(yaw), rx: Math.cos(yaw), rz: -Math.sin(yaw) });
const extent = (c, yaw) => {
  const co = Math.abs(Math.cos(c.yaw - yaw)),
    si = Math.abs(Math.sin(c.yaw - yaw));
  return { w: co * WIDE + si * LONG, l: co * LONG + si * WIDE };
};
// How much metres of steering there is per metre of road at this speed.
export const bend = (kmh, grip = 1) => (0.19 * Math.min(1.12, grip)) / (1 + (kmh / (38 * grip)) ** 2);

// Call this before traffic moves, so that it drives on from its own lane.
export function settle(cars) {
  for (const c of cars)
    if (c.tilt) {
      c.yaw -= c.tilt;
      c.tilt = 0;
    }
}
// And this once it has moved. `lead` is the police car with `speed` in m/s and
// `curve`, the steering in radians per metre. Without one everybody drifts back.
export function clearway(cars, lead, dt) {
  for (const c of cars) {
    const still = !!c.motion || c.stalled > 0, // these stay where they are put
      shy = c.shy;
    if (shy && !still) {
      c.x += shy.x;
      c.z += shy.z;
    } else if (still) c.shy = null;
    if (!lead && !c.shy) continue;
    if (!lead || Math.abs(c.x - lead.x) + Math.abs(c.z - lead.z) > 190) {
      ease(c, dt);
      continue;
    }
    const { fx, fz, rx, rz } = frame(lead.yaw),
      dx = c.x - lead.x,
      dz = c.z - lead.z,
      along = dx * fx + dz * fz,
      { w, l } = extent(c, lead.yaw),
      reach = Math.min(along, 30);
    // Where they are next to the line that the police car is on.
    const off = dx * rx + dz * rz + (along > 0 ? (lead.curve ?? 0) * reach * reach * 0.5 : 0),
      need = WIDE + w + ROOM,
      facing = -(Math.sin(c.yaw) * fx + Math.cos(c.yaw) * fz) * (c.speed || 0),
      closing = Math.max(lead.speed - facing, 0.1),
      gap = along - LONG - l,
      time = gap / closing;
    const coming = lead.speed > 5 && along > -(LONG + l) && time < 1.9;
    if (coming && Math.abs(off) < need) {
      const at = (side) => {
        const by = side * need - off;
        return { by, ok: road(c.x + rx * by - rx * Math.sign(by) * 0.6, c.z + rz * by - rz * Math.sign(by) * 0.6) };
      };
      let side = c.side || Math.sign(off) || 1;
      if (!at(side).ok && at(-side).ok) side = -side;
      c.side = side;
      const { by } = at(side),
        pace = Math.min(18, Math.max(2.6, Math.abs(by) / Math.max(0.1, time * 0.55)));
      shift(c, rx, rz, Math.sign(by) * Math.min(Math.abs(by), pace * dt), still, dt);
    } else {
      if (along < -12 || along > 70 || lead.speed < 3) ease(c, dt, lead);
      if (!coming) c.side = 0;
    }
    // Whatever happens, the two never touch.
    if (clearance(c, lead) < 0.12 && !c.suspect) {
      const side = c.side || Math.sign(off) || 1,
        by = side * (need - ROOM + 0.15) - off;
      if (Math.sign(by) === side) shift(c, rx, rz, side * Math.min(Math.abs(by), 70 * dt), still, dt);
    }
  }
}
function shift(c, rx, rz, by, still, dt) {
  c.x += rx * by;
  c.z += rz * by;
  if (!still) c.shy = { x: (c.shy?.x ?? 0) + rx * by, z: (c.shy?.z ?? 0) + rz * by };
  // The nose goes first.
  const { rx: sx, rz: sz } = frame(c.yaw),
    sideways = ((rx * sx + rz * sz) * by) / Math.max(dt, 1e-3);
  c.tilt = -Math.max(-0.3, Math.min(0.3, sideways / Math.max(9, c.speed || 0)));
  c.yaw += c.tilt;
}
// Back to their own line, unless the police car is standing on it.
function ease(c, dt, lead = null) {
  const { shy } = c;
  if (!shy) return;
  const size = Math.hypot(shy.x, shy.z),
    by = Math.min(size, dt * Math.min(1.8, 0.5 + (c.speed || 0) * 0.3));
  if (size < 0.01) return void (c.shy = null);
  const to = { x: c.x - (shy.x / size) * by, z: c.z - (shy.z / size) * by, yaw: c.yaw };
  if (lead && clearance(to, lead) < 0.6) return;
  c.x = to.x;
  c.z = to.z;
  c.shy = { x: shy.x * (1 - by / size), z: shy.z * (1 - by / size) };
}

// The co-driver with a hand on the wheel. Takes what the player wants to do and
// gives back the nearest thing that does not end in a crash: the same steering
// if the road is clear, a little more or less if it is not, and a lower speed
// if there is no way around. `solid` cannot be moved, `soft` is on its way out.
const tries = [0, 0.07, -0.07, 0.15, -0.15, 0.28, -0.28, 0.45, -0.45, 0.7, -0.7, 1, -1, 1.4, -1.4, 1.9, -1.9, 2.5, -2.5];
const MOST = 1.7, // how far it turns the wheel, where the player's own limit is 1
  BRAKE = 13;
export function guard(car, kmh, steer, { drivable, solid = [], soft = [], grip = 1 }) {
  const v = kmh / 3.6;
  if (v < 1) return { steer, kmh };
  const look = Math.min(52, Math.max(7, v * 1.25)),
    step = Math.max(0.9, look / 30),
    per = bend(kmh, grip),
    near = (list) => list.filter((o) => Math.hypot(o.x - car.x, o.z - car.z) < look + 7 && clearance(car, o) > 0.05),
    walls = near(solid),
    others = near(soft);
  const free = (u) => {
    let { x, z, yaw } = car,
      s = 0,
      brush = 0,
      tight = 0;
    while (s < look) {
      yaw += u * per * step;
      x -= Math.sin(yaw) * step;
      z -= Math.cos(yaw) * step;
      if (!drivable(x, z)) return { s, brush, tight };
      // Half a metre from the kerb is better than right along it.
      const cx = Math.cos(yaw) * 0.5, cz = -Math.sin(yaw) * 0.5;
      if (!tight && s < 30 && !(drivable(x + cx, z + cz) && drivable(x - cx, z - cz))) tight = 1;
      const me = { x, z, yaw };
      if (walls.some((o) => clearance(me, o) < 0.25)) return { s, brush, tight };
      if (!brush && s < 24 && others.some((o) => clearance(me, o) < 0.1)) brush = 1;
      s += step;
    }
    return { s: look, brush, tight };
  };
  let best = null;
  for (const d of tries) {
    const u = Math.max(-MOST, Math.min(MOST, steer + d)),
      way = free(u),
      // Any way that is clear beats every way that is not.
      cost = way.s >= look ? Math.abs(u - steer) + way.brush * 0.35 + way.tight * 0.6 : 10 + look - way.s + Math.abs(u - steer) * 0.5;
    if (!best || cost < best.cost - 1e-9) best = { cost, u, ...way };
    if (!cost) break;
  }
  const safe = best.s >= look ? Infinity : Math.sqrt(2 * BRAKE * Math.max(0.4, best.s - 2)) * 3.6;
  return { steer: best.u, kmh: Math.min(kmh, safe) };
}
