import * as T from "three";
import { RoundedBoxGeometry } from "three/addons/geometries/RoundedBoxGeometry.js";
import { pedestrian } from "./pedestrian.js";
import { criminal } from "./mode.js";

// The interrogation room: one table, one lamp, one mirror. The player sits
// cuffed at z = 0.95 and looks towards -z, where Officer Reyes sits.
export function station() {
  const scene = new T.Scene();
  scene.background = new T.Color(0x07090c);
  const mat = (color, roughness = 0.85, metalness = 0) =>
    new T.MeshStandardMaterial({ color, roughness, metalness });
  const wall = mat(0x59666b, 0.95),
    lower = mat(0x2c3a41, 0.8),
    floor = mat(0x33383a, 0.6),
    steel = mat(0x9aa3a8, 0.35, 0.85),
    dark = mat(0x14181b, 0.5),
    top = mat(0x6d7478, 0.42, 0.55),
    door = mat(0x39474d, 0.5, 0.3),
    paper = mat(0xe9e4d6, 0.95),
    folder = mat(0xb98b4c, 0.9),
    cup = mat(0xf1efe8, 0.6);
  const cube = new T.BoxGeometry(),
    tube = new T.CylinderGeometry(1, 1, 1, 24);
  const make = (m, x, y, z, w, h, d, geo = cube) => {
    const o = new T.Mesh(geo, m);
    o.position.set(x, y, z);
    o.scale.set(w, h, d);
    o.castShadow = o.receiveShadow = true;
    scene.add(o);
    return o;
  };
  // Room: 4.6 m wide, 5.4 m deep, 2.9 m high.
  make(floor, 0, -0.05, 0, 4.6, 0.1, 5.4);
  make(mat(0x23282b), 0, 2.95, 0, 4.6, 0.1, 5.4);
  for (const [x, z, w, d] of [
    [0, -2.7, 4.6, 0.1],
    [0, 2.7, 4.6, 0.1],
    [-2.3, 0, 0.1, 5.4],
    [2.3, 0, 0.1, 5.4],
  ]) {
    make(wall, x, 1.95, z, w, 1.9, d);
    make(lower, x, 0.5, z, w + (w < 1 ? 0.03 : 0), 1, d + (d < 1 ? 0.03 : 0));
    make(dark, x, 1.01, z, w + (w < 1 ? 0.04 : 0), 0.035, d + (d < 1 ? 0.04 : 0));
  }
  // Floor joints and wall seams keep the big surfaces from looking flat.
  for (let i = -3; i <= 3; i++) make(dark, 0, 0.001, i * 0.77, 4.6, 0.002, 0.008);
  for (let i = -2; i <= 2; i++) {
    make(dark, i * 0.92, 0.001, 0, 0.008, 0.002, 5.4);
    make(dark, i * 0.92, 1.95, -2.648, 0.006, 1.86, 0.004);
  }
  // One-way mirror behind the officer.
  make(dark, -0.35, 1.78, -2.63, 2.5, 1.12, 0.06);
  const mirror = make(
    new T.MeshPhysicalMaterial({ color: 0x1a252b, roughness: 0.06, metalness: 0.9, clearcoat: 1 }),
    -0.35, 1.78, -2.595, 2.36, 0.98, 0.02,
  );
  mirror.castShadow = false;
  // Steel door with a wired window, on the right.
  make(dark, 1.62, 1.06, -2.63, 1.06, 2.16, 0.07);
  make(door, 1.62, 1.05, -2.6, 0.94, 2.08, 0.07);
  make(new T.MeshStandardMaterial({ color: 0x9fc2c8, emissive: 0x34545c, roughness: 0.3 }), 1.62, 1.62, -2.56, 0.3, 0.42, 0.02);
  for (const i of [-1, 0, 1]) make(dark, 1.62 + i * 0.08, 1.62, -2.545, 0.006, 0.42, 0.006);
  make(steel, 1.27, 1.02, -2.54, 0.14, 0.03, 0.05);
  // Sign and clock.
  const board = document.createElement("canvas");
  board.width = 512;
  board.height = 160;
  const c = board.getContext("2d");
  c.fillStyle = "#16324a";
  c.fillRect(0, 0, 512, 160);
  c.fillStyle = "#f2f5f7";
  c.textAlign = "center";
  c.font = "900 52px Arial";
  c.fillText("INTERVIEW 2", 256, 72);
  c.font = "600 27px Arial";
  c.fillText("You are being recorded", 256, 120);
  const sign = new T.CanvasTexture(board);
  sign.colorSpace = T.SRGBColorSpace;
  make(new T.MeshStandardMaterial({ map: sign, roughness: 0.7 }), 1.62, 2.4, -2.64, 0.72, 0.225, 0.01);

  // Table, bolted down, with a ring for the handcuffs.
  make(top, 0, 0.74, 0, 1.5, 0.045, 0.9, new RoundedBoxGeometry(1, 1, 1, 3, 0.02));
  for (const x of [-0.66, 0.66]) {
    make(steel, x, 0.36, 0, 0.05, 0.72, 0.62);
    make(dark, x, 0.015, 0, 0.14, 0.03, 0.8);
  }
  const ring = make(steel, 0, 0.775, -0.02, 0.05, 0.05, 0.05, new T.TorusGeometry(1, 0.2, 10, 28));
  ring.rotation.y = Math.PI / 2;
  function chair(z, turn) {
    const g = new T.Group();
    const add = (m, x, y, k, w, h, d) => {
      const o = make(m, x, y, k, w, h, d);
      scene.remove(o);
      g.add(o);
    };
    add(dark, 0, 0.44, 0, 0.44, 0.045, 0.42);
    add(dark, 0, 0.78, 0.2, 0.42, 0.28, 0.035);
    for (const x of [-0.19, 0.19]) {
      add(steel, x, 0.22, -0.17, 0.025, 0.44, 0.025);
      add(steel, x, 0.46, 0.2, 0.025, 0.92, 0.025);
    }
    g.position.z = z;
    g.rotation.y = turn;
    scene.add(g);
  }
  chair(0.98, 0);
  chair(-0.98, Math.PI);
  // What lies on the table: the file, a recorder, a coffee.
  const file = new T.Group();
  scene.add(file);
  for (const [m, y, w, d, r] of [
    [folder, 0.768, 0.3, 0.38, 0],
    [paper, 0.774, 0.26, 0.35, 0.06],
    [paper, 0.778, 0.26, 0.35, -0.04],
  ]) {
    const sheet = make(m, 0, y, 0, w, 0.005, d);
    scene.remove(sheet);
    sheet.rotation.y = r;
    file.add(sheet);
  }
  file.position.set(0.42, 0, -0.14);
  file.rotation.y = -0.3;
  make(dark, -0.44, 0.782, -0.05, 0.11, 0.035, 0.17);
  const red = new T.MeshBasicMaterial({ color: 0xff2a1f });
  make(red, -0.44, 0.803, -0.11, 0.012, 0.008, 0.012, new T.SphereGeometry(1, 12, 10));
  make(cup, -0.3, 0.81, -0.28, 0.036, 0.1, 0.036, tube);
  make(mat(0x2b170c, 0.3), -0.3, 0.858, -0.28, 0.031, 0.006, 0.031, tube);
  // Camera in the corner.
  make(dark, -2.12, 2.62, -2.5, 0.1, 0.1, 0.2).rotation.y = -0.7;
  make(red, -2.03, 2.64, -2.42, 0.011, 0.011, 0.011, new T.SphereGeometry(1, 10, 8));

  // A single hard lamp over the table. The rest of the room stays dim.
  make(dark, 0, 2.5, -0.05, 0.012, 0.85, 0.012);
  make(dark, 0, 2.08, -0.05, 0.25, 0.14, 0.25, new T.CylinderGeometry(0.3, 1, 1, 28, 1, true)).material.side = T.DoubleSide;
  make(new T.MeshBasicMaterial({ color: new T.Color(6, 5, 3.5) }), 0, 2.04, -0.05, 0.055, 0.055, 0.055, new T.SphereGeometry(1, 18, 14)).castShadow = false;
  const spot = new T.SpotLight(0xffe7bd, 19, 5, 0.98, 0.75, 1.7);
  spot.position.set(0, 2.06, -0.05);
  spot.target.position.set(0, 0, -0.05);
  spot.castShadow = true;
  spot.shadow.mapSize.set(1024, 1024);
  spot.shadow.camera.near = 0.2;
  spot.shadow.bias = -0.003;
  spot.shadow.normalBias = 0.05;
  scene.add(spot, spot.target);
  scene.add(new T.HemisphereLight(0xa9c2cc, 0x3b3328, 1.15));
  // Light bouncing off the table keeps faces readable.
  const bounce = new T.PointLight(0xffe2b8, 1.25, 3.2, 1.6);
  bounce.position.set(0.5, 1.15, 0.5);
  scene.add(bounce);

  const player = pedestrian(scene),
    reyes = pedestrian(scene, "police"),
    partner = pedestrian(scene, "police");
  const still = { steps: 0, progress: 0, remaining: 0, offset: 0, bob: 0 };
  const me = { ...still, x: 0, z: 0.95, yaw: 0, pose: "table" },
    boss = { ...still, x: 0, z: -0.95, yaw: Math.PI, pose: "seated" },
    guard = { ...still, x: 1.35, z: -1.95, yaw: Math.PI * 0.86, pose: "waiting" };

  // Your own cuffed hands, for the first-person view.
  const hands = new T.Group();
  scene.add(hands);
  const sleeve = mat(criminal ? 0x14151a : 0xca5321, 0.85),
    skin = mat(criminal ? 0x0f1013 : 0xc98d68, 0.7);
  for (const s of [-1, 1]) {
    const arm = new T.Group();
    const add = (geo, m, x, y, z, rx = 0) => {
      const o = new T.Mesh(geo, m);
      o.position.set(x, y, z);
      o.rotation.x = rx;
      o.castShadow = o.receiveShadow = true;
      arm.add(o);
    };
    add(new T.CapsuleGeometry(0.047, 0.42, 8, 18), sleeve, 0, 0, 0.28, Math.PI / 2);
    add(new T.CylinderGeometry(0.05, 0.05, 0.05, 20), dark, 0, 0, 0.035, Math.PI / 2);
    add(new T.TorusGeometry(0.044, 0.0085, 10, 28), steel, 0, 0, -0.012);
    add(new T.TorusGeometry(0.044, 0.0085, 10, 28), steel, 0, 0, 0.004);
    add(new T.CapsuleGeometry(0.036, 0.05, 8, 18), skin, 0, -0.004, -0.06, Math.PI / 2);
    for (let i = 0; i < 4; i++)
      add(new T.CapsuleGeometry(0.0105, 0.045, 5, 10), skin, (i - 1.5) * 0.0205, -0.004 - Math.abs(i - 1.5) * 0.003, -0.125, Math.PI / 2 + 0.25);
    add(new T.CapsuleGeometry(0.0125, 0.035, 5, 10), skin, -s * 0.043, 0.006, -0.075, Math.PI / 2);
    arm.position.set(s * 0.085, 0.815, 0.12);
    arm.rotation.y = s * 0.3;
    hands.add(arm);
  }
  for (let i = -2; i <= 2; i++) {
    const link = new T.Mesh(new T.TorusGeometry(0.011, 0.0032, 8, 16), steel);
    link.position.set(i * 0.018, 0.812 - 0.006 * (2 - Math.abs(i)), 0.115);
    link.rotation.set(i % 2 ? 0 : Math.PI / 2, 0, Math.PI / 2);
    hands.add(link);
  }

  let slam = 0;
  return {
    scene,
    reflections: 0.12,
    allowed: () => false,
    get reyes() {
      return boss;
    },
    // Both hands hit the table.
    slam() {
      slam = 1;
    },
    draw(w, cam, third, time, pitch, look) {
      slam = Math.max(0, slam - 0.018);
      boss.lean = slam;
      player(me, third, time);
      reyes(boss, true, time);
      partner(guard, true, time);
      hands.visible = !third;
      hands.position.y = 0.0015 * Math.sin(time * 1.7);
      file.position.y = slam > 0.9 ? 0.012 : 0;
      spot.intensity = 19 * (slam > 0.8 ? 0.8 : 1);
      const jolt = slam > 0.75 ? (slam - 0.75) * 0.09 : 0;
      if (third) {
        // The security camera's view.
        cam.position.set(2.05, 2.35, 1.95);
        const aside = innerWidth < 1000 ? 0 : 0.55;
        cam.lookAt(aside, innerWidth < 1000 ? 0.5 : 0.85, -aside);
        cam.fov = 56;
      } else {
        cam.position.set(0, 1.27 + 0.003 * Math.sin(time * 1.7), 0.86);
        cam.rotation.set(
          Math.max(-0.95, Math.min(0.6, pitch)) - 0.17,
          Math.max(-1.5, Math.min(1.5, look)),
          0,
          "YXZ",
        );
        cam.fov = 62;
      }
      cam.position.y += jolt * Math.sin(time * 90);
      cam.updateProjectionMatrix();
    },
  };
}
