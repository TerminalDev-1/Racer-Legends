// Shooting, for whoever does it. No luck in here: a shooter aims at where the
// target will be if it carries on as it did half a moment ago, and the rounds
// of a burst always fan out the same way. Keep changing direction and they
// miss, get out of range and they stop.
export const SPEED = 85, // metres per second, slow enough to see coming
  LAG = 0.55; // seconds the aim is behind

export class Gunfire {
  constructor(emit = () => {}) {
    this.emit = emit;
    this.reset();
  }
  reset() {
    this.bullets = [];
    this.guns = new Map();
  }
  // Call it every frame for everybody with a gun out. `gun` has
  // { range, burst, every, pause, spread, team, power }. True while in range.
  aim(id, from, target, gun, dt) {
    let g = this.guns.get(id);
    if (!g) this.guns.set(id, (g = { t: gun.pause * 0.6, shot: 0, vx: target.vx ?? 0, vz: target.vz ?? 0 }));
    g.fresh = true;
    const k = Math.min(1, dt / (gun.lag ?? LAG));
    g.vx += ((target.vx ?? 0) - g.vx) * k;
    g.vz += ((target.vz ?? 0) - g.vz) * k;
    const gap = Math.hypot(target.x - from.x, target.z - from.z);
    if (gap > gun.range) {
      g.t = Math.max(g.t, gun.pause * 0.5);
      g.shot = 0;
      return false;
    }
    g.t -= dt;
    if (g.t > 0) return true;
    this.fire(from, target, gun, g, gap);
    g.shot = (g.shot + 1) % gun.burst;
    g.t = g.shot ? gun.every : gun.pause;
    return true;
  }
  fire(from, target, gun, g, gap) {
    const speed = gun.speed ?? SPEED,
      t = gap / speed,
      x = target.x + g.vx * t,
      z = target.z + g.vz * t;
    // Left, right and straight on, in turn.
    const fan = gun.burst > 1 ? ((g.shot / (gun.burst - 1)) * 2 - 1) * gun.spread : 0,
      a = Math.atan2(x - from.x, z - from.z) + fan;
    const far = Math.hypot(x - from.x, z - from.z) || 1;
    const b = {
      x: from.x, y: from.y, z: from.z,
      vx: Math.sin(a) * speed, vz: Math.cos(a) * speed, vy: ((target.y - from.y) / far) * speed,
      speed,
      left: gun.range * 1.25, team: gun.team, power: gun.power,
    };
    this.bullets.push(b);
    this.emit("shot", { from, yaw: Math.atan2(-b.vx, -b.vz), team: gun.team });
  }
  // `targets` are { x, z, r, team, hit }. `blocked(x, z)` says where a wall is.
  update(dt, targets, blocked = () => false) {
    for (const [id, g] of this.guns) {
      if (!g.fresh) this.guns.delete(id);
      g.fresh = false;
    }
    this.bullets = this.bullets.filter((b) => {
      const speed = b.speed ?? SPEED,
        step = Math.min(b.left, speed * dt),
        dx = b.vx / speed,
        dz = b.vz / speed;
      let first = null,
        at = step;
      for (const t of targets) {
        if (t.team === b.team) continue;
        const along = (t.x - b.x) * dx + (t.z - b.z) * dz;
        if (along < -t.r || along > step + t.r * 0.5) continue;
        const aside = Math.abs((t.x - b.x) * dz - (t.z - b.z) * dx);
        if (aside < t.r && Math.max(0, along - t.r * 0.6) < at) {
          first = t;
          at = Math.max(0, along - t.r * 0.6);
        }
      }
      for (let d = 0; d < at; d += 1.5)
        if (blocked(b.x + dx * d, b.z + dz * d)) {
          this.emit("wall", { x: b.x + dx * d, y: b.y, z: b.z + dz * d });
          return false;
        }
      b.x += dx * at;
      b.z += dz * at;
      b.y += (b.vy / speed) * at;
      b.left -= step;
      if (first) {
        first.hit?.({ x: b.x, y: b.y, z: b.z, nx: -dx, nz: -dz, power: b.power });
        this.emit("hit", { x: b.x, y: b.y, z: b.z, target: first });
        return false;
      }
      if (b.left <= 0) this.emit("miss", { x: b.x, y: b.y, z: b.z });
      return b.left > 0;
    });
  }
}
