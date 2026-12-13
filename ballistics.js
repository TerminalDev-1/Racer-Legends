import * as T from "three";

const MAX = 48;
// What gunfire looks like: glowing streaks, flashes at the muzzle, and sparks
// or little fountains where a round comes down.
export function ballistics(scene) {
  const streaks = new T.InstancedMesh(
    new T.BoxGeometry(0.045, 0.045, 1).translate(0, 0, 0.5),
    new T.MeshBasicMaterial({ color: new T.Color(6, 3.6, 1.1), transparent: true, opacity: 0.9, blending: T.AdditiveBlending, depthWrite: false }),
    MAX,
  );
  streaks.frustumCulled = false;
  streaks.userData.noReflection = true;
  streaks.count = 0;
  scene.add(streaks);
  const c = document.createElement("canvas");
  c.width = c.height = 64;
  const pen = c.getContext("2d"),
    fade = pen.createRadialGradient(32, 32, 0, 32, 32, 32);
  fade.addColorStop(0, "#fff");
  fade.addColorStop(0.3, "#ffd27a90");
  fade.addColorStop(1, "#ff900000");
  pen.fillStyle = fade;
  pen.fillRect(0, 0, 64, 64);
  const map = new T.CanvasTexture(c);
  const puffs = Array.from({ length: 40 }, () => {
    const s = new T.Sprite(new T.SpriteMaterial({ map, transparent: true, depthWrite: false, blending: T.AdditiveBlending }));
    s.visible = false;
    s.userData = { t: 1, life: 1, noReflection: true };
    scene.add(s);
    return s;
  });
  let next = 0;
  const puff = (p, color, size, life, vy = 0, spread = 0) => {
    const s = puffs[next++ % puffs.length];
    s.position.set(p.x, p.y, p.z);
    s.material.color.set(color);
    s.scale.setScalar(size);
    const a = Math.random() * 6.283;
    Object.assign(s.userData, { t: 0, life, size, vx: Math.cos(a) * spread, vz: Math.sin(a) * spread, vy });
    s.visible = true;
  };
  const m = new T.Matrix4(),
    q = new T.Quaternion(),
    at = new T.Vector3(),
    size = new T.Vector3(1, 1, 1),
    dir = new T.Vector3(),
    front = new T.Vector3(0, 0, 1);
  return {
    flash: (p) => puff(p, 0xffc56a, 1.1, 0.07),
    sparks(p) {
      puff(p, 0xffd9a0, 0.8, 0.1);
      for (let i = 0; i < 4; i++) puff(p, 0xff9d40, 0.11, 0.4, 2.5, 3);
    },
    plop(p) {
      for (let i = 0; i < 3; i++) puff(p, 0x9fb4b8, 0.35, 0.45, 2.6 + i, 0.5);
    },
    update(dt, bullets, visible = true) {
      streaks.count = visible ? Math.min(MAX, bullets.length) : 0;
      for (let i = 0; i < streaks.count; i++) {
        const b = bullets[i];
        dir.set(-b.vx, -b.vy, -b.vz).normalize();
        streaks.setMatrixAt(i, m.compose(at.set(b.x, b.y, b.z), q.setFromUnitVectors(front, dir), size.set(1, 1, 2.6)));
      }
      streaks.instanceMatrix.needsUpdate = true;
      for (const s of puffs) {
        if (!s.visible) continue;
        const u = s.userData;
        u.t += dt;
        u.vy -= 9 * dt * (u.vy ? 1 : 0);
        s.position.x += u.vx * dt;
        s.position.y += u.vy * dt;
        s.position.z += u.vz * dt;
        s.material.opacity = 1 - u.t / u.life;
        s.visible = visible && u.t < u.life;
      }
    },
  };
}
