import * as T from "three";
import { RoundedBoxGeometry } from "three/addons/geometries/RoundedBoxGeometry.js";
import { jackets, pedestrian } from "./pedestrian.js";
import { roomCamera } from "./interior.js";
import { deviceMesh } from "./computers.js";

// Apartment 12B, the player's own place: living room and kitchen on the left,
// the bed behind a slatted screen on the right, the sea across the back.
const left = -5,
  right = 5,
  back = -4.8,
  front = 4.9;
// Furniture the player walks around: [x, z, half width, half depth].
const solid = [
  [-4.55, -2.3, 0.5, 1.35], // television
  [-2.95, -2.3, 0.45, 0.75], // coffee table
  [-1.25, -2.3, 0.62, 1.3], // sofa
  [-4.6, 2.75, 0.5, 2.1], // kitchen
  [-2.35, 2.5, 0.48, 1], // island
  [3.85, -3.15, 1.2, 1.05], // bed
  [3.65, -1.5, 1.4, 0.14], // screen
  [4.65, 1.5, 0.42, 1.2], // wardrobe
  [4.55, 3.9, 0.5, 0.55], // armchair
  [0.85, -4.38, 0.82, 0.4], // desk
  [0.85, -3.86, 0.28, 0.2], // chair
];
// What the camera behind the player has to stay out of.
const tall = [
  [3.65, -1.5, 1.4, 0.06], // screen
  [4.65, 1.5, 0.42, 1.2], // wardrobe
  [-4.75, 2.75, 0.3, 2.1], // cabinets and fridge
];
const hash = (n) => {
  const v = Math.sin(n * 91.7 + 1.3) * 43758.5453;
  return v - Math.floor(v);
};

// The view from the twelfth floor, painted once by day and once by night.
function view(night, garden = false) {
  if (garden) return backGarden(night);
  const canvas = document.createElement("canvas");
  canvas.width = 2048;
  canvas.height = 1024;
  const c = canvas.getContext("2d");
  const horizon = 520;
  const sky = c.createLinearGradient(0, 0, 0, horizon);
  for (const [t, color] of night
    ? [[0, "#050a1a"], [0.7, "#122244"], [1, "#2c3d63"]]
    : [[0, "#4f9bdc"], [0.65, "#a9d3ee"], [1, "#e9f1ee"]])
    sky.addColorStop(t, color);
  c.fillStyle = sky;
  c.fillRect(0, 0, 2048, horizon);
  if (!night)
    for (let i = 0; i < 26; i++) {
      const x = hash(i) * 2048,
        y = 120 + hash(i + 40) * 290,
        w = 90 + hash(i + 80) * 220;
      for (let k = 0; k < 7; k++) {
        c.fillStyle = "rgba(255,255,255," + (0.07 + hash(i * 9 + k) * 0.08) + ")";
        c.beginPath();
        c.ellipse(x + (k - 3) * w * 0.16, y + hash(i + k * 5) * 12, w * 0.3, 10 + hash(k + i) * 13, 0, 0, 7);
        c.fill();
      }
    }
  const sea = c.createLinearGradient(0, horizon, 0, 830);
  for (const [t, color] of night
    ? [[0, "#1a2c4d"], [1, "#081225"]]
    : [[0, "#7fb6cf"], [0.25, "#3f8bb0"], [1, "#1f6a8c"]])
    sea.addColorStop(t, color);
  c.fillStyle = sea;
  c.fillRect(0, horizon, 2048, 400);
  for (let i = 0; i < 900; i++) {
    const t = hash(i) ** 1.6,
      y = horizon + 4 + t * 300;
    c.fillStyle = night
      ? "rgba(150,180,230," + 0.1 * hash(i + 5) + ")"
      : "rgba(255,255,255," + 0.2 * hash(i + 5) + ")";
    c.fillRect(hash(i + 3) * 2048, y, 8 + t * 60, 1 + t * 2);
  }
  // The pier, with sailboats either side of it.
  c.fillStyle = night ? "#0d1420" : "#75604b";
  c.fillRect(1180, 640, 420, 9);
  for (let x = 1184; x < 1600; x += 26) c.fillRect(x, 648, 5, 34);
  for (const [x, y, s] of [[300, 590, 1], [620, 560, 0.6], [980, 610, 1.2], [1720, 575, 0.8], [1900, 625, 1.3]]) {
    c.fillStyle = night ? "#5d6c88" : "#ffffff";
    c.beginPath();
    c.moveTo(x, y - 62 * s);
    c.lineTo(x + 30 * s, y - 6 * s);
    c.lineTo(x, y - 6 * s);
    c.fill();
    c.fillStyle = night ? "#1b2436" : "#243c54";
    c.fillRect(x - 17 * s, y - 4 * s, 52 * s, 9 * s);
    if (night) {
      c.fillStyle = "#ffd68a";
      c.fillRect(x, y - 66 * s, 4, 4);
    }
  }
  // Promenade, then the roofs across the street.
  c.fillStyle = night ? "#1a1d27" : "#b7ab99";
  c.fillRect(0, 800, 2048, 224);
  for (let i = 0; i < 40; i++) {
    const x = i * 54 + hash(i) * 24,
      h = 46 + hash(i + 2) * 34;
    c.strokeStyle = night ? "#0c120f" : "#7a6247";
    c.lineWidth = 5;
    c.beginPath();
    c.moveTo(x, 822);
    c.lineTo(x + 5, 822 - h);
    c.stroke();
    c.strokeStyle = night ? "#142018" : "#47733c";
    for (let k = 0; k < 7; k++) {
      const bend = Math.cos(k * 0.9);
      c.beginPath();
      c.moveTo(x + 5, 822 - h);
      c.quadraticCurveTo(x + 5 + bend * 22, 806 - h, x + 5 + bend * 36, 826 - h + Math.abs(Math.sin(k)) * 16);
      c.stroke();
    }
    if (night && i % 2) {
      const glow = c.createRadialGradient(x, 812, 0, x, 812, 42);
      glow.addColorStop(0, "rgba(255,208,130,.9)");
      glow.addColorStop(1, "rgba(255,190,110,0)");
      c.fillStyle = glow;
      c.fillRect(x - 42, 770, 84, 84);
    }
  }
  const tones = night ? ["#171c28", "#1d2230", "#131824"] : ["#a89985", "#8a9299", "#b48368"];
  for (let i = 0; i < 15; i++) {
    const x = i * 146 - 30,
      edge = Math.abs(i - 7) / 7,
      top = 905 - edge ** 3 * 520 - hash(i + 7) * 34;
    c.fillStyle = tones[i % 3];
    c.fillRect(x, top, 138, 1024 - top);
    c.fillStyle = night ? "#0e121b" : "#5f666b";
    c.fillRect(x - 3, top - 7, 144, 11);
    c.fillRect(x + 30 + hash(i) * 40, top - 26, 30, 22);
    for (let y = top + 20; y < 1010; y += 30)
      for (let k = 0; k < 6; k++) {
        const lit = night && hash(i * 50 + k * 7 + y) > 0.5;
        c.fillStyle = lit ? ["#ffd58c", "#ffe9bd", "#f2b46a"][k % 3] : night ? "#0b0f18" : "#3d5362";
        c.fillRect(x + 10 + k * 21, y, 13, 18);
      }
  }
  const map = new T.CanvasTexture(canvas);
  map.colorSpace = T.SRGBColorSpace;
  map.anisotropy = 8;
  return map;
}

// `television` is the picture on the TV.
// Out of a house's back window: the lawn, a fence, the trees at the end and the
// roofs of the next street.
function backGarden(night) {
  const canvas = document.createElement("canvas");
  canvas.width = 2048;
  canvas.height = 1024;
  const c = canvas.getContext("2d");
  const horizon = 560;
  const sky = c.createLinearGradient(0, 0, 0, horizon);
  for (const [t, color] of night ? [[0, "#050a1a"], [0.7, "#142449"], [1, "#2c3d63"]] : [[0, "#5aa4df"], [0.7, "#b4d9ef"], [1, "#eef3ec"]]) sky.addColorStop(t, color);
  c.fillStyle = sky;
  c.fillRect(0, 0, 2048, horizon);
  if (!night)
    for (let i = 0; i < 18; i++) {
      c.fillStyle = "rgba(255,255,255," + (0.12 + hash(i) * 0.12) + ")";
      c.beginPath();
      c.ellipse(hash(i + 3) * 2048, 90 + hash(i + 9) * 260, 120 + hash(i) * 160, 18 + hash(i + 1) * 16, 0, 0, 7);
      c.fill();
    }
  // Roofs of the houses behind, with chimneys and lit windows at night.
  for (let i = 0; i < 9; i++) {
    const x = i * 240 - 60 + hash(i) * 40,
      top = 470 + hash(i + 4) * 40;
    c.fillStyle = night ? "#161b27" : ["#b46a4a", "#d8cdb4", "#9a4b36"][i % 3];
    c.fillRect(x, top + 50, 200, 150);
    c.fillStyle = night ? "#0d1119" : "#5b4a3e";
    c.beginPath();
    c.moveTo(x - 14, top + 54);
    c.lineTo(x + 40, top);
    c.lineTo(x + 160, top);
    c.lineTo(x + 214, top + 54);
    c.fill();
    c.fillRect(x + 150, top - 30, 18, 40);
    for (const k of [0, 1]) {
      c.fillStyle = night ? (hash(i * 3 + k) > 0.4 ? "#ffd58c" : "#0b0f18") : "#3d5362";
      c.fillRect(x + 30 + k * 100, top + 80, 40, 46);
    }
  }
  // Trees along the bottom of the garden.
  for (let i = 0; i < 16; i++) {
    const x = i * 140 + hash(i + 2) * 60,
      r = 70 + hash(i + 6) * 50;
    c.fillStyle = night ? "#0c160f" : ["#3f6a34", "#4d7a3c", "#37602f"][i % 3];
    c.beginPath();
    c.arc(x, 640 - r * 0.4, r, 0, 7);
    c.fill();
  }
  // The fence, then the lawn up to the window.
  c.fillStyle = night ? "#1a140e" : "#8a6a48";
  c.fillRect(0, 640, 2048, 90);
  c.fillStyle = night ? "#120e0a" : "#6f5236";
  for (let x = 0; x < 2048; x += 46) c.fillRect(x, 640, 4, 90);
  const lawn = c.createLinearGradient(0, 730, 0, 1024);
  lawn.addColorStop(0, night ? "#0d1a10" : "#5f8a3c");
  lawn.addColorStop(1, night ? "#09120b" : "#4c7631");
  c.fillStyle = lawn;
  c.fillRect(0, 730, 2048, 294);
  for (let i = 0; i < 1400; i++) {
    c.fillStyle = night ? "rgba(40,70,45,.25)" : "rgba(120,170,80," + 0.25 * hash(i) + ")";
    c.fillRect(hash(i + 1) * 2048, 730 + hash(i + 2) ** 0.7 * 294, 2, 6 + hash(i) * 10);
  }
  // A patio and a table at the near end.
  c.fillStyle = night ? "#1d1f24" : "#c8bca8";
  c.fillRect(0, 930, 2048, 94);
  c.fillStyle = night ? "#101216" : "#3a3f45";
  c.fillRect(820, 860, 260, 14);
  c.fillRect(840, 874, 10, 70);
  c.fillRect(1050, 874, 10, 70);
  const map = new T.CanvasTexture(canvas);
  map.colorSpace = T.SRGBColorSpace;
  map.anisotropy = 8;
  return map;
}

// `garden` puts the room in a house with a back garden instead of on the
// twelfth floor; `machines` knows which computer is on the desk.
export function apartment(television, { garden = false, machines = null } = {}) {
  const scene = new T.Scene(),
    avatar = pedestrian(scene);
  scene.background = new T.Color(0x1a1f27);
  const mat = (color, roughness = 0.85, metalness = 0) =>
    new T.MeshStandardMaterial({ color, roughness, metalness });
  const wall = mat(0xe6dfd2, 0.95),
    accent = mat(0x2f5a5c, 0.9),
    trim = mat(0xf3eee5, 0.8),
    walnut = mat(0x6b4630, 0.5),
    pale = mat(0xb99467, 0.55),
    charcoal = mat(0x2a2f35, 0.7),
    black = mat(0x14171b, 0.4),
    steel = mat(0xc3c9cd, 0.3, 0.8),
    brass = mat(0xc9a25a, 0.3, 0.85),
    linen = mat(0xefe9de, 0.95),
    sofaCloth = mat(0x6f7f86, 0.95),
    mustard = mat(0xd29a3a, 0.95),
    teal = mat(0x2f6d70, 0.95),
    rugA = mat(0xd8cfbf, 1),
    rugB = mat(0x3c5a63, 1),
    stone = mat(0xe9e6df, 0.25),
    cabinet = mat(0x32474b, 0.6),
    leaf = mat(0x47743c, 0.8),
    clay = mat(0xb7684a, 0.85),
    slat = mat(0x8a5f3f, 0.55);
  const cube = new T.BoxGeometry(),
    cyl = new T.CylinderGeometry(0.5, 0.5, 1, 28),
    ball = new T.SphereGeometry(0.5, 24, 18);
  const make = (m, x, y, z, w, h, d, geo = cube, shadow = true) => {
    const o = new T.Mesh(geo, m);
    o.position.set(x, y, z);
    o.scale.set(w, h, d);
    o.castShadow = shadow;
    o.receiveShadow = true;
    scene.add(o);
    return o;
  };
  // Cushions keep their rounded corners at any size.
  const soft = (m, x, y, z, w, h, d, r = 0.07) =>
    make(m, x, y, z, 1, 1, 1, new RoundedBoxGeometry(w, h, d, 4, Math.min(r, w / 2, h / 2, d / 2)));

  // Floor, ceiling and walls.
  const oak = [0xa98058, 0x9c744e, 0xb48b62, 0xa37a53].map((color) => mat(color, 0.45));
  for (let i = -16; i <= 16; i++)
    for (let k = -2; k <= 2; k++) {
      // Staggered boards, trimmed so none pokes out past the glass or the front wall.
      const mid = k * 2.4 + (i & 1) * 0.9,
        z0 = Math.max(back, mid - 1.197),
        z1 = Math.min(front, mid + 1.197);
      if (z1 > z0) make(oak[(i * 7 + k * 3 + 120) % 4], i * 0.31, -0.05, (z0 + z1) / 2, 0.306, 0.1, z1 - z0, cube, false);
    }
  make(mat(0xf4f0e8, 1), 0, 2.98, 0, 10.4, 0.1, 10.4, cube, false);
  make(wall, left - 0.1, 1.5, 0, 0.2, 3, 10, cube, false);
  make(accent, right + 0.1, 1.5, 0, 0.2, 3, 10, cube, false);
  make(wall, 0, 1.5, front + 0.2, 10.4, 3, 0.2, cube, false);
  for (const x of [left + 0.02, right - 0.02]) make(trim, x, 0.06, 0, 0.03, 0.12, 9.8, cube, false);
  make(trim, 0, 0.06, front + 0.09, 10, 0.12, 0.03, cube, false);
  // Front door, with the number on it.
  make(trim, 0, 1.12, front + 0.09, 1.28, 2.26, 0.05);
  make(walnut, 0, 1.08, front + 0.06, 1.06, 2.14, 0.07);
  make(brass, 0.4, 1.02, front - 0.01, 0.16, 0.03, 0.05);
  const plate = document.createElement("canvas");
  plate.width = 128;
  plate.height = 64;
  const p = plate.getContext("2d");
  p.fillStyle = "#c9a25a";
  p.fillRect(0, 0, 128, 64);
  p.fillStyle = "#2b2116";
  p.font = "bold 44px Georgia";
  p.textAlign = "center";
  p.fillText(garden ? "1" : "12B", 64, 48);
  const plateMap = new T.CanvasTexture(plate);
  plateMap.colorSpace = T.SRGBColorSpace;
  const number = make(
    new T.MeshStandardMaterial({ map: plateMap, metalness: 0.4, roughness: 0.4 }),
    0, 1.72, front + 0.018, 0.17, 0.085, 0.01,
  );
  number.rotation.y = Math.PI;
  soft(charcoal, 0, 0.015, front - 0.55, 1.2, 0.03, 0.7, 0.014);

  // Floor-to-ceiling windows over the sea.
  const sunny = new T.MeshBasicMaterial({ map: view(false, garden) }),
    starry = new T.MeshBasicMaterial({ map: view(true, garden), transparent: true });
  const panorama = new T.PlaneGeometry(34, 17);
  for (const [m, z] of [[sunny, -17], [starry, -16.9]]) {
    const o = new T.Mesh(panorama, m);
    o.position.set(0, 1.5, z);
    scene.add(o);
  }
  for (const x of [-5, -3.35, -1.7, -0.05, 1.6, 3.3, 5]) make(charcoal, x, 1.5, back, 0.07, 3, 0.09);
  for (const y of [0.05, 2.9]) make(charcoal, 0, y, back, 10, 0.1, 0.1);
  make(
    new T.MeshPhysicalMaterial({ color: 0xbfd8e2, transparent: true, opacity: 0.08, roughness: 0.2, clearcoat: 0.35, clearcoatRoughness: 0.3 }),
    0, 1.5, back, 10, 2.9, 0.02, cube, false,
  );
  // Curtains gathered at the sides.
  for (const s of [-1, 1])
    for (let i = 0; i < 6; i++)
      make(linen, s * (4.88 - i * 0.085), 1.46, back + 0.17 + (i % 2) * 0.045, 0.1, 2.8, 0.09, cyl);

  // Living corner: television, low table, sofa.
  make(walnut, -4.72, 0.26, -2.3, 0.46, 0.36, 2.5);
  make(black, -4.72, 0.06, -2.3, 0.36, 0.06, 2.3);
  make(black, -4.86, 1.25, -2.3, 0.05, 1.02, 1.78);
  const screen = new T.Mesh(new T.PlaneGeometry(1.72, 0.96), new T.MeshBasicMaterial({ map: television }));
  screen.position.set(-4.83, 1.25, -2.3);
  screen.rotation.y = Math.PI / 2;
  scene.add(screen);
  const tvGlow = new T.PointLight(0x8fb8ff, 0, 5, 1.6);
  tvGlow.position.set(-4.2, 1.2, -2.3);
  scene.add(tvGlow);
  make(rugA, -2.7, 0.008, -2.3, 3.5, 0.016, 3.1, cube, false);
  for (let i = -3; i <= 3; i++)
    make(rugB, -2.7, 0.011, -2.3 + i * 0.42, 3.3, 0.016, i % 2 ? 0.05 : 0.11, cube, false);
  soft(pale, -2.95, 0.38, -2.3, 0.72, 0.05, 1.3, 0.02);
  for (const x of [-0.28, 0.28])
    for (const z of [-0.54, 0.54]) make(black, -2.95 + x, 0.18, -2.3 + z, 0.035, 0.36, 0.035, cyl);
  make(teal, -2.98, 0.42, -2.6, 0.24, 0.03, 0.32).rotation.y = 0.2;
  make(linen, -2.97, 0.447, -2.6, 0.22, 0.025, 0.29).rotation.y = -0.1;
  make(clay, -2.9, 0.46, -2, 0.11, 0.11, 0.11, cyl);
  soft(sofaCloth, -1.2, 0.27, -2.3, 0.95, 0.3, 2.3, 0.08);
  soft(sofaCloth, -0.86, 0.6, -2.3, 0.26, 0.62, 2.3, 0.1);
  for (const z of [-1.05, 1.05]) soft(sofaCloth, -1.22, 0.46, -2.3 + z, 0.95, 0.42, 0.22, 0.09);
  for (const z of [-0.48, 0.48]) {
    soft(sofaCloth, -1.28, 0.48, -2.3 + z, 0.78, 0.17, 0.92, 0.07);
    soft(sofaCloth, -1.04, 0.74, -2.3 + z, 0.18, 0.42, 0.88, 0.08);
  }
  soft(mustard, -1.14, 0.72, -3.06, 0.15, 0.38, 0.38, 0.07).rotation.z = -0.25;
  soft(teal, -1.14, 0.72, -1.5, 0.15, 0.38, 0.38, 0.07).rotation.z = -0.25;

  // Kitchen along the left wall, with an island.
  make(cabinet, -4.68, 0.45, 2.45, 0.62, 0.9, 3.2);
  make(stone, -4.67, 0.92, 2.45, 0.68, 0.045, 3.26);
  make(cabinet, -4.82, 2.05, 2.1, 0.34, 0.78, 2.5);
  make(trim, -4.985, 1.3, 2.45, 0.02, 0.72, 3.2, cube, false);
  for (let i = -3; i <= 3; i++) {
    make(black, -4.365, 0.46, 2.45 + i * 0.455 + 0.2275, 0.012, 0.8, 0.008, cube, false);
    if (i < 3) make(brass, -4.35, 0.76, 2.45 + i * 0.455 + 0.455, 0.018, 0.018, 0.16);
  }
  for (let i = -1; i <= 1; i++) make(black, -4.645, 2.05, 2.1 + i * 0.62, 0.012, 0.76, 0.008, cube, false);
  make(new T.MeshBasicMaterial({ color: new T.Color(2.2, 1.8, 1.2) }), -4.78, 1.65, 2.1, 0.03, 0.015, 2.4, cube, false);
  make(black, -4.67, 0.947, 1.6, 0.5, 0.01, 0.62);
  for (const [x, z] of [[-0.12, -0.15], [0.12, -0.15], [-0.12, 0.16], [0.12, 0.16]])
    make(charcoal, -4.67 + x, 0.954, 1.6 + z, 0.17, 0.006, 0.17, cyl);
  make(steel, -4.67, 0.93, 2.75, 0.42, 0.035, 0.56);
  make(black, -4.67, 0.95, 2.75, 0.35, 0.004, 0.48);
  make(steel, -4.9, 1.08, 2.75, 0.026, 0.3, 0.026, cyl);
  make(steel, -4.81, 1.22, 2.75, 0.2, 0.024, 0.024);
  make(clay, -4.72, 1.04, 3.45, 0.15, 0.2, 0.15, cyl);
  for (let i = 0; i < 5; i++)
    make(pale, -4.72 + (i - 2) * 0.022, 1.2, 3.42 + ((i * 7) % 5) * 0.014, 0.012, 0.24, 0.012, cyl).rotation.z = (i - 2) * 0.11;
  make(steel, -4.62, 0.95, 4.45, 0.72, 1.9, 0.76);
  make(black, -4.255, 1.16, 4.45, 0.008, 0.012, 0.74, cube, false);
  for (const y of [0.72, 1.5]) make(black, -4.23, y, 4.16, 0.03, 0.42, 0.025);
  make(cabinet, -2.35, 0.45, 2.5, 0.62, 0.9, 1.7);
  make(stone, -2.35, 0.92, 2.5, 0.82, 0.05, 1.9);
  for (const z of [1.95, 2.5, 3.05]) {
    make(walnut, -1.75, 0.66, z, 0.34, 0.045, 0.34, cyl);
    make(black, -1.75, 0.33, z, 0.04, 0.66, 0.04, cyl);
    make(black, -1.75, 0.012, z, 0.32, 0.024, 0.32, cyl);
  }
  make(linen, -2.35, 0.98, 2.2, 0.34, 0.07, 0.34, ball);
  for (const [i, m] of [mustard, clay, leaf, mustard].entries())
    make(m, -2.35 + Math.cos(i * 1.6) * 0.07, 1.02, 2.2 + Math.sin(i * 1.6) * 0.07, 0.085, 0.085, 0.085, ball);
  const bulbs = new T.MeshBasicMaterial({ color: new T.Color(3.2, 2.5, 1.5) });
  const cone = brass.clone();
  cone.side = T.DoubleSide;
  for (const z of [2, 3]) {
    make(black, -2.35, 2.5, z, 0.012, 0.9, 0.012, cyl, false);
    make(cone, -2.35, 2.02, z, 1, 1, 1, new T.CylinderGeometry(0.05, 0.16, 0.17, 24, 1, true), false);
    make(bulbs, -2.35, 1.96, z, 0.09, 0.09, 0.09, ball, false);
  }

  // Bedroom behind the slats.
  make(walnut, 3.8, 0.18, -3.15, 2.3, 0.22, 1.85);
  make(walnut, 4.94, 0.72, -3.15, 0.1, 1.15, 2.1);
  soft(linen, 3.8, 0.42, -3.15, 2.12, 0.28, 1.74, 0.09);
  soft(teal, 3.42, 0.5, -3.15, 1.42, 0.2, 1.84, 0.08);
  soft(linen, 4.1, 0.6, -3.15, 0.2, 0.05, 1.8, 0.02);
  for (const z of [-3.58, -2.72]) soft(linen, 4.6, 0.63, z, 0.42, 0.16, 0.68, 0.075);
  make(walnut, 4.7, 0.26, -1.86, 0.44, 0.48, 0.4);
  make(brass, 4.7, 0.6, -1.86, 0.03, 0.22, 0.03, cyl);
  const shadeCloth = new T.MeshBasicMaterial({ color: new T.Color(1.9, 1.45, 0.95) });
  make(shadeCloth, 4.7, 0.78, -1.86, 1, 1, 1, new T.CylinderGeometry(0.09, 0.14, 0.18, 24), false);
  for (let i = 0; i < 17; i++) make(slat, 2.35 + i * 0.165, 1.5, -1.5, 0.045, 2.94, 0.09);
  // Wardrobe, one side open on the jackets.
  make(walnut, 4.68, 1.15, 0.95, 0.6, 2.3, 1);
  make(black, 4.375, 1.15, 0.95, 0.01, 2.2, 0.008, cube, false);
  for (const z of [0.88, 1.02]) make(brass, 4.365, 1.1, z, 0.02, 0.2, 0.02);
  make(walnut, 4.96, 1.15, 2, 0.06, 2.3, 1.1);
  for (const y of [0.03, 2.28]) make(walnut, 4.68, y, 2, 0.6, 0.06, 1.1);
  make(walnut, 4.68, 1.15, 2.54, 0.6, 2.3, 0.04);
  make(steel, 4.7, 1.98, 2, 0.02, 0.02, 1.05);
  const hanging = jackets.map(([, color], i) => {
    const o = soft(mat(color, 0.9), 4.7, 1.5, 1.6 + i * 0.155, 0.44, 0.78, 0.09, 0.04);
    make(steel, 4.7, 1.93, 1.6 + i * 0.155, 0.012, 0.09, 0.012, cyl, false);
    return o;
  });
  for (let i = 0; i < 3; i++) make(i % 2 ? linen : charcoal, 4.68, 0.12, 1.65 + i * 0.35, 0.28, 0.1, 0.11);
  // Reading corner and plants.
  soft(mustard, 4.45, 0.3, 3.95, 0.8, 0.3, 0.8, 0.1);
  soft(mustard, 4.78, 0.66, 3.95, 0.2, 0.62, 0.8, 0.09);
  for (const z of [-0.38, 0.38]) soft(mustard, 4.45, 0.5, 3.95 + z, 0.72, 0.2, 0.14, 0.06);
  make(black, 3.75, 0.015, 4.45, 0.3, 0.03, 0.3, cyl);
  make(black, 3.75, 0.85, 4.45, 0.025, 1.7, 0.025, cyl);
  make(shadeCloth, 3.75, 1.72, 4.45, 1, 1, 1, new T.CylinderGeometry(0.14, 0.22, 0.26, 24), false);
  function plant(x, z, size) {
    make(clay, x, 0.2 * size, z, 1, 1, 1, new T.CylinderGeometry(0.2 * size, 0.15 * size, 0.4 * size, 24));
    for (let i = 0; i < 11; i++) {
      const a = i * 2.4;
      const blade = make(
        leaf,
        x + Math.cos(a) * 0.14 * size, (0.75 + (i % 4) * 0.13) * size, z + Math.sin(a) * 0.14 * size,
        0.13 * size, 0.8 * size, 0.025 * size, ball,
      );
      blade.rotation.set(Math.sin(a) * 0.5, -a, -Math.cos(a) * 0.5);
    }
  }
  plant(-0.3, -4.35, 0.85);
  // The desk under the window, with whatever computer you bought on it.
  make(walnut, 0.85, 0.74, -4.38, 1.64, 0.05, 0.78);
  for (const x of [0.1, 1.6]) for (const z of [-4.7, -4.06]) make(black, x, 0.36, z, 0.04, 0.72, 0.04, cyl);
  make(walnut, 0.85, 0.62, -4.68, 1.5, 0.22, 0.1);
  // The chair, tucked in under the desk.
  make(black, 0.85, 0.47, -4.0, 0.5, 0.07, 0.48);
  make(black, 0.85, 0.86, -3.74, 0.48, 0.7, 0.06);
  make(steel, 0.85, 0.23, -3.98, 0.05, 0.42, 0.05, cyl);
  for (let k = 0; k < 5; k++) make(black, 0.85 + Math.cos(k * 1.26) * 0.24, 0.03, -3.98 + Math.sin(k * 1.26) * 0.24, 0.06, 0.05, 0.06, ball);
  const deskLamp = new T.PointLight(0xfff0d8, 0, 3, 1.6);
  deskLamp.position.set(0.85, 1.4, -4);
  scene.add(deskLamp);
  const devices = new Map();
  function showDevice() {
    const now = machines?.current;
    for (const [id, g] of devices) g.visible = id === now?.id;
    if (!now || devices.has(now.id)) return;
    const g = deviceMesh(now);
    g.position.set(0.85, 0.765, -4.42);
    g.children.filter((c) => c.userData.floor).forEach((c) => c.position.set(1.0, -0.765, 0.05));
    scene.add(g);
    devices.set(now.id, g);
  }
  showDevice();
  plant(-4.6, -4.3, 0.9);
  // Two prints on the teal wall.
  for (const [z, color, w] of [[-0.3, 0xd2612a, 0.7], [3.1, 0x2c6d8c, 0.6]]) {
    make(black, right - 0.02, 1.72, z, 0.03, w * 0.75, w);
    make(linen, right - 0.037, 1.72, z, 0.01, w * 0.68, w * 0.93, cube, false);
    make(mat(color), right - 0.044, 1.66, z, 0.008, w * 0.22, w * 0.62, cube, false);
    make(mat(0xe8b45c), right - 0.044, 1.84, z + w * 0.18, 0.008, w * 0.14, w * 0.14, ball, false);
  }

  const ambient = new T.HemisphereLight(0xffffff, 0x8d7b67, 1);
  scene.add(ambient);
  const sunlight = new T.DirectionalLight(0xfff2dc, 2);
  sunlight.position.set(-3, 5.2, -11);
  sunlight.target.position.set(0.5, 0, 0.5);
  sunlight.castShadow = true;
  sunlight.shadow.mapSize.set(1024, 1024);
  Object.assign(sunlight.shadow.camera, { left: -7, right: 7, top: 7, bottom: -7, near: 1, far: 24 });
  sunlight.shadow.bias = -0.0008;
  sunlight.shadow.normalBias = 0.03;
  scene.add(sunlight, sunlight.target);
  const warm = [
    [-2.35, 1.8, 2.5, 8],
    [4.5, 1, -1.9, 4],
    [3.7, 1.75, 4.2, 5],
    [-1.2, 2.5, -1, 8],
    [1.6, 2.5, 1.4, 8],
  ].map(([x, y, z, power]) => {
    const lamp = new T.PointLight(0xffcf94, power, 8, 1.6);
    lamp.position.set(x, y, z);
    scene.add(lamp);
    return { lamp, power };
  });

  let watching = false;
  const near = (w, x, z, r) => Math.hypot(w.x - x, w.z - z) < r;
  return {
    scene,
    reflections: 0.35,
    // Where the player lies down: feet here, head towards the pillow.
    bed: { x: 2.95, y: 0.71, z: -2.72, yaw: Math.PI / 2 },
    allowed: (x, z) =>
      x > left + 0.35 &&
      x < right - 0.35 &&
      z > back + 0.45 &&
      z < front - 0.2 &&
      !solid.some(([a, b, w, d]) => Math.abs(x - a) < w + 0.22 && Math.abs(z - b) < d + 0.22),
    spot(w) {
      if (w.z < -2.6 && w.x > -0.2 && w.x < 1.9) {
        const pc = machines?.current;
        return { id: "computer", hint: pc ? "Use your " + pc.name : "Your desk · Buy a computer on Eden Walk" };
      }
      if (near(w, 3, -3.1, 2.1) && w.z < -1.5) return { id: "bed", hint: "Sleep until morning" };
      if (near(w, 4.1, 1.5, 1.5)) return { id: "wardrobe", hint: "Change jacket" };
      if (w.x < -1.6 && near(w, -3.4, -2.3, 2.6)) return { id: "tv", hint: watching ? "Turn the TV off" : "Watch TV" };
      return w.z > 2.7 && Math.abs(w.x) < 2 ? { id: "door", hint: "Go outside" } : null;
    },
    enter(shop) {
      showDevice();
      if (!garden) return;
      // The number of whichever house this is, on the door.
      const number = (shop?.label ?? "1").split(" ")[0];
      p.fillStyle = "#c9a25a";
      p.fillRect(0, 0, 128, 64);
      p.fillStyle = "#2b2116";
      p.fillText(number, 64, 48);
      plateMap.needsUpdate = true;
    },
    showDevice,
    tv() {
      return (watching = !watching);
    },
    // `day` runs from 0 at night to 1, `warmth` peaks at sunrise and sunset.
    draw(w, cam, third, time, pitch, look, { day, warmth, jacket }) {
      starry.opacity = 1 - day;
      sunny.color.setRGB(1.05 + warmth * 0.35, 1.05 - warmth * 0.12, 1.05 - warmth * 0.42);
      starry.color.setScalar(1.15);
      sunlight.intensity = day * 2.6;
      sunlight.color.setRGB(1, 0.95 - warmth * 0.28, 0.88 - warmth * 0.5);
      ambient.intensity = 0.4 + day * 0.95;
      for (const { lamp, power } of warm) lamp.intensity = power * (1 - day * 0.75);
      deskLamp.intensity = machines?.current ? 1.4 : 0;
      screen.visible = watching;
      tvGlow.intensity = watching ? 2.2 + Math.sin(time * 5) * 0.5 : 0;
      hanging.forEach((o, i) => (o.visible = i !== jacket));
      const asleep = w.pose === "asleep";
      avatar(w, third || asleep, time);
      if (asleep) {
        cam.position.set(1.75, 2.2, -1.75);
        cam.lookAt(3.7, 0.4, -3.1);
        cam.fov = 58;
        cam.updateProjectionMatrix();
      } else roomCamera(cam, w, third, pitch, look, [left + 0.2, right - 0.2, back + 0.25, front - 0.1], tall);
    },
  };
}
