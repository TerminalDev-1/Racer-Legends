import * as T from "three";
import { RoundedBoxGeometry } from "three/addons/geometries/RoundedBoxGeometry.js";
import { pedestrian } from "./pedestrian.js";
import { wardrobe } from "./wardrobe.js";
import { region, world } from "./world.js";

// Police motorcycles: a big touring bike in the force's livery with its rider.
// Patrol decides where a bike goes (a unit with `bike` set); this draws it.
// Forward is -z, like every car in the game.
const BLUE = { uk: 0x1d4fb8, us: 0x16305e, pk: 0x1b3a6b, in: 0x1f4f95 }[region];
const WHEEL = 0.355,
  FRONT = -0.74,
  REAR = 0.76;

// Battenburg-style squares for the fairing sides and the panniers.
function checks(columns, rows) {
  const c = document.createElement("canvas");
  c.width = columns * 32;
  c.height = rows * 32;
  const g = c.getContext("2d");
  const hex = (n) => "#" + n.toString(16).padStart(6, "0");
  for (let x = 0; x < columns; x++)
    for (let y = 0; y < rows; y++) {
      g.fillStyle = hex((x + y) % 2 ? BLUE : world.police);
      g.fillRect(x * 32, y * 32, 32, 32);
    }
  const map = new T.CanvasTexture(c);
  map.colorSpace = T.SRGBColorSpace;
  map.magFilter = T.NearestFilter;
  return map;
}

function build() {
  const paint = new T.MeshPhysicalMaterial({ color: 0xf2f4f5, roughness: 0.3, metalness: 0.1, clearcoat: 0.9, clearcoatRoughness: 0.1 }),
    livery = new T.MeshPhysicalMaterial({ map: checks(4, 2), roughness: 0.35, clearcoat: 0.7 }),
    band = new T.MeshPhysicalMaterial({ map: checks(6, 1), roughness: 0.35, clearcoat: 0.7 }),
    dark = new T.MeshStandardMaterial({ color: 0x1a1c20, roughness: 0.55, metalness: 0.4 }),
    rubber = new T.MeshStandardMaterial({ color: 0x141516, roughness: 0.92 }),
    alloy = new T.MeshStandardMaterial({ color: 0x9aa1a8, roughness: 0.28, metalness: 0.85 }),
    chrome = new T.MeshStandardMaterial({ color: 0xd4d8dc, roughness: 0.16, metalness: 1 }),
    seat = new T.MeshStandardMaterial({ color: 0x101113, roughness: 0.8 }),
    screen = new T.MeshPhysicalMaterial({ color: 0x9fb4c4, roughness: 0.04, transmission: 0.6, transparent: true, opacity: 0.45, side: T.DoubleSide }),
    lamp = new T.MeshBasicMaterial({ color: new T.Color(2.4, 2.3, 2.1) }),
    tail = new T.MeshBasicMaterial({ color: new T.Color(2.2, 0.06, 0.04) }),
    blueA = new T.MeshBasicMaterial({ color: new T.Color(0.1, 0.3, 3) }),
    blueB = new T.MeshBasicMaterial({ color: new T.Color(0.1, 0.3, 3) });
  const bike = new T.Group(),
    body = new T.Group();
  bike.add(body);
  const add = (geo, mat, x, y, z, rx = 0, ry = 0, rz = 0, parent = body) => {
    const m = new T.Mesh(geo, mat);
    m.position.set(x, y, z);
    m.rotation.set(rx, ry, rz);
    m.castShadow = m.receiveShadow = true;
    parent.add(m);
    return m;
  };
  const rounded = (w, h, d, r) => new RoundedBoxGeometry(w, h, d, 3, r);
  // A rod from one point to another.
  const rod = (r, a, b, mat) => {
    const from = new T.Vector3(...a),
      to = new T.Vector3(...b),
      m = add(new T.CylinderGeometry(r, r, from.distanceTo(to), 10), mat, 0, 0, 0);
    m.position.copy(from).add(to).multiplyScalar(0.5);
    m.quaternion.setFromUnitVectors(new T.Vector3(0, 1, 0), to.sub(from).normalize());
    return m;
  };
  // Wheels: tyre, rim and brake disc, turning about the x axis.
  const wheels = [FRONT, REAR].map((z) => {
    const w = new T.Group();
    w.position.set(0, WHEEL, z);
    body.add(w);
    add(new T.TorusGeometry(0.29, 0.066, 12, 32), rubber, 0, 0, 0, 0, Math.PI / 2, 0, w);
    add(new T.CylinderGeometry(0.235, 0.235, 0.07, 24), alloy, 0, 0, 0, 0, 0, Math.PI / 2, w);
    add(new T.CylinderGeometry(0.075, 0.075, 0.13, 12), dark, 0, 0, 0, 0, 0, Math.PI / 2, w);
    for (let i = 0; i < 5; i++) add(new T.BoxGeometry(0.075, 0.03, 0.2), dark, 0, 0, 0, (i * Math.PI * 2) / 5, 0, 0, w).geometry.translate(0, 0, 0.12);
    add(new T.CylinderGeometry(0.16, 0.16, 0.012, 24), chrome, -0.05, 0, 0, 0, 0, Math.PI / 2, w);
    return w;
  });
  // Front forks, raked back to the headstock.
  for (const x of [-0.085, 0.085]) rod(0.03, [x, WHEEL, FRONT], [x, 0.98, -0.52], chrome);
  add(new T.TorusGeometry(0.41, 0.035, 8, 20, Math.PI * 0.45), paint, 0, WHEEL, FRONT, 0, Math.PI / 2, Math.PI * 0.3);
  // Swingarm and engine, kept narrow so the rider's legs clear it.
  rod(0.035, [0.1, WHEEL, REAR], [0.1, 0.46, 0.12], dark);
  rod(0.035, [-0.1, WHEEL, REAR], [-0.1, 0.46, 0.12], dark);
  add(rounded(0.3, 0.34, 0.56, 0.06), dark, 0, 0.5, -0.08);
  add(rounded(0.24, 0.16, 0.3, 0.04), alloy, 0, 0.36, -0.12);
  // Exhaust down the right side.
  rod(0.03, [0.1, 0.3, -0.3], [0.15, 0.28, 0.3], chrome);
  add(new T.CylinderGeometry(0.06, 0.055, 0.46, 14), chrome, 0.2, 0.36, 0.5, Math.PI / 2 - 0.12, 0, 0);
  // Tank, seat and tail.
  add(rounded(0.3, 0.24, 0.44, 0.09), paint, 0, 0.97, -0.22);
  add(rounded(0.34, 0.1, 0.62, 0.045), seat, 0, 0.88, 0.27);
  add(rounded(0.36, 0.2, 0.46, 0.06), paint, 0, 0.84, 0.68);
  add(rounded(0.24, 0.06, 0.03, 0.01), tail, 0, 0.86, 0.915);
  // Number plate on a short hugger under the tail.
  add(new T.BoxGeometry(0.06, 0.1, 0.06), dark, 0, 0.72, 0.88);
  add(new T.BoxGeometry(0.2, 0.12, 0.012), new T.MeshStandardMaterial({ color: 0xf1c40f, roughness: 0.5 }), 0, 0.68, 0.915, -0.15);
  // The fairing: nose, sides in livery, headlamp and screen.
  add(rounded(0.62, 0.48, 0.42, 0.13), paint, 0, 1.0, -0.66);
  add(rounded(0.64, 0.14, 0.34, 0.04), band, 0, 0.86, -0.62);
  add(rounded(0.3, 0.24, 0.38, 0.08), paint, 0, 0.66, -0.16);
  add(rounded(0.28, 0.12, 0.04, 0.03), lamp, 0, 1.0, -0.875);
  add(new T.BoxGeometry(0.46, 0.4, 0.012), screen, 0, 1.33, -0.78, -0.45);
  for (const s of [-1, 1]) {
    // Mirrors on stalks, and blue lamps either side of the headlamp.
    rod(0.008, [s * 0.27, 1.12, -0.7], [s * 0.36, 1.22, -0.68], dark);
    add(rounded(0.12, 0.07, 0.03, 0.015), dark, s * 0.38, 1.24, -0.68);
    add(rounded(0.07, 0.05, 0.03, 0.012), s < 0 ? blueA : blueB, s * 0.22, 1.02, -0.875);
    // Panniers in livery, with a white lid.
    add(rounded(0.2, 0.34, 0.5, 0.05), livery, s * 0.33, 0.66, 0.66);
    add(rounded(0.21, 0.07, 0.51, 0.03), paint, s * 0.33, 0.85, 0.66);
    // Footrests.
    add(new T.CylinderGeometry(0.018, 0.018, 0.12, 8), dark, s * 0.2, 0.36, 0.08, 0, 0, Math.PI / 2);
  }
  // Handlebars with grips.
  rod(0.016, [-0.33, 1.1, -0.38], [0.33, 1.1, -0.38], dark);
  for (const s of [-1, 1]) add(new T.CylinderGeometry(0.022, 0.022, 0.11, 10), rubber, s * 0.3, 1.1, -0.38, 0, 0, Math.PI / 2);
  // The light bar on a mast behind the seat.
  rod(0.014, [0, 0.94, 0.86], [0, 1.42, 0.86], dark);
  add(rounded(0.32, 0.06, 0.07, 0.02), dark, 0, 1.44, 0.86);
  add(rounded(0.13, 0.05, 0.075, 0.015), blueA, -0.085, 1.475, 0.86);
  add(rounded(0.13, 0.05, 0.075, 0.015), blueB, 0.085, 1.475, 0.86);
  return { bike, body, wheels, blueA, blueB, grips: [new T.Vector3(-0.3, 1.1, -0.38), new T.Vector3(0.3, 1.1, -0.38)] };
}

export function motorbikes(scene, count = 6) {
  const pool = Array.from({ length: count }, (_, i) => {
    const kit = build();
    kit.bike.visible = false;
    scene.add(kit.bike);
    // A rider from the force, in a white helmet with a dark visor instead of a cap.
    // Officers whose hair fits under a helmet (no bun at the back).
    const fits = wardrobe.police.filter((o) => o.hair === "under");
    const rider = pedestrian(scene, { ...fits[i % fits.length], hat: null });
    const helmet = new T.Group();
    const shell = new T.MeshPhysicalMaterial({ color: 0xf4f5f6, roughness: 0.25, clearcoat: 1, clearcoatRoughness: 0.05 });
    const visor = new T.MeshPhysicalMaterial({ color: 0x0b0d10, roughness: 0.05, metalness: 0.6, clearcoat: 1 });
    // A full-face shell, longer than it is wide, with a dark visor across the
    // eyes and a stripe over the crown.
    const R = 0.128,
      shape = [0.97, 1.06, 1.17];
    const dome = new T.Mesh(new T.SphereGeometry(R, 28, 20), shell);
    dome.scale.set(...shape);
    const glass = new T.Mesh(new T.SphereGeometry(R * 1.035, 28, 10, Math.PI * 1.17, Math.PI * 0.66, Math.PI * 0.37, Math.PI * 0.19), visor);
    glass.scale.set(...shape);
    const stripe = new T.Mesh(new T.TorusGeometry(R * 1.01, 0.011, 6, 36, Math.PI * 0.9), new T.MeshStandardMaterial({ color: BLUE, roughness: 0.4 }));
    stripe.rotation.set(0, Math.PI / 2, Math.PI * 0.05);
    stripe.scale.set(1.17, 1.06, 1);
    for (const m of [dome, glass, stripe]) {
      m.castShadow = true;
      helmet.add(m);
    }
    helmet.position.set(0, 0.135, -0.004);
    rider.head.add(helmet);
    return { ...kit, rider, roll: 0, spin: 0, last: null, walker: { pose: "ride", lift: 0.445, reach: [new T.Vector3(), new T.Vector3()] } };
  });
  const angle = (a) => Math.atan2(Math.sin(a), Math.cos(a));
  // `rider(u)` is the officer of that bike when they are off it on foot.
  return (units, time, show, dt, rider = () => null) => {
    const bikes = units.filter((u) => u.bike);
    pool.forEach((p, i) => {
      const u = bikes[i];
      p.bike.visible = !!u && show;
      if (!p.bike.visible) {
        p.rider(null, false, time);
        p.last = null;
        return;
      }
      // Lean into the turn from how fast the heading changes, and roll the
      // wheels by the distance covered.
      const v = u.wrecked ? 0 : (u.v ?? u.speed ?? 0);
      const turn = p.last === null || dt <= 0 ? 0 : angle(u.yaw - p.last) / dt;
      p.last = u.yaw;
      const want = u.wrecked ? 0 : Math.max(-0.5, Math.min(0.5, turn * v * 0.06));
      p.roll += (want - p.roll) * Math.min(1, dt * 6);
      p.spin -= (v * dt) / WHEEL;
      for (const w of p.wheels) w.rotation.x = p.spin;
      p.bike.position.set(u.x, 0.01, u.z);
      // Upright first, so the rider's hands find the grips before both tip.
      p.bike.rotation.set(0, u.yaw, 0, "YXZ");
      p.bike.updateMatrixWorld(true);
      const on = Math.floor(time * 6) % 2 === 0;
      p.blueA.color.setRGB(on ? 0.1 : 0.01, on ? 0.3 : 0.02, on ? 3.2 : 0.12);
      p.blueB.color.setRGB(on ? 0.01 : 0.1, on ? 0.02 : 0.3, on ? 0.12 : 3.2);
      // The rider sits on it, unless they are off it on foot.
      const walker = rider(u),
        riding = !u.wrecked && !walker;
      const tip = () => {
        if (u.wrecked) {
          // Down on its side in the road.
          p.bike.rotation.set(0, u.yaw, Math.PI / 2 - 0.2, "YXZ");
          p.bike.position.y = 0.33;
        } else p.bike.rotation.set(0, u.yaw, p.roll, "YXZ");
      };
      if (!riding) {
        tip();
        // Off the bike they keep the helmet on.
        return p.rider(walker, !!walker && show, time);
      }
      const w = p.walker;
      w.reach[0].copy(p.grips[0]).applyMatrix4(p.bike.matrixWorld);
      w.reach[1].copy(p.grips[1]).applyMatrix4(p.bike.matrixWorld);
      const back = 0.24;
      Object.assign(w, { x: u.x + Math.sin(u.yaw) * back, z: u.z + Math.cos(u.yaw) * back, yaw: u.yaw });
      p.rider(w, true, time);
      // The rig stands upright; tip it with the bike.
      tip();
      const root = p.rider.head.parent.parent.parent;
      root.rotation.set(0, u.yaw, p.roll, "YXZ");
    });
  };
}
