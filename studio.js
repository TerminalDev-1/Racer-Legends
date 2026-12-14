import * as T from "three";
import { pedestrian } from "./pedestrian.js";
import { roomCamera } from "./interior.js";
import { world } from "./world.js";

// Studio 1 of Racer Legends News: the desk at -z, cameras and crew in the
// middle, the control room behind glass on the left, the weather wall on the
// right. `wall` is the canvas behind the anchors, `air` what is being sent.
export function studio({ wall, air, program: now }) {
  const scene = new T.Scene();
  scene.background = new T.Color(0x05070b);
  scene.fog = new T.Fog(0x05070b, 12, 30);
  const mat = (color, roughness = 0.6, extra) => new T.MeshStandardMaterial({ color, roughness, ...extra });
  const floor = mat(0x10151c, 0.16, { metalness: 0.35 }),
    dark = mat(0x151a21, 0.85),
    black = mat(0x0b0d10, 0.5),
    steel = mat(0x8d979e, 0.35, { metalness: 0.8 }),
    white = mat(0xeef1f4, 0.3),
    red = mat(0xc81e33, 0.35),
    glassy = new T.MeshPhysicalMaterial({ color: 0x9fc6d6, roughness: 0.08, transparent: true, opacity: 0.16, depthWrite: false }),
    strip = new T.MeshBasicMaterial({ color: new T.Color(3.4, 0.35, 0.5) }),
    cool = new T.MeshBasicMaterial({ color: new T.Color(0.9, 1.8, 3.2) }),
    tally = new T.MeshBasicMaterial({ color: 0x300404 });
  const cube = new T.BoxGeometry();
  const box = (m, x, y, z, w, h, d, ry = 0, rx = 0) => {
    const o = new T.Mesh(cube, m);
    o.position.set(x, y, z);
    o.scale.set(w, h, d);
    o.rotation.set(rx, ry, 0);
    o.castShadow = o.receiveShadow = !m.isMeshBasicMaterial;
    scene.add(o);
    return o;
  };
  // ---- The shell -------------------------------------------------------------------
  box(floor, 0, -0.05, 0, 16, 0.1, 14);
  box(black, 0, 5.85, 0, 16, 0.1, 14);
  for (const [x, z, w, d] of [[0, -7, 16, 0.2], [0, 7, 16, 0.2], [-8, 0, 0.2, 14], [8, 0, 0.2, 14]]) box(dark, x, 2.9, z, w, 5.8, d);
  // Acoustic panels.
  for (let i = 0; i < 9; i++) for (const y of [1.1, 2.3, 3.5]) box(mat(i % 2 ? 0x1b222b : 0x202832, 0.98), -7 + i * 1.75, y, 6.86, 1.6, 1.1, 0.07);
  // ---- The set ----------------------------------------------------------------------
  const wallMap = new T.CanvasTexture(wall),
    airMap = new T.CanvasTexture(air);
  for (const m of [wallMap, airMap]) m.colorSpace = T.SRGBColorSpace;
  const bright = (map, k = 1) => new T.MeshBasicMaterial({ map, color: new T.Color(k, k, k) });
  const display = (map, x, y, z, w, h, ry = 0, k = 1) => {
    const p = new T.Mesh(new T.PlaneGeometry(w, h), bright(map, k));
    p.position.set(x, y, z);
    p.rotation.y = ry;
    scene.add(p);
    return p;
  };
  // A curved video wall in three pieces.
  for (const [x, z, ry, u] of [[-3.55, -5.95, 0.32, 0], [0, -6.5, 0, 1], [3.55, -5.95, -0.32, 2]]) {
    box(black, x, 2.5, z - 0.06, 3.62, 3.3, 0.1, ry);
    const p = display(wallMap, x, 2.5, z, 3.5, 3.15, ry, 0.82);
    const uv = p.geometry.attributes.uv;
    for (let i = 0; i < uv.count; i++) uv.setX(i, (uv.getX(i) + u) / 3);
  }
  box(strip, 0, 0.82, -6.3, 11, 0.04, 0.04);
  box(strip, 0, 4.22, -6.3, 11, 0.04, 0.04);
  // The podium and the desk.
  const round = new T.Mesh(new T.CylinderGeometry(4, 4.1, 0.16, 64), mat(0x1c2430, 0.2, { metalness: 0.3 }));
  round.position.set(0, 0.08, -4.1);
  round.receiveShadow = true;
  scene.add(round);
  const edge = new T.Mesh(new T.TorusGeometry(4.06, 0.018, 8, 90), strip);
  edge.rotation.x = Math.PI / 2;
  edge.position.set(0, 0.13, -4.1);
  scene.add(edge);
  const top = new T.Shape();
  top.absarc(0, 0, 2.35, Math.PI * 0.1, Math.PI * 0.9);
  top.absarc(0, 0.25, 1.45, Math.PI * 0.85, Math.PI * 0.15, true);
  const slab = new T.Mesh(new T.ExtrudeGeometry(top, { depth: 0.07, bevelEnabled: true, bevelSize: 0.015, bevelThickness: 0.015, curveSegments: 40 }), white);
  slab.rotation.x = Math.PI / 2;
  slab.position.set(0, 1.0, -5.2);
  slab.castShadow = slab.receiveShadow = true;
  scene.add(slab);
  const skirt = new T.Mesh(new T.CylinderGeometry(2.2, 2.05, 0.76, 48, 1, true, -Math.PI * 0.4, Math.PI * 0.8), red);
  skirt.material.side = T.DoubleSide;
  skirt.position.set(0, 0.54, -5.2);
  skirt.castShadow = true;
  scene.add(skirt);
  for (const y of [0.24, 0.85]) {
    const ring = new T.Mesh(new T.TorusGeometry(y > 0.5 ? 2.2 : 2.09, 0.014, 8, 60, Math.PI * 0.8), strip);
    ring.rotation.set(Math.PI / 2, 0, Math.PI * 0.1);
    ring.position.set(0, y, -5.2);
    scene.add(ring);
  }
  const plate = document.createElement("canvas");
  plate.width = 512;
  plate.height = 128;
  const pen = plate.getContext("2d");
  pen.fillStyle = "#c81e33";
  pen.fillRect(0, 0, 512, 128);
  pen.fillStyle = "#fff";
  pen.textAlign = "center";
  pen.font = "italic 900 92px 'Barlow Condensed',Arial";
  pen.fillText("RLN NEWS", 256, 96);
  const badge = new T.CanvasTexture(plate);
  badge.colorSpace = T.SRGBColorSpace;
  const name = new T.Mesh(new T.PlaneGeometry(1.5, 0.38), mat(0xffffff, 0.4, { map: badge }));
  name.position.set(0, 0.56, -2.975);
  scene.add(name);
  for (const x of [-0.85, 0.85]) {
    box(mat(0xf6f3ea, 0.9), x - 0.1, 1.02, -3.42, 0.2, 0.012, 0.28, x * 0.2);
    box(black, x * 1.75, 1.1, -3.62, 0.3, 0.2, 0.015, -x * 0.5, -0.3);
    const mug = new T.Mesh(new T.CylinderGeometry(0.04, 0.036, 0.1, 18), red);
    mug.position.set(x * 0.45, 1.06, -3.38);
    scene.add(mug);
  }
  // ---- Cameras, prompters and cables ------------------------------------------------
  const solid = [];
  const pedestals = [[-2.9, -0.4, -0.55], [0, 0.25, 0], [2.9, -0.4, 0.55]];
  for (const [x, z, ry] of pedestals) {
    const g = new T.Group();
    const add = (m, px, py, pz, w, h, d, rx = 0) => {
      const o = new T.Mesh(cube, m);
      o.position.set(px, py, pz);
      o.scale.set(w, h, d);
      o.rotation.x = rx;
      o.castShadow = true;
      g.add(o);
      return o;
    };
    const base = new T.Mesh(new T.CylinderGeometry(0.42, 0.5, 0.14, 24), black);
    base.position.y = 0.1;
    const column = new T.Mesh(new T.CylinderGeometry(0.1, 0.15, 1.1, 18), steel);
    column.position.y = 0.7;
    g.add(base, column);
    add(black, 0, 1.45, 0.05, 0.3, 0.32, 0.72);
    add(dark, 0, 1.5, 0.5, 0.2, 0.2, 0.2);
    const lens = new T.Mesh(new T.CylinderGeometry(0.12, 0.1, 0.36, 24).rotateX(Math.PI / 2), black);
    lens.position.set(0, 1.45, -0.46);
    g.add(lens);
    // The sheet of glass the script is mirrored in.
    add(glassy, 0, 1.5, -0.72, 0.48, 0.4, 0.01, -0.7).castShadow = false;
    add(black, 0, 1.2, -0.74, 0.46, 0.03, 0.34);
    add(tally, 0, 1.66, -0.28, 0.09, 0.05, 0.05);
    for (const s of [-1, 1]) add(steel, s * 0.22, 1.28, 0.62, 0.025, 0.025, 0.6, 0.3);
    g.position.set(x, 0, z);
    g.rotation.y = ry;
    scene.add(g);
    solid.push([x, z, 0.7, 0.9]);
  }
  for (const [x, z, l, r] of [[-1.6, 2.2, 4.6, 0.5], [1.4, 2.5, 4.8, -0.35], [0.1, 3, 4.4, 0.06]]) box(black, x, 0.012, z, 0.04, 0.02, l, r);
  // ---- The grid above -----------------------------------------------------------------
  for (const z of [-4.5, -2, 0.5, 3]) box(steel, 0, 5.1, z, 15, 0.05, 0.05);
  for (const x of [-6, -2, 2, 6]) box(steel, x, 5.16, -0.8, 0.05, 0.05, 12);
  for (const [x, z, t] of [[-4, -2, 0.7], [-2, -2, 0.6], [0, -2, 0.55], [2, -2, 0.6], [4, -2, 0.7], [-3, 0.5, 0.8], [3, 0.5, 0.8], [-1.5, -4.5, -0.3], [1.5, -4.5, -0.3]]) {
    const can = new T.Group();
    const body = new T.Mesh(new T.CylinderGeometry(0.13, 0.17, 0.4, 18), black);
    const face = new T.Mesh(new T.CircleGeometry(0.15, 20), new T.MeshBasicMaterial({ color: new T.Color(5, 4.5, 3.8) }));
    face.rotation.x = Math.PI / 2;
    face.position.y = -0.201;
    can.add(body, face);
    for (const s of [-1, 1]) {
      const flap = new T.Mesh(cube, black);
      flap.scale.set(0.02, 0.16, 0.3);
      flap.position.set(s * 0.2, -0.26, 0);
      flap.rotation.z = s * 0.5;
      can.add(flap);
    }
    can.position.set(x, 4.8, z);
    can.rotation.x = t;
    scene.add(can);
  }
  // ---- The control room behind glass, on the left ---------------------------------------
  box(dark, -6.3, 0.5, 2.6, 0.14, 1, 5.4);
  box(dark, -6.3, 3.7, 2.6, 0.14, 2, 5.4);
  box(glassy, -6.3, 1.85, 2.6, 0.03, 1.7, 5.4).castShadow = false;
  for (const z of [-0.1, 1.7, 3.5, 5.3]) box(steel, -6.3, 1.85, z, 0.1, 1.7, 0.06);
  box(dark, -7.15, 2.2, -0.15, 1.6, 4.4, 0.12);
  for (let i = 0; i < 4; i++) for (const y of [1.6, 2.35]) display(i === 1 && y > 2 ? airMap : (i + (y > 2)) % 2 ? wallMap : airMap, -7.84, y, 0.9 + i * 1.22, 1.12, 0.65, Math.PI / 2, 0.8);
  box(black, -7.0, 0.82, 2.7, 0.7, 0.07, 4.6);
  for (let i = 0; i < 40; i++) box([strip, cool, steel][i % 3], -6.86 + (i % 4) * 0.09, 0.865, 0.7 + Math.floor(i / 4) * 0.44, 0.04, 0.02, 0.05);
  solid.push([-7, 2.6, 1.0, 3.1]);
  // ---- The weather wall, on the right ------------------------------------------------------
  box(black, 7.8, 2.1, 1.6, 0.1, 2.5, 4.2);
  display(airMap, 7.74, 2.1, 1.6, 4, 2.25, -Math.PI / 2, 0.9);
  box(cool, 7.74, 0.78, 1.6, 0.03, 0.03, 4.2);
  // The way out, and the sign that says when to be quiet.
  for (const s of [-1, 1]) {
    box(mat(0x2c3641, 0.5), s * 0.5, 1.1, 6.82, 0.98, 2.2, 0.08);
    box(steel, s * 0.1, 1.05, 6.76, 0.03, 0.5, 0.04);
  }
  const lit = document.createElement("canvas");
  lit.width = 256;
  lit.height = 80;
  const ink = lit.getContext("2d");
  ink.fillStyle = "#d3152c";
  ink.fillRect(0, 0, 256, 80);
  ink.fillStyle = "#fff";
  ink.textAlign = "center";
  ink.font = "900 54px Arial";
  ink.fillText("ON AIR", 128, 60);
  const onAir = new T.CanvasTexture(lit);
  onAir.colorSpace = T.SRGBColorSpace;
  for (const [x, y, z, r] of [[0, 2.62, 6.76, Math.PI], [-6.2, 3.1, 2.6, Math.PI / 2]]) display(onAir, x, y, z, 0.9, 0.28, r, 1.8);
  // ---- Light ----------------------------------------------------------------------------------
  scene.add(new T.HemisphereLight(0xc3cfe4, 0x343c4c, 1.9));
  const key = new T.SpotLight(0xfff1df, 95, 14, 0.62, 0.6, 1.6);
  key.position.set(-1.8, 4.9, -0.2);
  key.target.position.set(0, 1.1, -4.6);
  key.castShadow = true;
  key.shadow.mapSize.set(1024, 1024);
  key.shadow.bias = -0.0008;
  key.shadow.normalBias = 0.03;
  const fill = new T.SpotLight(0xdfe9ff, 42, 14, 0.7, 0.8, 1.6);
  fill.position.set(2.6, 4.6, 0);
  fill.target.position.set(0, 1.1, -4.6);
  const rim = new T.PointLight(0xff5570, 9, 7, 1.8);
  rim.position.set(0, 3.6, -6);
  const house = new T.PointLight(0xc9d8f2, 60, 15, 1.5);
  house.position.set(0.5, 4.4, 3.6);
  const gallery = new T.PointLight(0x7fb4ff, 7, 5, 1.5);
  gallery.position.set(-6.9, 2.9, 2.6);
  scene.add(gallery, key, key.target, fill, fill.target, rim, house);
  // ---- People ----------------------------------------------------------------------------------
  const still = { steps: 0, progress: 0, remaining: 0, offset: 0, bob: 0 };
  const cast = (outfit, at) => ({ draw: pedestrian(scene, outfit, { keen: 0 }), w: { ...still, ...at } });
  const anchors = [0, 1].map((i) => cast("anchor" + i, { x: i ? 0.78 : -0.78, z: -4.28, yaw: Math.PI + (i ? -0.08 : 0.08), pose: "seated", lift: 0.2 }));
  const crew = [
    ...pedestals.map(([x, z, ry]) => cast("crew", { x: x + Math.sin(ry) * 0.98, z: z + Math.cos(ry) * 0.98, yaw: ry, pose: "waiting" })),
    cast("reporter", { x: 5.1, z: -1.9, yaw: 0.9, pose: "phone" }),
    cast("crew", { x: -6.62, z: 1.6, yaw: Math.PI / 2, pose: "seated" }),
    cast("crew", { x: -6.62, z: 3.7, yaw: Math.PI / 2, pose: "seated" }),
  ];
  solid.push([5.1, -1.9, 0.4, 0.4], ...crew.slice(0, 3).map(({ w }) => [w.x, w.z, 0.32, 0.32]));
  const visitor = pedestrian(scene);
  const eye = new T.PerspectiveCamera(36, 16 / 9, 0.1, 40);
  return {
    scene,
    reflections: 0.3,
    start: { x: 0, z: 5.7, yaw: 0 },
    welcome: " · Quiet please, we are on air",
    allowed: (x, z) => Math.abs(x) < 7.4 && z < 6.5 && z > -1.6 && !solid.some(([a, b, w, d]) => Math.abs(x - a) < w && Math.abs(z - b) < d),
    spot: (w) => (w.z > 5.1 && Math.abs(w.x) < 1.4 ? { id: "door", hint: "Leave the studio" } : null),
    enter() {},
    // The picture from one of the studio cameras.
    camera(program) {
      const { shot, who, t } = program;
      const creep = 0.06 * Math.min(1, t / 8);
      if (shot === "weather") {
        eye.position.set(-1.5, 2.1, -0.9);
        eye.lookAt(0.75, 1.15, -4.4);
        eye.fov = 38;
      } else {
        const x = who ? 0.78 : -0.78;
        eye.position.set(x * 0.7, 1.5, -1.25 - creep * 4);
        // Leave room for the picture next to the head.
        eye.lookAt(x + (who ? -0.42 : 0.42), 1.24, -4.3);
        eye.fov = 22;
      }
      eye.updateProjectionMatrix();
      return eye;
    },
    people(time, program) {
      anchors.forEach((a, i) => {
        a.w.talking = program.shot !== "photo" && program.shot !== "live" && program.who === i;
        a.draw(a.w, true, time + i * 1.3);
      });
      crew.forEach((c, i) => c.draw(c.w, true, time + i * 0.9));
      tally.color.setRGB(...(program.shot === "live" ? [0.25, 0.02, 0.02] : [5, 0.2, 0.2]));
    },
    draw(w, cam, third, time, pitch, look) {
      wallMap.needsUpdate = airMap.needsUpdate = true;
      this.people(time, now());
      visitor(w, third, time);
      roomCamera(cam, w, third, pitch, look, [-6.1, 7.7, -6, 6.8]);
    },
    hideVisitor: () => visitor(null, false, 0),
  };
}
