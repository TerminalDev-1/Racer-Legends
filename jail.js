import * as T from "three";
import { RoundedBoxGeometry } from "three/addons/geometries/RoundedBoxGeometry.js";
import { pedestrian } from "./pedestrian.js";
import { roomCamera } from "./interior.js";

const WIDTH = 2.9,
  BACK = -1.9,
  BARS = 1.75; // the corridor starts here

// The cell: a bunk, a steel sink and toilet, a barred window and a guard who
// walks past. The tally on the wall counts the nights already served.
export function jail() {
  const scene = new T.Scene();
  scene.background = new T.Color(0x06080a);
  const mat = (color, roughness = 0.85, metalness = 0) =>
    new T.MeshStandardMaterial({ color, roughness, metalness });
  const block = [mat(0x8b928c, 0.95), mat(0x848b86, 0.95), mat(0x929890, 0.95)],
    mortar = mat(0x5d635f, 1),
    green = mat(0x50665b, 0.8),
    floor = mat(0x5a5c59, 0.65),
    steel = mat(0xb4bbc0, 0.32, 0.85),
    paint = mat(0x3d464a, 0.5, 0.5),
    dark = mat(0x15191b, 0.6),
    mattress = mat(0x47607c, 0.95),
    blanket = mat(0x6d6f66, 1),
    sheet = mat(0xd9d6cb, 0.95);
  const cube = new T.BoxGeometry(),
    cyl = new T.CylinderGeometry(0.5, 0.5, 1, 20);
  const make = (m, x, y, z, w, h, d, geo = cube) => {
    const o = new T.Mesh(geo, m);
    o.position.set(x, y, z);
    o.scale.set(w, h, d);
    o.castShadow = o.receiveShadow = true;
    scene.add(o);
    return o;
  };
  const soft = (m, x, y, z, w, h, d, r) =>
    make(m, x, y, z, 1, 1, 1, new RoundedBoxGeometry(w, h, d, 4, r));
  const side = WIDTH / 2;
  make(floor, 0, -0.05, 1.5, 9, 0.1, 7.2);
  make(mat(0x73777a, 0.95), 0, 2.75, 1.5, 9, 0.1, 7.2);
  // Painted block walls laid in courses, one draw call per colour.
  const bricks = new Map();
  function wall(along, fixed, from, to, hole) {
    const size = 0.48,
      row = 0.225;
    for (let r = 0; r < 12; r++)
      for (let u = from - (r % 2 ? size / 2 : 0), i = 0; u < to; u += size, i++) {
        const y = r * row + row / 2,
          m = y < 1.15 ? green : block[(i * 7 + r * 5) % 3];
        if (!bricks.has(m)) bricks.set(m, []);
        // Blocks next to the window are cut to size.
        const open = hole && y > hole.bottom && y < hole.top;
        for (const [left, right] of open ? [[from, -hole.side], [hole.side, to]] : [[from, to]]) {
          const a = Math.max(left, u),
            b = Math.min(right, u + size);
          if (b - a < 0.02) continue;
          const mid = (a + b) / 2,
            length = b - a - 0.012;
          bricks.get(m).push(
            along === "x" ? [mid, y, fixed, length, row - 0.012, 0.16] : [fixed, y, mid, 0.16, row - 0.012, length],
          );
        }
      }
  }
  wall("x", BACK - 0.08, -side - 0.1, side + 0.1, { side: 0.5, bottom: 1.74, top: 2.3 });
  for (const s of [-1, 1]) wall("z", s * (side + 0.08), BACK, BARS - 0.05);
  const at = new T.Object3D();
  for (const [m, items] of bricks) {
    const mesh = new T.InstancedMesh(cube, m, items.length);
    items.forEach(([x, y, z, w, h, d], i) => {
      at.position.set(x, y, z);
      at.scale.set(w, h, d);
      at.updateMatrix();
      mesh.setMatrixAt(i, at.matrix);
    });
    mesh.castShadow = mesh.receiveShadow = true;
    scene.add(mesh);
  }
  for (const [x, y, w, h] of [[-1.02, 1.35, 1.1, 2.7], [1.02, 1.35, 1.1, 2.7], [0, 0.87, 1, 1.74], [0, 2.52, 1, 0.42]])
    make(mortar, x, y, BACK - 0.08, w, h, 0.14);
  for (const s of [-1, 1]) {
    make(mortar, s * (side + 0.08), 1.35, (BACK + BARS) / 2, 0.14, 2.7, BARS - BACK);
    make(dark, s * (side - 0.004), 1.125, (BACK + BARS) / 2, 0.01, 0.03, BARS - BACK);
  }
  make(dark, 0, 1.125, BACK + 0.004, WIDTH, 0.03, 0.01);
  // The window: sky outside, five bars across.
  const sky = new T.MeshBasicMaterial({ color: 0xbfe0f5 });
  make(sky, 0, 2.02, BACK - 0.5, 1.9, 1.2, 0.02).castShadow = false;
  for (let i = -2; i <= 2; i++) make(paint, i * 0.19, 2.02, BACK - 0.06, 0.028, 0.62, 0.028, cyl);
  make(paint, 0, 1.8, BACK - 0.03, 1.1, 0.045, 0.2);
  make(paint, 0, 2.25, BACK - 0.05, 1.06, 0.045, 0.16);
  for (const s of [-1, 1]) make(paint, s * 0.5, 2.025, BACK - 0.05, 0.045, 0.48, 0.16);

  // Bunk along the left wall, with the pillow at the back.
  make(paint, -side + 0.42, 0.42, -0.75, 0.84, 0.05, 2.1);
  for (const z of [-1.72, 0.22]) make(paint, -side + 0.8, 0.21, z, 0.05, 0.42, 0.05);
  soft(mattress, -side + 0.42, 0.51, -0.75, 0.78, 0.14, 2, 0.05);
  soft(sheet, -side + 0.42, 0.61, -1.5, 0.5, 0.12, 0.34, 0.055);
  soft(blanket, -side + 0.42, 0.6, 0.02, 0.8, 0.06, 0.42, 0.025);
  // Steel toilet with a sink on top, in the far corner.
  make(steel, side - 0.3, 0.52, BACK + 0.24, 0.5, 1.04, 0.42);
  make(steel, side - 0.3, 0.36, BACK + 0.62, 0.36, 0.1, 0.5, cyl);
  make(steel, side - 0.3, 0.18, BACK + 0.58, 0.26, 0.36, 0.34, cyl);
  make(dark, side - 0.3, 0.413, BACK + 0.64, 0.26, 0.006, 0.36, cyl);
  make(dark, side - 0.3, 1.042, BACK + 0.26, 0.3, 0.006, 0.24, cyl);
  make(steel, side - 0.3, 1.12, BACK + 0.1, 0.03, 0.16, 0.03, cyl);
  make(steel, side - 0.3, 1.2, BACK + 0.15, 0.028, 0.028, 0.12);
  make(mat(0xa9bcc4, 0.12, 0.95), side - 0.3, 1.62, BACK + 0.012, 0.36, 0.46, 0.012);
  // A shelf with two books and a cup.
  make(paint, side - 0.12, 1.42, 0.1, 0.22, 0.03, 0.6);
  make(mat(0x8a2f2a), side - 0.12, 1.54, -0.06, 0.15, 0.21, 0.035);
  make(mat(0x2d4d7a), side - 0.12, 1.53, -0.015, 0.14, 0.19, 0.03);
  make(sheet, side - 0.12, 1.485, 0.22, 0.075, 0.1, 0.075, cyl);

  // Bars, a sliding door with a lock box, and the corridor beyond.
  const bar = new T.CylinderGeometry(0.016, 0.016, 2.7, 12);
  for (let x = -side + 0.06; x < side; x += 0.118) make(paint, x, 1.35, BARS, 1, 1, 1, bar);
  for (const y of [0.04, 1.12, 2.1, 2.66]) make(paint, 0, y, BARS, WIDTH, 0.055, 0.035);
  make(paint, 0.95, 1.12, BARS + 0.02, 0.26, 0.24, 0.07);
  make(steel, 0.95, 1.12, BARS - 0.025, 0.05, 0.07, 0.02);
  for (const x of [0.16, 1.32]) make(paint, x, 1.35, BARS + 0.025, 0.05, 2.7, 0.04);
  make(green, 0, 0.6, 4.6, 9, 1.2, 0.1);
  make(block[0], 0, 1.95, 4.6, 9, 1.5, 0.1);
  make(dark, 0, 1.2, 4.54, 9, 0.03, 0.02);
  const label = document.createElement("canvas");
  label.width = 512;
  label.height = 128;
  const c = label.getContext("2d");
  c.fillStyle = "#e9e6db";
  c.fillRect(0, 0, 512, 128);
  c.fillStyle = "#1c2a24";
  c.font = "900 58px Arial";
  c.textAlign = "center";
  c.fillText("CELL BLOCK A", 256, 84);
  const labelMap = new T.CanvasTexture(label);
  labelMap.colorSpace = T.SRGBColorSpace;
  const sign = new T.Mesh(
    new T.PlaneGeometry(1.4, 0.35),
    new T.MeshStandardMaterial({ map: labelMap, roughness: 0.8 }),
  );
  sign.position.set(-0.4, 1.95, 4.54);
  sign.rotation.y = Math.PI;
  scene.add(sign);
  // The cell across the corridor, dark and empty.
  make(dark, 2.6, 1.15, 4.52, 1.7, 2.3, 0.02);
  for (let i = 0; i < 12; i++) make(paint, 1.85 + i * 0.136, 1.15, 4.49, 0.026, 2.3, 0.026, cyl);

  // Nights served, scratched into the wall above the bunk.
  const marks = document.createElement("canvas");
  marks.width = 512;
  marks.height = 256;
  const pen = marks.getContext("2d");
  const tallyMap = new T.CanvasTexture(marks);
  tallyMap.colorSpace = T.SRGBColorSpace;
  const tally = new T.Mesh(
    new T.PlaneGeometry(0.9, 0.45),
    new T.MeshStandardMaterial({ map: tallyMap, transparent: true, roughness: 1 }),
  );
  tally.position.set(-side + 0.012, 1.55, -0.6);
  tally.rotation.y = Math.PI / 2;
  scene.add(tally);
  let drawn = -1;
  function count(nights) {
    if (nights === drawn) return;
    drawn = nights;
    pen.clearRect(0, 0, 512, 256);
    pen.strokeStyle = "#f1eee2";
    pen.lineCap = "round";
    pen.lineWidth = 8;
    for (let i = 0; i < nights; i++) {
      const k = i % 5,
        x = 40 + Math.floor(i / 5) * 190;
      pen.beginPath();
      if (k < 4) {
        pen.moveTo(x + k * 32 + (i % 2) * 4, 60);
        pen.lineTo(x + k * 32 - 3, 188);
      } else {
        pen.moveTo(x - 20, 160);
        pen.lineTo(x + 122, 84);
      }
      pen.stroke();
    }
    tallyMap.needsUpdate = true;
  }

  const ambient = new T.HemisphereLight(0xc9d8dd, 0x4a4a42, 0.9);
  scene.add(ambient);
  // A lamp in the cell and two tubes over the corridor.
  make(new T.MeshBasicMaterial({ color: new T.Color(2.6, 2.4, 1.9) }), 0, 2.68, 0.1, 0.7, 0.03, 0.14).castShadow = false;
  const lamp = new T.PointLight(0xfff0d2, 4, 6, 1.5);
  lamp.position.set(0, 2.45, 0.1);
  scene.add(lamp);
  const tubes = new T.MeshBasicMaterial({ color: new T.Color(2.2, 2.5, 2.6) });
  for (const x of [-2, 2]) {
    make(tubes, x, 2.68, 3.2, 1.3, 0.03, 0.12).castShadow = false;
    const tube = new T.PointLight(0xdff0ff, 5, 6.5, 1.5);
    tube.position.set(x, 2.5, 3.2);
    scene.add(tube);
  }
  // Daylight through the bars, crossing the floor over the day.
  const beam = new T.SpotLight(0xfff0d0, 0, 9, 0.5, 0.35, 1);
  beam.castShadow = true;
  beam.shadow.mapSize.set(1024, 1024);
  beam.shadow.camera.near = 0.3;
  beam.shadow.bias = -0.002;
  scene.add(beam, beam.target);

  const avatar = pedestrian(scene, "inmate"),
    officer = pedestrian(scene, "police");
  const guard = { x: -4, z: 3.2, yaw: -Math.PI / 2, steps: 0, progress: 0, remaining: Infinity, offset: 0, bob: 0 };
  let last = 0,
    direction = 1,
    pause = 0,
    looked = false;
  // The guard walks the corridor end to end and stops once per lap to look in.
  function patrol(dt) {
    if (pause > 0) {
      pause -= dt;
      guard.remaining = 0;
      guard.yaw += -guard.yaw * Math.min(1, dt * 5);
      return;
    }
    guard.remaining = Infinity;
    guard.yaw += ((-direction * Math.PI) / 2 - guard.yaw) * Math.min(1, dt * 5);
    guard.x += direction * dt * 1.05;
    guard.progress += (dt * 1.05) / 0.74;
    while (guard.progress >= 1) {
      guard.progress--;
      guard.steps++;
    }
    if (!looked && direction > 0 && guard.x > -0.1) {
      looked = true;
      pause = 3.2;
    }
    if (Math.abs(guard.x) > 3.9 && Math.sign(guard.x) === direction) {
      direction = -direction;
      if (direction > 0) looked = false;
    }
  }
  return {
    scene,
    reflections: 0.15,
    start: { x: 0.45, z: 0.9, yaw: 0.35 },
    // Where the player lies down: feet here, head towards the pillow.
    bed: { x: -side + 0.42, y: 0.66, z: 0.2, yaw: Math.PI },
    allowed: (x, z) =>
      Math.abs(x) < side - 0.26 &&
      z > BACK + 0.3 &&
      z < BARS - 0.25 &&
      !(x < -side + 1.06 && z < 0.5) &&
      !(x > side - 0.78 && z < BACK + 1.1),
    spot: (w) => (w.x < 0.35 && w.z < 1.2 ? { id: "bunk", hint: "Sleep until morning" } : null),
    get guard() {
      return guard;
    },
    draw(w, cam, third, time, pitch, look, { hour, served }) {
      const dt = Math.min(0.05, Math.max(0, time - last));
      last = time;
      count(served);
      patrol(dt);
      officer(guard, true, time);
      const arc = ((hour - 6) / 12) * Math.PI,
        sun = Math.max(0, Math.sin(arc)),
        glow = Math.min(1, sun * 2.2);
      sky.color.setRGB(0.02 + glow * 1.1, 0.04 + glow * 1.25, 0.1 + glow * 1.45);
      beam.intensity = glow * 46;
      beam.position.set(-Math.cos(arc) * 1.1, 3.1, BACK - 1.9);
      beam.target.position.set(Math.cos(arc) * 0.9, 0, 0.7);
      beam.color.setRGB(1, 0.72 + 0.23 * sun, 0.42 + 0.45 * sun);
      lamp.intensity = 2.2 + (1 - glow) * 2.2;
      ambient.intensity = 0.55 + glow * 0.5;
      const asleep = w.pose === "asleep";
      avatar(w, third || asleep, time);
      if (asleep) {
        cam.position.set(1.05, 1.95, 1.2);
        cam.lookAt(-0.75, 0.5, -0.7);
        cam.fov = 60;
      } else if (third) {
        // High in the corner, above the bars.
        cam.position.set(1.15, 2.35, 1.5);
        cam.lookAt(-0.35, 0.75, -0.75);
        cam.fov = 74;
      } else return roomCamera(cam, w, false, pitch, look, [-side, side, BACK, BARS]);
      cam.updateProjectionMatrix();
    },
  };
}
