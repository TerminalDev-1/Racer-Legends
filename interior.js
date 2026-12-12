import * as T from "three";
import { pedestrian } from "./pedestrian.js";
import { businesses } from "./career.js";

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
  make(dark, 0, 2.4, 5.9, 12.4, 5, 0.2);
  make(timber, 0, 1.3, 5.72, 2.15, 2.65, 0.16);
  const metal = new T.MeshStandardMaterial({ color: 0xe1b87a, metalness: 0.4 });
  const cyl = new T.CylinderGeometry(0.5, 0.5, 1, 24);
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
          make(
            shelfColors[(j + q + 2 * k + 10) % 5],
            5.68 * side,
            0.69 + j * 0.66,
            k * 2.2 + 0.2 + q * 0.31,
            0.32,
            0.4,
            0.24,
          );
      }
    }
    for (let z of [1.25, 3.85]) {
      make(dark, side * 4, 0.39, z, 0.12, 0.78, 0.12);
      make(timber, side * 4, 0.8, z, 1.55, 0.1, 1.55, cyl);
      make(cream, side * 4, 0.99, z, 0.23, 0.34, 0.23, cyl);
      for (let i = 0; i < 7; i++)
        make(accent, side * 4, 1.26, z, 0.08, 0.42, 0.08, cyl).rotation.z =
          i * 0.43;
      for (let k of [-1, 1]) {
        make(dark, side * 4 + 0.87 * k, 0.25, z, 0.4, 0.5, 0.45);
        make(accent, side * 4 + 0.87 * k, 0.53, z, 0.52, 0.08, 0.52);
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
  const staff = pedestrian(scene);
  const clerk = { x: 0, z: -4, steps: 0, progress: 0, yaw: Math.PI, offset: 0 };
  return {
    scene,
    enter(style) {
      const b = businesses[style];
      accent.color.setHex(b.color);
      props.forEach((o, i) => {
        o.visible = style === 0 || style === 3 || style === 5;
        o.scale.y = 0.25 + 0.08 * (i % 3);
      });
      const ctx = canvas.getContext("2d");
      ctx.fillStyle = "#14212a";
      ctx.fillRect(0, 0, 1024, 256);
      ctx.textAlign = "center";
      ctx.fillStyle = "#fff2d1";
      ctx.font = "bold 92px Georgia";
      ctx.fillText(b.name, 512, 115, 960);
      ctx.fillStyle = "#e7bd86";
      ctx.font = "bold 38px Arial";
      ctx.fillText(b.items.join("    /    "), 512, 199, 980);
      map.needsUpdate = true;
    },
    draw(w, cam, third, time, pitch, look) {
      avatar(w, third, time);
      staff(clerk, true, time);
      const a = w.yaw + look;
      cam.position.set(w.x, 1.66 + w.bob, w.z);
      if (third) {
        const d = Math.min(
          3.45,
          (5.6 - Math.sign(Math.sin(a)) * w.x) /
            Math.max(0.001, Math.abs(Math.sin(a))),
          (5.55 - Math.sign(Math.cos(a)) * w.z) /
            Math.max(0.001, Math.abs(Math.cos(a))),
        );
        cam.position.set(w.x + d * Math.sin(a), 2.13, w.z + d * Math.cos(a));
      }
      cam.rotation.set(pitch - (third ? 0.24 : 0.04), a, 0, "YXZ");
      cam.fov = third ? 62 : 74;
      cam.updateProjectionMatrix();
    },
  };
}
