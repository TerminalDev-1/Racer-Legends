import * as T from "three";

// Umbrellas for everybody on the pavement when it rains: one batch for the
// canopies and one for the sticks, whoever is underneath.
const colours = [0x14161a, 0x14161a, 0x1c2b45, 0x3a1a22, 0x23262c, 0x7d1f28, 0x2b4a3c, 0xb9a98a].map((c) => new T.Color(c));
function canopy() {
  // Eight panels that sag between the ribs, curved down at the edge.
  const RIBS = 8,
    AROUND = 48,
    RINGS = 6,
    position = [],
    index = [];
  for (let r = 0; r <= RINGS; r++)
    for (let a = 0; a <= AROUND; a++) {
      const t = r / RINGS,
        angle = (a / AROUND) * Math.PI * 2,
        between = Math.abs(Math.sin((angle * RIBS) / 2)),
        out = 0.53 * Math.sin((t * Math.PI) / 2.25) * (1 - 0.055 * between * t * t);
      position.push(Math.cos(angle) * out, 0.2 * Math.cos(t * 1.42) - 0.022 * between * t, Math.sin(angle) * out);
    }
  for (let r = 0; r < RINGS; r++)
    for (let a = 0; a < AROUND; a++) {
      const i = r * (AROUND + 1) + a,
        j = i + AROUND + 1;
      index.push(i, i + 1, j, i + 1, j + 1, j);
    }
  const g = new T.BufferGeometry();
  g.setAttribute("position", new T.Float32BufferAttribute(position, 3));
  g.setIndex(index);
  g.computeVertexNormals();
  return g;
}
export function umbrellas(scene, room) {
  const cloth = new T.InstancedMesh(canopy(), new T.MeshStandardMaterial({ roughness: 0.55, side: T.DoubleSide }), room),
    stick = new T.InstancedMesh(new T.CylinderGeometry(0.0055, 0.0055, 0.86, 8).translate(0, -0.2, 0), new T.MeshStandardMaterial({ color: 0x24262a, roughness: 0.4, metalness: 0.6 }), room);
  const at = new T.Object3D();
  let count = 0;
  for (const m of [cloth, stick]) {
    m.castShadow = true;
    m.frustumCulled = false;
    m.count = 0;
    m.visible = false;
    m.userData.noReflection = true;
    scene.add(m);
  }
  cloth.receiveShadow = true;
  for (let i = 0; i < room; i++) cloth.setColorAt(i, colours[0]);
  return {
    start() {
      count = 0;
    },
    // Over the right shoulder of somebody who stands at p.
    add(p, tall, id) {
      if (count >= room) return;
      const c = Math.cos(p.yaw),
        s = Math.sin(p.yaw),
        x = 0.17 * tall,
        z = -0.27 * tall;
      at.position.set(p.x + c * x + s * z, p.floor + 1.93 * tall, p.z - s * x + c * z);
      at.rotation.set(0.1, p.yaw, 0, "YXZ");
      at.updateMatrix();
      cloth.setMatrixAt(count, at.matrix);
      stick.setMatrixAt(count, at.matrix);
      cloth.setColorAt(count++, colours[Math.abs(Math.round(id)) % colours.length]);
    },
    done() {
      for (const m of [cloth, stick]) {
        m.count = count;
        m.visible = count > 0;
        if (count) m.instanceMatrix.needsUpdate = true;
      }
      if (count) cloth.instanceColor.needsUpdate = true;
    },
  };
}
