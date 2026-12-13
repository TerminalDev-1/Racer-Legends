import * as T from "three";
import { grids, block, north, south } from "./navigation.js";
import { merge } from "./bodywork.js";

// People walk laps of their block. Positions are a pure function of time, so
// only the blocks near the camera cost anything.
const half = 46;
const lap = half * 8;
export function lapPoint(s, inset = 0) {
  const r = half - inset;
  const t = ((s % lap) + lap) % lap,
    side = Math.floor(t / (half * 2)),
    u = (t / (half * 2) - side) * 2 * r - r;
  return side === 0
    ? { x: r, z: u, yaw: Math.PI }
    : side === 1
      ? { x: -u, z: r, yaw: Math.PI / 2 }
      : side === 2
        ? { x: -r, z: -u, yaw: 0 }
        : { x: u, z: -r, yaw: -Math.PI / 2 };
}
const hash = (n) => {
  const v = Math.sin(n * 127.1) * 43758.5453;
  return v - Math.floor(v);
};
export function crowd(scene) {
  const ball = (r, x, y, z, sx = 1, sy = 1, sz = 1) =>
    new T.SphereGeometry(r, 10, 7).scale(sx, sy, sz).translate(x, y, z);
  const rod = (a, b, l) => new T.CapsuleGeometry(a, l, 2, 7).scale(1, 1, b).translate(0, -l / 2, 0);
  const torso = new T.LatheGeometry(
    [
      [0, 0],
      [0.15, 0.0],
      [0.165, 0.08],
      [0.15, 0.2],
      [0.18, 0.38],
      [0.185, 0.46],
      [0.12, 0.53],
      [0, 0.55],
    ].map(([x, y]) => new T.Vector2(x, y)),
    14,
  ).scale(1, 1, 0.66);
  const parts = {
    torso,
    skin: merge([ball(0.1, 0, 0.14, 0, 0.92, 1.18, 1), ball(0.05, 0, 0.0, 0, 1, 1.6, 1)]),
    hair: merge([ball(0.108, 0, 0.17, 0.018, 0.97, 1.02, 1), ball(0.07, 0, 0.1, 0.055, 1.1, 1.2, 0.8)]),
    thigh: rod(0.078, 1.05, 0.36),
    shin: rod(0.056, 1, 0.36),
    shoe: new T.SphereGeometry(0.07, 10, 7).scale(0.78, 0.6, 1.75).translate(0, -0.43, -0.045),
    arm: rod(0.048, 1, 0.25),
  };
  const fabric = new T.MeshStandardMaterial({ roughness: 0.85 });
  const max = 64;
  const mesh = {};
  for (const [name, g] of Object.entries(parts)) {
    const per = ["torso", "skin", "hair"].includes(name) ? 1 : name === "arm" ? 4 : 2;
    const m = (mesh[name] = new T.InstancedMesh(g, fabric, max * per));
    m.frustumCulled = false;
    m.castShadow = ["torso", "thigh", "shin"].includes(name);
    m.userData.noReflection = true;
    m.receiveShadow = true;
    m.instanceMatrix.setUsage(T.DynamicDrawUsage);
    scene.add(m);
  }
  const shirts = [0xb8402f, 0xe9e4d8, 0x2c4a63, 0x31343a, 0x7d8f69, 0xd9a441, 0x6b4a7a, 0x4f8fa3, 0xc9b79c],
    trousers = [0x26303f, 0x3c3a37, 0x58606b, 0x8a7a61, 0x191b1f],
    skins = [0xf0c9a8, 0xc98f68, 0x8f5d3d, 0x5f3b27, 0xddb08c],
    hairs = [0x1b1411, 0x3b2619, 0x7a5430, 0x0f0f12, 0xb59a6a];
  const root = new T.Object3D(),
    joint = new T.Object3D(),
    matrix = new T.Matrix4(),
    hip = new T.Matrix4(),
    tone = new T.Color();
  function add(name, parent, color, y, x = 0, rx = 0, rz = 0) {
    const m = mesh[name];
    joint.position.set(x, y, 0);
    joint.rotation.set(rx, 0, rz);
    joint.updateMatrix();
    matrix.multiplyMatrices(parent, joint.matrix);
    m.setMatrixAt(m.count, matrix);
    m.setColorAt(m.count++, tone.setHex(color));
    return matrix;
  }
  function person(x, z, yaw, id, pace, time, height) {
    const jog = pace > 2,
      stride = (time * pace) / (jog ? 1.15 : 0.74) + hash(id) * 9,
      phase = stride * Math.PI,
      swing = jog ? 0.75 : 0.46;
    root.position.set(x, 0.11 + height * (0.9 + 0.022 * Math.abs(Math.cos(phase))), z);
    root.rotation.set(0, yaw, 0);
    root.scale.setScalar(height);
    root.updateMatrix();
    const shirt = shirts[Math.floor(hash(id + 3) * shirts.length)],
      cloth = trousers[Math.floor(hash(id + 5) * trousers.length)],
      skin = skins[Math.floor(hash(id + 8) * skins.length)],
      hair = hairs[Math.floor(hash(id + 13) * hairs.length)];
    const lean = jog ? -0.14 : -0.03;
    add("torso", root.matrix, shirt, -0.02, 0, lean);
    add("skin", root.matrix, skin, 0.56, 0, lean * 0.3);
    add("hair", root.matrix, hair, 0.56, 0, lean * 0.3);
    for (const s of [-1, 1]) {
      const a = s * Math.sin(phase) * swing;
      hip.copy(add("thigh", root.matrix, cloth, 0, s * 0.085, a));
      const bend = -Math.max(0, Math.cos(phase) * -s) * (jog ? 1.25 : 0.75) - 0.06;
      const knee = add("shin", hip, cloth, -0.41, 0, bend);
      hip.copy(knee);
      add("shoe", hip, hash(id + 21) > 0.5 ? 0xe8e6e0 : 0x1c1d21, 0);
      const sleeves = hash(id + 17) > 0.45 ? shirt : skin;
      hip.copy(add("arm", root.matrix, shirt, 0.44, s * 0.215, -a * 0.8, s * 0.1));
      add("arm", hip, sleeves, -0.28, 0, jog ? 1.3 : 0.3);
    }
  }
  return (camera, time, player, fair, twister) => {
    for (const m of Object.values(mesh)) m.count = 0;
    let n = 0;
    const each = fair > 0.5 ? 7 : 4;
    const step = (x, z, yaw, id, pace) => {
      if (n >= max || Math.hypot(x - camera.x, z - camera.z) > 95) return;
      // Nobody stays on their feet inside a tornado.
      if (twister?.grip && Math.hypot(x - twister.x, z - twister.z) < 30 * twister.grip) return;
      // Make room for the player instead of walking through them.
      if (player) {
        const dx = x - player.x,
          dz = z - player.z,
          d = Math.hypot(dx, dz);
        if (d < 1.1) {
          x += (dx / (d || 1)) * (1.1 - d);
          z += (dz / (d || 1)) * (1.1 - d);
        }
      }
      n++;
      person(x, z, yaw, id, pace, time, 0.94 + hash(id + 2) * 0.13);
    };
    for (const {west,east,north,south} of grids) for (let bx = west+60; bx < east; bx += block) {
      if (Math.abs(bx - camera.x) > 150) continue;
      for (let bz = north + 60; bz < south; bz += block) {
        if (Math.abs(bz - camera.z) > 150) continue;
        const seed = bx * 7 + bz * 13;
        // The garage forecourt stays clear.
        const garage = bx === 180 && bz === -60;
        for (let i = 0; i < each; i++) {
          const id = seed + i * 31,
            way = i % 2 ? 1 : -1,
            pace = 1.15 + hash(id) * 0.45;
          const p = lapPoint(hash(id + 1) * lap + way * pace * time, i % 2 ? 0 : 0.55);
          if (garage && p.x < -40 && Math.abs(p.z) < 18) continue;
          step(bx + p.x, bz + p.z, p.yaw + (way > 0 ? 0 : Math.PI), id, pace);
        }
      }
    }
    // Joggers and strollers along the seafront promenade.
    if (camera.x < 90)
      for (let i = 0; i < 34; i++) {
        const jogger = i % 3 === 0,
          pace = jogger ? 3.1 : 1.25,
          way = i % 2 ? 1 : -1,
          length = south - north - 40;
        const t = (hash(i + 400) * length + pace * time) % length;
        step(jogger ? -10.7 : -11.7, way > 0 ? north + 20 + t : south - 20 - t, way > 0 ? Math.PI : 0, i + 900, pace);
      }
    for (const m of Object.values(mesh)) {
      m.instanceMatrix.needsUpdate = true;
      if (m.instanceColor) m.instanceColor.needsUpdate = true;
    }
  };
}
