import * as T from "three";
import { pedestrian } from "./pedestrian.js";
import { roomCamera } from "./interior.js";
import { region } from "./world.js";

const wigs = region !== "us";
const any = (n) => {
  const v = Math.sin(n * 91.7) * 43758.5;
  return v - Math.floor(v);
};
// Oak veneer: long grain, a few darker rings, one plank next to the other.
export function oak(base, planks = 1, size = 512) {
  const c = document.createElement("canvas");
  c.width = c.height = size;
  const g = c.getContext("2d"),
    tone = new T.Color(base);
  g.fillStyle = "#" + tone.getHexString(T.SRGBColorSpace);
  g.fillRect(0, 0, size, size);
  for (let p = 0; p < planks; p++) {
    const x0 = (p * size) / planks,
      w = size / planks;
    g.fillStyle = `rgba(${any(p) > 0.5 ? "255,220,170" : "20,8,0"},${0.03 + 0.05 * any(p + 7)})`;
    g.fillRect(x0, 0, w, size);
    for (let i = 0; i < 70 / planks + 14; i++) {
      const x = x0 + any(p * 31 + i) * w,
        bend = (any(p * 17 + i) - 0.5) * 16;
      g.strokeStyle = `rgba(${any(i + p) > 0.35 ? "30,12,2" : "255,214,160"},${0.05 + 0.11 * any(i * 3 + p)})`;
      g.lineWidth = 0.6 + 1.8 * any(i * 7 + p);
      g.beginPath();
      g.moveTo(x, 0);
      g.bezierCurveTo(x + bend, size * 0.3, x - bend, size * 0.7, x, size);
      g.stroke();
    }
    if (planks > 1) {
      g.fillStyle = "rgba(10,4,0,.5)";
      g.fillRect(x0, 0, 1.5, size);
    }
  }
  const t = new T.CanvasTexture(c);
  t.colorSpace = T.SRGBColorSpace;
  t.wrapS = t.wrapT = T.RepeatWrapping;
  t.anisotropy = 8;
  return t;
}

// Court Two: the bench at -z, the dock in the middle, the public behind it.
export function courtroom() {
  const scene = new T.Scene();
  scene.background = new T.Color(0x0d0a08);
  const mat = (color, roughness = 0.8, extra) => new T.MeshStandardMaterial({ color, roughness, ...extra });
  const panel = mat(0xffffff, 0.55, { map: oak(0x6d5138, 1) }),
    dark = mat(0xffffff, 0.5, { map: oak(0x3d2c20, 1) }),
    boards = mat(0xffffff, 0.48, { map: oak(0x80664c, 6) }),
    wall = mat(0xd9d0bf, 0.95),
    trim = mat(0xf0e9da, 0.8),
    leather = mat(0x23402f, 0.55),
    brass = mat(0xd9b25a, 0.3, { metalness: 0.85 }),
    black = mat(0x191512, 0.6),
    paper = mat(0xf1ecdf, 0.95),
    carpet = mat(0x4a1a20, 1);
  boards.map.repeat.set(7, 8);
  const cube = new T.BoxGeometry();
  const box = (m, x, y, z, w, h, d, ry = 0) => {
    const o = new T.Mesh(cube, m);
    o.position.set(x, y, z);
    o.scale.set(w, h, d);
    o.rotation.y = ry;
    o.castShadow = o.receiveShadow = true;
    scene.add(o);
    return o;
  };
  // A framed front: rails and stiles around sunken panels.
  function front(x, y, z, w, h, n, ry = 0) {
    const g = new T.Group();
    const add = (m, px, py, pz, pw, ph, pd) => {
      const o = new T.Mesh(cube, m);
      o.position.set(px, py, pz);
      o.scale.set(pw, ph, pd);
      o.castShadow = o.receiveShadow = true;
      g.add(o);
    };
    add(dark, 0, h / 2, 0, w, h, 0.06);
    add(panel, 0, 0.07, 0.035, w, 0.14, 0.05);
    add(panel, 0, h - 0.05, 0.05, w + 0.06, 0.1, 0.14);
    for (let i = 0; i <= n; i++) add(panel, -w / 2 + (i * w) / n, h / 2, 0.035, 0.09, h, 0.05);
    for (let i = 0; i < n; i++) add(panel, -w / 2 + ((i + 0.5) * w) / n, h / 2, 0.03, w / n - 0.24, h - 0.42, 0.035);
    g.position.set(x, y, z);
    g.rotation.y = ry;
    scene.add(g);
  }
  // ---- The room: 14 by 16.4 metres, 5.4 high --------------------------------------
  box(boards, 0, -0.05, 0, 14, 0.1, 16.4);
  box(carpet, 0, 0.004, 1.2, 1.7, 0.01, 13.4);
  box(trim, 0, 5.45, 0, 14, 0.1, 16.4);
  for (const [x, z, w, d] of [[0, -8.2, 14, 0.2], [0, 8.2, 14, 0.2], [-7, 0, 0.2, 16.4], [7, 0, 0.2, 16.4]]) box(wall, x, 2.7, z, w, 5.4, d);
  front(0, 0, -8.07, 13.8, 3.5, 11);
  front(-6.87, 0, 0, 16.2, 1.5, 12, Math.PI / 2);
  front(6.87, 0, 0, 16.2, 1.5, 12, -Math.PI / 2);
  front(-4, 0, 8.07, 5.6, 1.5, 4, Math.PI);
  front(4, 0, 8.07, 5.6, 1.5, 4, Math.PI);
  for (const z of [-8.02, 8.02]) box(trim, 0, 5.22, z, 13.8, 0.36, 0.2);
  for (const x of [-6.84, 6.84]) box(trim, x, 5.22, 0, 0.2, 0.36, 16);
  // Tall windows on the left, with the day behind them.
  const sky = new T.MeshBasicMaterial({ color: 0xffffff });
  for (const z of [-5, -1, 3]) {
    box(trim, -6.88, 3.3, z, 0.1, 2.9, 1.9);
    box(sky, -6.84, 3.3, z, 0.06, 2.66, 1.66).castShadow = false;
    box(trim, -6.79, 3.3, z, 0.06, 2.66, 0.06);
    for (const y of [2.65, 3.3, 3.95]) box(trim, -6.79, y, z, 0.06, 0.05, 1.66);
  }
  // Globe lamps on brass stems.
  const glow = new T.MeshBasicMaterial({ color: new T.Color(2.6, 2.2, 1.6) });
  for (const z of [-4.4, 0.4, 5.2])
    for (const x of [-2.8, 2.8]) {
      box(brass, x, 4.85, z, 0.03, 1.1, 0.03);
      const globe = new T.Mesh(new T.SphereGeometry(0.2, 24, 16), glow);
      globe.position.set(x, 4.2, z);
      scene.add(globe);
    }
  // Doors to the street.
  for (const s of [-1, 1]) {
    box(dark, s * 0.58, 1.15, 8.06, 1.12, 2.3, 0.08);
    box(panel, s * 0.58, 1.6, 8.0, 0.8, 1, 0.04);
    box(panel, s * 0.58, 0.55, 8.0, 0.8, 0.7, 0.04);
    box(brass, s * 0.12, 1.05, 7.97, 0.03, 0.34, 0.05);
  }
  // ---- The bench --------------------------------------------------------------------
  box(dark, 0, 0.45, -6.9, 7.2, 0.9, 2.4);
  front(0, 0, -5.66, 7.2, 1.95, 7);
  box(panel, 0, 1.98, -5.86, 7.4, 0.06, 0.62);
  for (const x of [-3.6, 3.6]) front(x, 0, -6.9, 2.4, 1.95, 2, x > 0 ? Math.PI / 2 : -Math.PI / 2);
  // The chair, high-backed, under a canopy with the scales.
  box(dark, 0, 2.15, -7.62, 1.1, 2.1, 0.12);
  box(leather, 0, 2.2, -7.53, 0.86, 1.5, 0.1);
  box(leather, 0, 1.38, -7.2, 0.8, 0.12, 0.7);
  box(dark, 0, 3.75, -7.75, 3.2, 0.16, 0.7);
  for (const x of [-1.5, 1.5]) box(dark, x, 2.35, -7.9, 0.18, 2.9, 0.22);
  const crest = new T.Group();
  const gold = (geo, x, y, z = 0) => {
    const o = new T.Mesh(geo, brass);
    o.position.set(x, y, z);
    crest.add(o);
    return o;
  };
  gold(new T.CylinderGeometry(0.024, 0.04, 1, 16), 0, 0);
  gold(new T.SphereGeometry(0.06, 16, 12), 0, 0.54);
  gold(new T.BoxGeometry(1.1, 0.035, 0.035), 0, 0.4);
  gold(new T.CylinderGeometry(0.2, 0.24, 0.05, 24), 0, -0.52);
  for (const s of [-1, 1]) {
    for (const t of [-1, 1]) gold(new T.BoxGeometry(0.008, 0.48, 0.008), s * 0.54 + t * 0.09, 0.16).rotation.z = t * -0.38;
    gold(new T.SphereGeometry(0.2, 22, 10, 0, 6.3, Math.PI * 0.68, Math.PI * 0.32), s * 0.54, 0.1);
  }
  crest.position.set(0, 4.45, -7.96);
  scene.add(crest);
  // Papers, water, a gavel where they use one.
  for (const [x, r] of [[-0.6, 0.2], [0.2, -0.1], [0.24, 0.15]]) box(paper, x, 2.02, -5.9, 0.22, 0.02, 0.3, r);
  const gavel = new T.Group();
  for (const [r, h, rx, z] of [[0.045, 0.15, Math.PI / 2, 0], [0.013, 0.26, 0, 0.14]]) {
    const o = new T.Mesh(new T.CylinderGeometry(r, r, h, 18), dark);
    o.rotation.set(rx ? 0 : Math.PI / 2, 0, rx);
    o.position.z = z;
    o.castShadow = true;
    gavel.add(o);
  }
  gavel.position.set(0.62, 2.07, -5.95);
  gavel.rotation.y = 0.7;
  scene.add(gavel);
  // ---- The well of the court ---------------------------------------------------------
  front(0, 0, -4.3, 2.6, 1.02, 3);
  box(panel, 0, 1.03, -4.5, 2.7, 0.05, 0.75);
  box(black, 0.55, 1.2, -4.55, 0.5, 0.3, 0.03);
  box(paper, -0.4, 1.07, -4.42, 0.22, 0.03, 0.3, 0.1);
  for (const x of [-2.4, 2.4]) {
    front(x, 0, -1.2, 2.5, 0.8, 3, Math.PI);
    box(panel, x, 0.82, -1.08, 2.6, 0.05, 0.75);
    for (const [dx, r] of [[-0.7, 0.1], [0.1, -0.15], [0.7, 0.05]]) box(paper, x + dx, 0.855, -1.1, 0.22, 0.02, 0.3, r);
    box(mat(0xb98b4c, 0.9), x - 0.3, 0.86, -1.05, 0.26, 0.035, 0.34, 0.3);
  }
  // Witness stand.
  front(-5.1, 0.2, -3.1, 1.2, 1.05, 2);
  front(-4.5, 0.2, -3.7, 1.2, 1.05, 2, Math.PI / 2);
  box(dark, -5.1, 0.1, -3.7, 1.4, 0.2, 1.4);
  // The jury box: two rows, the one behind higher.
  box(dark, 5.2, 0.08, -2, 1.1, 0.16, 6);
  box(dark, 6.25, 0.24, -2, 1.1, 0.48, 6);
  front(4.5, 0, -2, 6, 1.08, 6, -Math.PI / 2);
  front(5.2, 0, 1.02, 1.5, 1.08, 2);
  for (const [x, y] of [[5.5, 0.16], [6.55, 0.48]]) {
    box(leather, x - 0.28, y + 0.42, -2, 0.5, 0.1, 5.8);
    box(leather, x + 0.03, y + 0.85, -2, 0.1, 0.75, 5.8);
  }
  // The dock, with glass on three sides.
  const glass = new T.MeshPhysicalMaterial({ color: 0xd8ecf0, roughness: 0.05, metalness: 0, transparent: true, opacity: 0.12, depthWrite: false });
  box(dark, 0, 0.09, 3.3, 2.6, 0.18, 2);
  front(0, 0, 2.28, 2.6, 1.12, 3, Math.PI);
  for (const x of [-1.3, 1.3]) {
    front(x, 0, 3.3, 2, 1.12, 2, x > 0 ? Math.PI / 2 : -Math.PI / 2);
    box(glass, x, 1.75, 3.3, 0.02, 1.2, 2).castShadow = false;
    box(brass, x, 1.75, 2.28, 0.05, 1.25, 0.05);
  }
  box(brass, 0, 1.19, 2.25, 2.7, 0.04, 0.05);
  // The public gallery.
  front(-3.95, 0, 4.9, 5.8, 1, 5, Math.PI);
  front(3.95, 0, 4.9, 5.8, 1, 5, Math.PI);
  for (const x of [-3.6, 3.6])
    for (const z of [5.9, 7]) {
      box(panel, x, 0.44, z, 4.6, 0.07, 0.46);
      box(panel, x, 0.8, z + 0.24, 4.6, 0.56, 0.06);
      for (const s of [-2.2, 0, 2.2]) box(dark, x + s, 0.22, z, 0.08, 0.44, 0.44);
    }
  // ---- Light ---------------------------------------------------------------------------
  const ambient = new T.HemisphereLight(0xfff1dc, 0x5c3d26, 1.15);
  scene.add(ambient);
  const day = new T.DirectionalLight(0xfff0d8, 2.4);
  day.position.set(-11, 8.5, -1);
  day.target.position.set(1.5, 0, -1.5);
  day.castShadow = true;
  day.shadow.mapSize.set(2048, 2048);
  Object.assign(day.shadow.camera, { left: -9, right: 9, top: 9, bottom: -9, near: 1, far: 26 });
  day.shadow.bias = -0.0008;
  day.shadow.normalBias = 0.03;
  scene.add(day, day.target);
  const lamps = new T.PointLight(0xffd9a4, 30, 14, 1.6);
  lamps.position.set(0, 4.1, -3.6);
  const back = new T.PointLight(0xffd9a4, 20, 13, 1.6);
  back.position.set(0.6, 4, 3);
  scene.add(lamps, back);
  // ---- People --------------------------------------------------------------------------
  const still = () => ({ steps: 0, progress: 0, remaining: 0, offset: 0, bob: 0 });
  const cast = (outfit, at) => ({ draw: pedestrian(scene, outfit), w: { ...still(), ...at } });
  const people = {
    judge: cast(wigs ? "judge" : "justice", { x: 0, z: -7.02, yaw: Math.PI, pose: "seated", lift: 1.2 }),
    clerk: cast("usher", { x: 0, z: -5.15, yaw: Math.PI, pose: "seated", lift: 0.12 }),
    prosecutor: cast(wigs ? "prosecutor" : "counsel0", { x: -2.4, z: -0.25, yaw: 0, pose: "waiting" }),
    defender: cast(wigs ? "defender" : "counsel1", { x: 2.4, z: -0.25, yaw: 0, pose: "waiting" }),
    guard: cast("police", { x: 1.72, z: 3.7, yaw: 0.35, pose: "waiting" }),
  };
  const me = { draw: pedestrian(scene), w: { ...still(), x: 0, z: 3, yaw: 0, pose: "cuffed", lift: 0.18 } };
  const jury = Array.from({ length: 12 }, (_, i) =>
    cast("driver" + ((i * 5 + Math.floor(i / 6)) % 6), { x: i < 6 ? 5.24 : 6.29, z: -4.55 + (i % 6) * 1.02, yaw: Math.PI / 2, pose: "seated", lift: i < 6 ? 0.16 : 0.48 }),
  );
  const public_ = [0, 1, 2, 3, 4].map((i) => cast("driver" + ((i * 2 + 1) % 6), { x: [-4.9, -3.1, 2.7, 4.4, -2.2][i], z: i < 4 ? 5.82 : 6.92, yaw: 0, pose: "seated" }));
  const visitor = pedestrian(scene);
  const shots = {
    wide: [-5.4, 4.2, 5.9, 0.9, 0.9, -2.6, 56],
    judge: [1.1, 2.6, -3.7, 0.1, 2.42, -7, 33],
    clerk: [-1.3, 1.75, -2.5, 0, 1.2, -5.1, 36],
    prosecutor: [-0.9, 1.6, -2.9, -2.4, 1.25, -0.25, 40],
    defender: [1, 1.6, -2.9, 2.4, 1.25, -0.25, 40],
    jury: [1.5, 2.3, -3.6, 5.7, 1.15, -1.7, 48],
    foreman: [2.6, 1.75, -3.1, 5.2, 1.35, -1.5, 38],
    me: [-1.2, 1.8, 0.55, 0, 1.45, 3, 42],
    pov: [-0.85, 2.15, 4.7, 0.35, 1.5, -3.4, 54],
  };
  const eye = new T.Vector3(),
    at = new T.Vector3();
  let shot = "wide",
    since = 0,
    last = 0,
    hammer = 0,
    empty = false, // no jury today
    session = false;
  const speakers = { judge: people.judge, clerk: people.clerk, prosecutor: people.prosecutor, defender: people.defender, foreman: jury[3], me };
  return {
    scene,
    reflections: 0.16,
    start: { x: 0, z: 7.3, yaw: 0 },
    welcome: " · Public entrance",
    // ---- As a visitor: the aisle between the benches, up to the rail.
    allowed: (x, z) => z < 7.75 && z > 5.15 && Math.abs(x) < 0.95,
    spot(w) {
      if (w.z > 7) return { id: "door", hint: "Leave the court" };
      if (w.z < 5.9) return { id: "surrender", hint: "Face your charges" };
    },
    enter() {},
    // ---- In the dock
    // Nobody wears handcuffs for a parking meter, and there is no jury either.
    begin(traffic = false) {
      session = true;
      empty = traffic;
      me.w.pose = traffic ? "waiting" : "cuffed";
      this.cut("wide");
    },
    end() {
      session = false;
    },
    cut(name) {
      shot = name;
      since = 0;
    },
    gavel() {
      hammer = 1;
    },
    say(who, on) {
      const p = speakers[who];
      if (p) p.w.talking = on;
      if (who === "foreman") p.w.pose = on ? "" : "seated";
    },
    draw(w, cam, third, time, pitch, look, info) {
      const dt = last ? Math.min(0.1, Math.max(0, time - last)) : 0;
      last = time;
      since += dt;
      hammer = Math.max(0, hammer - dt * 3.2);
      const light = session ? 1 : info.day;
      sky.color.setRGB(0.35 + 1.15 * light, 0.42 + 1.2 * light, 0.6 + 1.2 * light);
      day.intensity = 0.1 + 2.6 * light;
      ambient.intensity = 0.75 + 0.45 * light;
      gavel.position.y = 2.07 + 0.2 * Math.abs(Math.sin(hammer * Math.PI * 2)) * hammer;
      gavel.rotation.x = -0.6 * hammer;
      for (const p of Object.values(people)) p.draw(p.w, session || p === people.clerk, time);
      for (const [i, p] of jury.entries()) {
        p.w.yaw = Math.PI / 2 + 0.1 * Math.sin(time * 0.2 + i * 1.9);
        p.draw(p.w, session && !empty, time + i * 0.7);
      }
      for (const [i, p] of public_.entries()) p.draw(p.w, true, time + i);
      // Counsel look at whoever they are arguing with.
      people.prosecutor.w.yaw = people.prosecutor.w.talking ? -0.35 : 0;
      people.defender.w.yaw = people.defender.w.talking ? 0.25 : 0;
      me.draw(me.w, session, time);
      visitor(session ? null : w, third, time);
      if (!session) return roomCamera(cam, w, third, pitch, look, [-6.8, 6.8, -7.9, 7.9]);
      const [x, y, z, tx, ty, tz, fov] = shots[shot];
      // Every shot creeps in a little, and dragging looks around.
      eye.set(x, y, z);
      at.set(tx, ty, tz);
      eye.lerp(at, 0.045 * (1 - Math.exp(-since * 0.16)));
      cam.position.copy(eye);
      cam.lookAt(at);
      cam.rotation.order = "YXZ";
      cam.rotation.y += Math.max(-0.8, Math.min(0.8, look));
      cam.rotation.x += Math.max(-0.4, Math.min(0.4, pitch));
      cam.fov = innerWidth < innerHeight ? fov * 1.35 : fov;
      cam.updateProjectionMatrix();
    },
  };
}
