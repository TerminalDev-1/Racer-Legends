import * as T from "three";
import { pedestrian } from "./pedestrian.js";
import { outdoors, roomCamera, strobes } from "./interior.js";
import { forge } from "./car.js";
import { models } from "./models.js";
import { currency } from "./world.js";

const W = 15,
  D = 11.5;
// Where each car stands: x, z and the way its nose points.
const spots = {
  apex: [0, -5.2, Math.PI + 0.6],
  vantor: [-9.4, 5.4, -2.1],
  legend: [9.4, 5.4, 2.1],
  brute: [-9.6, -0.4, -2.1],
  pike: [9.6, -0.4, 2.1],
  bramley: [-9.2, -6.4, -2.3],
  fenland: [9.2, -6.4, 2.3],
};
// Legends Motors: every car there is, on turntables, with its price beside it.
export function showroom(garage) {
  const scene = new T.Scene(),
    avatar = pedestrian(scene);
  scene.background = new T.Color(0x20262c);
  const cube = new T.BoxGeometry(),
    disc = new T.CylinderGeometry(0.5, 0.5, 1, 48);
  const m = (color, roughness = 0.7, metalness = 0) => new T.MeshStandardMaterial({ color, roughness, metalness });
  const white = m(0x7f888f, 0.85),
    black = m(0x14171a, 0.4),
    lime = new T.MeshBasicMaterial({ color: 0xcdf23c }),
    steel = m(0xb9c0c4, 0.25, 0.8),
    oak = m(0x9d754d, 0.5),
    glow = new T.MeshBasicMaterial({ color: new T.Color(2.4, 2.3, 2.15) });
  const make = (mat, x, y, z, w, h, d, geo = cube, yaw = 0) => {
    const o = new T.Mesh(geo, mat);
    o.position.set(x, y, z);
    o.scale.set(w, h, d);
    o.rotation.y = yaw;
    o.receiveShadow = true;
    scene.add(o);
    return o;
  };
  // Large polished tiles.
  const tile = document.createElement("canvas");
  tile.width = tile.height = 256;
  const pen = tile.getContext("2d");
  pen.fillStyle = "#5c6369";
  pen.fillRect(0, 0, 256, 256);
  // Soft mottling, so that the tiles do not look like plastic.
  for (let i = 0; i < 260; i++) {
    const r = 8 + ((i * 37) % 30),
      x = (i * 97.3) % 256,
      y = (i * 61.7 + (i % 7) * 19) % 256,
      spot = pen.createRadialGradient(x, y, 0, x, y, r);
    spot.addColorStop(0, i % 2 ? "rgba(255,255,255,.035)" : "rgba(20,26,32,.05)");
    spot.addColorStop(1, "rgba(0,0,0,0)");
    pen.fillStyle = spot;
    pen.fillRect(x - r, y - r, r * 2, r * 2);
  }
  pen.strokeStyle = "#3f464c";
  pen.lineWidth = 2;
  pen.strokeRect(0, 0, 256, 256);
  const tiles = new T.CanvasTexture(tile);
  tiles.colorSpace = T.SRGBColorSpace;
  tiles.wrapS = tiles.wrapT = T.RepeatWrapping;
  tiles.repeat.set(20, 16);
  tiles.anisotropy = 8;
  const floor = make(new T.MeshStandardMaterial({ map: tiles, roughness: 0.16, metalness: 0.1 }), 0, -0.05, 0, W * 2, 0.1, D * 2);
  floor.receiveShadow = true;
  make(white, 0, 3, -D - 0.1, W * 2, 6.4, 0.2);
  for (const s of [-1, 1]) {
    make(white, s * (W + 0.1), 3, 0, 0.2, 6.4, D * 2);
    make(black, s * (W - 0.02), 1.5, 0, 0.06, 3, D * 2);
    make(lime, s * (W - 0.05), 3.04, 0, 0.05, 0.05, D * 2);
  }
  make(black, 0, 6.1, 0, W * 2, 0.1, D * 2);
  // Rings of light over the cars, and strips down the middle.
  for (const [x, z] of Object.values(spots)) {
    const ring = make(glow, x, 5.3, z, 1, 1, 1, new T.TorusGeometry(1.9, 0.07, 8, 48));
    ring.rotation.x = Math.PI / 2;
    for (const s of [-1, 1]) make(black, x + s * 1.9, 5.7, z, 0.02, 0.8, 0.02);
  }
  for (const x of [-4.2, 4.2]) make(glow, x, 5.98, 1, 0.18, 0.04, 18);
  // The glass front, with the avenue outside.
  const street = new T.MeshBasicMaterial({ map: outdoors() });
  make(street, 0, 2.7, D + 0.6, -W * 2, 5.6, 0.02);
  for (let x = -W; x <= W; x += 3) make(black, x, 3, D, 0.12, 6.2, 0.16);
  make(black, 0, 5.75, D, W * 2, 0.5, 0.2);
  make(black, 0, 3.1, D, 3, 0.12, 0.18);
  for (const s of [-1, 1]) make(steel, s * 0.14, 1.2, D - 0.1, 0.05, 1, 0.05);
  // Name on the back wall.
  const title = document.createElement("canvas");
  title.width = 2048;
  title.height = 256;
  const t = title.getContext("2d");
  t.fillStyle = "#14171a";
  t.fillRect(0, 0, 2048, 256);
  t.fillStyle = "#cdf23c";
  t.font = "italic 900 190px Arial";
  t.textAlign = "center";
  t.fillText("///  LEGENDS MOTORS", 1024, 195, 1980);
  const titleMap = new T.CanvasTexture(title);
  titleMap.colorSpace = T.SRGBColorSpace;
  make(black, 0, 4.4, -D + 0.02, 17, 2.2, 0.06);
  const name = new T.Mesh(new T.PlaneGeometry(16, 2), new T.MeshBasicMaterial({ map: titleMap }));
  name.position.set(0, 4.4, -D + 0.07);
  scene.add(name);
  // Reception, with somebody behind it, and a place to wait.
  make(oak, 0, 0.55, -D + 2.0, 4.6, 1.1, 0.7);
  make(black, 0, 1.13, -D + 2.0, 4.8, 0.07, 0.85);
  make(lime, 0, 0.09, -D + 2.37, 4.6, 0.05, 0.03);
  make(black, 1.2, 1.45, -D + 1.9, 0.75, 0.46, 0.04);
  const staff = pedestrian(scene, "clerk"),
    seller = { x: -0.4, z: -D + 1.1, yaw: Math.PI, steps: 0, progress: 0, offset: 0 };
  for (const s of [-1, 1]) {
    make(black, s * 13.8, 0.35, -D + 1, 1.6, 0.5, 0.9);
    make(m(0x2f6b48, 0.9), s * 13.8, 1.1, -D + 1, 1.3, 1, 0.7, new T.SphereGeometry(0.5, 12, 10));
  }

  scene.add(new T.HemisphereLight(0xf7fbff, 0x6f6a64, 0.85));
  const sun = new T.DirectionalLight(0xfff1dc, 1.75);
  sun.position.set(5, 11, 7);
  sun.castShadow = true;
  sun.shadow.mapSize.set(2048, 2048);
  Object.assign(sun.shadow.camera, { left: -17, right: 17, top: 14, bottom: -14, near: 1, far: 30 });
  sun.shadow.bias = -0.0006;
  sun.shadow.radius = 5;
  scene.add(sun);

  // The cars, each with a board that turns to whoever reads it.
  const cars = models.map((model) => {
    const [x, z, yaw] = spots[model.id];
    const rig = forge(model.id);
    for (const b of rig.beams) b.color.setRGB(1.5, 1.45, 1.35);
    rig.light.color.setRGB(0.9, 0.05, 0.07);
    const table = make(black, x, 0.03, z, 5.7, 0.14, 5.7, disc);
    const rim = make(lime, x, 0.085, z, 1, 1, 1, new T.TorusGeometry(2.85, 0.025, 6, 64));
    rim.rotation.x = Math.PI / 2;
    table.receiveShadow = true;
    rig.root.position.set(x, 0.1, z);
    rig.root.rotation.y = yaw;
    scene.add(rig.root);
    const canvas = document.createElement("canvas");
    canvas.width = 512;
    canvas.height = 320;
    const map = new T.CanvasTexture(canvas);
    map.colorSpace = T.SRGBColorSpace;
    map.anisotropy = 8;
    // Beside the car, on the way in.
    const bx = x ? x - Math.sign(x) * 3.15 : 3.3,
      bz = z + (x ? 1.5 : 1.4);
    make(steel, bx, 0.6, bz, 0.05, 1.2, 0.05, disc);
    const card = new T.Mesh(new T.PlaneGeometry(0.86, 0.54), new T.MeshBasicMaterial({ map }));
    card.position.set(bx, 1.32, bz);
    card.rotation.set(-0.35, x ? -Math.sign(x) * 0.35 : 0, 0, "YXZ");
    scene.add(card);
    return { model, rig, x, z, yaw, canvas, map, at: { x: bx, z: bz } };
  });
  function cards() {
    for (const { model, canvas, map, rig } of cars) {
      const c = canvas.getContext("2d"),
        mine = garage.owns(model.id);
      rig.paint.color.setHex(garage.paint(model.id)[1]);
      c.fillStyle = "#101418";
      c.fillRect(0, 0, 512, 320);
      c.fillStyle = "#cdf23c";
      c.fillRect(0, 0, 12, 320);
      c.fillStyle = "#fff";
      c.font = "900 58px Arial";
      c.fillText(model.name, 38, 76, 450);
      c.fillStyle = "#aeb9c2";
      c.font = "30px Arial";
      c.fillText(model.kind, 38, 122, 450);
      c.fillText(model.top + " mph", 38, 172);
      c.fillStyle = mine ? "#cdf23c" : "#fff";
      c.font = "900 66px Arial";
      c.fillText(mine ? (garage.current === model ? "YOU DRIVE IT" : "YOURS") : currency + model.price, 38, 272, 450);
      map.needsUpdate = true;
    }
  }
  const flash = strobes(scene, []);
  const inCar = (c, x, z, pad = 0) => {
    const dx = x - c.x,
      dz = z - c.z,
      cos = Math.cos(c.yaw),
      sin = Math.sin(c.yaw);
    return Math.abs(dx * cos - dz * sin) < 1.3 + pad && Math.abs(dx * sin + dz * cos) < 2.62 + pad;
  };
  return {
    scene,
    reflections: 0.6,
    start: { x: 0, z: D - 1.7, yaw: 0 },
    allowed: (x, z) =>
      Math.abs(x) < W - 0.5 && z > -D + 2.9 && z < D - 0.5 && !cars.some((c) => inCar(c, x, z)) && !cars.some((c) => Math.hypot(x - c.at.x, z - c.at.z) < 0.3),
    spot(w) {
      if (w.z > D - 2.4 && Math.abs(w.x) < 1.6) return { id: "door", hint: "Leave Legends Motors" };
      let best,
        near = 2.2;
      for (const c of cars) {
        const d = Math.max(0, Math.hypot(w.x - c.x, w.z - c.z) - 2.3);
        if (d < near) {
          near = d;
          best = c;
        }
      }
      return best && { id: "car", model: best.model, hint: (garage.owns(best.model.id) ? "Your " : "Look at the ") + best.model.name };
    },
    enter() {
      cards();
    },
    // A colour somebody is only looking at.
    paint(id, color) {
      cars.find((c) => c.model.id === id)?.rig.paint.color.setHex(color);
    },
    refresh: cards,
    draw(w, cam, third, time, pitch, look, { day = 1, alarm }) {
      street.color.setRGB(0.06 + day * 0.8, 0.08 + day * 0.78, 0.17 + day * 0.72);
      avatar(w, third, time);
      staff(seller, true, time);
      flash(alarm, time);
      roomCamera(cam, w, third, pitch, look, [-W + 0.2, W - 0.2, -D + 0.2, D - 0.2], cars.map((c) => [c.x, c.z, 1.5, 1.5]));
    },
  };
}
