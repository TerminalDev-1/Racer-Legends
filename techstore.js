import * as T from "three";
import { RoundedBoxGeometry } from "three/addons/geometries/RoundedBoxGeometry.js";
import { pedestrian } from "./pedestrian.js";
import { roomCamera } from "./interior.js";
import { computers, deviceMesh } from "./computers.js";
import { currency } from "./world.js";

const W = 14,
  D = 12;
// A canvas made into a texture.
function paint(w, h, draw) {
  const c = document.createElement("canvas");
  c.width = w;
  c.height = h;
  draw(c.getContext("2d"), w, h);
  const map = new T.CanvasTexture(c);
  map.colorSpace = T.SRGBColorSpace;
  map.anisotropy = 8;
  return map;
}
// The Apple Store and the Microsoft Store on Eden Walk. Walk up to a table and
// press F to look at what is on it; what you buy goes to the desk at home.
// `kind` is "apple" or "microsoft"; `machines` knows what you own.
export function techStore(kind, machines) {
  const apple = kind === "apple",
    name = apple ? "Apple Store" : "Microsoft Store";
  const scene = new T.Scene(),
    avatar = pedestrian(scene);
  scene.background = new T.Color(apple ? 0xe9e7e2 : 0x1c2024);
  const cube = new T.BoxGeometry(),
    cyl = new T.CylinderGeometry(0.5, 0.5, 1, 24),
    ball = new T.SphereGeometry(0.5, 20, 14);
  const m = (color, roughness = 0.7, metalness = 0) => new T.MeshStandardMaterial({ color, roughness, metalness });
  const glow = (r, g, b) => new T.MeshBasicMaterial({ color: new T.Color(r, g, b) });
  const make = (mat, x, y, z, w, h, d, geo = cube, shadow = true) => {
    const o = new T.Mesh(geo, mat);
    o.position.set(x, y, z);
    o.scale.set(w, h, d);
    o.castShadow = shadow;
    o.receiveShadow = true;
    scene.add(o);
    return o;
  };
  const solid = []; // [x, z, half width, half depth]
  const H = apple ? 5.6 : 5.2;

  // Floor: pale stone in one, light oak boards in the other.
  const floorMap = paint(512, 512, (p, w, h) => {
    p.fillStyle = apple ? "#d8d4cb" : "#c9b89d";
    p.fillRect(0, 0, w, h);
    if (apple) {
      for (let i = 0; i < 4; i++)
        for (let j = 0; j < 4; j++) {
          p.fillStyle = `rgba(${(i * 31 + j * 17) % 2 ? "255,255,255" : "120,110,95"},0.05)`;
          p.fillRect(i * 128 + 2, j * 128 + 2, 124, 124);
        }
      p.strokeStyle = "#c3bdb1";
      p.lineWidth = 3;
      for (let k = 0; k <= 512; k += 128) {
        p.beginPath();
        p.moveTo(k, 0);
        p.lineTo(k, 512);
        p.moveTo(0, k);
        p.lineTo(512, k);
        p.stroke();
      }
    } else {
      for (let row = 0; row < 16; row++) {
        const y = row * 32;
        for (let x = -((row * 97) % 200); x < 512; x += 200) {
          p.fillStyle = ["#cdb99b", "#c4af90", "#d3c1a4", "#bfa98a"][(row + Math.floor(x / 200) + 8) % 4];
          p.fillRect(x + 1, y + 1, 198, 30);
        }
      }
    }
  });
  floorMap.wrapS = floorMap.wrapT = T.RepeatWrapping;
  floorMap.repeat.set(apple ? 7 : 5, apple ? 6 : 5);
  make(new T.MeshStandardMaterial({ map: floorMap, roughness: apple ? 0.25 : 0.5 }), 0, -0.05, 0, W * 2, 0.1, D * 2, cube, false);

  // Walls and ceiling.
  const wall = m(apple ? 0xf3f2ef : 0xf1f2f3, 0.9),
    dark = m(0x23272b, 0.6);
  make(wall, 0, H / 2, -D - 0.1, W * 2, H, 0.2, cube, false);
  for (const s of [-1, 1]) make(wall, s * (W + 0.1), H / 2, 0, 0.2, H, D * 2, cube, false);
  make(wall, 0, H / 2, D + 0.1, W * 2, H, 0.2, cube, false);
  // The glass front with the street behind it, and the doors.
  const street = glow(0.75, 0.82, 0.88);
  make(street, 0, 2.4, D - 0.02, W * 2 - 2, 4.4, 0.02, cube, false);
  for (let x = -W + 1; x <= W - 1; x += 3.4) make(m(0x9aa0a5, 0.3, 0.8), x, 2.4, D - 0.06, 0.08, 4.4, 0.08);
  make(m(0x9aa0a5, 0.3, 0.8), 0, 4.62, D - 0.06, W * 2 - 2, 0.1, 0.1);
  if (apple) {
    // A ceiling that glows like a lightbox, between oak beams.
    make(glow(1.35, 1.33, 1.28), 0, H - 0.02, 0, W * 2, 0.04, D * 2, cube, false);
    for (let x = -W + 1.2; x < W; x += 2.4) make(m(0xb08454, 0.6), x, H - 0.25, 0, 0.18, 0.46, D * 2, cube, false);
  } else {
    make(m(0x2a2e33, 0.8), 0, H, 0, W * 2, 0.08, D * 2, cube, false);
    for (let z = -D + 2; z < D; z += 3) make(glow(1.6, 1.6, 1.62), 0, H - 0.08, z, W * 2 - 3, 0.05, 0.22, cube, false);
  }

  // The big screen across the back wall.
  const screenMap = paint(1024, 384, (p, w, h) => {
    if (apple) {
      const g = p.createLinearGradient(0, 0, w, h);
      g.addColorStop(0, "#1d1f2b");
      g.addColorStop(0.5, "#4b2d6f");
      g.addColorStop(1, "#e2884f");
      p.fillStyle = g;
      p.fillRect(0, 0, w, h);
      p.fillStyle = "#fff";
      p.textAlign = "center";
      p.font = "600 64px Helvetica, Arial";
      p.fillText("Today at the store", w / 2, 170);
      p.font = "34px Helvetica, Arial";
      p.fillText("Free sessions on photo, music and making things", w / 2, 236);
    } else {
      const tiles = ["#e8553e", "#7fba3a", "#2aa3e8", "#f6b92b", "#6d3fc9", "#0f7b8c"];
      for (let i = 0; i < 8; i++)
        for (let j = 0; j < 3; j++) {
          const g = p.createLinearGradient(i * 128, j * 128, i * 128 + 128, j * 128 + 128);
          g.addColorStop(0, tiles[(i + j * 3) % 6]);
          g.addColorStop(1, tiles[(i + j * 3 + 2) % 6]);
          p.fillStyle = g;
          p.fillRect(i * 128 + 3, j * 128 + 3, 122, 122);
        }
      p.fillStyle = "rgba(10,12,16,.55)";
      p.fillRect(0, 130, w, 124);
      p.fillStyle = "#fff";
      p.textAlign = "center";
      p.font = "600 60px Segoe UI, Arial";
      p.fillText("Play. Create. Get it done.", w / 2, 210);
    }
  });
  const wallScreen = new T.MeshBasicMaterial({ map: screenMap, color: new T.Color(1.2, 1.2, 1.2) });
  make(dark, 0, 2.9, -D + 0.08, apple ? 12.4 : 18.4, apple ? 4.8 : 4.6, 0.12);
  make(wallScreen, 0, 2.9, -D + 0.15, apple ? 12 : 18, apple ? 4.5 : 4.3, 0.01, cube, false);

  // Tables, each with one kind of computer on it, facing the door.
  const range = computers.filter((c) => c.store === kind);
  const tables = apple
    ? [
        { x: -6.6, z: 4.2, product: range[0] },
        { x: 6.6, z: 4.2, product: range[1] },
        { x: -6.6, z: -3.4, product: range[2] },
      ]
    : [
        { x: -5.2, z: 4.4, product: range[0] },
        { x: 5.2, z: 4.4, product: range[1] },
        { x: 6.4, z: -4.6, product: range[2], gaming: true },
      ];
  const top = apple ? m(0xc49a6c, 0.45) : m(0xf6f7f8, 0.35),
    legs = apple ? m(0x8a6a48, 0.6) : m(0xc6cbcf, 0.4, 0.4);
  const price = (product, x, z) => {
    const map = paint(256, 96, (p, w, h) => {
      p.fillStyle = apple ? "#ffffff" : "#20252a";
      p.fillRect(0, 0, w, h);
      p.fillStyle = apple ? "#1d1d1f" : "#ffffff";
      p.font = "600 30px Arial";
      p.fillText(product.name, 16, 40, 224);
      p.font = "26px Arial";
      p.fillStyle = apple ? "#6e6e73" : "#9fb3c4";
      p.fillText("From " + currency + product.price, 16, 78);
    });
    const card = make(new T.MeshBasicMaterial({ map }), x, 1.02, z, 0.36, 0.135, 0.01, cube, false);
    card.rotation.x = -0.5;
  };
  for (const t of tables) {
    const long = t.gaming ? 3.2 : 5.6,
      deep = t.gaming ? 1.3 : 1.5;
    if (apple) {
      make(top, t.x, 0.9, t.z, long, 0.07, deep, new RoundedBoxGeometry(1, 1, 1, 2, 0.02));
      for (const e of [-1, 1]) make(legs, t.x + e * (long / 2 - 0.4), 0.43, t.z, 0.1, 0.86, deep - 0.3);
      make(legs, t.x, 0.2, t.z, long - 0.8, 0.06, 0.08);
    } else {
      make(top, t.x, 0.9, t.z, long, 0.06, deep);
      make(m(0xdfe3e6, 0.5), t.x, 0.44, t.z, long - 0.4, 0.86, deep - 0.4);
      make(glow(0.3, 0.9, 1.6), t.x, 0.06, t.z + deep / 2 - 0.19, long - 0.4, 0.02, 0.02, cube, false);
    }
    solid.push([t.x, t.z, long / 2, deep / 2]);
    const count = t.gaming ? 1 : t.product.form === "allinone" ? 3 : 4;
    for (let k = 0; k < count; k++) {
      const device = deviceMesh(t.product);
      const along = count === 1 ? -0.45 : (k - (count - 1) / 2) * (long / count);
      device.position.set(t.x + along, 0.935, t.z + (t.product.form === "allinone" ? -0.15 : 0.05));
      if (t.gaming) device.children.filter((c) => c.userData.floor).forEach((c) => c.position.set(2.3, -0.935, 0));
      scene.add(device);
    }
    price(t.product, t.x + long / 2 - 0.45, t.z + deep / 2 - 0.12);
    if (t.gaming) {
      // A racing seat in front of the gaming PC: bucket cushion with side
      // bolsters, a winged back with a headrest, arms and a five-star base.
      const seat = m(0x15171a, 0.7),
        trim = m(0x2aa3e8, 0.6),
        chrome = m(0x2b2f33, 0.35, 0.7),
        soft = new RoundedBoxGeometry(1, 1, 1, 3, 0.18),
        cx = t.x - 0.45,
        cz = t.z + 1.25;
      make(seat, cx, 0.5, cz, 0.54, 0.11, 0.52, soft);
      for (const k of [-1, 1]) {
        make(seat, cx + k * 0.25, 0.57, cz, 0.09, 0.12, 0.5, soft);
        make(seat, cx + k * 0.27, 1.02, cz + 0.27, 0.1, 0.78, 0.13, soft);
        make(chrome, cx + k * 0.3, 0.64, cz - 0.02, 0.04, 0.18, 0.04);
        make(seat, cx + k * 0.3, 0.74, cz - 0.04, 0.08, 0.04, 0.3, soft);
      }
      make(seat, cx, 1.0, cz + 0.3, 0.46, 0.84, 0.1, soft);
      make(seat, cx, 1.52, cz + 0.29, 0.32, 0.22, 0.11, soft);
      make(trim, cx, 1.0, cz + 0.245, 0.12, 0.72, 0.012);
      make(trim, cx, 0.556, cz, 0.12, 0.012, 0.44);
      make(chrome, cx, 0.3, cz, 0.06, 0.38, 0.06, cyl);
      for (let k = 0; k < 5; k++) {
        const a = (k / 5) * Math.PI * 2,
          leg = make(chrome, cx + Math.sin(a) * 0.15, 0.09, cz + Math.cos(a) * 0.15, 0.05, 0.035, 0.3);
        leg.rotation.y = a;
        make(seat, cx + Math.sin(a) * 0.29, 0.035, cz + Math.cos(a) * 0.29, 0.06, 0.06, 0.06, ball);
      }
      solid.push([cx, cz + 0.1, 0.35, 0.35]);
    }
  }

  if (apple) {
    // Fig trees in white planters down the middle, shelves of accessories
    // along the walls, and the support bar at the back.
    const pot = m(0xf5f4f1, 0.5),
      leaf = m(0x47703c, 0.8),
      bark = m(0x6b5a49, 0.8);
    for (const [x, z] of [[-2.6, 6.4], [2.6, 6.4], [-2.6, -1], [2.6, -1]]) {
      make(pot, x, 0.4, z, 1, 0.8, 1, new RoundedBoxGeometry(1, 1, 1, 2, 0.05));
      make(bark, x, 1.6, z, 0.12, 1.8, 0.12, cyl);
      for (let k = 0; k < 7; k++) make(leaf, x + Math.cos(k * 2.4) * 0.45, 2.5 + (k % 3) * 0.32, z + Math.sin(k * 2.4) * 0.45, 0.9, 0.7, 0.9, ball);
      solid.push([x, z, 0.55, 0.55]);
    }
    for (const s of [-1, 1]) {
      make(m(0xc49a6c, 0.5), s * (W - 0.3), 1.6, 0, 0.5, 3.2, 14);
      for (let y = 0.6; y < 3; y += 0.6)
        for (let z = -6.5; z <= 6.5; z += 0.55)
          make(m([0xe8553e, 0x2a8ee8, 0xf2f2f0, 0x1d1d1f, 0x7fba3a, 0xf6b92b][Math.abs(Math.round(z * 7 + y * 3)) % 6], 0.6), s * (W - 0.55), y + 0.14, z, 0.14, 0.26, 0.36);
      solid.push([s * (W - 0.3), 0, 0.4, 7.2]);
    }
    make(top, 6.2, 0.95, -8.2, 6, 0.08, 1.2, new RoundedBoxGeometry(1, 1, 1, 2, 0.02));
    make(m(0xe9e6df, 0.6), 6.2, 0.47, -8.2, 5.8, 0.92, 0.9);
    solid.push([6.2, -8.2, 3, 0.7]);
    for (const x of [4.4, 6.2, 8]) {
      make(m(0x6e6e73, 0.4, 0.5), x, 0.38, -7.2, 0.06, 0.76, 0.06, cyl);
      make(m(0x2c2c2e, 0.6), x, 0.78, -7.2, 0.42, 0.06, 0.42, cyl);
    }
  } else {
    // A mezzanine along the left wall, with a glass rail and a stair up to it:
    // the store goes back further than it looks from the street.
    const slab = m(0xeef0f2, 0.5);
    make(slab, -W + 2.6, 3.0, -1, 5.2, 0.3, 20);
    make(dark, -W + 2.6, 2.83, -1, 5.24, 0.05, 20.04, cube, false);
    make(new T.MeshStandardMaterial({ color: 0xbfd6e2, transparent: true, opacity: 0.25, roughness: 0.05 }), -W + 5.22, 3.65, -1, 0.04, 1, 20, cube, false);
    make(m(0x9aa1a6, 0.3, 0.8), -W + 5.22, 4.17, -1, 0.06, 0.06, 20);
    for (let z = -10.5; z <= 8.5; z += 2) make(m(0xd8dcdf, 0.4), -W + 5.0, 1.42, z, 0.24, 2.84, 0.24);
    for (let k = 0; k < 10; k++) make(m(0xd8dcdf, 0.5), -W + 6.1, 0.15 + k * 0.3, 9.4 - k * 0.32, 1.2, 0.3, 0.32);
    solid.push([-W + 2.6, -1, 2.7, 10.2], [-W + 6.1, 7.9, 0.7, 1.8]);
    // Up there: a row of Surface devices on a long bench you can see from below.
    for (let k = 0; k < 6; k++) {
      const p = deviceMesh(range[k % 2]);
      p.position.set(-W + 3.6, 3.95, -9 + k * 3.2);
      p.rotation.y = Math.PI / 2;
      scene.add(p);
    }
    make(m(0xf6f7f8, 0.4), -W + 3.6, 3.6, -1, 1.2, 0.06, 19);
    // A display wall of colour cases and accessories on the right.
    make(m(0xffffff, 0.6), W - 0.25, 2.2, 6, 0.4, 3.6, 8);
    for (let y = 0.8; y < 3.8; y += 0.55)
      for (let z = 2.6; z <= 9.4; z += 0.5)
        make(m([0xe8553e, 0x7fba3a, 0x2aa3e8, 0xf6b92b, 0x3a4046][Math.abs(Math.round(z * 5 + y * 7)) % 5], 0.5), W - 0.5, y, z, 0.1, 0.32, 0.3);
    solid.push([W - 0.25, 6, 0.4, 4.1]);
    // A lounge of soft seats in front of the big screen.
    for (const x of [-3, 0, 3]) {
      make(m(0x2aa3e8, 0.9), x, 0.25, -6.5, 1.4, 0.5, 1.4, new RoundedBoxGeometry(1, 1, 1, 3, 0.18));
      solid.push([x, -6.5, 0.75, 0.75]);
    }
  }

  // Staff.
  const staff = [pedestrian(scene, "clerk"), pedestrian(scene, "clerk")],
    people = apple
      ? [{ x: -3.9, z: 3.5, yaw: Math.PI / 2 }, { x: 6.2, z: -9.2, yaw: 0 }]
      : [{ x: -1.8, z: 5.2, yaw: -Math.PI / 2 }, { x: 4.4, z: -3.4, yaw: Math.PI * 0.8 }];
  for (const p of people) Object.assign(p, { steps: 0, progress: 0, offset: 0 });

  const ambient = new T.HemisphereLight(0xffffff, apple ? 0xcfc6b5 : 0x5b5f66, apple ? 1.5 : 1.15);
  scene.add(ambient);
  const key = new T.DirectionalLight(0xffffff, apple ? 1.2 : 1.4);
  key.position.set(4, 9, 6);
  key.castShadow = true;
  key.shadow.mapSize.set(1024, 1024);
  Object.assign(key.shadow.camera, { left: -15, right: 15, top: 13, bottom: -13, near: 1, far: 30 });
  key.shadow.bias = -0.0006;
  scene.add(key);
  for (const t of tables) {
    const lamp = new T.PointLight(apple ? 0xfff6ea : 0xeaf4ff, 5, 9, 1.6);
    lamp.position.set(t.x, 3.6, t.z);
    scene.add(lamp);
  }

  const near = (w, t) => Math.abs(w.x - t.x) < (t.gaming ? 2.4 : 3.4) && w.z > t.z - 1.2 && w.z < t.z + (t.gaming ? 2.6 : 2.2);
  return {
    scene,
    reflections: apple ? 0.25 : 0.45,
    start: { x: 0, z: D - 1.7, yaw: 0 },
    welcome: apple ? " · Walk up to a table to look" : " · Surface, PCs and gaming",
    allowed: (x, z) =>
      Math.abs(x) < W - 0.5 &&
      z > -D + 0.6 &&
      z < D - 0.5 &&
      !solid.some(([a, b, w, d]) => Math.abs(x - a) < w + 0.3 && Math.abs(z - b) < d + 0.3),
    spot(w) {
      if (w.z > D - 2.4 && Math.abs(w.x) < 2) return { id: "door", hint: "Leave the " + name };
      const t = tables.find((t) => near(w, t));
      if (!t) return null;
      const mine = machines.owns(t.product.id);
      return { id: "product", product: t.product, hint: (mine ? "Your " : "Look at the ") + t.product.name + (mine ? "" : " · " + currency + t.product.price) };
    },
    enter() {},
    draw(w, cam, third, time, pitch, look) {
      avatar(w, third, time);
      staff.forEach((s, i) => s(people[i], true, time));
      roomCamera(cam, w, third, pitch, look, [-W + 0.2, W - 0.2, -D + 0.2, D - 0.2], solid.filter(([, , a, b]) => a > 1 || b > 1));
    },
  };
}
