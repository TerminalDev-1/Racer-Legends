import * as T from "three";
import { pedestrian } from "./pedestrian.js";
import { outdoors, roomCamera } from "./interior.js";
import { oak } from "./courtroom.js";
import { world, worlds, region } from "./world.js";

// Your older brother's place. He has been at this for longer than you have: a
// map of the world with a red thread across it, a wall of screens, a printer
// for passports, and one table with everything you need on it.
export function hideout(escape) {
  const scene = new T.Scene(),
    avatar = pedestrian(scene);
  scene.background = new T.Color(0x0b0a0c);
  const mat = (color, roughness = 0.7, metalness = 0) => new T.MeshStandardMaterial({ color, roughness, metalness });
  const lit = (r, g, b) => new T.MeshBasicMaterial({ color: new T.Color(r, g, b) });
  const cube = new T.BoxGeometry(),
    cyl = new T.CylinderGeometry(0.5, 0.5, 1, 24),
    ball = new T.SphereGeometry(0.5, 20, 14);
  const make = (m, x, y, z, w, h, d, geo = cube) => {
    const o = new T.Mesh(geo, m);
    o.position.set(x, y, z);
    o.scale.set(w, h, d);
    o.castShadow = o.receiveShadow = !m.isMeshBasicMaterial;
    scene.add(o);
    return o;
  };
  const brick = (() => {
    const c = document.createElement("canvas");
    c.width = 512;
    c.height = 512;
    const p = c.getContext("2d");
    p.fillStyle = "#4b423c";
    p.fillRect(0, 0, 512, 512);
    let seed = 4;
    const r = () => ((seed = (seed * 16807) % 2147483647) / 2147483647);
    for (let j = 0; j < 16; j++)
      for (let i = -1; i < 8; i++) {
        const v = 0.78 + r() * 0.4;
        p.fillStyle = `rgb(${122 * v},${72 * v},${56 * v})`;
        p.fillRect(i * 64 + (j % 2) * 32 + 2, j * 32 + 2, 60, 28);
      }
    const tex = new T.CanvasTexture(c);
    tex.wrapS = tex.wrapT = T.RepeatWrapping;
    tex.colorSpace = T.SRGBColorSpace;
    tex.anisotropy = 8;
    return tex;
  })();
  const bricks = (u) => {
    const map = brick.clone();
    map.repeat.set(u, 2.6);
    return new T.MeshStandardMaterial({ map, roughness: 0.92 });
  };
  const floor = new T.MeshStandardMaterial({ map: oak(0x5b4632, 6), roughness: 0.55 }),
    wood = new T.MeshStandardMaterial({ map: oak(0x3f2a1c, 1), roughness: 0.5 }),
    plaster = mat(0x8f897d, 0.95),
    black = mat(0x141518, 0.5, 0.2),
    steel = mat(0x7d858b, 0.35, 0.8),
    cloth = mat(0x33413b, 0.95),
    cushion = mat(0x6b2d24, 0.95),
    paper = mat(0xe8e2d2, 0.9),
    card = mat(0xa27c4f, 0.95),
    rug = mat(0x4b1f22, 1),
    rugTrim = mat(0xb08a4a, 1);
  // ---- Shell --------------------------------------------------------------------
  make(floor, 0, -0.05, 0, 9.4, 0.1, 8.6);
  make(plaster, 0, 2.95, 0, 9.4, 0.1, 8.6);
  make(bricks(5), 0, 1.45, -4.25, 9.4, 2.9, 0.1);
  make(plaster, 0, 1.45, 4.25, 9.4, 2.9, 0.1);
  for (const s of [-1, 1]) make(s < 0 ? bricks(4.6) : plaster, s * 4.65, 1.45, 0, 0.1, 2.9, 8.6);
  for (const x of [-3, 0, 3]) make(wood, x, 2.82, 0, 0.18, 0.2, 8.5);
  for (const [x, z, w, d] of [[0, -4.18, 9.2, 0.04], [0, 4.18, 9.2, 0.04], [-4.58, 0, 0.04, 8.4], [4.58, 0, 0.04, 8.4]]) make(black, x, 0.07, z, w, 0.14, d);
  // The door, with more locks than it needs.
  make(wood, 0, 1.06, 4.17, 1, 2.12, 0.07);
  for (const x of [-0.56, 0.56]) make(black, x, 1.08, 4.17, 0.1, 2.2, 0.1);
  make(black, 0, 2.17, 4.17, 1.22, 0.1, 0.1);
  for (const y of [1.0, 1.28, 1.5, 1.72]) make(steel, 0.38, y, 4.11, 0.09, 0.09, 0.05);
  // A window with the blinds down and the city behind it.
  const view = outdoors(),
    street = new T.MeshBasicMaterial({ map: view });
  make(black, 4.58, 1.65, -0.4, 0.06, 1.5, 2.2);
  make(street, 4.54, 1.65, -0.4, 0.02, 1.36, 2.06);
  for (let i = 0; i < 17; i++) make(plaster, 4.48, 1.02 + i * 0.08, -0.4, 0.06, 0.012, 2.1).rotation.z = 0.55;
  // ---- The map of the world, with a thread from there to here ---------------------
  const atlas = document.createElement("canvas");
  atlas.width = 1024;
  atlas.height = 560;
  const ink = atlas.getContext("2d");
  const chart = new T.CanvasTexture(atlas);
  chart.colorSpace = T.SRGBColorSpace;
  chart.anisotropy = 8;
  // Rough outlines in degrees of longitude and latitude.
  const land = [
    [[-168, 66], [-140, 70], [-95, 72], [-80, 63], [-60, 52], [-66, 45], [-75, 38], [-81, 26], [-97, 26], [-97, 18], [-83, 9], [-92, 15], [-106, 22], [-118, 34], [-125, 48], [-135, 58], [-160, 58]],
    [[-78, 9], [-60, 10], [-50, 0], [-35, -7], [-40, -22], [-55, -35], [-66, -45], [-70, -54], [-75, -48], [-71, -30], [-71, -17], [-81, -5]],
    [[-17, 15], [-10, 30], [-6, 36], [10, 37], [32, 31], [43, 12], [51, 11], [40, -10], [35, -24], [20, -35], [12, -17], [9, 4], [-8, 5]],
    [[-9, 38], [-9, 43], [-1, 46], [2, 51], [8, 54], [11, 59], [5, 60], [12, 66], [25, 71], [40, 67], [70, 73], [105, 77], [140, 73], [178, 68], [160, 60], [140, 53], [128, 42], [122, 38], [121, 28], [108, 20], [106, 10], [100, 13], [98, 8], [94, 17], [88, 22], [80, 14], [77, 8], [73, 17], [68, 24], [57, 26], [58, 20], [45, 13], [35, 28], [36, 36], [27, 37], [22, 37], [16, 40], [12, 44], [3, 43], [-2, 37]],
    [[-5, 50], [1, 51], [-1, 55], [-4, 58], [-5, 54]],
    [[114, -22], [131, -12], [142, -11], [153, -27], [147, -38], [135, -34], [116, -35]],
    [[96, 5], [104, -5], [115, -8], [119, 1], [109, 2], [101, 3]],
    [[-50, 60], [-30, 68], [-20, 80], [-60, 81], [-55, 69]],
    [[131, 33], [140, 36], [142, 44], [137, 37]],
  ];
  const cities = { uk: [-0.3, 51.4], pk: [74.3, 31.5], in: [72.8, 19], us: [-74, 40.7] };
  const X = (a) => 40 + ((a + 170) / 350) * 944,
    Y = (b) => 30 + ((84 - b) / 142) * 500;
  function draw(from) {
    ink.fillStyle = "#c9b68e";
    ink.fillRect(0, 0, 1024, 560);
    ink.strokeStyle = "#a48f66";
    ink.lineWidth = 1;
    for (let a = -160; a <= 180; a += 20) (ink.beginPath(), ink.moveTo(X(a), 24), ink.lineTo(X(a), 536), ink.stroke());
    for (let b = -40; b <= 80; b += 20) (ink.beginPath(), ink.moveTo(34, Y(b)), ink.lineTo(990, Y(b)), ink.stroke());
    ink.lineJoin = "round";
    for (const shape of land) {
      ink.beginPath();
      shape.forEach(([a, b], i) => (i ? ink.lineTo(X(a), Y(b)) : ink.moveTo(X(a), Y(b))));
      ink.closePath();
      ink.fillStyle = "#8a7a4d";
      ink.strokeStyle = "#5c4d2c";
      ink.lineWidth = 5;
      ink.stroke();
      ink.fill();
    }
    ink.strokeStyle = "#5c4d2c";
    ink.lineWidth = 6;
    ink.strokeRect(20, 16, 984, 528);
    const [a, b] = [cities[from] ?? cities.uk, cities[region]].map(([u, v]) => [X(u), Y(v)]);
    ink.strokeStyle = "#c01f1b";
    ink.lineWidth = 5;
    ink.beginPath();
    ink.moveTo(...a);
    ink.quadraticCurveTo((a[0] + b[0]) / 2, Math.min(a[1], b[1]) - 70, ...b);
    ink.stroke();
    ink.font = "900 30px Arial";
    for (const [p, name] of [[a, worlds[from]?.city ?? ""], [b, world.city]]) {
      ink.fillStyle = "#c01f1b";
      ink.beginPath();
      ink.arc(...p, 11, 0, 7);
      ink.fill();
      const w = ink.measureText(name).width + 18,
        u = Math.min(1000 - w, Math.max(26, p[0] - w / 2));
      ink.fillStyle = "#f5eeda";
      ink.fillRect(u, p[1] + 16, w, 40);
      ink.fillStyle = "#2a2116";
      ink.fillText(name, u + 9, p[1] + 47);
    }
    chart.needsUpdate = true;
  }
  make(new T.MeshStandardMaterial({ map: chart, roughness: 0.9 }), -1.2, 1.72, -4.17, 3.3, 1.8, 0.02);
  for (const [x, y] of [[-2.8, 2.58], [0.4, 2.58], [-2.8, 0.86], [0.4, 0.86]]) make(mat(0xd23a2a, 0.4), x, y, -4.15, 0.05, 0.05, 0.05, ball);
  for (const [x, y, r] of [[1.0, 2.2, 0.08], [1.35, 1.8, -0.1], [0.95, 1.45, 0.05]]) make(paper, x, y, -4.17, 0.27, 0.34, 0.01).rotation.z = r;
  // ---- The desk: screens and a scanner that listens to the police -------------------
  make(wood, 3.2, 0.74, -3.5, 2.3, 0.06, 0.95);
  for (const x of [2.15, 4.25]) make(black, x, 0.37, -3.5, 0.06, 0.74, 0.8);
  const screens = [[2.55, 1.16, 0.22], [3.3, 1.2, 0], [4.0, 1.16, -0.24]].map(([x, y, r], i) => {
    const frame = make(black, x, y, -3.78, 0.7, 0.44, 0.03);
    frame.rotation.y = r;
    const glow = make(lit(0.12, 0.3, 0.42), x + Math.sin(r) * 0.02, y, -3.78 + 0.02, 0.65, 0.39, 0.005);
    glow.rotation.y = r;
    make(black, x, 0.85, -3.8, 0.06, 0.2, 0.06);
    return glow;
  });
  make(black, 2.5, 0.84, -3.35, 0.26, 0.14, 0.3);
  const light = make(lit(0.2, 2.4, 0.5), 2.58, 0.9, -3.19, 0.02, 0.02, 0.01);
  make(black, 3.35, 0.785, -3.35, 0.5, 0.02, 0.18);
  make(cushion, 3.2, 0.5, -2.55, 0.5, 0.1, 0.5);
  make(cushion, 3.2, 0.86, -2.3, 0.48, 0.6, 0.08);
  make(steel, 3.2, 0.25, -2.55, 0.06, 0.5, 0.06, cyl);
  // ---- The table in the middle ------------------------------------------------------
  make(rug, 0, 0.012, 0, 4, 0.02, 2.9);
  make(rugTrim, 0, 0.016, 0, 3.6, 0.02, 2.5);
  make(rug, 0, 0.02, 0, 3.45, 0.02, 2.35);
  make(wood, 0, 0.78, -0.2, 1.9, 0.07, 0.95);
  for (const x of [-0.85, 0.85]) for (const z of [-0.58, 0.18]) make(wood, x, 0.39, z, 0.08, 0.78, 0.08);
  // The passport, dark blue with gold on it.
  const passport = new T.Group();
  {
    const c = document.createElement("canvas");
    c.width = 176;
    c.height = 250;
    const p = c.getContext("2d");
    p.fillStyle = { uk: "#14213f", pk: "#1d4a35", in: "#1b2445", us: "#17274d" }[region];
    p.fillRect(0, 0, 176, 250);
    p.fillStyle = "#d9b45c";
    p.textAlign = "center";
    p.font = "700 19px Georgia";
    p.fillText({ uk: "UNITED KINGDOM", pk: "PAKISTAN", in: "INDIA", us: "UNITED STATES" }[region], 88, 46, 160);
    p.font = "700 23px Georgia";
    p.fillText("PASSPORT", 88, 218);
    p.lineWidth = 5;
    p.strokeStyle = "#d9b45c";
    p.beginPath();
    p.arc(88, 125, 36, 0, 7);
    p.stroke();
    for (let i = 0; i < 12; i++) {
      p.save();
      p.translate(88, 125);
      p.rotate((i * Math.PI) / 6);
      p.fillRect(-2, -28, 4, 22);
      p.restore();
    }
    const map = new T.CanvasTexture(c);
    map.colorSpace = T.SRGBColorSpace;
    const cover = new T.MeshStandardMaterial({ map, roughness: 0.6 }),
      edge = mat(0x14213f, 0.7);
    const book = new T.Mesh(new T.BoxGeometry(0.19, 0.018, 0.27), [edge, edge, cover, edge, edge, edge]);
    book.castShadow = true;
    passport.add(book);
    passport.position.set(-0.42, 0.826, -0.1);
    passport.rotation.y = 0.2;
    scene.add(passport);
  }
  // The gun, on an oily cloth.
  const rag = make(paper, 0.42, 0.818, -0.12, 0.46, 0.006, 0.34);
  rag.rotation.y = -0.15;
  const gun = new T.Group();
  const iron = mat(0x1a1c20, 0.35, 0.75);
  for (const [w, h, d, x, z, r] of [[0.21, 0.034, 0.036, 0, 0, 0], [0.16, 0.03, 0.03, 0.005, 0.028, 0], [0.05, 0.03, 0.12, 0.075, 0.085, 0.18]]) {
    const b = new T.Mesh(cube, iron);
    b.scale.set(w, h, d);
    b.position.set(x, 0, z);
    b.rotation.y = r;
    b.castShadow = true;
    gun.add(b);
  }
  gun.position.set(0.42, 0.842, -0.15);
  gun.rotation.y = -0.4;
  scene.add(gun);
  make(black, 0.78, 0.85, -0.42, 0.14, 0.06, 0.09);
  make(card, -0.75, 0.9, -0.45, 0.24, 0.16, 0.2);
  make(steel, 0.02, 0.86, -0.46, 0.08, 0.09, 0.08, cyl);
  // ---- A sofa that is also a bed, boxes, a printer ------------------------------------
  make(cloth, -3.9, 0.32, 0.5, 0.95, 0.3, 2.4);
  make(cloth, -4.3, 0.66, 0.5, 0.26, 0.62, 2.4);
  for (const z of [-0.7, 1.7]) make(cloth, -3.9, 0.5, z, 0.95, 0.42, 0.2);
  make(cushion, -4.0, 0.56, -0.25, 0.22, 0.4, 0.42).rotation.z = 0.35;
  make(mat(0x7c8d9c, 0.95), -3.75, 0.49, 1.05, 0.8, 0.06, 1.1);
  for (const [x, y, z, w, h, r] of [[-4.0, 0.25, -2.9, 0.7, 0.5, 0.1], [-3.95, 0.72, -2.95, 0.56, 0.42, -0.2], [-3.2, 0.22, -3.5, 0.6, 0.44, 0.4], [4.0, 0.25, 2.9, 0.7, 0.5, -0.2]]) {
    make(card, x, y, z, w, h, w * 0.85).rotation.y = r;
    make(paper, x, y + h / 2 + 0.002, z, w * 0.16, 0.004, w * 0.86).rotation.y = r;
  }
  make(wood, 3.9, 0.42, 1.5, 0.7, 0.84, 0.9);
  make(paper, 3.9, 1.0, 1.5, 0.5, 0.3, 0.55);
  make(black, 3.9, 1.16, 1.5, 0.46, 0.02, 0.5);
  const solid = [[0, -0.2, 1.1, 0.62], [3.2, -3.2, 1.35, 1.2], [-3.95, 0.5, 0.75, 1.4], [-3.8, -3.1, 1.0, 0.9], [3.95, 2.0, 0.65, 1.3]];
  // ---- Light ----------------------------------------------------------------------------
  scene.add(new T.HemisphereLight(0xbfc9e6, 0x4a3524, 0.75));
  const lamp = new T.SpotLight(0xffca86, 62, 9, 0.95, 0.7, 1.5);
  lamp.position.set(0, 2.45, -0.15);
  lamp.target.position.set(0, 0, -0.15);
  lamp.castShadow = true;
  lamp.shadow.mapSize.set(1024, 1024);
  lamp.shadow.bias = -0.001;
  scene.add(lamp, lamp.target);
  make(black, 0, 2.72, -0.15, 0.02, 0.3, 0.02);
  make(black, 0, 2.5, -0.15, 0.5, 0.22, 0.5, new T.CylinderGeometry(0.2, 0.5, 1, 26, 1, true)).material.side = T.DoubleSide;
  make(lit(3.8, 2.8, 1.5), 0, 2.46, -0.15, 0.13, 0.13, 0.13, ball);
  for (const [x, y, z, color, power] of [[3.2, 1.3, -3.1, 0x7fb6ff, 5], [-4.0, 1.7, 2.6, 0xffb46a, 7], [-1.2, 2.6, -3.3, 0xffd9a0, 7]]) {
    const l = new T.PointLight(color, power, 7, 1.6);
    l.position.set(x, y, z);
    scene.add(l);
  }
  make(black, -4.0, 0.85, 2.6, 0.05, 1.7, 0.05);
  make(lit(2.2, 1.4, 0.7), -4.0, 1.75, 2.6, 0.34, 0.26, 0.34, cyl);
  // ---- Him -------------------------------------------------------------------------------
  const man = { steps: 0, progress: 0, remaining: 0, offset: 0, bob: 0, x: 0.1, z: -1.5, yaw: Math.PI, pose: "" },
    him = pedestrian(scene, "brother");
  let was = 0;
  return {
    scene,
    reflections: 0.35,
    start: { x: 0, z: 3.2, yaw: 0 },
    man,
    allowed: (x, z) => Math.abs(x) < 4.35 && Math.abs(z) < 3.9 && !solid.some(([a, b, w, d]) => Math.abs(x - a) < w + 0.2 && Math.abs(z - b) < d + 0.2) && Math.hypot(x - man.x, z - man.z) > 0.55,
    spot(w) {
      const { stage } = escape,
        near = Math.hypot(w.x, w.z - 0.3) < 1.9;
      if (stage === "brother" && near) return { id: "brother", hint: "Talk to your brother" };
      if (stage === "papers" && near) {
        if (!escape.renamed && (w.x < 0.05 || escape.armed)) return { id: "passport", hint: "Take your new passport" };
        if (!escape.armed) return { id: "pistol", hint: "Take the gun" };
      }
      if (w.z > 2.7 && Math.abs(w.x) < 1) return escape.renamed && escape.armed ? { id: "door", hint: "Go outside" } : null;
      return null;
    },
    enter() {
      draw(escape.state.from);
    },
    draw(w, cam, third, time, pitch, look, { day = 1 }) {
      const dt = Math.min(0.1, Math.max(0, time - was));
      was = time;
      street.color.setRGB(0.1 + day, 0.12 + day, 0.22 + day);
      passport.visible = !escape.renamed;
      gun.visible = !escape.armed;
      screens.forEach((s, i) => s.material.color.setRGB(0.1 + 0.05 * Math.sin(time * (2 + i)), 0.28 + 0.08 * Math.sin(time * 3.1 + i), 0.4));
      light.visible = time % 1 > 0.4;
      const want = Math.atan2(man.x - w.x, man.z - w.z);
      man.yaw += Math.atan2(Math.sin(want - man.yaw), Math.cos(want - man.yaw)) * Math.min(1, dt * 4);
      him(man, true, time);
      avatar(w, third, time);
      roomCamera(cam, w, third, pitch, look, [-4.5, 4.5, -4.1, 4.1]);
    },
  };
}
