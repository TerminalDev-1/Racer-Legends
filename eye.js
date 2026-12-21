import * as T from "three";

// The Kingston Eye: a 64 m observation wheel in Eastside Park. It turns once
// every twelve minutes, its 24 glass pods stay level, and after dark the rim
// and the pods light up. The wheel faces west, towards Eden Street.
export function kingstonEye(scene, { x, z }, phase, { scale = 1, minutes = 12, hall = true } = {}) {
  const root = new T.Group();
  root.position.set(x, 0, z);
  root.scale.setScalar(scale);
  scene.add(root);
  const R = 30,
    HUB = 35.5,
    PODS = 24;
  const white = new T.MeshStandardMaterial({ color: 0xeef1f3, metalness: 0.55, roughness: 0.32 }),
    grey = new T.MeshStandardMaterial({ color: 0x8d969c, metalness: 0.6, roughness: 0.4 }),
    glass = new T.MeshStandardMaterial({ color: 0x9fc4d4, metalness: 0.3, roughness: 0.08, transparent: true, opacity: 0.62 }),
    floor = new T.MeshStandardMaterial({ color: 0x5c6870, roughness: 0.7 }),
    led = new T.MeshBasicMaterial({ color: 0xffffff }),
    podGlow = new T.MeshBasicMaterial({ color: 0xffffff });
  const add = (parent, geo, mat, px, py, pz, shadow = true) => {
    const m = new T.Mesh(geo, mat);
    m.position.set(px, py, pz);
    m.castShadow = shadow;
    m.receiveShadow = true;
    parent.add(m);
    return m;
  };
  // A straight tube between two points.
  function strut(parent, a, b, r, mat = white) {
    const d = new T.Vector3().subVectors(b, a),
      m = add(parent, new T.CylinderGeometry(r, r, d.length(), 10), mat, (a.x + b.x) / 2, (a.y + b.y) / 2, (a.z + b.z) / 2);
    m.quaternion.setFromUnitVectors(new T.Vector3(0, 1, 0), d.normalize());
    return m;
  }
  // Two A-frames carry the axle from the east side, leaning in like the real thing.
  const hub = new T.Vector3(0, HUB, 0);
  for (const s of [-1, 1]) {
    strut(root, new T.Vector3(9, 0, s * 17), new T.Vector3(3.2, HUB, s * 0.6), 0.75);
    strut(root, new T.Vector3(14, 0, s * 4), new T.Vector3(3.2, HUB, s * 0.6), 0.6, grey);
    add(root, new T.BoxGeometry(3.4, 1.2, 3.4), floor, 9, 0.6, s * 17);
  }
  for (const y of [9, 20]) {
    const t = y / HUB;
    strut(root, new T.Vector3(9 - 5.8 * t, y, 17 * (1 - t) + 0.6 * t), new T.Vector3(9 - 5.8 * t, y, -(17 * (1 - t) + 0.6 * t)), 0.35, grey);
  }
  strut(root, new T.Vector3(4.6, HUB, 0), new T.Vector3(-2.6, HUB, 0), 1.1, grey);
  add(root, new T.CylinderGeometry(2.4, 2.4, 2.6, 24).rotateZ(Math.PI / 2), white, 0, HUB, 0);

  const wheel = new T.Group();
  wheel.position.copy(hub);
  root.add(wheel);
  // Two rims a few metres apart, tied together and back to the hub by cables.
  for (const s of [-1, 1]) add(wheel, new T.TorusGeometry(R, 0.42, 8, 120).rotateY(Math.PI / 2), white, s * 1.5, 0, 0);
  const ring = add(wheel, new T.TorusGeometry(R + 0.55, 0.12, 6, 160).rotateY(Math.PI / 2), led, 0, 0, 0, false);
  ring.userData.led = true;
  for (let k = 0; k < 48; k++) {
    const a = (k / 48) * Math.PI * 2,
      rim = new T.Vector3(k % 2 ? 1.5 : -1.5, R * Math.sin(a), R * Math.cos(a));
    strut(wheel, new T.Vector3(k % 2 ? 1.2 : -1.2, 0, 0), rim, 0.07, grey).castShadow = false;
    if (k % 2 === 0) strut(wheel, new T.Vector3(-1.5, R * Math.sin(a), R * Math.cos(a)), new T.Vector3(1.5, R * Math.sin(a), R * Math.cos(a)), 0.16, white);
  }
  // The pods: glass capsules with a floor and a white collar, always level.
  const capsule = new T.CapsuleGeometry(1.55, 4.6, 6, 16).rotateZ(Math.PI / 2),
    collar = new T.TorusGeometry(1.62, 0.16, 6, 24).rotateY(Math.PI / 2),
    deck = new T.BoxGeometry(5.6, 0.18, 2.4),
    lamp = new T.BoxGeometry(5, 0.08, 0.5);
  const pods = [];
  for (let k = 0; k < PODS; k++) {
    const pod = new T.Group();
    add(pod, capsule, glass, 0, 0, 0, false);
    for (const px of [-2.2, 2.2]) add(pod, collar, white, px, 0, 0, false);
    add(pod, deck, floor, 0, -1.05, 0, false);
    add(pod, lamp, podGlow, 0, 1.35, 0, false);
    add(pod, new T.BoxGeometry(0.3, 1.4, 0.3), white, 0, 2.2, 0, false);
    root.add(pod);
    pods.push(pod);
  }
  // A ticket hall and a queue at the foot of it.
  if (hall) {
  add(root, new T.BoxGeometry(40, 0.18, 26), floor, -18, 0.09, 0, false);
  add(root, new T.BoxGeometry(10, 4.2, 18), new T.MeshStandardMaterial({ color: 0x23323c, roughness: 0.4 }), -36, 2.1, -22);
  add(root, new T.BoxGeometry(11, 0.35, 19), white, -36, 4.35, -22);
  for (let k = 0; k < 5; k++) add(root, new T.BoxGeometry(0.08, 1, 14), grey, -28 + k * 2.2, 0.5, -4, false);

  }
  const turn = (Math.PI * 2) / (minutes * 60);
  const glow = new T.Color();
  return {
    update(time) {
      const night = Math.max(0, Math.min(1, -phase.value * 3 + 0.3));
      const a = time * turn;
      wheel.rotation.x = a;
      pods.forEach((pod, k) => {
        const b = a + (k / PODS) * Math.PI * 2,
          r = R + 2.1;
        pod.position.set(0, HUB + r * Math.sin(b), r * Math.cos(b));
      });
      // Pink and violet after dark, slowly changing; a soft white by day.
      glow.setHSL((0.82 + Math.sin(time * 0.05) * 0.08 + 1) % 1, 0.75, 0.6);
      led.color.setRGB(1, 1, 1).lerp(glow, night).multiplyScalar(0.9 + night * 2.2);
      podGlow.color.setRGB(1, 0.92, 0.78).multiplyScalar(0.7 + night * 2.4);
    },
  };
}
