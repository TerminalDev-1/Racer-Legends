// Builds every person in the game: node tools/sculpt/index.js
// Writes native/assets/people.bin, a gzipped file with a JSON header and the meshes in
// three levels of detail, and a fourth for crowds. Pass names to see only those rebuilt.
import { readFileSync, writeFileSync, existsSync, mkdirSync } from "node:fs";
import { gzipSync, gunzipSync } from "node:zlib";
import { Worker, isMainThread, parentPort, workerData } from "node:worker_threads";
import { availableParallelism } from "node:os";
import { mesh } from "./nets.js";
import * as B from "./body.js";
import { bend, faces, fold, frame, head } from "./head.js";
import * as H from "./hair.js";
import { grips, hand } from "./hand.js";

const FILE = new URL("../../native/assets/people.bin", import.meta.url);
const scalp = { min: [-0.135, -0.1, -0.135], max: [0.135, 0.3, 0.16], cell: 0.0028 };
const hat = { min: [-0.15, 0.15, -0.2], max: [0.15, 0.32, 0.16], cell: 0.0026 };
const figure = { min: [-0.64, 0.8, -0.26], max: [0.64, 1.58, 0.34], cell: 0.0052 };
// Collars are thin, so the cells are half as big around the neck.
const tailored = (low) => ({ min: [-0.38, 1.43 - (1.43 - low) / 2, -0.195], max: [0.38, 1.58, 0.22], cell: 0.0027, warp: [fold(0.1, 2), bend(1.43, 1.57, 2), bend(-0.125, 0.09, 2)] });
const trunk = { min: [-0.26, 0.9, -0.24], max: [0.26, 1.56, 0.34], cell: 0.004 };
const below = { min: [-0.31, 0.05, -0.22], max: [0.31, 1.1, 0.22], cell: 0.006 };
const parts = {};
// People in a crowd get by on very little. Only what crowd.js uses has this.
const mass = [[/^head-/, 130], [/^hair-.*-(crop|fade|waves|side|buzz|curls|afro|thin|bun|pony|long|bob|fringe|beanie|hijab)$/, 130], [/^top-(jacket|tee|shirt|hoodie|puffer|overcoat|kurta)/, 260], [/^legs-jeans/, 190], [/^arms/, 88], [/^shoe/, 44], [/^hand-relaxed/, 36]];
const part = (name, make, grid, budget, options = {}) => {
  const few = mass.find(([which]) => which.test(name));
  parts[name] = { make, grid, budget: few ? [...budget, few[1]] : budget, options };
};

for (const name of Object.keys(faces)) part("head-" + name, () => head(faces[name]), frame(0.0016), [16000, 3000, 440], { fine: 0.00045, ao: 0.02, skin: true });
for (const combo of ["ravi:crop", "ravi:under", "ravi:side", "reyes:side", "reyes:under", "reyes:crop", "omar:buzz", "omar:curls", "omar:under", "frank:thin", "frank:under", "maya:long", "maya:bun", "maya:underBun", "grace:bob", "grace:bun", "grace:underBun", "leo:fade", "leo:waves", "idris:afro", "idris:fade", "maya:pony", "noor:long", "noor:pony", "mei:fringe", "mei:bob", "grace:afro"]) {
  const [face, style] = combo.split(":");
  part("hair-" + face + "-" + style, () => {
    const h = head(faces[face]),
      d = H.hair(h, style);
    return { d, keep: H.above(h, d), mask: H.fringe(h, style) };
  }, ["long", "fringe"].includes(style) ? { ...scalp, cell: 0.0032 } : style === "pony" ? { ...scalp, min: [-0.135, -0.1, -0.135], max: [0.135, 0.3, 0.2] } : scalp, H.styles[style].long ? [9000, 1800, 360] : [6500, 1300, 260], { fine: 0.0007, ao: 0.018 });
}
for (const [face, length] of [["omar", 0.011], ["frank", 0.013], ["ravi", 0.0075], ["reyes", 0.0045]])
  part("beard-" + face, () => {
    const h = head(faces[face]),
      d = H.beard(h, length);
    return { d, keep: H.above(h, d), mask: (x, y, z) => [(h.solid(x, y, -z) + 0.0004) / (length * 0.75), 0, 0, 0] };
  }, scalp, [3200, 700, 120], { fine: 0.0007, ao: 0.015 });
part("hair-ravi-balaclava", () => {
  const h = head(faces.ravi),
    d = H.balaclava(h);
  return { d, keep: H.above(h, d) };
}, scalp, [8000, 1600, 300], { fine: 0.0007, ao: 0.02 });
for (const [face, style] of [["reyes", "beanie"], ["omar", "beanie"], ["mei", "beanie"], ["noor", "hijab"], ["maya", "hijab"]])
  part("hair-" + face + "-" + style, () => {
    const h = head(faces[face]),
      d = H[style](h);
    return { d, keep: H.above(h, d) };
  }, style === "hijab" ? { ...scalp, cell: 0.0034 } : scalp, style === "hijab" ? [8000, 1700, 340] : [5000, 1200, 240], { fine: 0.0008, ao: 0.02 });
for (const face of ["frank", "reyes", "omar"])
  part("hair-" + face + "-wig", () => {
    const h = head(faces[face]),
      d = H.wig(h);
    return { d, keep: H.above(h, d) };
  }, scalp, [6500, 1300, 260], { fine: 0.0007, ao: 0.015 });
for (const name of ["cap", "peaked", "corners"]) part("hat-" + name, () => ({ d: H[name] }), hat, [4200, 1000, 260], { fine: 0.0008, ao: 0.02 });
part("hat-hood", () => ({ d: H.hood }), { min: [-0.15, -0.12, -0.12], max: [0.15, 0.08, 0.16], cell: 0.0045 }, [2600, 700, 160], { fine: 0.001, ao: 0.03 });

// `top` and the rest are worn, so they bend with the bones.
const tops = {
  jacket: { fat: 0.0185, deep: 0.0062, hem: 0.985, waist: 0.01, ribs: true, collar: "band" },
  coat: { fat: 0.0205, deep: 0.0058, hem: 0.9, waist: 0.012, flare: 0.012, collar: "band" },
  polo: { fat: 0.0085, deep: 0.004, hem: 0.94, tuck: true, short: true, collar: "shirt", waist: 0.006 },
  tee: { fat: 0.0115, deep: 0.0046, hem: 0.915, short: true, collar: "crew", waist: 0.004, flare: 0.009 },
  shirt: { fat: 0.0105, deep: 0.005, hem: 0.905, collar: "shirt", waist: 0.003, flare: 0.011 },
  hoodie: { fat: 0.0175, deep: 0.0056, hem: 0.955, waist: 0.012, ribs: true, collar: "crew", hood: true },
  puffer: { fat: 0.021, deep: 0.0022, hem: 0.95, waist: 0.014, ribs: false, collar: "band", quilt: 0.013 },
  suit: { fat: 0.0165, deep: 0.0026, hem: 0.85, collar: "none", open: true, waist: 0.0, flare: 0.015 },
};
for (const [name, o] of Object.entries(tops))
  for (const woman of [false, true])
    part("top-" + name + (woman ? "-f" : ""), () => ({ d: B.top({ ...o, woman }), weights: B.rig(woman) }), tailored(0.8), [10000, 2400, 640], { fine: 0.0012, ao: 0.04 });
part("top-robe", () => ({ d: B.gown({ bell: true, hem: 0.3 }), weights: B.sway(false) }), tailored(0.26), [11000, 2600, 600], { fine: 0.0014, ao: 0.05 });
part("top-kurta", () => ({ d: B.gown({ hem: 0.6, wide: 0.03, fat: 0.0115 }), weights: B.sway(false) }), tailored(0.56), [10000, 2400, 600], { fine: 0.0014, ao: 0.05 });
part("top-kurta-f", () => ({ d: B.gown({ hem: 0.62, wide: 0.035, fat: 0.0105, woman: true }), weights: B.sway(true) }), tailored(0.56), [10000, 2400, 600], { fine: 0.0014, ao: 0.05 });
for (const woman of [false, true]) part("top-overcoat" + (woman ? "-f" : ""), () => ({ d: B.gown({ hem: 0.58, wide: 0.022, fat: 0.0165, woman, collar: "shirt" }), weights: B.sway(woman) }), tailored(0.52), [10000, 2400, 600], { fine: 0.0014, ao: 0.05 });
for (const woman of [false, true]) {
  const f = woman ? "-f" : "";
  part("legs-jeans" + f, () => ({ d: B.trousers({ woman, slim: woman ? 0.006 : 0 }), weights: B.rig(woman) }), below, [6500, 1700, 460], { fine: 0.0012, ao: 0.04 });
  part("legs-cargo" + f, () => ({ d: B.trousers({ woman, boots: true, fat: 0.0105, deep: 0.0055 }), weights: B.rig(woman) }), below, [6500, 1700, 460], { fine: 0.0012, ao: 0.04 });
  part("arms" + f, () => ({ d: B.bareArm(woman), weights: B.rig(woman) }), { ...figure, cell: 0.006 }, [2600, 800, 240], { fine: 0.001, ao: 0.03, skin: true });
  part("vest" + f, () => ({ d: B.vest(woman), weights: B.rig(woman) }), trunk, [7000, 1500, 300], { fine: 0.0009, ao: 0.03 });
  part("belt" + f, () => ({ d: B.belt(woman), weights: () => [[0, 1]] }), { ...trunk, min: [-0.26, 0.84, -0.24], max: [0.26, 1.06, 0.24], cell: 0.0036 }, [4600, 1200, 260], { fine: 0.0008, ao: 0.025 });
  part("radio" + f, () => ({ d: B.radio(woman), weights: () => [[1, 1]] }), { min: [-0.05, 1.18, -0.25], max: [0.16, 1.47, 0.0], cell: 0.0024 }, [3200, 700, 100], { fine: 0.0006, ao: 0.015 });
}
part("pack", () => ({ d: B.backpack(), weights: () => [[1, 1]] }), trunk, [6000, 1500, 300], { fine: 0.0012, ao: 0.04 });
part("apron", () => ({ d: B.apron(), weights: B.rig(false) }), { ...trunk, min: [-0.26, 0.58, -0.24], cell: 0.0046 }, [5000, 1200, 240], { fine: 0.0012, ao: 0.03 });
part("shoe", () => ({ d: B.shoe() }), { min: [-0.08, -0.12, -0.23], max: [0.08, 0.08, 0.11], cell: 0.0034 }, [2400, 640, 150], { fine: 0.0008, ao: 0.02 });
part("boot", () => ({ d: B.shoe(true) }), { min: [-0.08, -0.12, -0.23], max: [0.08, 0.2, 0.11], cell: 0.0036 }, [2800, 700, 170], { fine: 0.0008, ao: 0.02 });
for (const grip of Object.keys(grips)) part("hand-" + grip, () => hand(grip), { min: [-0.075, -0.435, -0.085], max: [0.055, -0.2, 0.06], cell: 0.0019 }, [4200, 1000, 130], { fine: 0.0004, ao: 0.011, skin: true });

function build(name) {
  const { make, grid, budget, options } = parts[name],
    made = make();
  return mesh(made.d, grid, { ...options, mask: made.mask, keep: made.keep, weights: made.weights, levels: budget });
}
if (!isMainThread) {
  for (const name of workerData) parentPort.postMessage([name, build(name)]);
} else {
  const only = process.argv.slice(2);
  const names = Object.keys(parts).filter((n) => !only.length || only.some((o) => n.startsWith(o)));
  const done = {};
  // Keep what is already in the file when only some are rebuilt.
  if (only.length && existsSync(FILE)) {
    const raw = gunzipSync(readFileSync(FILE)),
      size = raw.readUInt32LE(0);
    const head = JSON.parse(raw.subarray(4, 4 + size).toString());
    for (const [name, levels] of Object.entries(head)) if (parts[name] && !names.includes(name)) done[name] = levels.map((l) => ({ packed: Object.fromEntries(Object.entries(l.at).map(([k, [from, length]]) => [k, raw.subarray(from + 4 + size, from + 4 + size + length)])), box: l.box }));
  }
  const crews = Array.from({ length: Math.max(1, Math.min(8, availableParallelism() - 2)) }, () => []);
  names.forEach((n, i) => crews[i % crews.length].push(n));
  await Promise.all(
    crews.filter((c) => c.length).map(
      (crew) =>
        new Promise((resolve, reject) => {
          const w = new Worker(new URL(import.meta.url), { workerData: crew });
          w.on("message", ([name, levels]) => {
            done[name] = levels.map(pack);
            console.log(name.padEnd(26), levels.map((l) => l.index.length / 3).join(" / "));
          });
          w.on("error", reject);
          w.on("exit", resolve);
        }),
    ),
  );
  const chunks = [],
    header = {};
  let at = 0;
  for (const name of Object.keys(parts))
    header[name] = done[name].map(({ packed, box }) => ({
      box,
      at: Object.fromEntries(
        Object.entries(packed).map(([k, buffer]) => {
          const from = at,
            b = Buffer.from(buffer.buffer ?? buffer, buffer.byteOffset ?? 0, buffer.byteLength);
          chunks.push(b, Buffer.alloc((4 - (b.length % 4)) % 4));
          at += Math.ceil(b.length / 4) * 4;
          return [k, [from, b.length]];
        }),
      ),
    }));
  let json = Buffer.from(JSON.stringify(header));
  json = Buffer.concat([json, Buffer.alloc((4 - (json.length % 4)) % 4, 32)]);
  const size = Buffer.alloc(4);
  size.writeUInt32LE(json.length);
  mkdirSync(new URL(".", FILE), { recursive: true });
  const out = gzipSync(Buffer.concat([size, json, ...chunks]), { level: 9 });
  writeFileSync(FILE, out);
  console.log("people.bin", (out.length / 1e6).toFixed(2), "MB");
}
// Positions in 16 bits inside their own box, normals and shade in one byte each.
function pack(mesh) {
  // In the order they are first used, which is what the packing counts on.
  const { index } = mesh,
    n = mesh.position.length / 3,
    to = new Int32Array(n).fill(-1);
  let next = 0;
  for (let i = 0; i < index.length; i++) index[i] = to[index[i]] < 0 ? (to[index[i]] = next++) : to[index[i]];
  const sorted = (a) => {
    if (!a) return a;
    const size = a.length / n,
      out = new a.constructor(next * size);
    for (let i = 0; i < n; i++) if (to[i] >= 0) out.set(a.subarray(i * size, (i + 1) * size), to[i] * size);
    return out;
  };
  const [position, normal, shade, mask, bones, weights] = [mesh.position, mesh.normal, mesh.shade, mesh.mask, mesh.bones, mesh.weights].map(sorted);
  return squeeze({ position, normal, shade, index, mask, bones, weights });
}
function squeeze({ position, normal, shade, index, mask, bones, weights }) {
  const n = position.length / 3,
    min = [9, 9, 9],
    max = [-9, -9, -9];
  for (let i = 0; i < position.length; i++) {
    min[i % 3] = Math.min(min[i % 3], position[i]);
    max[i % 3] = Math.max(max[i % 3], position[i]);
  }
  const p = new Uint16Array(n * 4),
    q = new Int8Array(n * 4);
  for (let i = 0; i < n; i++) {
    for (let k = 0; k < 3; k++) {
      p[i * 4 + k] = Math.round(((position[i * 3 + k] - min[k]) / (max[k] - min[k])) * 65535);
      q[i * 4 + k] = Math.round(normal[i * 3 + k] * 127);
    }
    q[i * 4 + 3] = Math.round(shade[i] * 127);
  }
  // Differences from one vertex to the next, high and low bytes apart, squeeze
  // down far better than the numbers themselves.
  const d = new Uint8Array(n * 6),
    e = new Uint8Array(n * 4);
  for (let i = 0; i < n; i++) {
    for (let k = 0; k < 3; k++) {
      const v = (p[i * 4 + k] - (i ? p[i * 4 - 4 + k] : 0)) & 65535,
        z = ((v << 1) ^ (v & 32768 ? 65535 : 0)) & 65535;
      d[n * k + i] = z >> 8;
      d[n * (3 + k) + i] = z & 255;
    }
    for (let k = 0; k < 4; k++) e[n * k + i] = q[i * 4 + k] - (i ? q[i * 4 - 4 + k] : 0);
  }
  const c = new Uint8Array(index.length * 2);
  let high = 0;
  index.forEach((v, i) => {
    const back = high - v;
    if (back === 0) high++;
    c[i] = back >> 8;
    c[index.length + i] = back & 255;
  });
  const packed = { d, e, c };
  if (mask?.some((v) => v)) packed.m = mask;
  if (bones) Object.assign(packed, { b: bones, w: weights });
  return { packed, box: [...min, ...max].map((v) => +v.toFixed(5)) };
}
