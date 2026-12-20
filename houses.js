import * as T from "three";
import { hoods, zone } from "./navigation.js";
import { HOME } from "./career.js";

// Kingston's houses. Every plot in Elmwood and Coombe Hill has one, facing its
// avenue like a shop does. Some are for sale; you can buy them on your phone or
// on a computer, and you live in whichever one you call home.
const hash = (a, b) => {
  const n = Math.sin(a * 127.1 + b * 311.7) * 43758.5453;
  return n - Math.floor(n);
};
// Plot sizes, in metres. `depth` runs back from the avenue, `width` along it.
const kinds = {
  family: { depth: 12, width: 13, height: 6.4, centre: 29, slots: [-33, 0, 33], garage: 5 },
  big: { depth: 16, width: 19, height: 7.6, centre: 27, slots: [-27, 27], garage: 7 },
};
export const houses = [];
for (const hood of hoods) {
  const kind = hood.big ? kinds.big : kinds.family;
  for (let x = hood.west + 60; x < hood.east; x += 120)
    for (let z = hood.north + 60; z < hood.south; z += 120)
      for (const side of [-1, 1])
        for (const v of kind.slots) {
          const avenue = x + side * 60,
            street = zone({ x: avenue, z: z + v, yaw: 0 }).name,
            along = Math.round((z + v + 2400) / 33),
            // Odd numbers on the west side of the street, even on the east.
            number = 2 * along - (side === 1 ? 1 : 0),
            r = hash(x + v, z + side * 7),
            front = side * (kind.centre + kind.depth / 2),
            door = v + (side > 0 ? -1 : 1) * kind.width * 0.22;
          houses.push({
            id: hood.name.toLowerCase().replace(" ", "-") + "-" + houses.length,
            hood: hood.name,
            big: hood.big,
            address: number + " " + street,
            street,
            price: hood.big ? 2800 + Math.round(r * 16) * 200 : 800 + Math.round(r * 16) * 50,
            bedrooms: hood.big ? 4 + Math.floor(r * 3) : 2 + Math.floor(r * 2.2),
            forSale: hash(z - v, x + side) < 0.42,
            block: { x, z },
            v,
            side,
            // The front door, and where you stand to go in, like a shop's.
            door: { avenue, x: x + front + side * 1.05, z: z + door, side, style: HOME },
            colour: hood.big
              ? [0xe9e2d2, 0xcfc4ae, 0xb9b3a8, 0xdcd6c8][Math.floor(r * 4)]
              : [0xa8573d, 0x9a4b36, 0xd8cdb4, 0xc4b59a, 0x8c8f8f, 0xb46a4a][Math.floor(r * 6)],
          });
        }
}
// Everybody starts out in a little house on Eden Street, five minutes from
// the High Street, where Bayview Apartments used to be the first stop.
export const STARTER =
  houses.find((h) => h.hood === "Elmwood" && h.door.avenue === 960 && h.v === -33 && h.block.z === 300)?.id ?? null;
for (const h of houses) {
  if (h.id === STARTER) Object.assign(h, { forSale: false, price: 0, starter: true });
  h.door.house = h.id;
}
export const houseById = (id) => houses.find((h) => h.id === id);
export const forSale = () => houses.filter((h) => h.forSale).sort((a, b) => a.price - b.price);

// Ownership lives in the career save: `houses` and `home`.
export function homes(ledger) {
  const { state } = ledger;
  state.houses ??= [];
  if (STARTER && !state.houses.length) {
    state.houses = [STARTER];
    state.home = STARTER;
  }
  return {
    owns: (id) => state.houses.includes(id),
    get current() {
      return houseById(state.home);
    },
    buy(id) {
      const h = houseById(id);
      if (!h || !h.forSale || state.houses.includes(id)) return false;
      if (!ledger.pay("House · " + h.address, h.price)) return false;
      state.houses.push(id);
      state.home = id;
      ledger.save();
      return true;
    },
    live(id) {
      if (!state.houses.includes(id)) return false;
      state.home = id;
      ledger.save();
      return true;
    },
  };
}

// One shared "for sale" board for every plot that has one.
let saleSign;
function signFace() {
  if (saleSign) return saleSign;
  const c = document.createElement("canvas");
  c.width = 256;
  c.height = 160;
  const p = c.getContext("2d");
  p.fillStyle = "#f4f1ea";
  p.fillRect(0, 0, 256, 160);
  p.fillStyle = "#c8202b";
  p.fillRect(0, 0, 256, 54);
  p.fillStyle = "#ffffff";
  p.font = "900 40px Arial";
  p.textAlign = "center";
  p.fillText("FOR SALE", 128, 42);
  p.fillStyle = "#1e2a36";
  p.font = "700 28px Arial";
  p.fillText("Kingston Homes", 128, 98);
  p.font = "22px Arial";
  p.fillText("Buy on your phone", 128, 134);
  const map = new T.CanvasTexture(c);
  map.colorSpace = T.SRGBColorSpace;
  return (saleSign = new T.MeshBasicMaterial({ map }));
}

// Draws the plots of one neighbourhood block with the city's batched boxes.
// `stone` is the plain material, `roof` the hip roof and `bulb` lit glass.
export function buildHouses(scene, x, z, { box, tree, bush }, { stone, roof, bulb, round }, solid) {
  const here = houses.filter((h) => h.block.x === x && h.block.z === z);
  const face = signFace();
  // Back gardens meet in the middle: fences between them, a shed or two.
  box(0x4d6630, 0, 0.12, 0, 46, 0.04, 100);
  for (const h of here) {
    const kind = h.big ? kinds.big : kinds.family,
      s = h.side,
      v = h.v,
      u = s * kind.centre,
      front = s * (kind.centre + kind.depth / 2),
      { depth, width, height, garage } = kind,
      door = h.door.z - z,
      // The garage stands beside the house, on the side away from the door.
      drive = v - Math.sign(door - v) * (width / 2 + garage / 2 + 0.4);
    // Front lawn, the path to the door and the driveway.
    box(h.big ? 0x557232 : 0x5a7434, s * 40.6, 0.135, v, 11.2, 0.05, h.big ? 52 : 31.5);
    // Each surface sits a few centimetres above the one below it, never one
    // or two, or they flicker into each other from down the street.
    box(0xc8bca8, (front + s * 46.4) / 2, 0.18, door, 46.4 - Math.abs(front), 0.04, 1.5);
    box(0x6f6c68, s * 40.4, 0.17, drive, 12, 0.04, garage - 0.6);
    box(0x86827c, s * 48.7, 0.15, drive, 4.6, 0.03, garage - 0.6);
    // Low hedge along the pavement, with gaps for the path and the drive.
    const gaps = [door, drive].sort((a, b) => a - b),
      half = h.big ? 26 : 15.75,
      edges = [v - half, gaps[0] - (gaps[0] === drive ? garage / 2 : 1.2), gaps[0] + (gaps[0] === drive ? garage / 2 : 1.2), gaps[1] - (gaps[1] === drive ? garage / 2 : 1.2), gaps[1] + (gaps[1] === drive ? garage / 2 : 1.2), v + half];
    for (let k = 0; k < edges.length; k += 2) {
      const a = edges[k],
        b = edges[k + 1];
      if (b - a < 0.6) continue;
      box(0x3f6235, s * 46.4, 0.48, (a + b) / 2, 0.8, 0.95, b - a, stone, undefined);
      solid(s * 46.4, (a + b) / 2, 0.8, b - a);
    }
    // The house: two floors under a hipped roof, a chimney and a porch.
    box(h.colour, u, height / 2, v, depth, height, width, stone);
    solid(u, v, depth, width);
    box(0xf1ece2, u, height + 0.05, v, depth + 0.6, 0.22, width + 0.6);
    box(h.big ? 0x4e5257 : 0x5b4a3e, u, height + 0.15, v, depth + 1.1, h.big ? 4 : 3.4, width + 1.1, stone, roof);
    box(0x7e4a36, u - s * depth * 0.2, height + 2.1, v + width * 0.32, 1.1, 3.4, 1.1);
    box(0x3f3a36, u - s * depth * 0.2, height + 3.85, v + width * 0.32, 1.3, 0.16, 1.3);
    // Windows on both floors, with white frames and warm light behind them.
    const faceX = front + s * 0.04;
    for (const y of [1.5, height * 0.5 + 1.6])
      for (const o of h.big ? [-0.36, -0.14, 0.14, 0.36] : [-0.3, 0.3]) {
        const at = v + o * width;
        if (y < 2 && Math.abs(at - door) < 1.6) continue;
        box(0xf3f0e8, faceX, y, at, 0.08, 1.55, 1.75);
        box(0x5d4f3c, faceX + s * 0.03, y, at, 0.06, 1.3, 1.5, bulb);
        box(0xf3f0e8, faceX + s * 0.07, y, at, 0.04, 0.07, 1.5);
        box(0xf3f0e8, faceX + s * 0.07, y, at, 0.04, 1.3, 0.07);
        box(0xe8e3d8, faceX + s * 0.18, y - 0.82, at, 0.3, 0.1, 1.9);
      }
    // Side windows, so the gables are not blank.
    for (const t of [-1, 1])
      for (const y of [1.5, height * 0.5 + 1.6]) {
        box(0xf3f0e8, u, y, v + t * (width / 2 + 0.04), 1.75, 1.45, 0.08);
        box(0x5d4f3c, u, y, v + t * (width / 2 + 0.07), 1.5, 1.2, 0.06, bulb);
      }
    // Front door, a step, a canopy and the light beside it.
    box([0x1f3b5a, 0x7a1f26, 0x234a35, 0x2b2b2e][Math.floor(hash(h.v, h.block.z) * 4)], front + s * 0.07, 1.1, door, 0.12, 2.2, 1.12);
    box(0xd9a441, front + s * 0.16, 1.05, door + (s > 0 ? 0.36 : -0.36), 0.06, 0.06, 0.06);
    box(0xd6d0c4, front + s * 0.5, 0.1, door, 1, 0.2, 2);
    box(0x3a4249, front + s * 0.75, 2.55, door, 1.5, 0.14, 2.4);
    box(0xffe2a8, front + s * 0.12, 2.0, door + 1.0, 0.1, 0.25, 0.14, bulb);
    if (h.big) {
      // A portico on two columns, and gate piers at the drive.
      for (const t of [-1, 1]) box(0xf2eee6, front + s * 1.35, 1.45, door + t * 1.15, 0.36, 2.9, 0.36, stone, round);
      box(0xf2eee6, front + s * 1.35, 3.0, door, 1.4, 0.3, 3.0);
      for (const t of [-1, 1]) {
        box(0xd8d0c0, s * 46.4, 0.8, drive + t * (garage / 2 + 0.4), 0.8, 1.6, 0.8);
        box(0xe9e2d4, s * 46.4, 1.65, drive + t * (garage / 2 + 0.4), 0.95, 0.12, 0.95);
      }
    }
    // The garage beside it, with a pale up-and-over door.
    const gy = h.big ? 1.9 : 1.6,
      gd = h.big ? 9 : 7,
      gu = u + s * (depth / 2 - 0.6 - gd / 2);
    box(h.colour, gu, gy, drive, gd, gy * 2, garage);
    solid(gu, drive, gd, garage);
    box(h.big ? 0x4e5257 : 0x5b4a3e, gu, gy * 2 + 0.12, drive, gd + 0.4, 0.25, garage + 0.4);
    box(0xe7e4dc, gu + s * (gd / 2 + 0.02), gy * 0.85, drive, 0.08, gy * 1.65, garage - 1.1);
    for (let k = 1; k < 4; k++) box(0xcfcac0, gu + s * (gd / 2 + 0.07), k * gy * 0.42, drive, 0.04, 0.05, garage - 1.1);
    // Something growing out front, and a tree out back.
    bush(s * 38.5, v + (door > v ? -1 : 1) * width * 0.3, 1.6 + hash(v, z) * 0.8);
    bush(s * 39.5, door + (door > v ? 2.2 : -2.2), 1.2);
    tree(s * 13, v + width * 0.2);
    if (h.big) tree(s * 6, v - width * 0.3);
    // Fences between the back gardens.
    const end = h.big ? 26.5 : 16.25;
    box(0x7a5c3f, s * 11.5, 0.85, v + end, 23, 1.7, 0.1);
    // A for-sale board on the lawn.
    if (h.forSale) {
      box(0xf4f1ea, s * 44.8, 1.1, v + (door > v ? -1 : 1) * width * 0.38, 0.12, 2.2, 0.12);
      const sign = new T.Mesh(new T.PlaneGeometry(1.25, 0.78), face);
      sign.position.set(x + s * 44.88, 1.85, z + v + (door > v ? -1 : 1) * width * 0.38);
      sign.rotation.y = (s * Math.PI) / 2;
      sign.userData.detail = true;
      scene.add(sign);
    }
  }
  return here.map((h) => h.door);
}
