import * as T from "three";
import { pedestrian } from "./pedestrian.js";
import { duffel, outdoors, roomCamera, strobes } from "./interior.js";
import { businesses, BAR } from "./career.js";
import { oak } from "./courtroom.js";

// The bar: a long counter with lit bottles behind it, a pool table, a fire and
// three regulars. Everybody in here has a wallet.
export const WALLETS = [
  { value: 85, seconds: 1.1, name: "a wallet" },
  { value: 140, seconds: 1.1, name: "a wallet" },
  { value: 60, seconds: 1.1, name: "a wallet" },
];
export function pub() {
  const scene = new T.Scene(),
    avatar = pedestrian(scene);
  scene.background = new T.Color(0x0c0a09);
  const b = businesses[BAR];
  const mat = (color, roughness = 0.7, metalness = 0) => new T.MeshStandardMaterial({ color, roughness, metalness });
  const lit = (r, g, bl) => new T.MeshBasicMaterial({ color: new T.Color(r, g, bl) });
  const wood = new T.MeshStandardMaterial({ map: oak(0x5a3822, 1), roughness: 0.42 }),
    floor = new T.MeshStandardMaterial({ map: oak(0x6f4d33, 6), roughness: 0.5 }),
    dark = mat(0x21150f, 0.45),
    wall = mat(b.color, 0.9),
    brass = mat(0xd2a24a, 0.28, 0.85),
    leather = mat(0x6d1f22, 0.45),
    felt = mat(0x1f7050, 0.95),
    slate = mat(0x2a2a2d, 0.8),
    cream = mat(0xe9dfc8, 0.9),
    black = mat(0x141416, 0.5),
    glow = lit(2.8, 1.9, 0.95);
  const cube = new T.BoxGeometry(),
    cyl = new T.CylinderGeometry(0.5, 0.5, 1, 28),
    ball = new T.SphereGeometry(0.5, 20, 14);
  const make = (m, x, y, z, w, h, d, geo = cube) => {
    const o = new T.Mesh(geo, m);
    o.position.set(x, y, z);
    o.scale.set(w, h, d);
    o.castShadow = o.receiveShadow = !m.isMeshBasicMaterial;
    scene.add(o);
    return o;
  };
  // ---- Shell ------------------------------------------------------------------
  make(floor, 0, -0.05, 0, 12.6, 0.1, 11.2);
  make(cream, 0, 3.75, 0, 12.6, 0.1, 11.2);
  for (const x of [-4.2, -1.4, 1.4, 4.2]) make(dark, x, 3.6, 0, 0.2, 0.24, 11.2);
  for (const [x, z, w, d] of [[0, -5.6, 12.6, 0.2], [0, 5.6, 12.6, 0.2], [-6.3, 0, 0.2, 11.2], [6.3, 0, 0.2, 11.2]]) {
    make(wall, x, 2.5, z, w, 2.5, d);
    make(wood, x * 0.995, 0.62, z * 0.995, w, 1.24, d);
    make(dark, x * 0.985, 1.27, z * 0.985, w, 0.08, d);
    make(dark, x * 0.985, 0.1, z * 0.985, w, 0.2, d);
  }
  // ---- The front: door and two windows on the street ----------------------------
  const street = new T.MeshBasicMaterial({ map: outdoors() });
  for (const s of [-1, 1]) {
    make(dark, s * 3.6, 2.15, 5.5, 3.1, 1.75, 0.08);
    make(street, s * 3.6, 2.15, 5.46, -2.9, 1.55, 0.02);
    for (const x of [-0.72, 0, 0.72]) make(dark, s * 3.6 + x, 2.15, 5.44, 0.05, 1.55, 0.03);
    make(dark, s * 3.6, 2.15, 5.44, 2.9, 0.05, 0.03);
    make(wood, s * 0.52, 1.12, 5.46, 1, 2.24, 0.1);
    make(street, s * 0.52, 1.55, 5.4, -0.62, 1, 0.02);
    make(brass, s * 0.1, 1.05, 5.39, 0.03, 0.4, 0.05);
  }
  make(dark, 0, 2.3, 5.46, 2.3, 0.14, 0.14);
  // ---- The bar ------------------------------------------------------------------
  make(wood, -1.5, 0.54, -2.75, 7.4, 1.08, 0.62);
  make(dark, -1.5, 1.12, -2.72, 7.7, 0.08, 0.86);
  for (let i = 0; i < 8; i++) make(dark, -4.75 + i * 0.93, 0.54, -2.42, 0.76, 0.8, 0.03);
  const rail = make(brass, -1.5, 0.2, -2.22, 0.045, 7.4, 0.045, cyl);
  rail.rotation.z = Math.PI / 2;
  // Pumps, with a badge on every handle.
  for (let i = 0; i < 5; i++) {
    const x = -2.6 + i * 0.3;
    make(brass, x, 1.24, -2.86, 0.06, 0.18, 0.06, cyl);
    make(black, x, 1.45, -2.84, 0.045, 0.3, 0.045, cyl);
    make([leather, felt, cream, brass, slate][i], x, 1.37, -2.8, 0.1, 0.11, 0.02);
  }
  // The till.
  make(black, 0.9, 1.28, -2.75, 0.42, 0.24, 0.36);
  make(lit(0.5, 1.5, 1.1), 0.9, 1.5, -2.8, 0.34, 0.2, 0.02).rotation.x = -0.25;
  // Glasses left standing.
  const glassy = new T.MeshPhysicalMaterial({ color: 0xffffff, roughness: 0.05, transparent: true, opacity: 0.28, depthWrite: false }),
    beer = mat(0xd98a1f, 0.2),
    head = mat(0xfff4dd, 0.9);
  const pint = (x, y, z, full = 0.7) => {
    make(glassy, x, y + 0.08, z, 0.085, 0.16, 0.085, cyl).castShadow = false;
    make(beer, x, y + 0.075 * full, z, 0.075, 0.14 * full, 0.075, cyl);
    make(head, x, y + 0.145 * full + 0.005, z, 0.076, 0.018, 0.076, cyl);
  };
  for (const [x, f] of [[-4.3, 0.9], [-0.9, 0.4], [0.25, 0.8]]) pint(x, 1.16, -2.55, f);
  // Behind it: a mirror, four shelves of bottles and the light under them.
  make(dark, -1.5, 2.1, -5.42, 7.2, 2.5, 0.12);
  make(new T.MeshStandardMaterial({ color: 0x6f7c84, roughness: 0.12, metalness: 0.85 }), -1.5, 2.2, -5.35, 6.8, 2.2, 0.02);
  const shades = [0x2f6b3a, 0x7a3b16, 0xd9b25a, 0xe9eef0, 0x1f3a6b, 0x8a1f2c, 0x3a2416, 0xc97b28];
  const bottle = new T.LatheGeometry([[0, 0], [0.5, 0], [0.5, 0.58], [0.2, 0.74], [0.17, 1], [0, 1]].map(([x, y]) => new T.Vector2(x, y)), 16);
  const rows = new T.InstancedMesh(bottle, new T.MeshPhysicalMaterial({ roughness: 0.12, transparent: true, opacity: 0.9 }), 132);
  const put = new T.Object3D(),
    tint = new T.Color();
  for (let k = 0; k < 4; k++) {
    const y = 1.2 + k * 0.52;
    make(dark, -1.5, y - 0.025, -5.18, 6.8, 0.045, 0.28);
    make(glow, -1.5, y - 0.055, -5.06, 6.7, 0.014, 0.02);
    for (let i = 0; i < 33; i++) {
      put.position.set(-4.78 + i * 0.205, y, -5.2 + (i % 2) * 0.06);
      put.scale.set(0.085, 0.3 + ((i * 7 + k * 5) % 5) * 0.03, 0.085);
      put.updateMatrix();
      rows.setMatrixAt(k * 33 + i, put.matrix);
      rows.setColorAt(k * 33 + i, tint.setHex(shades[(i * 5 + k * 3) % 8]));
    }
  }
  scene.add(rows);
  make(wood, -1.5, 0.5, -5.2, 7, 1, 0.4);
  // The name, painted on a board above it all.
  const board = Object.assign(document.createElement("canvas"), { width: 1024, height: 160 }),
    pen = board.getContext("2d");
  pen.fillStyle = "#" + b.color.toString(16).padStart(6, "0");
  pen.fillRect(0, 0, 1024, 160);
  pen.strokeStyle = b.ink;
  pen.lineWidth = 6;
  pen.strokeRect(12, 12, 1000, 136);
  pen.fillStyle = b.ink;
  pen.font = b.font;
  pen.textAlign = "center";
  pen.fillText(b.sign, 512, 112, 940);
  const name = new T.CanvasTexture(board);
  name.colorSpace = T.SRGBColorSpace;
  const plate = new T.Mesh(new T.PlaneGeometry(3.2, 0.5), new T.MeshStandardMaterial({ map: name, roughness: 0.6 }));
  plate.position.set(-1.5, 3.38, -2.6);
  scene.add(plate);
  make(dark, -1.5, 3.38, -2.65, 3.34, 0.62, 0.08);
  // Stools along the bar.
  const stool = (x, z, h = 0.76) => {
    make(black, x, 0.02, z, 0.42, 0.04, 0.42, cyl);
    make(brass, x, h / 2, z, 0.05, h, 0.05, cyl);
    make(leather, x, h, z, 0.38, 0.1, 0.38, cyl);
  };
  for (const x of [-4.5, -3.4, -2.1, -0.6, 0.6]) stool(x, -1.86);
  // ---- Pool table -----------------------------------------------------------------
  make(wood, 4, 0.7, -2.7, 1.62, 0.3, 2.9);
  make(felt, 4, 0.856, -2.7, 1.36, 0.02, 2.64);
  for (const [x, z] of [[-0.66, -1.28], [0.66, -1.28], [-0.66, 1.28], [0.66, 1.28]]) make(dark, 4 + x, 0.3, -2.7 + z, 0.16, 0.6, 0.16);
  for (const [x, z] of [[-0.67, -1.3], [0.67, -1.3], [-0.69, 0], [0.69, 0], [-0.67, 1.3], [0.67, 1.3]]) make(black, 4 + x, 0.862, -2.7 + z, 0.13, 0.02, 0.13, cyl);
  const pool = [0xf2c418, 0x1c4fa0, 0xc62a22, 0x4a2a7a, 0xe0701c, 0x1d7a45, 0x7a1f22, 0x111214];
  pool.forEach((c, i) => make(mat(c, 0.12), 3.75 + ((i * 37) % 10) * 0.06, 0.893, -3.6 + ((i * 53) % 17) * 0.11, 0.057, 0.057, 0.057, ball));
  make(mat(0xfaf6ea, 0.12), 4.2, 0.893, -1.75, 0.057, 0.057, 0.057, ball);
  const cue = make(mat(0xc99a5c, 0.4), 4.35, 0.93, -1.55, 0.022, 1.4, 0.022, cyl);
  cue.rotation.set(Math.PI / 2 - 0.06, 0, 0.25);
  make(black, 4, 2.35, -2.7, 0.5, 0.12, 1.8);
  make(glow, 4, 2.28, -2.7, 0.42, 0.02, 1.7);
  for (const z of [-3.3, -2.1]) make(black, 4, 3.05, z, 0.02, 1.3, 0.02);
  // Darts.
  const dart = new T.Group();
  for (const [r, m] of [[0.27, black], [0.225, cream], [0.2, leather], [0.185, cream], [0.12, felt], [0.105, cream], [0.03, leather]]) {
    const o = new T.Mesh(cyl, m);
    o.scale.set(r * 2, 0.02 + (0.27 - r) * 0.04, r * 2);
    dart.add(o);
  }
  dart.rotation.z = Math.PI / 2;
  dart.position.set(6.17, 1.85, 1.2);
  scene.add(dart);
  // ---- The fire, on the left ---------------------------------------------------------
  make(mat(0x7b4634, 0.95), -6, 1.4, 1.2, 0.5, 2.8, 2.1);
  make(black, -5.78, 0.62, 1.2, 0.12, 0.95, 1.15);
  make(dark, -5.8, 1.32, 1.2, 0.34, 0.12, 2.2);
  const flames = [-0.3, -0.1, 0.12, 0.32].map((z, i) => make(lit(4.6, 1.5 + (i % 2) * 0.6, 0.22), -5.74, 0.42, 1.2 + z, 0.06, 0.4, 0.17, ball));
  for (const z of [-0.25, 0.2]) make(dark, -5.72, 0.22, 1.2 + z, 0.12, 0.12, 0.6, cyl).rotation.x = Math.PI / 2;
  // ---- Tables -----------------------------------------------------------------------------
  const solid = [[-1.5, -2.75, 4.0, 0.62], [4, -2.7, 0.95, 1.6], [-6, 1.2, 0.5, 1.2]];
  const table = (x, z) => {
    make(black, x, 0.02, z, 0.5, 0.04, 0.5, cyl);
    make(black, x, 0.37, z, 0.08, 0.72, 0.08, cyl);
    make(wood, x, 0.75, z, 0.95, 0.05, 0.95, cyl);
    solid.push([x, z, 0.5, 0.5]);
  };
  table(-3.7, 2.3);
  table(3.9, 2.3);
  for (const [x, z] of [[-3.7, 2.3], [3.9, 2.3]]) {
    pint(x + 0.2, 0.775, z - 0.12);
    pint(x - 0.22, 0.775, z + 0.14, 0.3);
    for (const s of [-1, 1]) {
      make(leather, x + s * 0.95, 0.44, z, 0.46, 0.1, 0.5);
      make(leather, x + s * 1.17, 0.78, z, 0.08, 0.6, 0.5);
      for (const k of [-0.18, 0.18]) for (const q of [-0.18, 0.18]) make(dark, x + s * 0.95 + k, 0.2, z + q, 0.04, 0.4, 0.04);
      solid.push([x + s * 1, z, 0.3, 0.3]);
    }
  }
  // ---- Light -------------------------------------------------------------------------------------
  scene.add(new T.HemisphereLight(0xffe2bd, 0x4a3324, 0.85));
  const lamp = (color, power, x, y, z, reach, shade = true) => {
    const l = new T.PointLight(color, power, reach, 1.6);
    l.position.set(x, y, z);
    scene.add(l);
    if (shade) {
      make(black, x, (3.7 + y) / 2 + 0.16, z, 0.015, 3.6 - y, 0.015);
      make(brass, x, y + 0.2, z, 0.36, 0.2, 0.36, new T.CylinderGeometry(0.2, 0.5, 1, 24));
      make(glow, x, y + 0.1, z, 0.16, 0.16, 0.16, ball);
    }
    return l;
  };
  for (const x of [-4.2, -1.5, 1.2]) lamp(0xffc98a, 8, x, 2.35, -2.2, 7);
  lamp(0xffd9a0, 8, -3.7, 2.2, 2.3, 7);
  lamp(0xffd9a0, 8, 3.9, 2.2, 2.3, 7);
  lamp(0xfff0cf, 9, 4, 2.15, -2.7, 5, false);
  lamp(0xffc070, 7, -1.5, 2.2, -4.7, 5, false);
  const hearth = lamp(0xff7a2c, 9, -5.2, 0.7, 1.2, 6, false);
  // ---- People ---------------------------------------------------------------------------------------
  const still = { steps: 0, progress: 0, remaining: 0, offset: 0, bob: 0 };
  const staff = pedestrian(scene, "clerk"),
    barman = { ...still, x: -0.4, z: -3.75, yaw: Math.PI };
  const regulars = [
    { draw: pedestrian(scene, "driver3"), w: { ...still, x: -4.65, z: 2.3, yaw: -Math.PI / 2, pose: "seated", lift: 0.02 } },
    { draw: pedestrian(scene, "driver1"), w: { ...still, x: 4.85, z: 2.3, yaw: Math.PI / 2, pose: "seated", lift: 0.02 } },
    { draw: pedestrian(scene, "driver4"), w: { ...still, x: 2.6, z: -1.5, yaw: -0.9, pose: "waiting" } },
  ];
  for (const r of regulars) r.sits = { pose: r.w.pose, yaw: r.w.yaw };
  solid.push([2.6, -1.5, 0.3, 0.3]);
  const flash = strobes(scene, [[-5.6, 3.3, -4.9], [5.6, 3.3, 4.9]]);
  const loot = duffel(scene);
  loot.bag.position.set(0.3, 1.16, -2.6);
  let taken = [];
  return {
    scene,
    reflections: 0.35,
    allowed: (x, z) => Math.abs(x) < 5.75 && z > -4.6 && z < 5 && !solid.some(([a, c, w, d]) => Math.abs(x - a) < w + 0.22 && Math.abs(z - c) < d + 0.22) && !(z < -2.2 && x < 2.9),
    spot(w) {
      const i = regulars.findIndex(({ w: p }, k) => !taken.includes(k) && Math.hypot(p.x - w.x, p.z - w.z) < 1.5);
      if (i >= 0) return { id: "take", index: i, item: WALLETS[i], offer: "Take their wallet" };
      return w.z < -0.7 && w.x < 2.4 ? { id: "counter" } : null;
    },
    enter(shop, broken = []) {
      taken = [...broken].filter((i) => i < WALLETS.length);
    },
    open(index) {
      taken.push(index);
    },
    draw(w, cam, third, time, pitch, look, { alarm, bagging = 0, scared, day = 1 }) {
      street.color.setRGB(0.1 + day * 1.15, 0.13 + day * 1.1, 0.24 + day);
      flames.forEach((f, i) => {
        f.scale.y = 0.36 + 0.13 * Math.sin(time * (7 + i) + i * 2);
        f.position.y = 0.26 + f.scale.y / 2;
      });
      hearth.intensity = 9 + 2.4 * Math.sin(time * 9) * Math.sin(time * 5.3);
      avatar(w, third, time);
      barman.pose = scared ? "surrender" : "";
      barman.x = -0.4 + (scared ? 0 : 1.1 * Math.sin(time * 0.17));
      staff(barman, true, time);
      for (const r of regulars) {
        const p = r.w,
          near = Math.hypot(w.x - p.x, w.z - p.z) < 1.1;
        p.pose = scared ? "surrender" : r.sits.pose;
        p.lift = p.pose === "seated" ? 0.02 : 0;
        const want = scared ? Math.atan2(p.x - w.x, p.z - w.z) : r.sits.yaw + 0.14 * Math.sin(time * 0.5 + p.x);
        p.yaw += Math.atan2(Math.sin(want - p.yaw), Math.cos(want - p.yaw)) * 0.07;
        r.draw(near && !third ? null : p, true, time);
      }
      flash(alarm, time);
      loot.bag.position.x = Math.min(0.5, w.x + 0.4);
      loot.show(bagging > 0, bagging, [0.9 - loot.bag.position.x, 0.2, -0.15]);
      roomCamera(cam, w, third, pitch, look, [-6.05, 6.05, -5.1, 5.3]);
    },
  };
}
