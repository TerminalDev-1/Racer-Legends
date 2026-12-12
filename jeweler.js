import * as T from "three";
import { pedestrian } from "./pedestrian.js";
import { duffel, roomCamera, strobes } from "./interior.js";

// Where the four display cases stand. The player walks down the middle.
const spots = [
  [-3.45, 2.35],
  [3.45, 2.35],
  [-3.45, -0.35],
  [3.45, -0.35],
];
const hash = (n) => {
  const v = Math.sin(n * 127.1 + 3.7) * 43758.5453;
  return v - Math.floor(v);
};

// Crown Jewelers: dark walls, brass, and glass you can break.
export function jeweler() {
  const scene = new T.Scene(),
    avatar = pedestrian(scene),
    staff = pedestrian(scene, "clerk");
  scene.background = new T.Color(0x0b0f18);
  const mat = (color, roughness = 0.8, metalness = 0) => new T.MeshStandardMaterial({ color, roughness, metalness });
  const navy = mat(0x1a2740, 0.85),
    panel = mat(0x23345a, 0.7),
    marble = [mat(0xdcd7cf, 0.22), mat(0xcfc9c0, 0.22)],
    vein = mat(0x5c5a58, 0.3),
    brass = mat(0xd2a64c, 0.28, 0.9),
    walnut = mat(0x3b2519, 0.45),
    velvet = mat(0x10131d, 1),
    display = mat(0x2d3346, 0.95),
    cream = mat(0xe9e1d0, 0.9),
    dark = mat(0x12161e, 0.5),
    gold = mat(0xffc94d, 0.18, 1),
    silver = mat(0xe8eef4, 0.12, 1),
    warm = new T.MeshBasicMaterial({ color: new T.Color(2.6, 2.1, 1.35) });
  const gem = (color) =>
    new T.MeshPhysicalMaterial({ color, roughness: 0.02, metalness: 0.1, clearcoat: 1, emissive: color, emissiveIntensity: 0.35 });
  const gems = [gem(0xf3fbff), gem(0x2fd08a), gem(0xff3b5c), gem(0x3f7dff)];
  const pane = new T.MeshPhysicalMaterial({
    color: 0xcfe6ee, transparent: true, opacity: 0.16, roughness: 0.03, metalness: 0, clearcoat: 1, side: T.DoubleSide, depthWrite: false,
  });
  const cube = new T.BoxGeometry(),
    cyl = new T.CylinderGeometry(0.5, 0.5, 1, 28),
    ring = new T.TorusGeometry(0.034, 0.0065, 10, 28),
    stone = new T.OctahedronGeometry(0.02),
    chain = new T.TorusGeometry(0.084, 0.0085, 10, 40),
    dial = new T.CylinderGeometry(0.032, 0.032, 0.014, 24);
  const make = (m, x, y, z, w = 1, h = 1, d = 1, geo = cube, parent = scene) => {
    const o = new T.Mesh(geo, m);
    o.position.set(x, y, z);
    o.scale.set(w, h, d);
    o.receiveShadow = true;
    parent.add(o);
    return o;
  };
  // Marble in a checker of two close tones, with brass strips between.
  for (let i = -3; i <= 3; i++)
    for (let k = -3; k <= 3; k++) make(marble[(i + k + 8) % 2], i * 1.75, -0.05, k * 1.75, 1.742, 0.1, 1.742);
  make(vein, 0, -0.09, 0, 12.4, 0.08, 12.4);
  make(navy, 0, 0.012, 1.1, 2.3, 0.016, 7.2);
  for (const x of [-1.1, 1.1]) make(brass, x, 0.016, 1.1, 0.04, 0.018, 7.2);
  make(cream, 0, 4.4, 0, 12.4, 0.15, 12.4);
  make(dark, 0, 4.3, 0, 7, 0.06, 8);
  for (const [x, w, z, d] of [[0, 7.1, 4, 0.07], [0, 7.1, -4, 0.07], [-3.5, 0.07, 0, 8], [3.5, 0.07, 0, 8]]) make(warm, x, 4.31, z, w, 0.03, d);
  make(navy, 0, 2.2, -5.9, 12.4, 4.5, 0.2);
  make(navy, 0, 2.2, 5.95, 12.4, 4.5, 0.2);
  make(walnut, 0, 1.3, 5.82, 2.3, 2.62, 0.14);
  for (const x of [-0.58, 0.58]) {
    make(new T.MeshStandardMaterial({ color: 0x8fb4c4, emissive: 0x27404c, roughness: 0.2 }), x, 1.45, 5.74, 0.9, 1.9, 0.04);
    make(brass, x * 0.2, 1.2, 5.7, 0.04, 0.7, 0.06);
  }
  for (const s of [-1, 1]) {
    make(navy, 6.05 * s, 2.2, 0, 0.2, 4.5, 12);
    for (let k = -2; k <= 2; k++) {
      // Wall panels framed in brass, each with a lit niche.
      make(panel, 5.9 * s, 2.1, k * 2.3, 0.08, 3.3, 1.9);
      for (const z of [-0.97, 0.97]) make(brass, 5.86 * s, 2.1, k * 2.3 + z, 0.05, 3.3, 0.025);
      for (const y of [0.45, 3.75]) make(brass, 5.86 * s, y, k * 2.3, 0.05, 0.025, 1.96);
      make(velvet, 5.84 * s, 2.15, k * 2.3, 0.06, 1.15, 0.95);
      make(warm, 5.78 * s, 2.74, k * 2.3, 0.05, 0.03, 0.9);
      bust(5.74 * s, 1.72, k * 2.3, (-s * Math.PI) / 2, k + 3 + (s > 0 ? 2 : 0), scene);
      make(brass, 5.76 * s, 1.6, k * 2.3, 0.18, 0.02, 0.95);
    }
  }
  // A necklace on a velvet bust.
  function bust(x, y, z, yaw, seed, parent) {
    const g = new T.Group();
    g.position.set(x, y, z);
    g.rotation.y = yaw;
    parent.add(g);
    const form = make(display, 0, 0.14, 0, 0.26, 0.3, 0.13, new T.SphereGeometry(0.5, 24, 18), g);
    form.rotation.x = -0.15;
    make(display, 0, 0.31, 0, 0.085, 0.14, 0.085, cyl, g);
    make(brass, 0, 0.385, 0, 0.09, 0.012, 0.09, cyl, g);
    const loop = make(seed % 3 ? gold : silver, 0, 0.225, 0.052, 1, 1.15, 1, chain, g);
    loop.rotation.x = -0.55;
    make(gems[seed % 4], 0, 0.13, 0.098, 1.7, 2.2, 1.3, stone, g);
    return g;
  }
  // One row of rings, watches and stones on velvet.
  function tray(parent, length, width, y, seed) {
    for (let i = 0; i < 9; i++) {
      const z = ((i - 4) / 9) * length,
        kind = Math.floor(hash(seed + i) * 3);
      for (const [row, x] of [[0, -width * 0.2], [1, width * 0.16]]) {
        const n = seed * 7 + i * 2 + row;
        const metal = hash(n) > 0.45 ? gold : silver;
        if (row === 0 || kind < 2) {
          make(velvet, x, y + 0.02, z, 0.07, 0.04, 0.07, cyl, parent);
          const band = make(metal, x, y + 0.062, z, 1, 1, 1, ring, parent);
          band.rotation.y = hash(n + 5) * 1.4;
          make(gems[n % 4], x, y + 0.104, z, 0.95, 0.95, 0.95, stone, parent);
        } else {
          const face = make(metal, x, y + 0.05, z, 1.2, 1, 1.2, dial, parent);
          face.rotation.z = 0.5;
          const strap = make(walnut, x, y + 0.035, z, 1.15, 1.15, 2.6, new T.TorusGeometry(0.03, 0.007, 8, 24), parent);
          strap.rotation.x = 0.2;
        }
      }
    }
  }
  // A small diffraction star catches the light as the camera passes each display.
  const glint=document.createElement("canvas");
  glint.width=glint.height=128;
  const pen=glint.getContext("2d");
  pen.translate(64,64);
  for(let i=0;i<4;i++){
    const gradient=pen.createLinearGradient(0,0,60,0);
    gradient.addColorStop(0,"#fff");gradient.addColorStop(1,"#ffefb900");
    pen.fillStyle=gradient;
    pen.beginPath();pen.moveTo(0,-4);pen.lineTo(60,0);pen.lineTo(0,4);pen.fill();
    pen.rotate(Math.PI/2);
  }
  const sparkle=new T.CanvasTexture(glint);
  const cases = spots.map(([x, z], index) => {
    const root = new T.Group();
    root.position.set(x, 0, z);
    scene.add(root);
    const L = 1.95,
      W = 0.82;
    make(walnut, 0, 0.42, 0, W, 0.84, L, cube, root).castShadow = true;
    make(brass, 0, 0.05, 0, W + 0.03, 0.1, L + 0.03, cube, root);
    make(brass, 0, 0.86, 0, W + 0.05, 0.035, L + 0.05, cube, root);
    make(velvet, 0, 0.885, 0, W - 0.04, 0.03, L - 0.04, cube, root);
    const jewels = new T.Group();
    root.add(jewels);
    const star=new T.Sprite(new T.SpriteMaterial({map:sparkle,transparent:true,depthWrite:false,blending:T.AdditiveBlending}));
    star.position.set(-Math.sign(x)*.115,1.05,.7);
    jewels.add(star);
    tray(jewels, L - 0.15, W, 0.9, index + 1);
    bust(0, 0.9, -L * 0.36, x < 0 ? Math.PI / 2 : -Math.PI / 2, index, jewels);
    bust(0, 0.9, L * 0.36, x < 0 ? Math.PI / 2 : -Math.PI / 2, index + 1, jewels);
    const glass = new T.Group();
    root.add(glass);
    const H = 0.46,
      y = 0.9 + H / 2;
    for (const s of [-1, 1]) {
      make(pane, (s * W) / 2, y, 0, 0.012, H, L, cube, glass);
      make(pane, 0, y, (s * L) / 2, W, H, 0.012, cube, glass);
    }
    make(pane, 0, 0.9 + H, 0, W, 0.012, L, cube, glass);
    for (const a of [-1, 1])
      for (const b of [-1, 1]) make(brass, (a * W) / 2, y, (b * L) / 2, 0.022, H, 0.022, cube, root);
    for (const a of [-1, 1]) {
      make(brass, (a * W) / 2, 0.9 + H, 0, 0.022, 0.022, L, cube, root);
      make(brass, 0, 0.9 + H, (a * L) / 2, W, 0.022, 0.022, cube, root);
    }
    make(warm, 0, 0.9 + H - 0.02, L / 2 - 0.03, W - 0.1, 0.012, 0.012, cube, root);
    make(warm, 0, 0.9 + H - 0.02, -L / 2 + 0.03, W - 0.1, 0.012, 0.012, cube, root);
    const glow = new T.PointLight(0xfff0cf, 1.1, 2.6, 1.6);
    glow.position.set(0, 1.28, 0);
    root.add(glow);
    // Teeth of glass left standing in the frame after a hit.
    const jagged = new T.Group();
    const tooth = new T.BufferGeometry().setAttribute(
      "position",
      new T.Float32BufferAttribute([-0.5, 0, 0, 0.5, 0, 0, 0.1, 1, 0], 3),
    );
    tooth.computeVertexNormals();
    for (let i = 0; i < 22; i++) {
      const s = i % 2 ? 1 : -1,
        t = make(pane, (s * W) / 2, 0.9, (hash(i + index * 30) - 0.5) * (L - 0.2), 0.12 + hash(i) * 0.16, 0.05 + hash(i + 9) * 0.2, 1, tooth, jagged);
      t.rotation.y = Math.PI / 2;
    }
    jagged.visible = false;
    root.add(jagged);
    return { root, star, jewels, glass, jagged, x, z };
  });
  // Flying and fallen splinters, shared by all four cases.
  const shard = new T.MeshPhysicalMaterial({ color: 0xdff3fa, transparent: true, opacity: 0.55, roughness: 0.02, side: T.DoubleSide, emissive: 0x24404a });
  const pieces = Array.from({ length: 160 }, (_, i) => {
    const size = 0.02 + hash(i) * 0.07;
    const geo = new T.BufferGeometry().setAttribute(
      "position",
      new T.Float32BufferAttribute([-size, 0, -size * 0.6, size, 0, -size * 0.4, size * (hash(i + 1) - 0.5), 0, size], 3),
    );
    geo.computeVertexNormals();
    const o = new T.Mesh(geo, shard);
    o.visible = false;
    scene.add(o);
    return { o, v: new T.Vector3(), spin: new T.Vector3(), floor: 0.02 };
  });

  // Counter and the back wall with the name.
  make(walnut, 0, 0.52, -3, 6.4, 1.04, 0.9);
  for (let i = -7; i <= 7; i++) make(brass, i * 0.44, 0.52, -2.54, 0.018, 0.92, 0.02);
  make(marble[0], 0, 1.07, -3, 6.6, 0.07, 1.06);
  make(brass, 0, 1.025, -2.5, 6.6, 0.025, 0.03);
  make(dark, 1.9, 1.28, -3, 0.62, 0.36, 0.05).rotation.x = -0.25;
  make(dark, 1.9, 1.13, -2.95, 0.3, 0.05, 0.22);
  bust(-1.9, 1.1, -2.95, 0, 2, scene);
  bust(-2.5, 1.1, -2.95, 0.2, 5, scene);
  const board = document.createElement("canvas");
  board.width = 1024;
  board.height = 256;
  const c = board.getContext("2d");
  c.fillStyle = "#0e1524";
  c.fillRect(0, 0, 1024, 256);
  c.textAlign = "center";
  c.fillStyle = "#f0c977";
  c.font = "bold 92px Georgia";
  c.fillText("CROWN", 512, 112);
  c.font = "500 44px Georgia";
  c.fillText("J  E  W  E  L  E  R  S", 512, 186);
  const map = new T.CanvasTexture(board);
  map.colorSpace = T.SRGBColorSpace;
  map.anisotropy = 4;
  make(brass, 0, 3, -5.79, 4.3, 1.14, 0.04);
  make(new T.MeshBasicMaterial({ map }), 0, 3, -5.76, 4.2, 1.05, 0.03);
  for (const s of [-1, 1])
    for (let j = 0; j < 3; j++) {
      make(walnut, s * 4.1, 1.5 + j * 0.75, -5.66, 1.9, 0.05, 0.34);
      make(warm, s * 4.1, 1.47 + j * 0.75, -5.52, 1.8, 0.014, 0.014);
      for (let q = -1; q <= 1; q++) bust(s * 4.1 + q * 0.55, 1.53 + j * 0.75, -5.66, 0, j * 3 + q + 4, scene);
    }
  scene.add(new T.HemisphereLight(0xfff1dc, 0x6a6472, 0.9));
  const key = new T.DirectionalLight(0xfff0d8, 0.7);
  key.position.set(2, 6, 4);
  scene.add(key);
  for (const [x, z, power] of [[0, 3.4, 24], [0, -0.6, 22], [0, -3.6, 20]]) {
    const lamp = new T.PointLight(0xffe9c8, power, 11, 1.7);
    lamp.position.set(x, 3.9, z);
    scene.add(lamp);
  }
  const flash = strobes(scene, [
    [-5.4, 4, -5.2],
    [5.4, 4, 5.2],
  ]);
  const loot = duffel(scene);
  const clerk = { x: 0.3, z: -4.2, steps: 0, progress: 0, yaw: Math.PI, offset: 0 };
  let last = 0;
  function shatter(index) {
    const { x, z } = cases[index];
    pieces.forEach((p, i) => {
      if (i % 4 !== index) return;
      const s = i % 8 < 4 ? 1 : -1;
      p.o.visible = true;
      p.o.position.set(x + (hash(i) - 0.5) * 0.8, 1 + hash(i + 3) * 0.4, z + (hash(i + 7) - 0.5) * 1.8);
      p.v.set((x < 0 ? 1 : -1) * (0.4 + hash(i + 11) * 2.1) * (i % 3 ? 1 : -0.4), 0.6 + hash(i + 2) * 2.2, s * hash(i + 5) * 1.5);
      p.spin.set(hash(i) * 14, hash(i + 1) * 12, hash(i + 2) * 14);
    });
  }
  return {
    scene,
    reflections: 0.5,
    allowed: (x, z) => Math.abs(x) < 2.72 && z > -2.1 && z < 4.93,
    spot(w) {
      const near = cases.findIndex(({ x, z }) => Math.abs(z - w.z) < 1.25 && Math.abs(x - w.x) < 1.75);
      if (near >= 0) return { id: "case", index: near };
      return w.z < -0.9 ? { id: "counter" } : null;
    },
    // `broken` lists the cases that were already hit on an earlier visit.
    enter(shop, broken = []) {
      cases.forEach((item, i) => {
        const gone = broken.includes(i);
        item.jewels.visible = item.glass.visible = !gone;
        item.jagged.visible = gone;
      });
      pieces.forEach((p, i) => {
        if (!broken.includes(i % 4)) p.o.visible = false;
      });
    },
    open(index) {
      const item = cases[index];
      item.jewels.visible = item.glass.visible = false;
      item.jagged.visible = true;
      shatter(index);
    },
    draw(w, cam, third, time, pitch, look, { alarm, scared }) {
      const dt = Math.min(0.05, Math.max(0, time - last));
      last = time;
      avatar(w, third, time);
      clerk.pose = scared ? "surrender" : "";
      clerk.z += ((scared ? -4.9 : -4.2) - clerk.z) * 0.08;
      staff(clerk, true, time);
      flash(alarm, time);
      for(const [i,{star}] of cases.entries()){
        const glimmer=Math.pow(Math.max(0,Math.cos(time*2.4+i*3.87+w.z*.6)),10);
        star.scale.setScalar(.075+.21*glimmer);
        star.material.rotation=time*.32+i;
      }
      loot.show(false);
      for (const { o, v, spin } of pieces) {
        if (!o.visible || o.position.y <= 0.02) continue;
        v.y -= 9.8 * dt;
        o.position.addScaledVector(v, dt);
        o.rotation.x += spin.x * dt;
        o.rotation.z += spin.z * dt;
        if (o.position.y < 0.02) {
          o.position.y = 0.0199;
          o.rotation.set(0, spin.y, 0);
        }
      }
      roomCamera(cam, w, third, pitch, look, [-5.6, 5.6, -5.5, 5.5]);
    },
  };
}
