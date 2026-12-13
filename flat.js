import * as T from "three";
import { pedestrian } from "./pedestrian.js";
import { outdoors, roomCamera } from "./interior.js";
import { oak } from "./courtroom.js";

// Somebody's flat. Nobody is in, and six things in it are worth carrying.
export const LOOT = [
  { value: 300, seconds: 1.5, name: "the television", at: [-2.5, -3.3] },
  { value: 260, seconds: 1, name: "the laptop", at: [3.75, -2.5] },
  { value: 420, seconds: 1, name: "the jewellery box", at: [3.75, 1.5] },
  { value: 350, seconds: 1.4, name: "the painting", at: [-4.1, 1.3] },
  { value: 180, seconds: 0.9, name: "the silver", at: [0.4, 0.9] },
  { value: 900, seconds: 4, name: "what is in the safe", at: [1.5, -3.3] },
];
const papers = [
  ["#7d9188", "#8a9e95", 0x3e5750],
  ["#b89a78", "#c3a786", 0x6d4530],
  ["#5f7390", "#6b809d", 0x2f3f5c],
  ["#a97b76", "#b58983", 0x5c2f30],
];
export function flat() {
  const scene = new T.Scene(),
    avatar = pedestrian(scene);
  scene.background = new T.Color(0x0d1016);
  const mat = (color, roughness = 0.75, metalness = 0) => new T.MeshStandardMaterial({ color, roughness, metalness });
  const floor = new T.MeshStandardMaterial({ map: oak(0x9a7350, 6), roughness: 0.5 }),
    walnut = new T.MeshStandardMaterial({ map: oak(0x5b3d29, 1), roughness: 0.45 }),
    white = mat(0xefece4, 0.8),
    black = mat(0x131518, 0.4),
    steel = mat(0x9aa2a8, 0.35, 0.7),
    gold = mat(0xe3b23c, 0.25, 0.9),
    silver = mat(0xe6ebf0, 0.16, 0.95),
    fabric = mat(0x3f5566, 0.95),
    cushion = mat(0xd08a3c, 0.95),
    rug = mat(0x8c3f37, 1),
    rim = mat(0xe2cfa4, 1),
    leaf = mat(0x3f7a44, 0.8),
    safe = mat(0x343b42, 0.4, 0.5),
    warm = new T.MeshBasicMaterial({ color: new T.Color(2.4, 1.8, 1.1) });
  const cube = new T.BoxGeometry(),
    cyl = new T.CylinderGeometry(0.5, 0.5, 1, 26),
    ball = new T.SphereGeometry(0.5, 18, 12);
  const make = (m, x, y, z, w, h, d, geo = cube, parent = scene) => {
    const o = new T.Mesh(geo, m);
    o.position.set(x, y, z);
    o.scale.set(w, h, d);
    o.castShadow = o.receiveShadow = !m.isMeshBasicMaterial;
    parent.add(o);
    return o;
  };
  // ---- Shell: striped wallpaper, a different one in every building ---------------------
  const paper = Object.assign(document.createElement("canvas"), { width: 256, height: 256 }),
    ink = paper.getContext("2d");
  const stripes = new T.CanvasTexture(paper);
  stripes.colorSpace = T.SRGBColorSpace;
  stripes.wrapS = stripes.wrapT = T.RepeatWrapping;
  stripes.repeat.set(5, 1.4);
  const wall = new T.MeshStandardMaterial({ map: stripes, roughness: 0.95 });
  make(floor, 0, -0.05, 0, 10.2, 0.1, 9.4);
  make(white, 0, 2.95, 0, 10.2, 0.1, 9.4);
  for (const [x, z, w, d] of [[0, -4.7, 10.2, 0.2], [0, 4.7, 10.2, 0.2], [-5.1, 0, 0.2, 9.4], [5.1, 0, 0.2, 9.4]]) {
    make(wall, x, 1.45, z, w, 2.9, d);
    make(white, x * 0.99, 0.09, z * 0.99, w, 0.18, d);
    make(white, x * 0.99, 2.84, z * 0.99, w, 0.12, d);
  }
  // The front door, with a broken lock.
  make(white, 0, 1.1, 4.58, 1.3, 2.3, 0.08);
  make(walnut, 0, 1.05, 4.54, 1.05, 2.1, 0.07);
  make(gold, 0.4, 1.02, 4.49, 0.07, 0.07, 0.07, ball);
  make(black, 0.4, 1.18, 4.495, 0.09, 0.12, 0.02);
  // Two sash windows on the right, over the street.
  const street = new T.MeshBasicMaterial({ map: outdoors() });
  for (const z of [-0.6, 3]) {
    make(white, 4.98, 1.6, z, 0.08, 1.65, 1.25);
    const pane = make(street, 4.93, 1.6, z, 1.1, 1.5, 0.01, new T.PlaneGeometry(1, 1));
    pane.rotation.y = -Math.PI / 2;
    make(white, 4.92, 1.6, z, 0.03, 0.05, 1.1);
    for (const s of [-1, 1]) {
      const drape = make(rug, 4.86, 1.5, z + s * 0.78, 0.1, 2.3, 0.32);
      drape.scale.z = 0.3;
    }
    make(steel, 4.86, 2.68, z, 0.03, 0.03, 2);
  }
  const solid = [];
  const block = (x, z, w, d) => solid.push([x, z, w / 2 + 0.2, d / 2 + 0.2]);
  // ---- Living room ------------------------------------------------------------------------
  make(rim, -2.5, 0.006, -1.3, 3.3, 0.012, 2.5);
  make(rug, -2.5, 0.01, -1.3, 3.1, 0.014, 2.3);
  make(walnut, -2.5, 0.27, -4.3, 2, 0.5, 0.46);
  block(-2.5, -4.3, 2, 0.46);
  for (const [x, y, z, w, h, d] of [[-2.5, 0.28, -0.15, 2.3, 0.36, 0.9], [-2.5, 0.64, 0.24, 2.3, 0.55, 0.22], [-3.72, 0.46, -0.15, 0.22, 0.62, 0.9], [-1.28, 0.46, -0.15, 0.22, 0.62, 0.9]]) make(fabric, x, y, z, w, h, d);
  for (const x of [-3.25, -1.75]) make(cushion, x, 0.62, 0.02, 0.46, 0.4, 0.16).rotation.x = -0.25;
  block(-2.5, 0, 2.6, 1);
  make(walnut, -2.5, 0.34, -1.75, 1.1, 0.06, 0.6);
  for (const x of [-0.48, 0.48]) for (const z of [-0.24, 0.24]) make(black, -2.5 + x, 0.16, -1.75 + z, 0.04, 0.32, 0.04);
  make(white, -2.7, 0.385, -1.72, 0.22, 0.03, 0.3).rotation.y = 0.3;
  block(-2.5, -1.75, 1.1, 0.6);
  // Bookcase between the windows of the other side.
  make(walnut, -4.82, 1.1, -2.6, 0.34, 2.2, 1.3);
  for (let k = 0; k < 4; k++) {
    make(black, -4.66, 0.32 + k * 0.52, -2.6, 0.06, 0.44, 1.2);
    for (let i = 0; i < 11; i++) make(mat([0x8c2f2c, 0x2d5570, 0xc9a24a, 0x3c5f41, 0xe5dcc8, 0x51386a][(i * 5 + k) % 6], 0.8), -4.62, 0.27 + k * 0.52, -3.1 + i * 0.1, 0.14, 0.28 + ((i * 3 + k) % 4) * 0.03, 0.07);
  }
  block(-4.8, -2.6, 0.4, 1.3);
  // ---- Dining table in the middle -----------------------------------------------------------
  make(walnut, 0.4, 0.74, 0.1, 1.5, 0.06, 0.95);
  for (const x of [-0.66, 0.66]) for (const z of [-0.38, 0.38]) make(walnut, 0.4 + x, 0.36, 0.1 + z, 0.07, 0.72, 0.07);
  for (const [x, z, r] of [[-0.75, 0.1, 1], [1.55, 0.1, -1]]) {
    make(walnut, x, 0.45, z, 0.42, 0.05, 0.42);
    make(walnut, x - r * 0.19, 0.76, z, 0.05, 0.6, 0.42);
    for (const a of [-0.17, 0.17]) for (const c of [-0.17, 0.17]) make(walnut, x + a, 0.22, z + c, 0.04, 0.44, 0.04);
  }
  block(0.4, 0.1, 2.5, 0.95);
  // ---- Desk and bed on the right ---------------------------------------------------------------
  make(walnut, 4.6, 0.73, -2.5, 0.7, 0.05, 1.5);
  for (const z of [-3.2, -1.8]) make(walnut, 4.6, 0.36, z, 0.66, 0.72, 0.05);
  make(black, 3.95, 0.48, -2.5, 0.46, 0.08, 0.46);
  make(black, 3.74, 0.8, -2.5, 0.06, 0.55, 0.42);
  make(black, 3.95, 0.24, -2.5, 0.06, 0.45, 0.06);
  block(4.6, -2.5, 0.7, 1.5);
  block(3.9, -2.5, 0.4, 0.4);
  // Chest of drawers with a mirror.
  make(walnut, 4.72, 0.5, 1.5, 0.5, 1, 1.3);
  for (let k = 0; k < 3; k++) for (const z of [-0.3, 0.3]) make(gold, 4.45, 0.24 + k * 0.28, 1.5 + z, 0.03, 0.03, 0.1);
  make(gold, 4.96, 1.62, 1.5, 0.05, 1.02, 0.82);
  make(new T.MeshStandardMaterial({ color: 0xaec2cc, roughness: 0.08, metalness: 0.9 }), 4.93, 1.62, 1.5, 0.03, 0.92, 0.72);
  block(4.72, 1.5, 0.5, 1.3);
  // Plant and lamps.
  const plant = (x, z) => {
    make(rug, x, 0.18, z, 0.36, 0.36, 0.36, cyl);
    for (let i = 0; i < 12; i++) {
      const o = make(leaf, x + Math.cos(i * 2.4) * 0.15, 0.72 + (i % 4) * 0.12, z + Math.sin(i * 2.4) * 0.15, 0.13, 0.75, 0.03, ball);
      o.rotation.set(Math.sin(i * 2.4) * 0.5, -i * 2.4, -Math.cos(i * 2.4) * 0.5);
    }
    block(x, z, 0.4, 0.4);
  };
  plant(-4.6, -4.2);
  plant(4.55, 4.1);
  // ---- What can be taken. Each one is a group that can vanish ------------------------------------
  const items = LOOT.map(() => {
    const g = new T.Group();
    scene.add(g);
    return g;
  });
  const on = (i, ...rest) => make(...rest.slice(0, 7), rest[7] ?? cube, items[i]);
  on(0, black, -2.5, 1.16, -4.42, 1.75, 1.02, 0.06);
  const screen = on(0, new T.MeshBasicMaterial({ color: 0x1b2a3c }), -2.5, 1.16, -4.385, 1.68, 0.94, 0.01);
  on(0, black, -2.5, 0.58, -4.35, 0.6, 0.04, 0.24);
  on(1, steel, 4.55, 0.77, -2.5, 0.28, 0.018, 0.4);
  on(1, black, 4.69, 0.89, -2.5, 0.015, 0.26, 0.4).rotation.z = -0.22;
  on(1, new T.MeshBasicMaterial({ color: new T.Color(0.5, 0.95, 1.5) }), 4.68, 0.89, -2.5, 0.016, 0.22, 0.36).rotation.z = -0.22;
  on(2, walnut, 4.65, 1.06, 1.5, 0.24, 0.12, 0.34);
  on(2, gold, 4.65, 1.14, 1.5, 0.2, 0.05, 0.3);
  for (let i = 0; i < 7; i++) on(2, i % 2 ? silver : gold, 4.6 + (i % 3) * 0.05, 1.18, 1.39 + i * 0.037, 0.05, 0.035, 0.05, ball);
  // The painting: a harbour in thick paint.
  const art = Object.assign(document.createElement("canvas"), { width: 256, height: 192 }),
    c = art.getContext("2d");
  for (let i = 0; i < 900; i++) {
    const y = (i * 37) % 192,
      x = (i * 101) % 256;
    c.fillStyle = y < 92 ? ["#e8a24c", "#e87b47", "#f2c66d", "#9d6b8a"][i % 4] : ["#2c5a7a", "#1f4460", "#4c86a0", "#e59a55"][(i * 7) % 4];
    c.fillRect(x - 12, y - 2, 26, 5);
  }
  c.fillStyle = "#1c1a22";
  for (const [x, s] of [[60, 1], [128, 1.5], [196, 0.8]]) {
    c.fillRect(x, 92 - 44 * s, 3, 50 * s);
    c.beginPath();
    c.moveTo(x - 22 * s, 94);
    c.lineTo(x + 24 * s, 94);
    c.lineTo(x + 16 * s, 94 + 9 * s);
    c.lineTo(x - 15 * s, 94 + 9 * s);
    c.fill();
  }
  const oils = new T.CanvasTexture(art);
  oils.colorSpace = T.SRGBColorSpace;
  on(3, gold, -4.97, 1.65, 1.3, 0.06, 1, 1.3);
  const canvas = on(3, new T.MeshStandardMaterial({ map: oils, roughness: 0.6 }), -4.93, 1.65, 1.3, 1.14, 0.84, 1, new T.PlaneGeometry(1, 1));
  canvas.rotation.y = Math.PI / 2;
  // A paler patch on the wallpaper where it used to hang.
  const ghost = make(new T.MeshStandardMaterial({ color: 0xffffff, transparent: true, opacity: 0.2, roughness: 1 }), -4.985, 1.65, 1.3, 0.02, 1, 1.3);
  ghost.castShadow = false;
  for (const x of [0.1, 0.7]) {
    on(4, silver, x, 0.79, 0.1, 0.12, 0.03, 0.12, cyl);
    on(4, silver, x, 0.91, 0.1, 0.03, 0.22, 0.03, cyl);
    on(4, white, x, 1.1, 0.1, 0.028, 0.17, 0.028, cyl);
  }
  on(4, silver, 0.4, 0.8, 0.1, 0.34, 0.05, 0.24, ball);
  // The safe: the door swings open and the shelf is empty afterwards.
  make(safe, 1.5, 0.45, -4.34, 0.8, 0.9, 0.06);
  for (const x of [-0.37, 0.37]) make(safe, 1.5 + x, 0.45, -4.2, 0.06, 0.9, 0.5);
  for (const y of [0.03, 0.45, 0.87]) make(safe, 1.5, y, -4.2, 0.8, 0.06, 0.5);
  block(1.5, -4.25, 0.8, 0.6);
  const hinge = new T.Group();
  hinge.position.set(1.1, 0.45, -3.94);
  scene.add(hinge);
  make(safe, 0.4, 0, 0, 0.8, 0.9, 0.06, cube, hinge);
  const wheel = make(steel, 0.42, 0.05, 0.05, 0.2, 0.2, 0.05, new T.TorusGeometry(0.4, 0.1, 10, 28), hinge);
  make(black, 0.42, 0.26, 0.04, 0.16, 0.06, 0.02, cube, hinge);
  for (let i = 0; i < 9; i++) on(5, i % 4 ? mat(0x7fa878, 0.9) : gold, 1.28 + (i % 3) * 0.2, 0.53 + Math.floor(i / 3) * 0.05, -4.2, 0.16, 0.045, 0.1);
  // ---- Light: one lamp left on, the street outside ------------------------------------------------------
  scene.add(new T.HemisphereLight(0xdfe8ff, 0x6a5140, 0.9));
  for (const [x, y, z, p] of [[-4.5, 1.5, 0.4, 7], [0.4, 2.3, 0.1, 13], [4.4, 1.35, -3.6, 5]]) {
    const l = new T.PointLight(0xffc88c, p, 8, 1.6);
    l.position.set(x, y, z);
    scene.add(l);
  }
  make(black, 0.4, 2.72, 0.1, 0.02, 0.5, 0.02);
  make(rim, 0.4, 2.4, 0.1, 0.6, 0.28, 0.6, new T.CylinderGeometry(0.3, 0.5, 1, 26, 1, true)).material.side = T.DoubleSide;
  make(warm, 0.4, 2.36, 0.1, 0.14, 0.14, 0.14, ball);
  const moon = new T.SpotLight(0xbcd2ff, 60, 12, 0.6, 0.7, 1.4);
  moon.position.set(7.5, 3.6, -0.6);
  moon.target.position.set(0, 0, -0.4);
  moon.castShadow = true;
  moon.shadow.mapSize.set(1024, 1024);
  moon.shadow.bias = -0.001;
  scene.add(moon, moon.target);

  let gone = [],
    swing = 0;
  const show = () => items.forEach((g, i) => (g.visible = !gone.includes(i)));
  return {
    scene,
    reflections: 0.3,
    start: { x: 0, z: 3.7, yaw: 0 },
    welcome: " · Nobody home. Take what you can",
    allowed: (x, z) => Math.abs(x) < 4.75 && Math.abs(z) < 4.4 && !solid.some(([a, b, w, d]) => Math.abs(x - a) < w && Math.abs(z - b) < d),
    spot(w) {
      let best = null,
        reach = 1.25;
      LOOT.forEach((item, index) => {
        const d = Math.hypot(item.at[0] - w.x, item.at[1] - w.z);
        if (gone.includes(index) || d > reach) return;
        reach = d;
        best = { id: "take", index, item, offer: index === 5 ? "Crack the safe" : "Take " + item.name };
      });
      return best ?? (w.z > 3.2 && Math.abs(w.x) < 1.2 ? { id: "door", hint: "Leave the flat" } : null);
    },
    enter(shop, broken = []) {
      gone = [...broken];
      swing = gone.includes(5) ? 1 : 0;
      const [a, b, trim] = papers[Math.abs(Math.round(shop.x * 7 + shop.z)) % papers.length];
      ink.fillStyle = a;
      ink.fillRect(0, 0, 256, 256);
      ink.fillStyle = b;
      for (let x = 0; x < 256; x += 64) ink.fillRect(x, 0, 32, 256);
      stripes.needsUpdate = true;
      fabric.color.setHex(trim);
      show();
    },
    open(index) {
      gone.push(index);
      show();
    },
    draw(w, cam, third, time, pitch, look, { day = 1, taking }) {
      street.color.setRGB(0.08 + day * 1.1, 0.1 + day * 1.05, 0.2 + day);
      moon.intensity = 25 + day * 60;
      screen.material.color.setRGB(0.1 + 0.05 * Math.sin(time * 3), 0.16, 0.24 + 0.05 * Math.sin(time * 2.1));
      // Turning the wheel takes a while.
      if (taking?.index === 5) wheel.rotation.z = taking.t * 2.6;
      swing += ((gone.includes(5) ? 1 : 0) - swing) * 0.08;
      hinge.rotation.y = -1.9 * swing;
      avatar(w, third, time);
      roomCamera(cam, w, third, pitch, look, [-4.95, 4.95, -4.55, 4.5]);
    },
  };
}
