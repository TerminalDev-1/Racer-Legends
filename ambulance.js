import * as T from "three";
import { RoundedBoxGeometry } from "three/addons/geometries/RoundedBoxGeometry.js";
import { box, greenhouse, liners, lower, merge, tube, wheel } from "./bodywork.js";
import { polish } from "./mirrors.js";
import { pedestrian } from "./pedestrian.js";
import { region } from "./world.js";

// The ambulance, its stretcher, the two medics and the people they look after.
// Rescue decides what happens, this draws it.
const cab = {
  floor: 0.3,
  hub: 0.36,
  radius: 0.42,
  arches: [-1.84],
  rows: [
    [-2.84, 0.8, 0.86, 0.93],
    [-2.73, 0.95, 1.02, 1.08],
    [-2.25, 1.0, 1.15, 1.2],
    [-1.5, 1.01, 1.22, 1.25],
    [-0.62, 1.01, 1.24, 1.26],
  ],
  cabin: [
    [-2.28, 1.15, 1.16, 0.88, 0.8],
    [-1.8, 1.19, 1.74, 0.93, 0.81],
    [-1.45, 1.21, 2.1, 0.95, 0.83],
    [-1.05, 1.23, 2.19, 0.96, 0.85],
    [-0.62, 1.23, 2.21, 0.96, 0.85],
  ],
  roof: [-1.45, -0.72],
  pillars: [[-0.98, -0.66]],
};
const BOX = { from: -0.7, to: 2.8, low: 0.44, high: 2.62, half: 1.06, wheel: 1.62, floor: 0.64 };
const look = {
  uk: { paint: 0xf1d417, base: "#f1d417", ink: "#0f6b3c", band: "#0f6b3c", beacon: 0x155aff, number: "999" },
  us: { paint: 0xf3f5f7, base: "#f3f5f7", ink: "#16305e", band: "#e8501c", beacon: 0xff1028, number: "911" },
  pk: { paint: 0xf4f5f2, base: "#f4f5f2", ink: "#b81f24", band: "#b81f24", beacon: 0xff1028, number: "1122" },
  in: { paint: 0xf4f5f2, base: "#f4f5f2", ink: "#1f4f95", band: "#c9272c", beacon: 0x155aff, number: "108" },
}[region];

function picture(width, height, paint) {
  const canvas = document.createElement("canvas");
  canvas.width = width;
  canvas.height = height;
  const c = canvas.getContext("2d");
  paint(c, (color, x, y, w, h) => {
    c.fillStyle = color;
    c.fillRect(x, y, w, h);
  }, (text, color, x, y, size, most) => {
    c.fillStyle = color;
    c.textAlign = "center";
    c.textBaseline = "middle";
    c.font = "900 " + size + "px Arial";
    c.fillText(text, x, y, most);
  });
  const map = new T.CanvasTexture(canvas);
  map.colorSpace = T.SRGBColorSpace;
  map.anisotropy = 8;
  return map;
}
// The line on a heart monitor, as their badge.
function pulse(c, x, y, size, color) {
  c.strokeStyle = color;
  c.lineWidth = size * 0.11;
  c.lineJoin = c.lineCap = "round";
  c.beginPath();
  for (const [i, [u, v]] of [[-1, 0], [-0.42, 0], [-0.24, -0.34], [0.02, 0.5], [0.24, -0.72], [0.42, 0], [1, 0]].entries())
    c[i ? "lineTo" : "moveTo"](x + u * size, y + v * size);
  c.stroke();
}
const sides = () =>
  picture(1408, 872, (c, rect, label) => {
    rect(look.base, 0, 0, 1408, 872);
    if (region === "uk") {
      for (let i = 0; i < 8; i++) for (let j = 0; j < 2; j++) if ((i + j) % 2 === 0) rect(look.band, i * 176, 430 + j * 150, 176, 150);
    } else {
      rect(look.band, 0, 470, 1408, 150);
      rect(look.ink, 0, 640, 1408, 26);
    }
    label("AMBULANCE", look.ink, 640, 236, 168, 1010);
    pulse(c, 1268, 236, 92, look.ink);
    label(look.number, region === "uk" ? look.ink : "#ffffff", region === "uk" ? 968 : 704, region === "uk" ? 506 : 546, 104, 320);
    // Where the side door is.
    c.strokeStyle = "#20262c66";
    c.lineWidth = 5;
    c.strokeRect(60, 60, 400, 730);
  });
const rears = () =>
  picture(512, 512, (c, rect, label) => {
    rect(region === "uk" ? "#f5e52a" : look.base, 0, 0, 512, 512);
    c.strokeStyle = "#e23320";
    c.lineWidth = 44;
    for (let k = -3; k < 9; k++) {
      c.beginPath();
      c.moveTo(0, k * 96 + 130);
      c.lineTo(256, k * 96);
      c.lineTo(512, k * 96 + 130);
      c.stroke();
    }
    rect("#101820", 70, 52, 148, 150);
    rect("#101820", 294, 52, 148, 150);
    rect(look.ink, 0, 226, 512, 62);
    label("AMBULANCE", "#ffffff", 256, 258, 56, 440);
    rect("#15191d", 253, 0, 6, 512);
  });
// UVs from where a point is, so one picture covers a whole side.
function project(geometry, u, v) {
  const g = geometry.index ? geometry.toNonIndexed() : geometry,
    { position } = g.attributes,
    uv = new Float32Array(position.count * 2);
  for (let i = 0; i < position.count; i++) {
    const p = [position.getX(i), position.getY(i), position.getZ(i)];
    uv[i * 2] = u(p);
    uv[i * 2 + 1] = v(p);
  }
  g.setAttribute("uv", new T.BufferAttribute(uv, 2));
  return g;
}

function vehicle() {
  const root = new T.Group(),
    { from, to, low, high, half, floor } = BOX;
  const physical = (options) => polish(new T.MeshPhysicalMaterial({ metalness: 0.15, roughness: 0.36, clearcoat: 0.9, clearcoatRoughness: 0.08, side: T.DoubleSide, ...options }), { gain: 1.2, coat: 1.9 });
  const paint = physical({ color: look.paint }),
    livery = physical({ map: sides() }),
    stern = physical({ map: rears() }),
    glass = polish(new T.MeshStandardMaterial({ color: 0x0a0f14, roughness: 0.07, side: T.DoubleSide }), { gain: 2.4 }),
    dark = new T.MeshStandardMaterial({ color: 0x0e1114, roughness: 0.7 }),
    alloy = new T.MeshStandardMaterial({ color: 0xb9bec4, metalness: 0.85, roughness: 0.3 });
  const add = (geometry, material, parent = root) => {
    const mesh = new T.Mesh(geometry, material);
    mesh.castShadow = mesh.receiveShadow = true;
    parent.add(mesh);
    return mesh;
  };
  const front = greenhouse(cab);
  add(merge([lower(cab), front.panels]), paint);
  add(front.glass, glass);

  // The box: two sides with an arch cut into them, a roof and a front wall.
  const outline = new T.Shape();
  outline.moveTo(from, low);
  outline.lineTo(BOX.wheel - 0.45, low);
  outline.absarc(BOX.wheel, low, 0.45, Math.PI, 0, true);
  outline.lineTo(to, low);
  outline.lineTo(to, high - 0.1);
  outline.lineTo(from, high - 0.1);
  outline.closePath();
  for (const side of [-1, 1]) {
    // The shape is drawn in z and y, and stands upright along the side.
    const panel = new T.ExtrudeGeometry(outline, { depth: 0.04, bevelEnabled: false, curveSegments: 18 }).rotateY(-Math.PI / 2).translate(side * half + (side > 0 ? 0 : 0.04), 0, 0);
    const along = (z) => (z - from) / (to - from);
    add(project(panel, (p) => (side < 0 ? along(p[2]) : 1 - along(p[2])), (p) => (p[1] - low) / (high - low)), livery);
  }
  const length = to - from,
    middle = (to + from) / 2;
  const edge = (side) => new T.CylinderGeometry(0.1, 0.1, length, 14, 1).rotateX(Math.PI / 2).translate(side * (half - 0.1), high - 0.1, middle);
  add(
    merge([
      box(half * 2 - 0.2, 0.05, length, 0, high - 0.025, middle),
      edge(-1),
      edge(1),
      box(half * 2 - 0.04, high - 1.1, 0.05, 0, (high + 0.95) / 2, from),
      box(half * 2 - 0.1, 0.1, 0.06, 0, high - 0.1, to - 0.03),
      box(0.07, high - floor - 0.1, 0.06, -half + 0.05, (high + floor) / 2, to - 0.03),
      box(0.07, high - floor - 0.1, 0.06, half - 0.05, (high + floor) / 2, to - 0.03),
    ]),
    paint,
  );
  const tyre = wheel(0.36, 0.25, 8);
  add(
    merge([
      ...liners(cab, 0.72),
      ...[-1, 1].map((s) => tube(0.44, 0.42, s * 0.8, 0.4, BOX.wheel, 20)),
      box(1.9, 0.2, 4.6, 0, 0.5, 0.2),
      box(1.9, 0.2, 0.14, 0, 0.42, -2.83),
      box(1.28, 0.2, 0.05, 0, 0.74, -2.845),
      box(half * 2, 0.14, 0.24, 0, 0.5, to + 0.02),
      ...[-1, 1].flatMap((s) => [box(0.22, 0.3, 0.1, s * 1.14, 1.42, -1.72), box(0.1, 0.04, 0.05, s * 1.02, 1.36, -1.72), box(0.03, 0.04, 0.16, s * 1.005, 1.1, -0.95)]),
      box(0.03, 1.5, 0.05, 0, 1, from - 0.02),
    ]),
    dark,
  );
  const wheels = [-1, 1].flatMap((s) =>
    [cab.arches[0], BOX.wheel].map((z) => {
      const hub = new T.Group();
      hub.position.set(s * 0.89, 0.36, z);
      root.add(hub);
      add(merge([tyre.tire, tyre.disc]), dark, hub);
      add(tyre.rim, alloy, hub);
      return hub;
    }),
  );

  // Inside, only visible with the doors open.
  const ward = new T.Group();
  root.add(ward);
  const wall = new T.MeshStandardMaterial({ color: 0xe9eeec, roughness: 0.6, emissive: 0xdfeeff, emissiveIntensity: 0.32, side: T.BackSide });
  add(new T.BoxGeometry(half * 2 - 0.1, high - floor - 0.08, length - 0.08).translate(0, (high + floor) / 2 - 0.02, middle), wall, ward).castShadow = false;
  const fit = (color, list, emissive = 0) => (add(merge(list), new T.MeshStandardMaterial({ color, roughness: 0.65, emissive: color, emissiveIntensity: emissive }), ward).castShadow = false);
  fit(0x59636a, [box(half * 2 - 0.12, 0.03, length - 0.1, 0, floor + 0.02, middle)], 0.1);
  fit(0x256b58, [box(0.42, 0.14, 1.6, 0.78, floor + 0.45, 1.3), box(0.1, 0.5, 1.6, 0.96, floor + 0.78, 1.3)], 0.14);
  fit(0xc9d2d4, [box(0.4, 0.42, 1.5, 0.76, floor + 0.2, 1.3), box(0.3, 0.6, 2.6, -0.86, 2.12, 1.1), box(0.3, 0.75, 1.1, -0.86, floor + 0.4, 0)], 0.16);
  fit(0xd43b2c, [box(0.16, 0.3, 0.3, -0.88, floor + 1, 0.2), box(0.16, 0.22, 0.4, -0.88, floor + 0.95, 1.5)], 0.14);
  add(box(0.26, 0.03, 2.4, 0, high - 0.1, 1.2), new T.MeshBasicMaterial({ color: new T.Color(3, 3.3, 3.5) }), ward).castShadow = false;

  const doors = [-1, 1].map((side) => {
    const leaf = new T.Group(),
      wide = half - 0.035,
      tall = high - floor - 0.14;
    leaf.position.set(side * (half - 0.02), 0, to);
    const panel = new T.BoxGeometry(wide, tall, 0.045).translate((-side * wide) / 2, floor + tall / 2, 0.02);
    add(project(panel, (p) => 0.5 + (side * (half - 0.02) + p[0]) / (half * 2), (p) => (p[1] - floor) / tall), stern, leaf);
    add(box(wide - 0.06, tall - 0.06, 0.01, (-side * wide) / 2, floor + tall / 2, -0.01), wall.clone(), leaf).material.side = T.FrontSide;
    add(box(0.05, 0.2, 0.04, -side * (wide - 0.1), floor + 0.85, 0.055), dark, leaf);
    root.add(leaf);
    return { side, leaf };
  });

  const glow = new T.BoxGeometry();
  const lamp = (x, y, z, w, h, d) => {
    const mesh = new T.Mesh(glow, new T.MeshBasicMaterial());
    mesh.position.set(x, y, z);
    mesh.scale.set(w, h, d);
    root.add(mesh);
    return mesh;
  };
  add(merge([box(1.5, 0.05, 0.3, 0, 2.22, -1.05)]), dark);
  const blues = [-1, 1].flatMap((s) => [
    { s, j: 0, mesh: lamp(s * 0.16, 2.3, -1.05, 0.22, 0.12, 0.26) },
    { s, j: 1, mesh: lamp(s * 0.42, 2.3, -1.05, 0.26, 0.12, 0.26) },
    { s, j: 2, mesh: lamp(s * 0.67, 2.3, -1.05, 0.2, 0.12, 0.26) },
    { s, j: 1, mesh: lamp(s * 0.3, 0.75, -2.88, 0.17, 0.06, 0.03) },
    { s, j: 1, mesh: lamp(s * 0.86, high - 0.05, to + 0.02, 0.24, 0.1, 0.08) },
    { s, j: 1, mesh: lamp(s * (half + 0.045), high - 0.24, 0, 0.03, 0.09, 0.3) },
    { s, j: 1, mesh: lamp(s * (half + 0.045), high - 0.24, 2.2, 0.03, 0.09, 0.3) },
  ]);
  const fronts = [-1, 1].map((s) => lamp(s * 0.7, 0.84, -2.82, 0.36, 0.15, 0.06)),
    tails = [-1, 1].map((s) => lamp(s * 0.86, 0.53, to + 0.145, 0.3, 0.09, 0.02)),
    hazards = [-1, 1].flatMap((s) => [lamp(s * 0.93, 0.86, -2.76, 0.1, 0.12, 0.08), lamp(s * 0.6, 0.53, to + 0.145, 0.16, 0.09, 0.02)]);
  const shadow = new T.Mesh(new T.PlaneGeometry(2.2, 5.7).rotateX(-Math.PI / 2).translate(0, 0.019, 0), new T.MeshBasicMaterial({ color: 0x050817, transparent: true, opacity: 0.4, depthWrite: false }));
  root.add(shadow);
  root.visible = false;
  let spin = 0;
  return {
    root,
    draw(van, dt, time, day) {
      root.visible = true;
      root.position.set(van.x, 0, van.z);
      root.rotation.y = van.yaw;
      spin = (spin - (van.speed * dt) / 0.36) % (Math.PI * 2);
      for (const hub of wheels) hub.rotation.x = spin;
      ward.visible = van.doors > 0;
      for (const { side, leaf } of doors) leaf.rotation.y = side * 1.75 * van.doors;
      const beat = time * 2.15;
      for (const { s, j, mesh } of blues) {
        const t = (beat + (s > 0 ? 0.5 : 0)) % 1,
          on = van.active && (t < 0.128 || (t > 0.208 && t < 0.336));
        mesh.material.color.setHex(j === 0 ? 0xd3eeff : look.beacon).multiplyScalar(on ? 13 : 0.45);
      }
      for (const mesh of fronts) mesh.material.color.setHex(0xfff1d4).multiplyScalar(1.4 + 5 * (1 - day));
      for (const mesh of tails) mesh.material.color.setHex(0xff1018).multiplyScalar(van.speed < 3 ? 5 : 1.4);
      for (const mesh of hazards) mesh.material.color.setHex(0xff8e09).multiplyScalar(van.stage === "there" && Math.sin(time * 9) > 0 ? 6 : 0.4);
    },
  };
}

// The stretcher. It stands on the road, and folds its legs to go in.
function trolley() {
  const root = new T.Group(),
    legs = new T.Group(),
    alloy = new T.MeshStandardMaterial({ color: 0xd9dde0, metalness: 0.7, roughness: 0.35 }),
    make = (list, color, parent = root) => {
      const mesh = new T.Mesh(merge(list), color.isMaterial ? color : new T.MeshStandardMaterial({ color, roughness: 0.8 }));
      mesh.castShadow = mesh.receiveShadow = true;
      parent.add(mesh);
      return mesh;
    };
  root.add(legs);
  const cushion = (w, h, d, x, y, z, r) => new RoundedBoxGeometry(w, h, d, 3, r).translate(x, y, z);
  make([cushion(0.54, 0.09, 1.92, 0, 0.695, 0, 0.035)], 0x1c2f52);
  make([cushion(0.42, 0.07, 0.3, 0, 0.755, 0.78, 0.03)], 0xf2f2ee);
  make(
    [-1, 1].flatMap((s) => [
      tube(0.017, 2.0, s * 0.3, 0.64, 0, 10, "z"),
      tube(0.013, 0.9, s * 0.3, 0.86, 0.1, 8, "z"),
      box(0.02, 0.22, 0.02, s * 0.3, 0.75, -0.3),
      box(0.02, 0.22, 0.02, s * 0.3, 0.75, 0.5),
      tube(0.014, 0.22, s * 0.2, 0.93, 1.03, 8),
      box(0.02, 0.3, 0.02, s * 0.3, 0.79, 1.01),
    ]),
    alloy,
  );
  make(
    [-1, 1].flatMap((s) => [
      box(0.028, 0.76, 0.028, s * 0.25, 0.37, 0.34, 0.75),
      box(0.028, 0.76, 0.028, s * 0.25, 0.37, -0.34, -0.75),
      box(0.028, 0.76, 0.028, s * 0.25, 0.37, 0.34, -0.75),
      box(0.028, 0.76, 0.028, s * 0.25, 0.37, -0.34, 0.75),
    ]),
    alloy,
    legs,
  );
  make([-1, 1].flatMap((s) => [-0.62, 0.62].map((z) => tube(0.08, 0.04, s * 0.26, 0.08, z, 16))), 0x14171a, legs);
  // A blanket up to the chest, with two straps over it.
  const cover = new T.Group();
  root.add(cover);
  make([new T.CapsuleGeometry(0.2, 0.86, 6, 18).rotateX(Math.PI / 2).scale(1.18, 0.74, 1).translate(0, 0.84, -0.35)], 0xa9323a, cover);
  make([-0.62, -0.05].map((z) => tube(0.246, 0.05, 0, 0, 0, 24, "z").scale(1, 0.66, 1).translate(0, 0.84, z)), 0x15181c, cover);
  root.visible = false;
  return {
    root,
    draw(cot) {
      root.visible = true;
      root.position.set(cot.x, cot.y, cot.z);
      root.rotation.y = cot.yaw;
      // The wheels stay on the road, or on the floor of the ambulance.
      const up = cot.y / 0.35,
        foot = BOX.floor * up - cot.y;
      legs.position.y = foot;
      legs.scale.y = (0.64 - foot) / 0.64;
      cover.visible = !!cot.load;
    },
  };
}

export function ambulance(scene, rescue) {
  const van = vehicle(),
    cot = trolley(),
    bag = new T.Group();
  scene.add(van.root, cot.root, bag);
  for (const [color, list] of [
    [0x1f7a4b, [new RoundedBoxGeometry(0.44, 0.28, 0.24, 3, 0.05).translate(0, 0.14, 0)]],
    [0xe8eef0, [box(0.45, 0.035, 0.245, 0, 0.19, 0), box(0.12, 0.1, 0.01, 0, 0.13, -0.122)]],
    [0x14171a, [new T.TorusGeometry(0.09, 0.013, 8, 20, Math.PI).translate(0, 0.27, 0)]],
  ]) {
    const mesh = new T.Mesh(merge(list), new T.MeshStandardMaterial({ color, roughness: 0.8 }));
    mesh.castShadow = true;
    bag.add(mesh);
  }
  bag.visible = false;
  const medics = [0, 1].map(() => pedestrian(scene, "medic")),
    people = [0, 1].map((i) => ({ draw: pedestrian(scene, "driver" + i), who: null })),
    officers = [];
  // Whoever is hurt keeps the same face until they are gone.
  function face(v) {
    const pool = v.car.police ? officers : people;
    let slot = pool.find((s) => s.who === v) ?? pool.find((s) => !s.who);
    if (!slot) pool.push((slot = { draw: pedestrian(scene, v.car.police ? "police" : "driver" + (pool.length % 3)), who: null }));
    slot.who = v;
    return slot;
  }
  // Drawn while the game starts, out of sight below the road. Otherwise
  // the first ambulance would hold up the game while its shaders are built.
  let rehearsal = 20;
  const rehearse = (on) => {
    for (const { root } of [van, cot]) {
      root.visible = on;
      root.position.set(0, on ? -40 : 0, 0);
      root.traverse((o) => (o.frustumCulled = !on));
    }
  };
  return (dt, time, outdoors, day) => {
    if (rehearsal) {
      rehearse(--rehearsal > 0);
      if (rehearsal) return;
    }
    for (const slot of [...people, ...officers]) {
      if (slot.who && !rescue.victims.includes(slot.who)) slot.who = null;
      if (!slot.who) slot.draw(null, false, time);
    }
    for (const v of rescue.victims) face(v).draw(v, outdoors, time);
    medics.forEach((draw, i) => draw(rescue.medics[i], outdoors, time));
    if (rescue.van && outdoors) van.draw(rescue.van, dt, time, day);
    else van.root.visible = false;
    if (rescue.cot && outdoors && rescue.van?.doors > 0) cot.draw(rescue.cot);
    else cot.root.visible = false;
    // In the hand on the way, on the ground next to the patient after that.
    const [m] = rescue.medics;
    bag.visible = !!m && !m.hidden && outdoors;
    if (bag.visible) {
      const down = m.pose === "kneel",
        c = Math.cos(m.yaw),
        s = Math.sin(m.yaw),
        right = down ? 0.62 : 0.33,
        back = down ? 0.05 : 0.02;
      const spot = (m.bag ??= {});
      if (!down || !spot.down) Object.assign(spot, { x: m.x + right * c + back * s, z: m.z - right * s + back * c, yaw: m.yaw + (down ? 0.3 : Math.PI / 2), down });
      bag.position.set(spot.x, down ? 0.02 : 0.42, spot.z);
      bag.rotation.y = spot.yaw;
    }
  };
}
