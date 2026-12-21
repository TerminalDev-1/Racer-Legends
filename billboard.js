import * as T from "three";
import { mergeGeometries } from "three/addons/utils/BufferGeometryUtils.js";
import { boards } from "./roast.js";

// Easter egg: a rooftop billboard on the corner building across the first
// junction, angled at the spot where every game starts.
export const spot = { block: [180, -60], corner: [-1, 1], yaw: -0.38 };
// Anthropic mode puts one on every fourth block near the middle of town, with
// another of the boards in roast.js. Returns which, or -1.
export function extra(x, z) {
  const i = (x - 60) / 120,
    k = (z - 60) / 120;
  if (x === spot.block[0] && z === spot.block[1]) return -1;
  if (Math.abs(k) > 6 || x > 700 || (((i * 3 + k) % 4) + 4) % 4) return -1;
  return 1 + ((((i + k) % 3) + 3) % 3);
}
const faces = new Map();
const W = 18,
  H = 7.2;

function face(copy) {
  const c = document.createElement("canvas");
  c.width = 2048;
  c.height = 820;
  const g = c.getContext("2d");
  const bg = g.createLinearGradient(0, 0, 0, 820);
  bg.addColorStop(0, "#1c1b19");
  bg.addColorStop(1, "#0e0e0d");
  g.fillStyle = bg;
  g.fillRect(0, 0, 2048, 820);
  // Orange strip along the bottom for the small print.
  g.fillStyle = "#d9622b";
  g.fillRect(0, 676, 2048, 144);
  g.strokeStyle = "#efe6d4";
  g.lineWidth = 10;
  g.strokeRect(20, 20, 2008, 780);
  const [name, line1, line2, quote, small, aside] = copy;
  g.textBaseline = "alphabetic";
  g.fillStyle = "#efe6d4";
  g.font = "900 120px 'Arial Black', Impact, sans-serif";
  g.fillText(name, 90, 175, 1860);
  // A smug little aside after the name.
  if (aside) {
    g.fillStyle = "#b9b1a2";
    const nameW = Math.min(g.measureText(name).width, 1860);
    g.font = "italic 700 64px Georgia, serif";
    g.fillText(aside, 120 + nameW, 170);
  }
  g.font = "900 150px Impact, 'Arial Black', sans-serif";
  g.fillStyle = "#e8492f";
  g.fillText(line1, 90, 360, 1860);
  g.fillStyle = "#efe6d4";
  g.fillText(line2, 90, 515, 1860);
  g.font = "italic 700 62px Georgia, serif";
  g.fillStyle = "#d4ccbd";
  g.fillText(quote, 92, 628, 1860);
  g.font = "900 76px 'Arial Black', Arial, sans-serif";
  g.fillStyle = "#16120f";
  g.textAlign = "center";
  g.fillText(small, 1024, 776, 1900);
  const map = new T.CanvasTexture(c);
  map.colorSpace = T.SRGBColorSpace;
  map.anisotropy = 8;
  return map;
}

// `x`, `z` is the middle of the roof edge it stands on and `y` the roof, in the
// space of `parent`: the city block it belongs to, so it hides when that does.
export function roastBoard(parent, { x, z, y }, which = 0, yaw = spot.yaw) {
  const steel = new T.MeshStandardMaterial({ color: 0x3b3f44, metalness: 0.6, roughness: 0.5 });
  const back = new T.MeshStandardMaterial({ color: 0x2a2c2f, roughness: 0.8 });
  const rig = new T.Group();
  rig.position.set(x, y, z);
  rig.rotation.y = yaw;
  const lift = 4.2,
    mid = lift + H / 2;
  // All the parts of one material become a single mesh: forty small ones would
  // each be drawn again in every shadow and reflection.
  const parts = new Map(),
    at = new T.Object3D();
  const add = (geo, mat, px, py, pz, rx = 0) => {
    at.position.set(px, py, pz);
    at.rotation.set(rx, 0, 0);
    at.updateMatrix();
    if (!parts.has(mat)) parts.set(mat, []);
    parts.get(mat).push(geo.applyMatrix4(at.matrix));
    return at.matrix.clone();
  };
  // Legs on the roof, each with a strut running back to a foot plate.
  for (let px = -W / 2 + 1; px <= W / 2 - 0.99; px += (W - 2) / 3) {
    add(new T.BoxGeometry(0.28, mid + H / 2, 0.28), steel, px, (mid + H / 2) / 2, -0.75);
    const strut = Math.hypot(3, mid);
    add(new T.BoxGeometry(0.16, strut, 0.16), steel, px, mid / 2, -2.25, Math.atan2(3, mid));
    add(new T.BoxGeometry(0.9, 0.08, 0.9), steel, px, 0.04, -3.75);
    add(new T.BoxGeometry(0.9, 0.08, 0.9), steel, px, 0.04, -0.75);
  }
  // Frame and the board itself, lit from inside.
  add(new T.BoxGeometry(W + 0.5, H + 0.5, 0.4), back, 0, mid, -0.35);
  if (!faces.has(which)) faces.set(which, new T.MeshBasicMaterial({ map: face(boards[which]), color: 0xe6e6e6 }));
  const art = faces.get(which);
  const board = new T.Mesh(new T.PlaneGeometry(W, H), art);
  board.position.set(0, mid, -0.14);
  rig.add(board);
  // A catwalk along the bottom edge with a rail, and three floodlights.
  // The rail stops just under the board's edge, so nothing crosses the words.
  const deck = lift - 1.1;
  add(new T.BoxGeometry(W + 0.4, 0.1, 1.2), steel, 0, deck, 0.35);
  add(new T.BoxGeometry(W + 0.4, 0.06, 0.06), steel, 0, deck + 0.85, 0.92);
  for (let px = -W / 2 - 0.1; px <= W / 2 + 0.11; px += (W + 0.2) / 6)
    add(new T.BoxGeometry(0.06, 0.85, 0.06), steel, px, deck + 0.42, 0.92);
  const glow = new T.MeshBasicMaterial({ color: 0xfff3d6 }),
    bulbs = [];
  // Hung off the catwalk below the board and tilted up at it, never in front of the words.
  for (const px of [-W / 3, 0, W / 3]) {
    add(new T.BoxGeometry(0.08, 0.08, 1.1), steel, px, deck - 0.1, 1.45);
    const lamp = add(new T.BoxGeometry(0.6, 0.32, 0.18), steel, px, deck - 0.1, 2.05, 0.9);
    bulbs.push(new T.PlaneGeometry(0.5, 0.24).rotateY(Math.PI).translate(0, 0, -0.1).applyMatrix4(lamp));
  }
  for (const [mat, list] of parts) {
    const mesh = new T.Mesh(mergeGeometries(list), mat);
    mesh.castShadow = true;
    rig.add(mesh);
  }
  rig.add(new T.Mesh(mergeGeometries(bulbs), glow));
  parent.add(rig);
  return rig;
}
