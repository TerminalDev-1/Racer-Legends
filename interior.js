import * as T from "three";
import { pedestrian } from "./pedestrian.js";
import { businesses } from "./career.js";
import { stock } from "./stock.js";

// Follow the player around a room without the camera leaving through a wall.
// `walls` gives the inside edges as [left, right, back, front].
export function roomCamera(cam, w, third, pitch, look, [left, right, back, front], tall = []) {
  const a = w.yaw + look,
    sin = Math.sin(a),
    cos = Math.cos(a);
  cam.position.set(w.x, 1.66 + w.bob, w.z);
  if (third) {
    // How far back the camera can go before it meets a wall.
    const room = (slope, edge) => (Math.abs(slope) < 0.001 ? Infinity : edge / slope);
    let d = Math.max(
      0.5,
      Math.min(3.45, room(sin, (sin > 0 ? right : left) - w.x), room(cos, (cos > 0 ? front : back) - w.z)),
    );
    // Or a piece of furniture that reaches up to it.
    const inside = (s) =>
      tall.some(([x, z, hw, hd]) => Math.abs(w.x + s * sin - x) < hw + 0.18 && Math.abs(w.z + s * cos - z) < hd + 0.18);
    for (let s = 0.5; s < d; s += 0.06) if (inside(s)) d = Math.max(0.5, s - 0.06);
    cam.position.set(w.x + d * sin, 2.13, w.z + d * cos);
  }
  cam.rotation.set(pitch - (third ? 0.24 : 0.04), a, 0, "YXZ");
  cam.fov = third ? 62 : 74;
  cam.updateProjectionMatrix();
}
// Two red lamps that flash while an alarm rings.
export function strobes(scene, spots) {
  const glass = new T.MeshBasicMaterial({ color: 0x3a0a08 });
  const lamps = spots.map(([x, y, z]) => {
    const dome = new T.Mesh(new T.SphereGeometry(0.11, 16, 12), glass);
    dome.position.set(x, y, z);
    const glow = new T.PointLight(0xff2a1a, 0, 13, 1.5);
    glow.position.set(x * 0.9, y - 0.25, z * 0.9);
    scene.add(dome, glow);
    return glow;
  });
  return (on, time) => {
    const lit = on && Math.sin(time * 11) > 0;
    glass.color.setRGB(lit ? 5 : 0.2, lit ? 0.35 : 0.04, lit ? 0.2 : 0.03);
    lamps.forEach((lamp, i) => (lamp.intensity = lit !== !!(i % 2) && on ? 34 : 0));
  };
}
// The bag the money goes into. `fill` runs from 0 to 1.
export function duffel(scene) {
  const bag = new T.Group();
  const cloth = new T.MeshStandardMaterial({ color: 0x20242b, roughness: 0.95 }),
    strap = new T.MeshStandardMaterial({ color: 0x8c7a55, roughness: 0.9 }),
    cash = new T.MeshStandardMaterial({ color: 0x7fa878, roughness: 0.9 }),
    band = new T.MeshStandardMaterial({ color: 0xe8e2cf, roughness: 0.9 });
  const add = (geo, m, x, y, z) => {
    const o = new T.Mesh(geo, m);
    o.position.set(x, y, z);
    o.castShadow = true;
    bag.add(o);
    return o;
  };
  const body = add(new T.CapsuleGeometry(0.15, 0.36, 8, 20), cloth, 0, 0.14, 0);
  body.rotation.z = Math.PI / 2;
  body.scale.set(1, 1, 0.92);
  for (const x of [-0.1, 0.1]) add(new T.TorusGeometry(0.13, 0.012, 8, 24, Math.PI), strap, x, 0.24, 0.03).rotation.y = Math.PI / 2;
  const notes = Array.from({ length: 9 }, (_, i) => {
    const stack = add(new T.BoxGeometry(0.15, 0.035, 0.075), cash, 0, 0, 0);
    const ribbon = new T.Mesh(new T.BoxGeometry(0.03, 0.037, 0.077), band);
    stack.add(ribbon);
    stack.rotation.y = (i * 0.7) % 0.6;
    return stack;
  });
  bag.visible = false;
  scene.add(bag);
  return {
    bag,
    // Bundles hop from the register, at `from`, into the bag one by one.
    show(on, fill = 0, from = [0.9, 0.25, 0]) {
      bag.visible = on;
      if (!on) return;
      notes.forEach((stack, i) => {
        const t = Math.max(0, Math.min(1, fill * 10 - i));
        stack.visible = t > 0;
        const rest = [((i % 3) - 1) * 0.13, 0.27 + Math.floor(i / 3) * 0.03, 0.015 * (i % 2)];
        stack.position.set(
          from[0] + (rest[0] - from[0]) * t,
          from[1] + (rest[1] - from[1]) * t + Math.sin(t * Math.PI) * 0.28,
          from[2] + (rest[2] - from[2]) * t,
        );
      });
    },
  };
}

// The avenue as seen through shop windows, out of focus.
export function outdoors() {
  const canvas = document.createElement("canvas");
  canvas.width = 512;
  canvas.height = 320;
  const c = canvas.getContext("2d");
  const sky = c.createLinearGradient(0, 0, 0, 200);
  sky.addColorStop(0, "#8fc3e8");
  sky.addColorStop(1, "#e2eef2");
  c.fillStyle = sky;
  c.fillRect(0, 0, 512, 320);
  c.filter = "blur(3px)";
  const block = (color, x, y, w, h) => {
    c.fillStyle = color;
    c.fillRect(x, y, w, h);
  };
  for (const [x, w, top, color] of [
    [-10, 120, 50, "#9aa7ad"],
    [118, 96, 92, "#b98f77"],
    [226, 130, 28, "#8798a5"],
    [368, 160, 74, "#c0b49f"],
  ]) {
    block(color, x, top, w, 180);
    for (let y = top + 12; y < 178; y += 17)
      for (let i = x + 8; i < x + w - 10; i += 16) block("#4c6172", i, y, 9, 10);
  }
  block("#d3cdbf", 0, 208, 512, 26);
  block("#5f666c", 0, 230, 512, 60);
  for (let x = 10; x < 512; x += 80) block("#e9e6da", x, 257, 42, 4);
  block("#cfc9bb", 0, 286, 512, 34);
  for (const x of [70, 318, 452]) {
    block("#7d6248", x, 120, 7, 98);
    c.fillStyle = "#4d8a4a";
    for (let i = 0; i < 7; i++) {
      c.beginPath();
      c.ellipse(x + 3 + Math.cos(i * 0.9) * 22, 116 + Math.sin(i * 0.9) * 12, 24, 8, i * 0.9, 0, 7);
      c.fill();
    }
  }
  const map = new T.CanvasTexture(canvas);
  map.colorSpace = T.SRGBColorSpace;
  return map;
}

export function interior() {
  const scene = new T.Scene(),
    avatar = pedestrian(scene);
  scene.background = new T.Color(0x283441);
  const timber = new T.MeshStandardMaterial({
    color: 0x986346,
    roughness: 0.52,
  });
  const dark = new T.MeshStandardMaterial({ color: 0x182327, roughness: 0.35 });
  const cream = new T.MeshStandardMaterial({ color: 0xe3d6bb });
  const accent = new T.MeshStandardMaterial({ color: 0x155952 });
  const lamp = new T.MeshBasicMaterial({ color: new T.Color(3, 2.1, 1.23) });
  const cube = new T.BoxGeometry();
  const make = (m, x, y, z, w, h, d, geo = cube) => {
    const o = new T.Mesh(geo, m);
    o.position.set(x, y, z);
    o.scale.set(w, h, d);
    scene.add(o);
    return o;
  };
  // Staggered oak boards in four close tones, with a rug up to the counter.
  const oak = [0xb88a62, 0xaa7c56, 0xc29770, 0xb1835c].map(
    (color) => new T.MeshStandardMaterial({ color, roughness: 0.42 }),
  );
  for (let i = -15; i <= 15; i++)
    for (let k = -2; k <= 2; k++)
      make(oak[(i * 5 + k * 3 + 90) % 4], i * 0.4, -0.065, k * 3 + (i & 1) * 1.1, 0.394, 0.13, 2.992);
  const rug = new T.MeshStandardMaterial({ color: 0x2f4650, roughness: 1 });
  make(cream, 0, 0.006, 1.6, 2.5, 0.016, 6.1);
  make(rug, 0, 0.01, 1.6, 2.34, 0.016, 5.94);
  make(accent, 0, 2.4, -5.85, 12.4, 5, 0.2);
  make(cream, 0, 4.85, 0, 12.4, 0.15, 12);
  const metal = new T.MeshStandardMaterial({ color: 0xe1b87a, metalness: 0.4 });
  const cyl = new T.CylinderGeometry(0.5, 0.5, 1, 24);
  // The front: a glazed double door between two shop windows on the street.
  make(cream, 0, 2.4, 5.9, 12.4, 5, 0.2);
  make(timber, 0, 0.45, 5.78, 12.2, 0.9, 0.06);
  make(accent, 0, 0.93, 5.76, 12.2, 0.06, 0.1);
  const street = new T.MeshBasicMaterial({ map: outdoors() });
  for (const s of [-1, 1]) {
    make(dark, s * 3.5, 2.2, 5.77, 3.5, 2.3, 0.05);
    make(street, s * 3.5, 2.2, 5.74, -3.34, 2.14, 0.02);
    for (const x of [-0.56, 0.56]) make(dark, s * 3.5 + x, 2.2, 5.725, 0.05, 2.14, 0.04);
    make(timber, s * 3.5, 1.03, 5.66, 3.6, 0.07, 0.26);
    make(timber, s * 0.6, 1.36, 5.72, 1.14, 2.72, 0.12);
    make(street, s * 0.6, 1.5, 5.655, -0.82, 2.1, 0.02);
    make(metal, s * 0.14, 1.3, 5.6, 0.035, 0.7, 0.05);
  }
  for (const x of [-1.22, 1.22]) make(dark, x, 1.42, 5.71, 0.1, 2.84, 0.2);
  make(dark, 0, 2.79, 5.71, 2.54, 0.1, 0.2);
  const light = new T.HemisphereLight(0xfff4e2, 0xc9a68c, 1.5);
  scene.add(light);
  // Ceiling panels light the room evenly, from the door to the shelves.
  const panel = new T.MeshBasicMaterial({ color: new T.Color(1.9, 1.75, 1.5) });
  for (const z of [0.6, 3.9]) {
    for (const x of [-2.7, 2.7]) make(panel, x, 4.76, z, 2.2, 0.04, 0.5);
    const glow = new T.PointLight(0xffecd2, 26, 14, 1.7);
    glow.position.set(0, 4.3, z);
    scene.add(glow);
  }
  const canvas = document.createElement("canvas");
  canvas.width = 1024;
  canvas.height = 256;
  const map = new T.CanvasTexture(canvas);
  map.colorSpace = T.SRGBColorSpace;
  make(new T.MeshBasicMaterial({ map }), 0, 3.1, -5.69, 5.4, 1.35, 0.03);
  const shelfColors = [cream, accent, metal, dark, timber];
  const products = stock(scene),
    generic = [], // the plain boxes, for shops without their own stock
    seating = [];
  for (const side of [-1, 1]) {
    make(cream, 6.1 * side, 2.4, 0, 0.2, 5, 12);
    for (let k = -2; k < 3; k++) {
      make(timber, 5.75 * side, 1.35, k * 2.2, 0.42, 2.7, 0.076);
      for (let j = 0; j < 4; j++) {
        make(
          dark,
          5.65 * side,
          0.46 + j * 0.66,
          k * 2.2 + 0.98,
          0.65,
          0.05,
          1.98,
        );
        for (let q = 0; q < 6; q++)
          generic.push(make(
            shelfColors[(j + q + 2 * k + 10) % 5],
            5.68 * side,
            0.69 + j * 0.66,
            k * 2.2 + 0.2 + q * 0.31,
            0.32,
            0.4,
            0.24,
          ));
      }
    }
    for (let z of [1.25, 3.85]) {
      seating.push(
      make(dark, side * 4, 0.39, z, 0.12, 0.78, 0.12),
      make(timber, side * 4, 0.8, z, 1.55, 0.1, 1.55, cyl),
      make(cream, side * 4, 0.99, z, 0.23, 0.34, 0.23, cyl),
      );
      for (let i = 0; i < 7; i++) {
        const stem = make(accent, side * 4, 1.26, z, 0.08, 0.42, 0.08, cyl);
        stem.rotation.z = i * 0.43;
        seating.push(stem);
      }
      for (let k of [-1, 1]) {
        seating.push(make(dark, side * 4 + 0.87 * k, 0.25, z, 0.4, 0.5, 0.45), make(accent, side * 4 + 0.87 * k, 0.53, z, 0.52, 0.08, 0.52));
      }
    }
    make(metal, side * 4.52, 2.1, -5.63, 0.09, 4.2, 0.15);
  }
  make(timber, 0, 0.58, -2.6, 8, 1.16, 1.25);
  make(dark, 0, 1.18, -2.6, 8.25, 0.13, 1.45);
  for (let i = -18; i <= 18; i++)
    make(accent, i * 0.212, 0.59, -1.955, 0.18, 1.01, 0.06);
  make(lamp, 0, 1.09, -1.905, 7.87, 0.025, 0.03);
  make(dark, 1.7, 1.5, -2.6, 0.16, 0.55, 0.13);
  make(dark, 1.7, 1.74, -2.6, 0.85, 0.54, 0.1);
  make(accent, 1.7, 1.74, -2.54, 0.79, 0.48, 0.03);
  for (let i = -1; i <= 1; i++) {
    const x = i * 3.35;
    make(dark, x, 4.12, -2.55, 0.04, 1.5, 0.04);
    make(
      metal,
      x,
      3.45,
      -2.55,
      0.64,
      0.38,
      0.64,
      new T.CylinderGeometry(0.22, 0.5, 1, 24),
    );
    make(lamp, x, 3.23, -2.55, 0.58, 0.07, 0.58, cyl);
    const bulb = new T.PointLight(0xffdfac, 14, 10);
    bulb.position.set(x, 3, -2.45);
    scene.add(bulb);
  }
  const props = [];
  for (let j = 0; j < 8; j++)
    props.push(make(cream, -3.5 + j * 0.29, 1.41, -2.5, 0.22, 0.34, 0.22, cyl));
  const staff = pedestrian(scene, "clerk");
  // Two people doing their shopping.
  const shoppers = [
    { draw: pedestrian(scene, "driver2"), w: { x: -2.98, z: 2.45, yaw: Math.PI / 2 - 0.35, steps: 0, progress: 0, offset: 0, pose: "phone" } },
    { draw: pedestrian(scene, "driver1"), w: { x: 2.95, z: 1.3, yaw: -Math.PI / 2, steps: 0, progress: 0, offset: 0, pose: "" } },
  ];
  const flash = strobes(scene, [
    [-5.3, 4.3, -5.1],
    [5.3, 4.3, 5.1],
  ]);
  const loot = duffel(scene);
  loot.bag.position.set(0.55, 1.25, -2.45);
  const clerk = { x: 0, z: -4, steps: 0, progress: 0, yaw: Math.PI, offset: 0 };
  return {
    scene,
    allowed: (x, z) =>
      Math.abs(x) < 5.08 && z > -1.44 && z < 4.93 && !(Math.abs(x) > 2.52 && z > 0.19),
    // What can be done from here.
    spot: (w) => (w.z < 0.5 && Math.abs(w.x) < 4 ? { id: "counter" } : null),
    enter({ style }) {
      const b = businesses[style];
      accent.color.setHex(b.color);
      products.fill(b);
      for (const o of generic) o.visible = !b.shelves;
      for (const o of seating) o.visible = !b.shelves || b.islands === "cafe";
      props.forEach((o, i) => {
        o.visible = style === 0 || style === 3 || style === 5;
        o.scale.y = 0.25 + 0.08 * (i % 3);
      });
      const ctx = canvas.getContext("2d");
      ctx.fillStyle = b.sign ? (b.band ?? "#" + b.color.toString(16).padStart(6, "0")) : "#14212a";
      ctx.fillRect(0, 0, 1024, 256);
      ctx.textAlign = "center";
      ctx.fillStyle = b.ink ?? "#fff2d1";
      ctx.font = b.font ?? "bold 92px Georgia";
      ctx.fillText(b.sign ?? b.name, 512, 122, 960);
      ctx.fillStyle = b.ink ?? "#e7bd86";
      ctx.font = "bold 38px Arial";
      ctx.fillText(b.items.join("    /    "), 512, 199, 980);
      map.needsUpdate = true;
    },
    draw(w, cam, third, time, pitch, look, { alarm, bagging = 0, scared, day = 1 }) {
      street.color.setRGB(0.1 + day * 1.15, 0.13 + day * 1.1, 0.24 + day);
      avatar(w, third, time);
      clerk.pose = scared ? "surrender" : "";
      clerk.z += ((scared ? -4.55 : -4) - clerk.z) * 0.08;
      staff(clerk, true, time);
      for (const { draw, w: customer } of shoppers) {
        // They put their hands up as well, and turn to look.
        if (!customer.calm) customer.calm = { pose: customer.pose, yaw: customer.yaw };
        customer.pose = scared ? "surrender" : customer.calm.pose;
        const near = Math.hypot(w.x - customer.x, w.z - customer.z) < 1.6;
        const want = scared ? Math.atan2(customer.x - w.x, customer.z - w.z) : customer.calm.yaw + 0.22 * Math.sin(time * 0.4 + customer.x);
        customer.yaw += Math.atan2(Math.sin(want - customer.yaw), Math.cos(want - customer.yaw)) * 0.06;
        draw(near && !third ? null : customer, true, time);
      }
      flash(alarm, time);
      loot.bag.position.x = w.x + 0.42;
      loot.show(bagging > 0, bagging, [1.7 - loot.bag.position.x, 0.25, -0.1]);
      roomCamera(cam, w, third, pitch, look, [-5.6, 5.6, -5.55, 5.55]);
    },
  };
}
