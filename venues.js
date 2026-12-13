import * as T from "three";
import { forge } from "./car.js";
import { models } from "./models.js";
import { COURT, DEALER, NEWS, venue, venues } from "./career.js";

// The buildings that are more than a shop: the dealership, the Crown Court
// and the news station. Each takes a whole block and faces its avenue.
// `o` is the way out of the front door along x, -1 or 1.
export function civic(scene, { group, board, stone, round, lampHead }) {
  const doors = [],
    solid = [],
    stands = []; // cars on show outside
  const pane = new T.MeshStandardMaterial({ color: 0xa9cfdb, metalness: 0.55, roughness: 0.06, transparent: true, opacity: 0.3, depthWrite: false });
  const tiles = new T.MeshStandardMaterial({ roughness: 0.35 });
  const prism = new T.CylinderGeometry(0.5, 0.5, 1, 3, 1).rotateY(Math.PI / 2).rotateZ(Math.PI / 2); // a pediment, pointing up
  const dome = new T.SphereGeometry(0.5, 32, 16, 0, Math.PI * 2, 0, Math.PI / 2);
  const screen = new T.MeshBasicMaterial({ color: 0xffffff });

  for (const { style, x, z, side: o } of venues) {
    const g = group(x, z),
      { box, root, bulb, tree, finish } = g;
    const sheet = (w, h, u, y, v, turn) => {
      const m = new T.Mesh(new T.PlaneGeometry(w, h), pane);
      m.position.set(u, y, v);
      m.rotation.y = turn;
      m.userData.detail = true;
      root.add(m);
    };
    const sign = (text, y, u, w, h, color, ink, v = 0) => board(scene, text, x + o * u, y, z + v, w, h, (o * Math.PI) / 2, color, ink);
    const block = (u, v, w, l) => solid.push({ x: x + u, z: z + v, w: w / 2 + 0.35, l: l / 2 + 0.35 });
    let front;
    if (style === DEALER) {
      front = 27;
      // A glass hall, 40 m wide, with a forecourt of cars in front of it.
      box(0xaeb5b9, o * 9, 0.13, 0, 36, 0.06, 42, tiles);
      box(0x3a4047, o * 36, 0.115, 0, 17.6, 0.04, 60);
      box(0xf2f4f5, o * 7, 6.5, 0, 46, 0.7, 46);
      box(0x15181b, o * 7, 6.08, 0, 46.3, 0.14, 46.3);
      box(0xfff4df, o * 8, 5.98, 0, 30, 0.06, 36, bulb);
      box(0xeceff0, -o * 11, 3.1, 0, 4, 6, 42);
      for (const s of [-1, 1]) box(0xe4e8ea, -o * 1, 3.1, s * 20.6, 22, 6, 0.6);
      for (let v = -20; v <= 20; v += 5) if (Math.abs(v) > 2) box(0x2d3338, o * front, 3.1, v, 0.16, 6, 0.16);
      for (const s of [-1, 1]) {
        box(0x2d3338, o * front, 2.7, s * 1.7, 0.22, 5.2, 0.22);
        box(0xc9cfd2, o * (front + 0.16), 1.25, s * 0.16, 0.07, 1.1, 0.06);
        sheet(18.6, 6, o * front, 3.1, s * 11.2, (o * Math.PI) / 2);
        sheet(17, 6, o * 18.5, 3.1, s * 20.4, s > 0 ? 0 : Math.PI);
      }
      sheet(3.4, 5.2, o * front, 2.7, 0, (o * Math.PI) / 2);
      box(0x2d3338, o * front, 5.35, 0, 0.24, 0.16, 3.6);
      sign("LEGENDS   MOTORS", 7.9, 29.4, 24, 2.1, "#0d0f12", "#cdf23c");
      box(0x1a1d20, o * 29.2, 7.9, 0, 0.3, 2.3, 24.4);
      // Flags and low walls along the pavement.
      for (const v of [-30, -22, 22, 30]) {
        box(0xd7dcde, o * 45, 3.6, v, 0.12, 7.2, 0.12);
        box(Math.abs(v) > 25 ? 0xcdf23c : 0xff5a00, o * 45, 5.7, v + 0.62, 0.05, 2.6, 1.1);
      }
      for (const s of [-1, 1]) {
        box(0xb9b3a6, o * 45.6, 0.4, s * 17, 0.5, 0.55, 20);
        for (let k = 0; k < 4; k++) tree(-o * 34, s * (8 + k * 10));
      }
      block(o * 6, 0, 42, 41.5);
      // Four outside, three behind the glass.
      const show = ["apex", "brute", "fenland", "pike", "bramley", "vantor", "legend"];
      show.forEach((id, i) => {
        const out = i < 4,
          u = o * (out ? 37.5 : 21.5),
          v = [-8.5, 9, 16.5, -16, -13, 7.5, 14.5][i];
        if (out) block(u, v, 5.6, 4.6);
        stands.push({ id, i, x: x + u, z: z + v, y: out ? 0.14 : 0.2, yaw: (o * -Math.PI) / 2 + (out ? 0.5 : 0.35) * (v > 0 ? -1 : 1) });
        if (!out) box(0xc7ccd0, u, 0.17, v, 5.4, 0.08, 5.4, stone, round);
      });
    } else if (style === COURT) {
      front = 21;
      const pale = 0xe2d9c4,
        shade = 0xcabfa6;
      // Steps, a portico of eight columns and a dome.
      for (let i = 0; i < 7; i++) box(i % 2 ? 0xd2c8b2 : 0xdcd3be, o * (27.5 - i * 0.85), 0.1 + i * 0.07, 0, 17 - i * 0.2, 0.14 + i * 0.1, 46 - i * 1.4);
      box(pale, -o * 4, 8, 0, 44, 16, 66);
      for (const y of [0.9, 8.3, 15.7]) box(shade, -o * 4, y, 0, 45, 0.7, 67);
      for (const s of [-1, 1])
        for (let k = 0; k < 3; k++)
          for (const y of [4.4, 11.9]) {
            const v = s * (20.2 + k * 4.7);
            box(0xf0e9d8, o * 18.1, y, v, 0.3, 4.7, 2.5);
            box(0x1b2932, o * 18.2, y, v, 0.3, 4.1, 1.9);
            box(0xd9cfb8, o * 18.32, y, v, 0.16, 4.1, 0.09);
            box(0xd9cfb8, o * 18.32, y + 0.5, v, 0.16, 0.09, 1.9);
            box(0xf0e9d8, o * 18.5, y + 2.6, v, 0.8, 0.3, 3);
          }
      box(shade, o * 23.5, 12.9, 0, 11.5, 1.5, 36);
      box(pale, o * 23.5, 14.1, 0, 12.4, 0.9, 37.6);
      box(pale, o * 23.5, 15.55, 0, 12, 5.4, 41.6, stone, prism);
      for (let k = 0; k < 8; k++) {
        const v = -15.4 + k * 4.4;
        box(0xeae2cf, o * 27.4, 6.6, v, 1.75, 11.4, 1.75, stone, round);
        box(0xd6ccb4, o * 27.4, 1.05, v, 2.3, 0.5, 2.3, stone, round);
        box(0xd6ccb4, o * 27.4, 12.05, v, 2.3, 0.45, 2.3);
      }
      box(pale, -o * 6, 18.6, 0, 20, 5, 20, stone, round);
      for (let a = 0; a < 16; a++) box(0xf0e9d8, -o * 6 + 10.2 * Math.cos((a * Math.PI) / 8), 18.6, 10.2 * Math.sin((a * Math.PI) / 8), 0.8, 4.6, 0.8, stone, round);
      box(0x4f7a6c, -o * 6, 21, 0, 21, 17, 21, stone, dome);
      box(0xe2b64e, -o * 6, 30.4, 0, 1.6, 2.4, 1.6, stone, round);
      // Blind Justice, in gold, on top.
      box(0xe2b64e, -o * 6, 33, 0, 0.7, 3.4, 0.7, stone, round);
      box(0xe2b64e, -o * 6, 33.9, 0, 0.16, 0.16, 3.4);
      for (const s of [-1, 1]) box(0xe2b64e, -o * 6, 33.2, s * 1.6, 0.7, 0.1, 0.7, stone, round);
      // The doors and the name above them.
      box(0x3a2417, o * 18.2, 4, 0, 0.5, 6.4, 4.4);
      box(0xf0e9d8, o * 18.15, 4.2, 0, 0.4, 7.2, 5.4);
      for (const s of [-1, 1]) {
        box(0x55341f, o * 18.5, 3.9, s * 1.08, 0.12, 5.8, 1.9);
        box(0xd9a441, o * 18.6, 3.4, s * 0.2, 0.14, 0.5, 0.1);
        box(0x23282c, o * 30.5, 2.4, s * 17.4, 0.22, 4.4, 0.22);
        box(0xffe7b8, o * 30.5, 4.9, s * 17.4, 0.7, 0.8, 0.7, bulb);
      }
      sign(venue(COURT).name.toUpperCase().replace(" ", "   "), 12.92, 29.35, 17, 1.25, "#cabfa6", "#3b3428");
      block(-o * 4, 0, 44.5, 66.5);
      for (let k = 0; k < 8; k++) block(o * 27.4, -15.4 + k * 4.4, 1.5, 1.5);
      for (const s of [-1, 1]) for (let k = 0; k < 3; k++) tree(o * 38, s * (28 + k * 7));
    } else if (style === NEWS) {
      front = 20;
      // A dark glass tower with the live picture across the front of it.
      box(0x1b2228, -o * 2, 2.4, 0, 43, 4.6, 52);
      box(0x243039, -o * 4, 18, 0, 38, 27, 48);
      for (let y = 5.6; y < 31; y += 3.4) {
        box(0x5f8296, -o * 4, y + 1.1, 0, 38.3, 2, 48.3);
        box(0x9fc0cd, o * 15.1, y + 1.1, y % 2 > 1 ? -19 : 18.5, 0.1, 1.7, 8);
        box(0x141a1f, -o * 4, y + 2.4, 0, 39, 0.5, 49);
      }
      for (const s of [-1, 1]) box(0xd7263d, -o * 4, 18, s * 24.4, 38.6, 27.4, 0.5);
      box(0x0b0d10, o * 15.6, 17.6, 0, 0.7, 13.6, 23.4);
      const picture = new T.Mesh(new T.PlaneGeometry(22.4, 12.6), screen);
      picture.position.set(x + o * 15.99, 17.6, z);
      picture.rotation.y = (o * Math.PI) / 2;
      scene.add(picture);
      sign("R L N   N E W S", 27, 15.9, 19, 2.6, "#d7263d", "#ffffff");
      // Entrance: a lit canopy and a red carpet of light.
      box(0xd7263d, o * 21.5, 4.9, 0, 5, 0.5, 13);
      box(0xfff2dc, o * 21.5, 4.62, 0, 4.4, 0.06, 12, bulb);
      for (let k = -3; k <= 3; k++) if (k) box(0xa9d2e2, o * 19.65, 2.3, k * 3.1, 0.12, 4, 2.9);
      for (const s of [-1, 1]) {
        box(0x0f1418, o * 19.8, 1.9, s * 0.72, 0.12, 3.5, 1.36);
        box(0xd7dde0, o * 19.9, 1.5, s * 0.14, 0.08, 0.9, 0.05);
      }
      // Dishes and a mast on the roof.
      box(0x39444c, -o * 4, 32.4, 0, 14, 2, 18);
      for (const [u, v, d] of [[-10, -14, 5], [4, 13, 6.4], [-14, 12, 4]]) {
        box(0x7c878d, o * u, 33.4, v, 0.4, 3.4, 0.4);
        const dish = new T.Mesh(new T.SphereGeometry(d / 2, 28, 12, 0, Math.PI * 2, 0, 1), new T.MeshStandardMaterial({ color: 0xe9edef, roughness: 0.5, side: T.DoubleSide }));
        dish.position.set(o * u, 35.2 - d * 0.2, v);
        dish.rotation.set(Math.PI + 0.75, v, 0);
        dish.castShadow = true;
        root.add(dish);
      }
      for (let i = 0; i < 9; i++) box(i % 2 ? 0xf2f2ef : 0xd7263d, -o * 6, 34.5 + i * 2.4, 0, 0.7 - i * 0.05, 2.4, 0.7 - i * 0.05);
      box(0xff3b2a, -o * 6, 55.6, 0, 0.5, 0.6, 0.5, bulb);
      // Satellite vans at the kerb side of the building.
      for (const v of [-16, 17]) {
        const u = o * 31;
        block(u, v, 2.4, 6);
        box(0xf1f3f4, u, 1.42, v, 2.1, 1.9, 5.2);
        box(0xf1f3f4, u, 1.05, v + 2.9, 2.05, 1.15, 1);
        box(0x16212a, u, 1.95, v + 2.62, 1.9, 0.75, 0.2);
        box(0xd7263d, u, 1.1, v - 0.4, 2.14, 0.5, 4.2);
        for (const s of [-1, 1]) for (const k of [-1.7, 2.3]) box(0x17191b, u + s * 0.98, 0.42, v + k, 0.22, 0.66, 0.66);
        box(0x9aa5ab, u, 2.9, v - 0.9, 0.16, 1.1, 0.16);
        box(0xe9edef, u, 3.4, v - 0.9, 1.7, 0.2, 1.7, stone, round);
        sign("RLN  LIVE", 1.95, 32.08, 2.6, 0.6, "#f1f3f4", "#d7263d", v - 0.5);
      }
      block(-o * 2, 0, 43.4, 52.5);
      for (const s of [-1, 1]) for (let k = 0; k < 3; k++) tree(o * 42, s * (27 + k * 7));
    }
    finish();
    doors.push({ avenue: x + o * 60, x: x + o * (front + (style === COURT ? -2.2 : 0.45)), z, side: o, style });
  }

  // The cars on show are real ones, made when somebody is near enough to see.
  const root = new T.Group();
  scene.add(root);
  let built = false;
  return {
    doors,
    solid,
    screen,
    update(camera) {
      const near = stands.length && Math.hypot(stands[0].x - camera.x, stands[0].z - camera.z) < 190;
      root.visible = near;
      if (!near || built) return;
      built = true;
      for (const { id, i, x, y, z, yaw } of stands) {
        const rig = forge(id),
          { colors } = models.find((m) => m.id === id);
        rig.paint.color.setHex(colors[i % 2][1]);
        for (const b of rig.beams) b.color.setRGB(0.8, 0.82, 0.85);
        rig.light.color.setRGB(0.4, 0.03, 0.04);
        rig.root.position.set(x, y, z);
        rig.root.rotation.y = yaw;
        root.add(rig.root);
      }
    },
  };
}
