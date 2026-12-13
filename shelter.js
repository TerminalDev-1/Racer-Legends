import { block, snap, district } from "./navigation.js";
import { laneSign } from "./world.js";

// Where people go when a tornado is coming. Everybody runs along the pavement
// to the nearest real door, and walks the same way back afterwards.
const KERB = 14, // the pavement people walk on, from the middle of the street
  ROAD = 8, // where the road itself begins
  FARTHEST = 90;

// The street doors of every shop and home, sorted by avenue.
export function doorways(shops) {
  const avenues = new Map();
  for (const { avenue, x, z, side } of shops) {
    if (!avenues.has(avenue)) avenues.set(avenue, []);
    avenues.get(avenue).push({ x, z, side, kerb: avenue - side * KERB, road: avenue - side * ROAD });
  }
  return avenues;
}
const far = (a, b) => Math.hypot(a.x - b.x, a.z - b.z);

// The nearest door for somebody on the pavement of an avenue. Crossing the
// road counts for more, because there is traffic on it.
function nearestDoor(avenues, at) {
  let best,
    least = FARTHEST;
  for (const door of avenues.get(snap(at.x)) ?? []) {
    const cost = Math.abs(door.z - at.z) + (Math.abs(door.kerb - at.x) < 3 ? 0 : 30);
    if (cost < least) {
      least = cost;
      best = door;
    }
  }
  return { door: best, cost: least };
}
function indoors(path, door) {
  const last = path.at(-1);
  if (Math.abs(door.kerb - last.x) < 3) path.push({ x: last.x, z: door.z });
  else path.push({ x: last.x, z: door.z }, { x: door.road, z: door.z });
  path.push({ x: door.x - door.side * 2.4, z: door.z });
  return { path, door };
}

// `from` is on the pavement round the block centred at (bx, bz).
export function shelterOnFoot(avenues, from, bx, bz) {
  const path = [{ x: from.x, z: from.z }];
  // There are no doors on the cross streets, so those go round the corner.
  if (bz !== undefined && Math.abs(from.z - bz) > Math.abs(from.x - bx))
    path.push({ x: bx + (from.x < bx ? -1 : 1) * (block / 2 - KERB), z: from.z });
  const { door } = nearestDoor(avenues, path.at(-1));
  return door ? indoors(path, door) : { path: [path[0]] };
}

// Out of the driver's door, behind the car and off the road.
export const driverSide = -laneSign;
export function shelterFromCar(avenues, car) {
  const s = Math.sin(car.yaw),
    c = Math.cos(car.yaw),
    spot = (right, back) => ({ x: car.x + right * c + back * s, z: car.z - right * s + back * c });
  const start = [spot(driverSide * 1.55, -0.1), spot(driverSide * 1.55, 3.1)],
    behind = start[1];
  if (!car.edge && district(car.x, car.z)) {
    const avenue = snap(car.x),
      street = snap(car.z);
    let ways;
    if (car.vertical)
      ways = [1, -1].map((side) => [{ x: avenue + side * ROAD, z: behind.z }, { x: avenue + side * KERB, z: behind.z }]);
    else
      ways = [-1, 1].map((side) => {
        const corner = avenue + (Math.sign(car.x - avenue) || 1) * KERB,
          z = street + side * KERB;
        return [{ x: behind.x, z: street + side * ROAD }, { x: behind.x, z }, { x: corner, z }];
      });
    let best;
    for (const way of ways) {
      const { door, cost } = nearestDoor(avenues, way.at(-1));
      const total = cost + far(behind, way[0]);
      if (door && (!best || total < best.total)) best = { total, way, door };
    }
    if (best) return indoors([...start, ...best.way], best.door);
  }
  // Out on the motorway there is no door to run to. They get well off the
  // road and lie low.
  if (car.edge) {
    const { edge, lane } = car,
      side = Math.sign(lane) || Math.sign(car.z - edge.at(car.x)) || 1;
    // Straight off the road, whichever way the bend lies.
    const out = -Math.sign(s) * side;
    return { path: [...start, spot(out * (edge.width + 6 - Math.abs(lane)), 3.6)] };
  }
  return { path: [...start, spot(-driverSide * 9, 5)] };
}

// Somebody on their way along one of those paths.
export class Dash {
  s = 0;
  constructor({ path, door = null }, pace = 5) {
    // Corners that fall on top of each other would leave no direction to face.
    this.path = path.filter((p, i) => !i || far(p, path[i - 1]) > 0.05);
    this.door = door;
    this.pace = pace;
    this.along = [0];
    for (let i = 1; i < this.path.length; i++) this.along.push(this.along[i - 1] + far(this.path[i], this.path[i - 1]));
  }
  get length() {
    return this.along.at(-1);
  }
  get arrived() {
    return this.s >= this.length;
  }
  // Through the door and out of sight.
  get hidden() {
    return !!this.door && this.s > this.length - 1.72;
  }
  flee(dt) {
    this.s = Math.min(this.length, this.s + this.pace * dt);
    this.back = false;
  }
  // Returns whether they are back where they started.
  home(dt, pace = 1.5) {
    this.s = Math.max(0, this.s - pace * dt);
    this.back = true;
    return this.s === 0;
  }
  spot(s) {
    const { path, along } = this;
    let i = 1;
    while (i < along.length - 1 && along[i] < s) i++;
    if (!along[i]) return path[0];
    const t = Math.max(0, Math.min(1, (s - along[i - 1]) / (along[i] - along[i - 1])));
    return { x: path[i - 1].x + (path[i].x - path[i - 1].x) * t, z: path[i - 1].z + (path[i].z - path[i - 1].z) * t };
  }
  // Where they are and which way they face, with the corners taken in a curve.
  get place() {
    const a = this.spot(Math.max(0, this.s - 0.6)),
      b = this.spot(Math.min(this.length, this.s + 0.6)),
      way = this.back ? -1 : 1;
    return { x: (a.x + b.x) / 2, z: (a.z + b.z) / 2, yaw: Math.atan2(way * (a.x - b.x), way * (a.z - b.z)) };
  }
  // How far the door stands open for them, from 0 to 1.
  get opening() {
    if (!this.door) return 0;
    const gone = Math.abs(this.length - 1.6 - this.s);
    return this.back === undefined || (this.arrived && !this.back) ? 0 : Math.max(0, Math.min(1, (3.4 - gone) / 1.6));
  }
}
