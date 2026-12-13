// What crashes have done to the player's car. Dents are stored in the car's
// own frame: where they are, which way the metal was pushed and how hard.
const limit = 10;
export const HALF = { width: 1.1, length: 2.43 };

// `at` and `normal` are in the world, `closing` in metres per second.
export function dentOn(car, { at, normal }, closing) {
  const c = Math.cos(car.yaw),
    s = Math.sin(car.yaw);
  const own = (x, z) => ({ x: x * c - z * s, z: x * s + z * c });
  const p = own(at.x - car.x, at.z - car.z),
    n = own(normal.x, normal.z);
  return { x: p.x, z: p.z, nx: n.x, nz: n.z, power: Math.max(0.05, Math.min(1, (closing - 1.5) / 18)) };
}

export class Damage {
  constructor(storage, key = "pacific-damage-v1") {
    this.storage = storage;
    this.key = key;
    let saved;
    try {
      saved = JSON.parse(storage?.getItem(key));
    } catch {}
    this.dents = Array.isArray(saved) ? saved.filter((d) => [d.x, d.z, d.nx, d.nz, d.power].every(Number.isFinite)) : [];
  }
  save() {
    try {
      this.storage?.setItem(this.key, JSON.stringify(this.dents));
    } catch {}
  }
  hit(car, touch, closing) {
    const dent = dentOn(car, touch, closing);
    // Hits on the same spot add up instead of filling the list.
    const same = this.dents.find(
      (d) => Math.hypot(d.x - dent.x, d.z - dent.z) < 0.5 && d.nx * dent.nx + d.nz * dent.nz > 0.8,
    );
    if (same) same.power = Math.min(1, Math.hypot(same.power, dent.power));
    else {
      this.dents.push(dent);
      if (this.dents.length > limit) {
        const least = this.dents.reduce((a, b) => (b.power < a.power ? b : a));
        this.dents.splice(this.dents.indexOf(least), 1);
      }
    }
    this.save();
    return same ?? dent;
  }
  // 0 is showroom, 1 is scrap.
  get total() {
    return 1 - this.dents.reduce((left, d) => left * (1 - 0.55 * d.power), 1);
  }
  get percent() {
    return Math.round(this.total * 100);
  }
  // How bad each side is, for the dashboard.
  get zones() {
    const zone = { front: 0, rear: 0, left: 0, right: 0 };
    for (const { x, z, power } of this.dents) {
      const end = Math.abs(z) / HALF.length > Math.abs(x) / HALF.width;
      const name = end ? (z < 0 ? "front" : "rear") : x < 0 ? "left" : "right";
      zone[name] = Math.min(1, zone[name] + power);
    }
    return zone;
  }
  // A bent car is slower and pulls towards the side that was hit.
  get pace() {
    return 1 - 0.55 * Math.max(0, this.total - 0.2);
  }
  get pull() {
    const side = this.dents.reduce((sum, d) => sum + (d.z < 0.4 ? -Math.sign(d.x) * Math.min(1, Math.abs(d.x)) * d.power : 0), 0);
    return Math.max(-0.12, Math.min(0.12, side * 0.1));
  }
  get cost() {
    return this.dents.length ? Math.max(10, Math.round((this.total * 160) / 5) * 5) : 0;
  }
  repair() {
    this.dents = [];
    this.save();
  }
}

const hash = (x, y, z) => {
  const n = Math.sin(x * 12.9898 + y * 78.233 + z * 37.719) * 43758.5453;
  return n - Math.floor(n);
};
// Smooth enough to buckle panels, uneven enough to look like torn metal.
function crumple(x, y, z) {
  const f = (a, b, c) => hash(Math.floor(a), Math.floor(b), Math.floor(c));
  const u = x * 6.5,
    v = y * 6.5,
    w = z * 6.5;
  const a = u - Math.floor(u),
    b = v - Math.floor(v),
    c = w - Math.floor(w);
  const mix = (p, q, t) => p + (q - p) * t * t * (3 - 2 * t);
  const layer = (k) => mix(mix(f(u, v, w + k), f(u + 1, v, w + k), a), mix(f(u, v + 1, w + k), f(u + 1, v + 1, w + k), a), b);
  return mix(layer(0), layer(1), c);
}
// Move a point of the bodywork, given in the car's frame.
export function bend(p, dents) {
  let { x, y, z } = p;
  for (const d of dents) {
    const dx = p.x - d.x,
      dz = p.z - d.z;
    const inward = dx * d.nx + dz * d.nz, // how far behind the struck surface
      along = dx * -d.nz + dz * d.nx;
    const reach = 0.4 + 0.8 * d.power,
      zone = 0.45 + 1.05 * d.power;
    const near = Math.max(0, 1 - Math.max(0, inward) / zone) * Math.exp(-((along / reach) ** 2)) * Math.exp(-(((p.y - 0.62) / 0.75) ** 2));
    if (near < 0.004) continue;
    const buckle = crumple(p.x, p.y, p.z) - 0.5;
    const push = (0.05 + 0.5 * d.power) * near ** 1.25 * (1 + 0.95 * buckle);
    x += d.nx * push - d.nz * push * 0.28 * buckle;
    z += d.nz * push + d.nx * push * 0.28 * buckle;
    // The bonnet folds upwards where it has nowhere else to go.
    if (p.y > 0.5) y += d.power * near * (0.17 * Math.sin(inward * 7.5 + along * 1.4) + 0.12 * buckle);
    else y -= d.power * near * 0.05;
  }
  return { x, y, z };
}
