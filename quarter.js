import * as T from "three";
import { RoundedBoxGeometry } from "three/addons/geometries/RoundedBoxGeometry.js";
import { mergeGeometries } from "three/addons/utils/BufferGeometryUtils.js";
import { HALF, blockOf, names, yards } from "./districts.js";
import { greenhouse, lower, merge } from "./bodywork.js";
import { streetShapes } from "./streetcars.js";
import { kingstonEye } from "./eye.js";
import { berth, WATER } from "./river.js";
import { region, world } from "./world.js";

// Everything that stands in the South Quarter: the docks, the scrapyard, the
// bus station, the funfair and the rest. districts.js says where.
const GATE = 7;
const unit = new T.BoxGeometry();
const ball = new T.SphereGeometry(0.5, 14, 10),
  tyre = new T.TorusGeometry(0.29, 0.115, 8, 18).rotateX(Math.PI / 2),
  soft = new RoundedBoxGeometry(1, 1, 1, 3, 0.07);
const flat = (g) => {
  const out = g.index ? g.toNonIndexed() : g;
  for (const name of Object.keys(out.attributes)) if (!["position", "normal", "uv"].includes(name)) out.deleteAttribute(name);
  return out;
};
const join = (list) => mergeGeometries(list.map(flat));
const slab = (w, h, l, x, y, z) => new T.BoxGeometry(w, h, l).translate(x, y, z);

// A shipping container, 12.2 m long, with ribs down its sides and a door end.
const container = (() => {
  const L = 12.2,
    H = 2.59,
    W = 2.44,
    parts = [slab(L - 0.1, H - 0.1, W - 0.12, 0, H / 2, 0)];
  for (let i = 0; i < 40; i++) parts.push(slab(0.15, H - 0.34, W - 0.02, -L / 2 + 0.35 + (i * (L - 0.7)) / 39, H / 2, 0));
  for (const s of [-1, 1]) {
    for (const t of [-1, 1]) {
      parts.push(slab(0.16, H, 0.16, (s * (L - 0.16)) / 2, H / 2, (t * (W - 0.16)) / 2), slab(L, 0.16, 0.12, 0, H / 2 + t * (H / 2 - 0.08), s * (W / 2 - 0.06)));
      parts.push(slab(0.07, H - 0.3, 0.05, L / 2 + 0.03, H / 2, s * (0.28 + 0.5 * (t > 0))));
    }
    parts.push(slab(0.14, 0.16, W, (s * (L - 0.14)) / 2, 0.08, 0), slab(0.14, 0.16, W, (s * (L - 0.14)) / 2, H - 0.08, 0));
  }
  return join(parts);
})();
const paints = [0xa83a26, 0x1f5a86, 0x2f7050, 0xc9762a, 0x5c6870, 0xb9b2a2, 0x7a2f3c, 0x23404f];

// A car that has been through the crusher.
const cube = (() => {
  const g = new T.BoxGeometry(1, 1, 1, 9, 5, 7),
    p = g.attributes.position,
    n = (a, b, c) => Math.sin(a * 17 + b * 31 + c * 23) * 0.5 + Math.sin(a * 41 - b * 13 + c * 37) * 0.5;
  for (let i = 0; i < p.count; i++) {
    const [x, y, z] = [p.getX(i), p.getY(i), p.getZ(i)];
    p.setXYZ(i, x * (1 + 0.07 * n(y, z, 1)), y * (1 + 0.05 * n(z, x, 2)), z * (1 + 0.07 * n(x, y, 3)));
  }
  g.computeVertexNormals();
  return g;
})();

const shapes = Object.fromEntries(
  Object.entries(streetShapes).map(([name, spec]) => {
    const cabin = greenhouse(spec);
    return [name, { spec, body: flat(merge([lower(spec), cabin.panels])), glass: flat(cabin.glass) }];
  }),
);
const wheelGeo = new T.CylinderGeometry(0.33, 0.33, 0.22, 18).rotateZ(Math.PI / 2),
  capGeo = new T.CylinderGeometry(0.2, 0.2, 0.235, 14).rotateZ(Math.PI / 2);

// `solid(x, z, w, l)` takes a footprint that nobody can walk through.
export function southQuarter(scene, { group, board, stone, round, walls, bulb, phase, solid }) {
  const steel = new T.MeshStandardMaterial({ color: 0xffffff, metalness: 0.25, roughness: 0.55 }),
    paint = new T.MeshPhysicalMaterial({ color: 0xffffff, metalness: 0.3, roughness: 0.38, clearcoat: 0.8, clearcoatRoughness: 0.12, side: T.DoubleSide }),
    rust = new T.MeshStandardMaterial({ color: 0xffffff, metalness: 0.3, roughness: 0.85, side: T.DoubleSide }),
    glass = new T.MeshStandardMaterial({ color: 0x10181e, roughness: 0.08, metalness: 0.2, side: T.DoubleSide }),
    cloth = new T.MeshStandardMaterial({ color: 0xffffff, roughness: 0.92, side: T.DoubleSide });
  const mesh = (() => {
    // Chain-link, drawn once and repeated for every panel of fence.
    const c = document.createElement("canvas");
    c.width = c.height = 256;
    const g = c.getContext("2d");
    g.strokeStyle = "#fff";
    g.lineWidth = 3.4;
    for (let i = -256; i < 512; i += 32) {
      g.beginPath();
      g.moveTo(i, 0);
      g.lineTo(i + 256, 256);
      g.moveTo(i + 256, 0);
      g.lineTo(i, 256);
      g.stroke();
    }
    const map = new T.CanvasTexture(c);
    map.anisotropy = 8;
    return new T.MeshStandardMaterial({ color: 0x9aa4a8, alphaMap: map, transparent: true, depthWrite: false, side: T.DoubleSide, metalness: 0.5, roughness: 0.5 });
  })();
  const panel = new T.PlaneGeometry(4, 2.1);
  const moving = [];

  // ---- Shared pieces -------------------------------------------------------
  // The pavement around a yard with its gates cut out, the ground inside and a
  // fence or wall that stops where the gates are.
  function enclose(y, g, { ground = 0x777672, fence = true, wall = 0 } = {}) {
    const { box } = g,
      cuts = (side) => y.gates.filter((q) => q[0] === side).map((q) => q[1]);
    box(ground, 0, -0.045, 0, 2 * HALF + 2, 0.15, 2 * HALF + 2);
    for (const side of ["e", "w", "n", "s"]) {
      const out = side === "e" || side === "s" ? 1 : -1,
        across = side === "e" || side === "w";
      const spans = [];
      let from = -51;
      for (const at of cuts(side).sort((a, b) => a - b)) {
        spans.push([from, at - GATE]);
        from = at + GATE;
      }
      spans.push([from, 51]);
      const put = (color, off, h, w, a, b, up = 0) => {
        if (b - a < 0.1) return;
        const mid = (a + b) / 2;
        if (across) box(color, out * off, up + h / 2, mid, w, h, b - a);
        else box(color, mid, up + h / 2, out * off, b - a, h, w);
      };
      const post = (color, v, h, w, up = h / 2) => (across ? box(color, out * (HALF + 0.8), up, v, w, h, w) : box(color, v, up, out * (HALF + 0.8), w, h, w));
      for (const [a, b] of spans) {
        put(0x958d83, 49, 0.11, 4, a, b);
        put(0xded6c7, 50.8, 0.14, 0.35, a, b);
        const lo = Math.max(a, -HALF - 0.8),
          hi = Math.min(b, HALF + 0.8);
        if (wall) {
          put(wall, HALF + 0.8, 1.05, 0.45, lo, hi);
          put(0xd6d0c2, HALF + 0.8, 0.1, 0.6, lo, hi, 1.05);
        }
        if (!fence) continue;
        const n = Math.max(1, Math.round((hi - lo) / 4)),
          step = (hi - lo) / n;
        for (let i = 0; i <= n; i++) {
          const v = lo + i * step;
          post(0x7d878b, v, 2.3, 0.09);
          if (i === n) continue;
          if (across) box(0xffffff, out * (HALF + 0.8), 1.15, v + step / 2, step / 4, 1, 1, mesh, panel, Math.PI / 2);
          else box(0xffffff, v + step / 2, 1.15, out * (HALF + 0.8), step / 4, 1, 1, mesh, panel);
        }
        put(0x7d878b, HALF + 0.8, 0.07, 0.07, lo, hi, 2.2);
      }
      // Striped posts either side of a gate, and a painted threshold.
      for (const at of cuts(side)) {
        for (const s of [-1, 1]) {
          post(0xf2b92c, at + s * (GATE + 0.35), 2.7, 0.5);
          for (const h of [0.7, 1.5, 2.3]) post(0x1b1e20, at + s * (GATE + 0.35), 0.3, 0.52, h);
        }
        if (across) box(0x6d6c69, out * 50, -0.03, at, 6.4, 0.12, 2 * GATE);
        else box(0x6d6c69, at, -0.03, out * 50, 2 * GATE, 0.12, 6.4);
      }
    }
    for (const [u, v, w, l] of y.solid) solid(y.x + u, y.z + v, w, l);
  }
  const line = (g, u, v, w, l, color = 0xe9e6da) => g.box(color, u, 0.032, v, w, 0.012, l);
  // Street cars standing still, whole or without their wheels.
  function car(g, kind, u, v, yaw, color, { y = 0, wheels = true, finish = paint } = {}) {
    const { spec, body, glass: panes } = shapes[kind];
    g.box(color, u, y, v, 1, 1, 1, finish, body, yaw);
    if (finish === paint) g.box(0xffffff, u, y, v, 1, 1, 1, glass, panes, yaw);
    if (!wheels) return;
    const c = Math.cos(yaw),
      s = Math.sin(yaw);
    for (const a of spec.arches)
      for (const side of [-1, 1]) {
        const x = side * (spec.w - 0.13),
          px = u + c * x + s * a,
          pz = v - s * x + c * a;
        g.box(0x111315, px, y + 0.33, pz, 1, 1, 1, steel, wheelGeo, yaw);
        g.box(0xaab0b5, px, y + 0.33, pz, 1, 1, 1, steel, capGeo, yaw);
      }
  }
  const yard = (kind) => {
    const y = yards.find((q) => q.kind === kind);
    return [y, group(y.x, y.z, "", y)];
  };

  // ---- The docks -----------------------------------------------------------
  function docks(kind) {
    const [y, g] = yard(kind),
      { box } = g;
    enclose(y, g, { ground: 0x7d7b75 });
    let n = kind === "docks" ? 0 : 5;
    for (const [u, v, w, l, high] of y.solid) {
      if (!high) continue;
      const along = w >= l,
        slots = Math.max(1, Math.round((along ? w : l) / 12.7));
      for (let k = 0; k < slots; k++)
        for (const row of [-1, 1])
          for (let h = 0; h < Math.max(1, high - ((k + row + n) % 3 === 0 ? 1 : 0)); h++) {
            const off = (k - (slots - 1) / 2) * 12.6,
              color = paints[(n = (n * 7 + 3) % 61) % paints.length];
            box(color, u + (along ? off : row * 1.26), 0.03 + h * 2.6, v + (along ? row * 1.26 : off), 1, 1, 1, steel, container, along ? 0 : Math.PI / 2);
          }
    }
    // Bays painted on the ground and tall masts of light.
    for (let i = -2; i <= 2; i++) line(g, 6 + i * 7, 8, 0.16, 26, 0xf2c94a);
    for (const [u, v] of [[-38.5, 45], [44.6, 19]]) {
      box(0x7f898d, u, 10, v, 0.42, 20, 0.42, stone, round);
      box(0x59636a, u, 20, v, 3.4, 0.3, 0.9);
      for (const d of [-1.2, 0, 1.2]) box(0xfff1cf, u + d, 19.8, v, 0.8, 0.16, 0.7, bulb);
    }
    if (kind === "docks2") {
      // The bonded warehouse, with loading doors and a sign down its side.
      box(0x8a4a35, -26, 5.2, 34, 38, 10.4, 18);
      for (let i = 0; i < 9; i++) box(0x74402f, -43 + i * 4.25, 5.2, 24.9, 0.5, 10.4, 0.3);
      box(0x3a4248, -26, 10.6, 34, 39, 0.5, 19);
      for (let i = 0; i < 4; i++) {
        const u = -40 + i * 9.4;
        box(0x2f4a5c, u, 2.2, 24.92, 5.6, 4.4, 0.24);
        for (let k = 0; k < 5; k++) box(0x3d5c70, u, 0.6 + k * 0.86, 24.78, 5.5, 0.08, 0.1);
        box(0xf2b92c, u, 4.55, 24.85, 6, 0.24, 0.4);
        box(0xffe2a8, u, 5.6, 24.6, 1, 0.16, 0.5, bulb);
      }
      board(scene, names.docks.toUpperCase(), y.x - 26, 8, y.z + 24.7, 26, 2.2, Math.PI, "#13303f");
    } else {
      // A reach stacker with its long arm out.
      const [u, v] = [36, 32];
      box(0xe58a1c, u, 1.5, v, 6.4, 1.5, 2.6, steel, soft);
      box(0x1f262b, u + 1.6, 2.9, v, 1.8, 1.6, 1.7, glass, soft);
      box(0xe58a1c, u - 1.6, 3.6, v, 6.8, 0.6, 0.7);
      for (const a of [-2.2, 2.2]) for (const b of [-1.2, 1.2]) box(0x14171a, u + a, 0.75, v + b, 2.2, 2.2, 2.2, steel, wheelGeo, Math.PI / 2);
    }
    g.finish();
  }
  function quayside() {
    const g = group(0, berth.z, "tall"),
      { box } = g;
    // Two gantry cranes that straddle the riverside road.
    for (const dz of [-36, 40]) {
      const blue = 0x2a6fa8,
        H = 27;
      for (const x of [-13.4, 14.6]) {
        for (const s of [-1, 1]) {
          box(blue, x, H / 2, dz + s * 7.5, 1.1, H, 1.1);
          box(0x20262b, x, 0.5, dz + s * 7.5, 1.5, 1, 2.6);
          solid(x, berth.z + dz + s * 7.5, 1.4, 2.4);
        }
        box(blue, x, 9, dz, 0.9, 0.9, 15);
        box(blue, x, H, dz, 1.3, 1.5, 16.4);
      }
      for (const s of [-1, 1]) {
        box(blue, 0.6, H, dz + s * 7.5, 28, 1.3, 1);
        box(blue, 0.6, 14, dz + s * 7.5, 28, 0.7, 0.7);
        box(0xe8ecee, -14, H + 1.6, dz + s * 1.7, 66, 1.5, 0.7);
      }
      for (let i = 0; i < 12; i++) box(0xe8ecee, -45 + i * 5.7, H + 1.6, dz, 0.4, 0.5, 3.4);
      box(blue, 0, H + 8, dz, 1, 15, 1);
      box(0xff4427, 0, H + 15.8, dz, 0.5, 0.5, 0.5, bulb);
      // Stays from the mast to both ends of the boom.
      for (const far of [-44, 17]) {
        const len = Math.hypot(far, 13),
          stay = new T.Mesh(new T.CylinderGeometry(0.12, 0.12, len, 6), steel);
        stay.position.set(far / 2, H + 8.8, dz);
        stay.rotation.z = Math.atan2(-far, -13) + Math.PI;
        g.root.add(stay);
      }
      box(0xb8372b, -40, H - 0.4, dz, 3.4, 2.4, 3.2);
      box(0x1d2a33, -40, H - 1, dz - 1.7, 2.6, 1.2, 0.2, glass);
      for (const a of [-1, 1]) for (const b of [-1, 1]) box(0x16191c, -35 + a, H - 5, dz + b, 0.07, 11, 0.07);
      box(0xf2b92c, -35, H - 10.6, dz, 2.6, 0.4, 9);
      box(paints[dz > 0 ? 3 : 1], -35, H - 13.4, dz, 1, 1, 1, steel, container, Math.PI / 2);
    }
    // The ship: a hull with a proper bow, boxes on deck and a white bridge aft.
    const { w, l, x } = berth,
      plan = new T.Shape(),
      h = w / 2;
    plan.moveTo(-h, -l / 2 + 3);
    plan.quadraticCurveTo(-h, -l / 2, -h + 3, -l / 2);
    plan.lineTo(h - 3, -l / 2);
    plan.quadraticCurveTo(h, -l / 2, h, -l / 2 + 3);
    plan.lineTo(h, l / 2 - 26);
    plan.quadraticCurveTo(h * 0.86, l / 2 - 8, 0, l / 2);
    plan.quadraticCurveTo(-h * 0.86, l / 2 - 8, -h, l / 2 - 26);
    plan.closePath();
    const hull = (color, from, to, grow = 1) => {
      const geo = new T.ExtrudeGeometry(plan, { depth: to - from, bevelEnabled: false, curveSegments: 14 }).rotateX(-Math.PI / 2).scale(grow, 1, grow);
      const m = new T.Mesh(geo, new T.MeshStandardMaterial({ color, roughness: 0.6, metalness: 0.2 }));
      m.position.set(x, from, 0);
      m.castShadow = m.receiveShadow = true;
      g.root.add(m);
    };
    // Extruding turns the plan round, so the bow points north, upstream.
    hull(0x7c2720, WATER - 1.6, WATER + 0.5, 0.985);
    hull(0x16283a, WATER + 0.5, 4.4);
    hull(0xdfe3e2, 4.4, 4.75, 1.004);
    hull(0x5f6e63, 4.75, 4.8, 0.985);
    let n = 11;
    for (let bay = 0; bay < 5; bay++)
      for (let k = -3; k <= 3; k++)
        for (let up = 0; up < 2 + ((bay * 3 + k * k) % 3); up++)
          box(paints[(n = (n * 7 + 3) % 59) % paints.length], x + k * 2.52, 4.9 + up * 2.6, -25 + bay * 13.2, 1, 1, 1, steel, container, Math.PI / 2);
    const aft = l / 2 - 17;
    box(0xeef0ee, x, 11, aft, 17, 13, 10);
    for (let f = 0; f < 4; f++) {
      box(0xd3d8d8, x, 6 + f * 3, aft, 18, 0.24, 11);
      for (let k = -3; k <= 3; k++) for (const s of [-1, 1]) box(0x16232c, x + k * 2.2, 7.6 + f * 3, aft + s * 5.05, 1.2, 1.1, 0.1, glass);
      for (let k = -1; k <= 1; k++) for (const s of [-1, 1]) box(0x16232c, x + s * 8.55, 7.6 + f * 3, aft + k * 3, 0.1, 1.1, 1.2, glass);
    }
    box(0xeef0ee, x, 19, aft, 23, 3, 6);
    box(0x14202a, x, 19.3, aft, 23.2, 1.2, 6.2, glass);
    box(0xc23a2b, x, 13, aft + 9, 4, 16, 4, steel, soft);
    box(0x15181a, x, 20.4, aft + 9, 4.1, 1.4, 4.1, steel, soft);
    box(0xd9dddc, x, 24, aft, 0.3, 8, 0.3);
    box(0xff4427, x, 28, aft, 0.4, 0.4, 0.4, bulb);
    board(g.root, names.ship, x + h + 0.06, 1.6, 12, 26, 2.6, Math.PI / 2, "#16283a");
    g.finish();
  }

  // ---- The scrapyard -------------------------------------------------------
  function scrap() {
    const [y, g] = yard("scrap"),
      { box } = g;
    enclose(y, g, { ground: 0x6a6156 });
    // Oil and puddles on the packed earth.
    for (let i = 0; i < 16; i++) box(i % 3 ? 0x635a50 : 0x5a5248, -34 + ((i * 37) % 71), 0.031, -20 + ((i * 53) % 40), 3 + (i % 4), 0.008, 2 + (i % 3), stone, round);
    const kinds = ["sedan", "hatch", "suv"];
    let n = 3;
    // Rows of wrecks up to three deep, not quite square on each other.
    for (const [cu, cv, w, l] of [y.solid[0], y.solid[2]]) {
      const nx = Math.floor(w / 5),
        nz = Math.floor(l / 2.2);
      for (let a = 0; a < nx; a++)
        for (let b = 0; b < nz; b++) {
          const deep = 1 + ((a * 2 + b * 5) % 3);
          for (let up = 0; up < deep; up++) {
            n = (n * 5 + 7) % 97;
            const color = [0x7a4a30, 0x6b7378, 0x8a5a3a, 0x59656a, 0x8d8577, 0x5e3b2c, 0x4c5a4a, 0xa08a62][n % 8];
            car(g, kinds[n % 3], cu + (a - (nx - 1) / 2) * 4.9, cv + (b - (nz - 1) / 2) * 2.15, Math.PI / 2 + ((n % 7) - 3) * 0.035, color, { y: up * 1.22 - 0.16, wheels: false, finish: rust });
          }
        }
    }
    // Baled cars, straight from the crusher.
    const [bu, bv, bw, bl] = y.solid[1];
    for (let a = 0; a < 10; a++)
      for (let b = 0; b < 6; b++)
        for (let up = 0; up < 2 + ((a * b + a) % 3); up++) {
          n = (n * 5 + 7) % 97;
          box([0x8c3b2a, 0x4e6472, 0x9a9c98, 0x7a6a4c, 0x5a6b4e, 0x3d454b][n % 6], bu - bw / 2 + 1.2 + a * 2.38, 0.7 + up * 1.32, bv - bl / 2 + 1 + b * 1.98, 2.2, 1.3, 1.85, rust, cube, (n % 5) * 0.03);
        }
    // The crusher: a yellow press with a car half way in.
    const [cu, cv] = y.solid[4];
    box(0xd99a1f, cu, 1, cv, 12, 2, 7.6);
    for (const s of [-1, 1]) for (const t of [-1, 1]) box(0xd99a1f, cu + s * 5.4, 4, cv + t * 3.3, 0.9, 6, 0.9);
    box(0xd99a1f, cu, 6.9, cv, 12, 1, 7.6);
    box(0x4a4f52, cu, 4.6, cv, 9.4, 1.4, 5.8);
    for (const s of [-1, 1]) box(0xc7cdd0, cu + s * 2.6, 5.8, cv, 0.8, 1.6, 0.8, steel, round);
    for (let i = 0; i < 8; i++) for (const s of [-1, 1]) box(i % 2 ? 0x16191b : 0xf2c01f, cu - 5.2 + i * 1.5, 1.7, cv + s * 3.84, 1.5, 0.4, 0.06);
    car(g, "hatch", cu, cv, 0.05, 0x3f6d8c, { y: 1.75, wheels: false });
    // An office in a cabin with the lights on, and a mountain of tyres.
    const [ou, ov, ow, ol] = y.solid[3],
      cw = ow - 8;
    box(0x5b7f73, ou - 3, 2.2, ov, cw, 4.2, ol - 4, steel, soft);
    box(0x2d3a3c, ou - 3, 4.4, ov, cw + 0.8, 0.24, ol - 3.2);
    for (const d of [-3.2, 3.2]) box(0xffdca0, ou - 3 + d, 2.7, ov - (ol - 4) / 2 - 0.02, 1.8, 1.2, 0.12, bulb);
    box(0x2a3133, ou - 3, 1.5, ov - (ol - 4) / 2 - 0.02, 1.1, 2.6, 0.14);
    for (let i = 0; i < 66; i++) {
      const layer = Math.floor(i / 22),
        a = i * 2.4,
        r = (2.9 - layer * 0.8) * Math.sqrt(((i % 22) + 0.5) / 22);
      box(0x17191b, ou + 6 + r * Math.cos(a), 0.16 + layer * 0.42 + (i % 4) * 0.1, ov + r * Math.sin(a), 1.15, 1.15, 1.15, rust, tyre, a);
    }
    g.finish();
    // The magnet crane swings all day with a car on its hook.
    const tall = group(y.x + y.solid[5][0], y.z + y.solid[5][1], "tall");
    tall.box(0x3b4348, 0, 0.6, 0, 6.6, 1.2, 6.6);
    tall.box(0xd99a1f, 0, 6, 0, 1.6, 11, 1.6);
    tall.finish();
    const arm = new T.Group();
    arm.position.set(0, 11.6, 0);
    const yellow = new T.MeshStandardMaterial({ color: 0xd99a1f, roughness: 0.55, metalness: 0.2 }),
      dark = new T.MeshStandardMaterial({ color: 0x23282b, roughness: 0.6 });
    const add = (geo, m, px, py, pz) => {
      const o = new T.Mesh(geo, m);
      o.position.set(px, py, pz);
      o.castShadow = true;
      arm.add(o);
      return o;
    };
    add(new T.BoxGeometry(3, 2.6, 3.4), yellow, 0, 0.6, 0);
    add(new T.BoxGeometry(1.8, 1.7, 1.5), glass, 1.2, 0.8, -1.4);
    add(new T.BoxGeometry(4, 1.8, 2.6), dark, -3, 0.4, 0);
    for (const s of [-1, 1]) add(new T.BoxGeometry(22, 0.36, 0.36), yellow, 11, 1.6, s * 0.6);
    for (let i = 0; i < 9; i++) add(new T.BoxGeometry(0.24, 0.24, 1.4), yellow, 2 + i * 2.4, 1.6, 0);
    add(new T.CylinderGeometry(0.07, 0.07, 5, 6), dark, 21, -0.9, 0);
    add(new T.CylinderGeometry(1.5, 1.5, 0.5, 20), dark, 21, -3.6, 0);
    const lifted = add(shapes.sedan.body, new T.MeshStandardMaterial({ color: 0x6f3427, roughness: 0.8, side: T.DoubleSide }), 21, -5.25, 0);
    tall.root.add(arm);
    moving.push({
      at: y,
      tick(t) {
        arm.rotation.y = 0.75 + Math.sin(t * 0.11) * 0.8;
        lifted.rotation.y = Math.sin(t * 0.5) * 0.3;
      },
    });
    board(scene, names.scrap.toUpperCase(), y.x + HALF + 1.2, 4.4, y.z + 17, 17, 2.1, Math.PI / 2, "#8a2f1d", "#ffe9b8");
    board(scene, "WE BUY ANY WRECK   •   CASH", y.x + HALF + 1.2, 2.7, y.z + 17, 17, 1.1, Math.PI / 2, "#1d1f20", "#f2c01f");
    for (const v of [9, 25]) scene.add(new T.Mesh(new T.BoxGeometry(0.2, 5.6, 0.2).translate(y.x + HALF + 1, 2.8, y.z + v), dark));
  }

  // ---- The bus station -----------------------------------------------------
  const liveries = { uk: [0xc4141b, 0xf2efe6], pk: [0xc7272d, 0xf1e9d2], in: [0xc51f1f, 0xf5d76a], us: [0x1f5fae, 0xf0f3f5] }[region];
  function bus(g, u, v, yaw, double) {
    const c = Math.cos(yaw),
      s = Math.sin(yaw),
      H = double ? 4.35 : 3.05;
    const put = (color, x, y, z, w, h, l, m = steel, geo = unit) => g.box(color, u + c * x + s * z, y, v - s * x + c * z, w, h, l, m, geo, yaw);
    put(liveries[0], 0, 0.35 + (H - 0.35) / 2, 0, 2.55, H - 0.35, 11.2, paint, soft);
    put(liveries[1], 0, double ? 2.42 : 1.12, 0, 2.58, 0.22, 10.8);
    for (const [y, h] of double ? [[1.75, 1], [3.35, 0.95]] : [[1.95, 1.15]]) {
      put(0xffffff, 0, y, 0.1, 2.6, h, 10.3, glass);
      for (let k = -3; k <= 3; k++) put(liveries[0], 0, y, k * 1.5, 2.63, h, 0.1);
      put(0xffffff, 0, y, 0, 2.2, h + 0.15, 11.26, glass);
    }
    put(0x111416, 0, double ? 2.42 : 2.78, -5.62, 1.9, 0.34, 0.06);
    put(0xffb347, 0, double ? 2.42 : 2.78, -5.66, 1.5, 0.2, 0.04, bulb);
    for (const x of [-0.95, 0.95]) {
      put(0xfff3d6, x, 0.75, -5.6, 0.32, 0.22, 0.08, bulb);
      put(0x8f1414, x, 0.95, 5.6, 0.26, 0.4, 0.08);
    }
    for (const z of [-3.6, 3.3])
      for (const x of [-1.12, 1.12]) {
        put(0x101214, x, 0.5, z, 1.5, 1.5, 1.5, steel, wheelGeo);
        put(0xa8aeb2, x, 0.5, z, 1.5, 1.5, 1.5, steel, capGeo);
      }
  }
  function buses() {
    const [y, g] = yard("bus"),
      { box } = g,
      double = region === "uk" || region === "in",
      tint = "#" + world.paint.toString(16).padStart(6, "0");
    enclose(y, g, { ground: 0x66686a, fence: false, wall: 0x8b8379 });
    // The hall: glass front, a long roof and the name over the doors.
    box(world.stone, 0, 5.2, -38, 78, 10.3, 11, walls);
    box(0xe7e2d6, 0, 10.6, -36, 81, 0.8, 17);
    box(0x2b343a, 0, 4.8, -30, 80, 0.5, 4);
    for (let i = -9; i <= 9; i++) box(0xdfe3e4, i * 4.4, 2.3, -28.4, 0.2, 4.6, 0.2, steel, round);
    for (let i = -8; i <= 8; i += 2) box(0xffe9c4, i * 4.4, 4.5, -30, 2.4, 0.08, 0.4, bulb);
    board(scene, names.bus.toUpperCase(), y.x, 7.4, y.z - 32.3, 42, 2.6, 0, tint);
    for (const [k, v] of [[0, 20], [1, 36], [2, -14]]) {
      box(0xb9b2a4, 0, 0.1, v, 60, 0.2, 5);
      for (const s of [-1, 1]) box(0xf2d24a, 0, 0.21, v + s * 2.3, 60, 0.02, 0.25);
      for (let i = -4; i <= 4; i++) {
        box(0xcfd5d8, i * 7, 1.9, v, 0.2, 3.6, 0.2, steel, round);
        if (i % 2 || i === 4) continue;
        box(0x7a5433, i * 7 + 3.5, 0.62, v, 4, 0.1, 0.6);
        for (const d of [-1.6, 1.6]) box(0x30383c, i * 7 + 3.5 + d, 0.4, v, 0.1, 0.42, 0.5);
        box(0x24506b, i * 7 + 6, 1.35, v, 0.12, 2, 1.3);
        box(0xffe9c4, i * 7 + 6, 1.5, v, 0.16, 1.4, 1.05, bulb);
      }
      box(0xe9ecec, 0, 3.8, v, 62, 0.22, 5.6, steel, soft);
      box(world.paint, 0, 3.72, v, 62.2, 0.26, 5.2);
      for (let i = -3; i <= 3; i++) box(0xffe9c4, i * 8.6, 3.55, v, 3, 0.06, 0.3, bulb);
      for (const s of [-1, 1]) board(scene, "   " + "ABC"[k] + "   ", y.x + s * 31.2, 4.6, y.z + v, 3, 1.5, (s * Math.PI) / 2, tint);
    }
    y.solid.slice(4).forEach(([u, v], i) => bus(g, u, v, i === 3 ? Math.PI / 2 : -Math.PI / 2, double && i !== 1));
    // The taxi rank, by the gate.
    for (const v of [9, 15, 21]) line(g, -39, v, 8, 0.14, 0xf2c94a);
    board(scene, "TAXI", y.x - 45, 2.6, y.z + 10, 3, 1.2, -Math.PI / 2, "#141414", "#ffc21a");
    g.finish();
  }

  // ---- The police, the fire brigade and the hospital -------------------------
  function services() {
    for (const kind of ["police", "fire", "hospital"]) {
      const [y, g] = yard(kind),
        { box } = g,
        [bu, , bw, bl] = y.solid[0],
        o = y.gates[0][0] === "e" ? 1 : -1, // the way the front faces
        front = bu + (o * bw) / 2;
      enclose(y, g, { ground: 0x6b6d6e, fence: false, wall: kind === "fire" ? 0x7d3327 : 0x8e8980 });
      const face = (text, w, h, up, color, ink, v = 0, out = 0.34) => board(scene, text, y.x + front + o * out, up, y.z + v, w, h, (o * Math.PI) / 2, color, ink);
      if (kind === "police") {
        box(0xb7ab98, bu, 10.4, 0, bw, 20.7, bl, walls);
        box(0xb7ab98, bu - o * 6, 25.9, 10, bw - 18, 10.4, bl - 34, walls);
        for (const h of [3.6, 20.8]) box(0xddd5c4, bu, h, 0, bw + 1, 0.5, bl + 1);
        box(0x4a5055, bu - o * 6, 31.4, 10, bw - 16, 0.6, bl - 32);
        // A canopy with a blue lamp on each side of the doors.
        box(0x1a3a72, front + o * 2, 4.4, 0, 5, 0.5, 14);
        box(0xffffff, front + o * 0.1, 1.95, 0, 0.3, 3.8, 9, glass);
        for (const v of [-3, 0, 3]) box(0xc9cfd2, front + o * 0.28, 1.95, v, 0.1, 3.8, 0.14, steel);
        for (const s of [-1, 1]) {
          box(0xe1e5e6, front + o * 4, 2.1, s * 6.4, 0.3, 4.2, 0.3, steel, round);
          box(0x20262b, front + o * 0.5, 3.2, s * 5.6, 0.9, 0.08, 0.1);
          box(0x3f7dff, front + o * 1, 3.2, s * 5.6, 0.6, 0.8, 0.6, bulb);
        }
        face(names.police.toUpperCase(), 34, 2.4, 6.6, "#12356e");
        box(0xcfd4d6, bu, 38, 14, 0.35, 14, 0.35, steel, round);
        for (const h of [36, 40, 43]) box(0xcfd4d6, bu, h, 14, 0.12, 0.12, 4);
        box(0xff4427, bu, 45.2, 14, 0.4, 0.4, 0.4, bulb);
        // Bays, and the cars that are not out on patrol.
        for (let i = 0; i < 9; i++) line(g, -36, -42 + i * 3.4, 5.4, 0.14);
        y.solid.slice(2).forEach(([u, v], i) => {
          const suv = i % 2 === 1,
            w = suv ? 0.985 : 0.945;
          car(g, suv ? "suv" : "sedan", u, v, Math.PI / 2, 0xeef1f3);
          for (const s of [-1, 1]) for (let k = 0; k < 5; k++) box((k + (s > 0)) % 2 ? 0x1f4fb0 : region === "us" ? 0xeef1f3 : 0xe9e02c, u - 1.7 + k * 0.85, suv ? 0.86 : 0.72, v + s * w, 0.85, 0.22, 0.03);
          box(0x20262b, u - 0.1, suv ? 1.76 : 1.47, v, 0.3, 0.06, 1.1);
          for (const s of [-1, 1]) box(s < 0 && region === "us" ? 0xff2d2d : 0x3166ff, u - 0.1, suv ? 1.83 : 1.54, v + s * 0.3, 0.28, 0.11, 0.48, bulb);
        });
      } else if (kind === "fire") {
        box(0xa23f2c, bu, 5.2, 0, bw, 10.35, bl, walls);
        box(0xe2dac8, bu, 10.6, 0, bw + 1, 0.6, bl + 1);
        box(0x9c3b29, bu - 8, 13, -24, 9, 26, 9);
        for (const h of [8, 14, 20, 25.8]) box(0xe2dac8, bu - 8, h, -24, 9.6, 0.4, 9.6);
        for (const h of [17, 23]) for (const s of [-1, 1]) box(0x16232b, bu - 8 + s * 4.52, h, -24, 0.12, 3, 3.4);
        for (let i = 0; i < 4; i++) {
          const v = -11 + i * 11;
          box(0xe9e2d2, front + 0.1, 3, v, 0.5, 6, 8.2);
          box(0xb3211a, front + 0.22, 2.7, v, 0.5, 5.4, 7);
          for (let k = 0; k < 5; k++) box(0x8f1712, front + 0.5, 0.6 + k * 1.05, v, 0.06, 0.08, 6.9);
          box(0xffe3a6, front + 0.5, 3.2, v, 0.05, 0.6, 5.6, bulb);
        }
        face(names.fire.toUpperCase(), 36, 1.9, 7.8, "#7b1710", "#ffe9c0", 5, 0.5);
        for (const [u, v] of y.solid.slice(1)) engine(g, u, v, -Math.PI / 2);
        for (const v of [-18, -30, -42]) line(g, 28, v, 14, 0.16, 0xf2c94a);
      } else {
        box(0xd9d5ca, bu, 8.6, 0, bw, 17.25, bl, walls);
        box(0xe8e5dc, bu - 4, 24.2, -12, bw - 22, 13.8, bl - 34, walls);
        for (const h of [3.5, 17.4]) box(0x3f8a8c, bu, h, 0, bw + 0.8, 0.5, bl + 0.8);
        // The ambulance canopy, and a helipad on the roof.
        box(0xf2f3f1, front + 6, 4.6, 0, 13, 0.7, 26, steel, soft);
        box(0xc62828, front + 12.6, 4.6, 0, 0.12, 0.72, 25);
        for (const s of [-1, 1]) {
          box(0xdfe3e4, front + 11, 2.2, s * 11.5, 0.4, 4.4, 0.4, steel, round);
          box(0xfff3d6, front + 6, 4.2, s * 6, 7, 0.08, 0.5, bulb);
        }
        box(0xffffff, front + 0.12, 1.9, 0, 0.3, 3.6, 9, glass);
        for (const v of [-3, 0, 3]) box(0xdfe3e4, front + 0.3, 1.9, v, 0.1, 3.6, 0.14, steel);
        face(names.hospital.toUpperCase(), 34, 2.4, 7, "#0b5a63");
        face(region === "us" ? "EMERGENCY" : "A & E", 12, 1.6, 5.75, "#c62828", "white", 0, 13);
        const pad = [bu - 4, -12];
        box(0x5b6266, pad[0], 31.6, pad[1], 24, 0.8, 24, stone, round);
        box(0xf0c12e, pad[0], 32.03, pad[1], 20, 0.05, 20, stone, round);
        box(0x5b6266, pad[0], 32.06, pad[1], 18.6, 0.05, 18.6, stone, round);
        for (const s of [-1, 1]) box(0xf4f4f0, pad[0] + s * 3, 32.1, pad[1], 1.2, 0.05, 8);
        box(0xf4f4f0, pad[0], 32.1, pad[1], 5, 0.05, 1.2);
        for (const [u, v] of y.solid.slice(1)) {
          car(g, "van", u, v, 0, 0xf2f3ee);
          box(0xc62828, u, 1.02, v, 1.965, 0.14, 4);
          box(0x20262b, u, 2.03, v - 0.7, 1.3, 0.06, 0.3);
          box(0x3166ff, u, 2.1, v - 0.7, 1.24, 0.12, 0.24, bulb);
        }
      }
      g.finish();
    }
  }
  function engine(g, u, v, yaw) {
    const c = Math.cos(yaw),
      s = Math.sin(yaw);
    const put = (color, x, y, z, w, h, l, m = steel, geo = unit) => g.box(color, u + c * x + s * z, y, v - s * x + c * z, w, h, l, m, geo, yaw);
    put(0xb8151a, 0, 1.75, -2.9, 2.5, 2.5, 2.3, paint, soft);
    put(0xffffff, 0, 2.2, -3.1, 2.54, 0.95, 1.95, glass);
    put(0xb8151a, 0, 1.7, 1.2, 2.5, 2.3, 5.8, paint, soft);
    for (const z of [-0.6, 1.2, 3]) put(0xb9bfc3, 0, 1.75, z, 2.54, 1.5, 1.6);
    put(0xe5dc2c, 0, 0.8, 0, 2.56, 0.24, 8.1);
    for (const x of [-0.45, 0.45]) put(0xc9ced2, x, 3.1, 0.9, 0.09, 0.14, 7);
    for (let k = 0; k < 14; k++) put(0xc9ced2, 0, 3.1, -2.3 + k * 0.5, 0.9, 0.06, 0.06);
    put(0x3166ff, 0, 3.08, -3.1, 2, 0.2, 0.4, bulb);
    for (const z of [-2.7, 2.4]) for (const x of [-1.1, 1.1]) {
      put(0x101214, x, 0.52, z, 1.55, 1.55, 1.55, steel, wheelGeo);
      put(0xc9ced2, x, 0.52, z, 1.55, 1.55, 1.55, steel, capGeo);
    }
  }

  // ---- The night market ------------------------------------------------------
  function market() {
    const { x, z } = blockOf("market"),
      g = group(x, z, "", { gates: [["e", 0]] }),
      { box } = g;
    box(0x8f7f6c, 0, 0.06, 0, 97, 0.13, 97);
    for (let i = -5; i <= 5; i++) box(0x7f705f, i * 9, 0.126, 0, 0.1, 0.02, 96);
    const awnings = [[0xc4342b, 0xf5ecd8], [0x1f7a6b, 0xf5ecd8], [0xe0912a, 0xf7efdc], [0x34558f, 0xf5ecd8], [0x8c2f5d, 0xf7e3c0]];
    const goods = [0xd94f2a, 0xe8b53a, 0x5a8f3c, 0xc23b3b, 0xf0e2c0, 0x7b4a8c, 0xd98c4a];
    let n = 5;
    for (let row = 0; row < 5; row++) {
      const v = -36 + row * 18;
      for (let i = 0; i < 9; i++) {
        const u = -40 + i * 10;
        if (row === 2 && Math.abs(u) < 8) continue; // the square in the middle
        if (row === 2 && u > 30) continue; // and the way in
        n = (n * 5 + 11) % 101;
        const [a, b] = awnings[n % 5],
          s = row % 2 ? 1 : -1;
        solid(x + u, z + v, 5.4, 3.6);
        box(0x6b4a31, u, 0.62, v + s * 0.9, 5, 0.98, 1.5);
        box(0x8a6242, u, 1.14, v + s * 0.9, 5.2, 0.08, 1.7);
        box(0x4d3524, u, 1.4, v - s * 1.5, 5, 2.6, 0.12);
        for (const p of [-2.6, 2.6]) for (const q of [-1.6, 1.7]) box(0x5b4030, u + p, 1.4, v + q, 0.1, 2.8, 0.1);
        // The awning, in stripes, stepping down towards the customer.
        for (let k = 0; k < 8; k++) {
          const at = u - 2.45 + k * 0.7,
            tone = k % 2 ? a : b;
          box(tone, at, 2.95, v - s * 0.6, 0.7, 0.07, 2.5, cloth);
          box(tone, at, 2.72, v + s * 1.5, 0.7, 0.07, 1.9, cloth);
          box(tone, at, 2.56, v + s * 2.45, 0.7, 0.34, 0.05, cloth);
        }
        // Heaps of fruit, bolts of cloth, or pots on the boil.
        const kind = n % 3;
        for (let k = 0; k < 5; k++) {
          const at = u - 2 + k,
            tone = goods[(n + k) % 7];
          if (kind === 0) for (let q = 0; q < 6; q++) box(tone, at + ((q % 3) - 1) * 0.24, 1.3 + (q > 2 ? 0.17 : 0), v + s * (0.7 + (q % 2) * 0.3), 0.26, 0.26, 0.26, cloth, ball);
          else if (kind === 1) for (let q = 0; q < 3; q++) box(goods[(n + k + q) % 7], at, 1.27 + q * 0.17, v + s * 0.9, 0.85, 0.16, 1.1 - q * 0.1, cloth, soft);
          else {
            box(0x9aa1a5, at, 1.36, v + s * 0.9, 0.66, 0.4, 0.66, steel, round);
            box(tone, at, 1.56, v + s * 0.9, 0.58, 0.04, 0.58, cloth, round);
          }
          box(goods[(n + k * 3) % 7], at, 1.9, v - s * 1.35, 0.7, 0.6, 0.18, cloth, soft);
        }
        for (const d of [0, 2]) box(0xffcf87, u + d, 2.5, v + s * 0.4, 0.3, 0.34, 0.3, bulb, ball);
      }
      // Strings of bulbs and paper lanterns over the aisles.
      if (row < 4)
        for (let i = 0; i < 29; i++) {
          const u = -42 + i * 3,
            sag = Math.pow(((i % 7) - 3) / 3, 2) * 0.8;
          if (i % 7 === 3) box([0xff7a45, 0xffc04d, 0xff5a6e][(i + row) % 3], u, 4 + sag - 0.1, v + 9, 0.8, 0.95, 0.8, bulb, ball);
          else box(0xffe0a0, u, 4 + sag, v + 9, 0.16, 0.16, 0.16, bulb, ball);
          if (i % 7 === 0) box(0x3c4246, u, 2.5, v + 9, 0.12, 5, 0.12, steel, round);
        }
    }
    // A gate on the avenue with the name in lights.
    for (const s of [-1, 1]) {
      box(0x7b2f25, 46.5, 3.4, s * 6.2, 1, 6.8, 1);
      box(0xe0b25a, 46.5, 6.9, s * 6.2, 1.4, 0.3, 1.4);
      solid(x + 46.5, z + s * 6.2, 1.1, 1.1);
    }
    box(0x7b2f25, 46.5, 6.2, 0, 0.8, 2, 13.4);
    for (let i = 0; i < 17; i++) for (const h of [5.1, 7.3]) box(0xffd27a, 47, h, -6.4 + i * 0.8, 0.18, 0.18, 0.18, bulb, ball);
    for (const s of [-1, 1]) board(scene, names.market.toUpperCase(), x + 46.5 + s * 0.42, 6.2, z, 11.6, 1.6, (s * Math.PI) / 2, "#5c1d17", "#ffdf9a");
    g.finish();
  }

  // ---- The funfair -------------------------------------------------------------
  function fair() {
    const { x, z } = blockOf("fair"),
      wheelAt = { x: x + 24, z: z - 20 },
      g = group(x, z, "", { gates: [["w", 0]] }),
      { box } = g;
    box(0xa79a86, 0, 0.06, 0, 97, 0.13, 97);
    box(0x5f8c45, 36, 0.1, 30, 22, 0.12, 32);
    const colours = [0xe2433b, 0xf3c13a, 0x2f9fb0, 0xf28fb0, 0x6bb35a];
    // Booths along the way in, each with a striped roof and prizes.
    for (const v of [-13, 13])
      for (let i = 0; i < 4; i++) {
        const u = -38 + i * 9.4,
          tone = colours[(i + (v > 0 ? 2 : 0)) % 5],
          s = Math.sign(v);
        solid(x + u, z + v, 6.4, 4.4);
        box(tone, u, 0.6, v - s * 1.8, 6.2, 1.1, 0.2);
        box(0xf6efdf, u, 1.2, v - s * 1.8, 6.4, 0.1, 0.6);
        box(0x7d3b45, u, 1.7, v + s * 2, 6.2, 3.3, 0.2);
        for (const p of [-3.05, 3.05]) box(0x7d3b45, u + p, 1.7, v + s * 0.2, 0.15, 3.3, 3.8);
        for (let k = 0; k < 10; k++) {
          box(k % 2 ? tone : 0xf8f3e6, u - 2.93 + k * 0.65, 3.5, v, 0.65, 0.12, 4.8, cloth);
          box(k % 2 ? tone : 0xf8f3e6, u - 2.93 + k * 0.65, 3.28, v - s * 2.4, 0.65, 0.42, 0.06, cloth);
        }
        for (let k = 0; k < 12; k++) box(colours[(k + i) % 5], u - 2.5 + (k % 6), 1.7 + Math.floor(k / 6) * 0.8, v + s * 1.7, 0.55, 0.6, 0.5, cloth, ball);
        for (let k = 0; k < 9; k++) box(0xffe2a0, u - 2.8 + k * 0.7, 3.62, v - s * 2.42, 0.13, 0.13, 0.13, bulb, ball);
      }
    // The big top.
    const [tu, tv] = [-22, 33];
    solid(x + tu, z + tv, 21, 21);
    const canvas = [[new T.CylinderGeometry(9.6, 10.6, 4.4, 20, 1, true), 2.2], [new T.ConeGeometry(11.2, 7.4, 20, 1, true), 8]];
    for (const [geo, y] of canvas) {
      const striped = geo.toNonIndexed(),
        uv = striped.attributes.uv,
        col = new Float32Array(uv.count * 3),
        red = new T.Color(0xd23a35),
        cream = new T.Color(0xf7efdd);
      for (let i = 0; i < uv.count; i++) {
        const j = Math.floor(i / 3) * 3,
          mid = (uv.getX(j) + uv.getX(j + 1) + uv.getX(j + 2)) / 3,
          tone = Math.floor(mid * 20) % 2 ? red : cream;
        col.set([tone.r, tone.g, tone.b], i * 3);
      }
      striped.setAttribute("color", new T.BufferAttribute(col, 3));
      const m = new T.Mesh(striped, new T.MeshStandardMaterial({ vertexColors: true, roughness: 0.9, side: T.DoubleSide }));
      m.position.set(tu, y, tv);
      m.castShadow = m.receiveShadow = true;
      g.root.add(m);
    }
    box(0xf3c13a, tu, 11.9, tv, 0.7, 0.7, 0.7, steel, ball);
    for (let k = 0; k < 20; k++) box(0xffd98a, tu + 11 * Math.cos(k * 0.314), 4.5, tv + 11 * Math.sin(k * 0.314), 0.26, 0.26, 0.26, bulb, ball);
    // The way in, off the avenue.
    for (const s of [-1, 1]) {
      box(0x2f9fb0, -46.4, 3.6, s * 6.4, 1.6, 7.2, 1.6);
      box(0xf3c13a, -46.4, 7.6, s * 6.4, 1.1, 1.3, 1.1, steel, ball);
      solid(x - 46.4, z + s * 6.4, 1.7, 1.7);
      board(scene, names.fair.toUpperCase(), x - 46.4 + s * 0.52, 6.4, z, 11.6, 1.9, (s * Math.PI) / 2, "#a51d3a", "#fff1c9");
    }
    box(0xe2433b, -46.4, 6.4, 0, 1, 2.4, 13);
    for (let i = 0; i < 18; i++) for (const h of [5.1, 7.7]) box([0xffe2a0, 0xff9db5, 0x9de8ff][i % 3], -47, h, -6.6 + i * 0.78, 0.22, 0.22, 0.22, bulb, ball);
    for (const u of [-6, 8]) for (const v of [-4, 4]) {
      box(0x3c4246, u, 2.6, v, 0.14, 5.2, 0.14, steel, round);
      for (let k = 0; k < 4; k++) box([0xffe2a0, 0xff9db5, 0x9de8ff, 0xffd27a][k], u, 5 - k * 0.42, v, 0.3, 0.3, 0.3, bulb, ball);
    }
    solid(wheelAt.x + 4, wheelAt.z, 14, 26);
    solid(x + 12, z + 32, 15, 15);
    g.finish();
    strongman(x + 1, z + 12);
    carousel(x + 12, z + 32);
    return kingstonEye(scene, wheelAt, phase, { scale: 0.62, minutes: 3, hall: false });
  }
  // The strength tester: a pad to punch, a tower of lights and a bell. The
  // player stands north of it and faces south.
  let tester = null;
  function strongman(x, z) {
    const g = group(x, z),
      { box } = g;
    solid(x, z + 0.7, 2.6, 2.4);
    box(0x8a1f32, 0, 0.22, 0.7, 2.6, 0.24, 2.4);
    box(0xf3c13a, 0, 0.35, 0.7, 2.7, 0.06, 2.5);
    box(0x1f2f52, 0, 3.6, 1.1, 1.5, 6.6, 0.5, steel, soft);
    box(0xf3c13a, 0, 7.05, 1.1, 1.8, 0.2, 0.72);
    for (const s of [-1, 1]) {
      box(0xf3c13a, s * 0.79, 3.6, 0.9, 0.1, 6.7, 0.16);
      for (let k = 0; k < 13; k++) box([0xffe2a0, 0xff9db5][k % 2], s * 0.79, 0.7 + k * 0.52, 0.78, 0.13, 0.13, 0.13, bulb, ball);
    }
    box(0x3a4149, 0, 1.32, 0.55, 0.18, 0.18, 0.7, steel, soft);
    box(0xd9a13a, 0, 7.55, 1.1, 0.74, 0.66, 0.74, steel, ball);
    box(0xd9a13a, 0, 7.3, 1.1, 0.95, 0.1, 0.95, steel, round);
    g.finish();
    board(scene, "STRONGMAN", x, 2.42, z + 0.82, 1.34, 0.34, Math.PI, "#a51d3a", "#fff1c9");
    const pad = new T.Mesh(new T.CylinderGeometry(0.3, 0.33, 0.3, 24).rotateX(Math.PI / 2), new T.MeshStandardMaterial({ color: 0xc8202e, roughness: 0.45 }));
    pad.position.set(0, 1.36, 0.12);
    pad.castShadow = true;
    g.root.add(pad);
    const lamps = Array.from({ length: 20 }, (_, k) => {
      const m = new T.Mesh(new T.BoxGeometry(0.92, 0.15, 0.06), new T.MeshBasicMaterial());
      m.position.set(0, 2.78 + k * 0.21, 0.83);
      g.root.add(m);
      return m;
    });
    const tones = [0x35c46a, 0xffc62e, 0xff7a1f, 0xff2d3d].map((c) => new T.Color(c));
    tester = {
      x, z: z - 0.95, yaw: Math.PI,
      // `level` from 0 to 1 is how high the light stands, `hit` how far the pad is in.
      set(level, hit = 0) {
        lamps.forEach((m, k) => m.material.color.copy(tones[k > 18 ? 3 : k > 16 ? 2 : k > 13 ? 1 : 0]).multiplyScalar(level * 20 > k ? 1.9 : 0.13));
        pad.position.z = 0.12 + hit * 0.22;
      },
    };
    tester.set(0);
  }
  function carousel(x, z) {
    const g = group(x, z, "tall"),
      { box } = g;
    box(0x7d5a3a, 0, 0.3, 0, 15, 0.5, 15, stone, round);
    box(0xf3c13a, 0, 0.56, 0, 15.2, 0.1, 15.2, stone, round);
    g.finish();
    const spin = new T.Group();
    g.root.add(spin);
    const mats = [0xe2433b, 0xf7efdd, 0xe0ac3a, 0x2f9fb0].map((color) => new T.MeshStandardMaterial({ color, roughness: 0.6, side: T.DoubleSide }));
    const add = (geo, m, px, py, pz, ry = 0) => {
      const o = new T.Mesh(geo, m);
      o.position.set(px, py, pz);
      o.rotation.y = ry;
      o.castShadow = true;
      spin.add(o);
      return o;
    };
    add(new T.CylinderGeometry(1.4, 1.6, 5, 12), mats[1], 0, 3, 0);
    for (let k = 0; k < 12; k++) add(new T.ConeGeometry(8, 3, 3, 1, true, (k / 12) * Math.PI * 2, Math.PI / 6), mats[k % 2], 0, 6.9, 0);
    add(new T.CylinderGeometry(7.9, 7.9, 0.9, 24, 1, true), mats[2], 0, 5.2, 0);
    add(new T.SphereGeometry(0.5, 14, 10), mats[2], 0, 8.5, 0);
    const lamp = new T.MeshBasicMaterial({ color: 0xffdf9a }),
      dot = new T.SphereGeometry(0.13, 8, 6);
    for (let k = 0; k < 24; k++) add(dot, lamp, 7.95 * Math.cos(k * 0.2618), 5, 7.95 * Math.sin(k * 0.2618));
    // Horses: a barrel, a neck, a head, four legs and a tail on a brass pole.
    const horse = join([
      new T.CapsuleGeometry(0.32, 0.9, 4, 10).rotateX(Math.PI / 2),
      new T.CapsuleGeometry(0.17, 0.55, 4, 8).rotateX(-0.6).translate(0, 0.5, -0.66),
      new T.CapsuleGeometry(0.14, 0.32, 4, 8).rotateX(1.1).translate(0, 0.84, -1),
      ...[[-0.18, -0.5, 0.5], [0.18, -0.5, -0.3], [-0.18, 0.5, -0.5], [0.18, 0.5, 0.35]].map(([a, b, tilt]) => new T.CapsuleGeometry(0.075, 0.62, 3, 6).rotateX(tilt).translate(a, -0.5, b)),
      new T.CapsuleGeometry(0.09, 0.45, 3, 6).rotateX(0.5).translate(0, 0.02, 0.92),
    ]);
    const pole = new T.CylinderGeometry(0.045, 0.045, 4.4, 8),
      saddle = new T.CylinderGeometry(0.345, 0.345, 0.45, 12).rotateX(Math.PI / 2),
      coats = [0xf4efe4, 0x4a3226, 0xc9b28a, 0x2b2b2e].map((color) => new T.MeshStandardMaterial({ color, roughness: 0.45 }));
    const herd = [];
    for (let k = 0; k < 16; k++) {
      const a = (k / 16) * Math.PI * 2,
        r = k % 2 ? 6.2 : 4,
        px = r * Math.cos(a),
        pz = r * Math.sin(a);
      add(pole, mats[2], px, 2.8, pz);
      herd.push([add(horse, coats[k % 4], px, 1.8, pz, Math.PI - a), add(saddle, mats[[0, 3, 2][k % 3]], px, 1.84, pz, Math.PI - a), k]);
    }
    moving.push({
      at: { x, z },
      tick(t) {
        spin.rotation.y = t * 0.42;
        for (const [h, s, k] of herd) {
          h.position.y = 1.75 + 0.3 * Math.sin(t * 2 + k * 1.7);
          s.position.y = h.position.y + 0.04;
        }
        lamp.color.setRGB(1, 0.87, 0.6).multiplyScalar(1.2 + Math.max(0, -phase.value) * 2.6);
      },
    });
  }

  // ---- The roller coaster -----------------------------------------------------
  let train = null;
  function coaster() {
    const { x, z } = blockOf("coaster"),
      ground = group(x, z, "", { gates: [["e", 14]] }),
      g = group(x, z, "tall");
    ground.box(0x6f9150, 0, 0.06, 0, 97, 0.13, 97);
    ground.box(0xa79a86, 38, 0.09, 6, 20, 0.12, 80);
    ground.finish();
    const rail = new T.CatmullRomCurve3(
      [
        [30, 3, 24], [30, 3, 4], [30, 6, -14], [27, 17, -30], [14, 27, -39], [-4, 28, -39], [-20, 18, -36], [-35, 5, -28],
        [-39, 5, -10], [-34, 15, 6], [-22, 17, 12], [-10, 11, 4], [-6, 4, -12], [4, 5, -22], [14, 12, -16], [13, 14, 0],
        [2, 9, 12], [-12, 5, 24], [-26, 9, 28], [-37, 13, 33], [-32, 12, 41], [-14, 6, 40], [6, 3, 40], [24, 3, 38],
      ].map((p) => new T.Vector3(...p)),
      true,
      "centripetal",
    );
    rail.arcLengthDivisions = 1200;
    const N = 420,
      up = new T.Vector3(0, 1, 0),
      frames = [];
    for (let i = 0; i <= N; i++) {
      const p = rail.getPointAt((i / N) % 1),
        d = rail.getTangentAt((i / N) % 1),
        e = rail.getTangentAt(((i + 5) / N) % 1),
        turn = d.x * e.z - d.z * e.x, // lean into the bend
        side = new T.Vector3().crossVectors(d, up).normalize(),
        level = T.MathUtils.smoothstep(Math.min(i, N - i), 16, 44), // flat in the station
        n = up.clone().addScaledVector(side, level * Math.max(-0.95, Math.min(0.95, turn * 4.2))).normalize();
      frames.push({ p, d, n, side: new T.Vector3().crossVectors(d, n).normalize() });
    }
    const beside = (offset, drop) => new T.CatmullRomCurve3(frames.slice(0, N).map((f) => f.p.clone().addScaledVector(f.side, offset).addScaledVector(f.n, drop)), true);
    const red = new T.MeshStandardMaterial({ color: 0xd23a35, roughness: 0.45, metalness: 0.3 }),
      white = new T.MeshStandardMaterial({ color: 0xf1efe8, roughness: 0.55 });
    for (const [o, d, r] of [[-0.6, 0, 0.11], [0.6, 0, 0.11], [0, -0.5, 0.2]]) {
      const t = new T.Mesh(new T.TubeGeometry(beside(o, d), 620, r, 6, true), red);
      t.castShadow = true;
      g.root.add(t);
    }
    const ties = new T.InstancedMesh(new T.BoxGeometry(1.3, 0.12, 0.16), white, N / 2),
      frame = new T.Matrix4();
    for (let i = 0; i < N; i += 2) {
      const f = frames[i];
      ties.setMatrixAt(i / 2, frame.makeBasis(f.side, f.n, f.d.clone().negate()).setPosition(f.p.clone().addScaledVector(f.n, -0.16)));
    }
    ties.frustumCulled = false;
    g.root.add(ties);
    // Legs wherever nothing else passes underneath.
    for (let i = 0; i < N; i += 10) {
      const { p } = frames[i];
      if (p.y < 3.4) continue;
      const clear = frames.every((f, j) => Math.min(Math.abs(i - j), N - Math.abs(i - j)) < 12 || f.p.y > p.y || Math.hypot(f.p.x - p.x, f.p.z - p.z) > 1.9);
      if (!clear) continue;
      g.box(0xf1efe8, p.x, (p.y - 0.6) / 2, p.z, 0.42, p.y - 0.6, 0.42, steel, round);
      g.box(0x8b8f8c, p.x, 0.3, p.z, 1.4, 0.6, 1.4);
      solid(x + p.x, z + p.z, 1.4, 1.4);
    }
    // The station, with a striped roof.
    solid(x + 32.6, z + 14, 9, 24);
    g.box(0x8a6242, 34, 1.3, 14, 5, 2.6, 24);
    g.box(0xe9e2d2, 34, 2.64, 14, 5.2, 0.1, 24.2);
    for (let i = 0; i < 12; i++) g.box(i % 2 ? 0x2f9fb0 : 0xf7efdd, 32, 6.4, 3 + i * 2, 11, 0.22, 2, cloth);
    for (const u of [27, 36.6]) for (const v of [3, 14, 25]) g.box(0xf1efe8, u, 3.2, v, 0.3, 6.4, 0.3, steel, round);
    for (let i = 0; i < 24; i++) g.box(0xffdf9a, 37.6, 6.2, 2.5 + i, 0.2, 0.2, 0.2, bulb, ball);
    g.box(0x1a5f78, 37.4, 8, 14, 0.3, 3.2, 20.4);
    board(scene, names.coaster.toUpperCase(), x + 37.6, 8, z + 14, 20, 3, Math.PI / 2, "#1a5f78", "#ffe08a");
    solid(x + 40, z - 24, 4, 4);
    g.box(0xe2433b, 40, 1.5, -24, 3.6, 3, 3.6, steel, soft);
    g.box(0xffe2a0, 41.85, 1.9, -24, 0.06, 1, 1.8, bulb);
    g.finish();
    // The train: it crawls up the lift hill and gravity does the rest.
    const shell = join([
      new RoundedBoxGeometry(1.5, 0.62, 2.1, 3, 0.18).translate(0, 0.42, 0),
      slab(1.3, 0.62, 0.18, 0, 0.98, 0.62),
      slab(1.3, 0.62, 0.18, 0, 0.98, -0.24),
    ]);
    const riders = join([-0.32, 0.32].flatMap((a) => [0.3, -0.56].flatMap((b) => [new T.SphereGeometry(0.17, 10, 8).translate(a, 1.42, b), new T.CapsuleGeometry(0.19, 0.32, 3, 8).translate(a, 0.98, b)])));
    const cars = [0, 1, 2, 3, 4].map((i) => {
      const c = new T.Group();
      c.matrixAutoUpdate = false;
      const body = new T.Mesh(shell, new T.MeshStandardMaterial({ color: i ? 0xf3c13a : 0xd23a35, roughness: 0.35, metalness: 0.2 }));
      body.castShadow = true;
      c.add(body, new T.Mesh(riders, new T.MeshStandardMaterial({ color: [0x7b5540, 0x33567a, 0x9b3f4d, 0x55713f, 0xc9a27a][i], roughness: 0.8 })));
      g.root.add(c);
      return c;
    });
    const length = rail.getLength(),
      top = Math.max(...frames.map((f) => f.p.y)) + 1.4;
    let s = 0,
      wait = 6,
      last = null;
    const show = () =>
      cars.forEach((c, i) => {
        const t = ((((s - i * 2.35) / length) % 1) + 1) % 1,
          k = Math.min(N - 1, Math.floor(t * N)),
          f = frames[k],
          q = frames[k + 1],
          m = t * N - k,
          p = f.p.clone().lerp(q.p, m),
          d = f.d.clone().lerp(q.d, m).normalize(),
          n = f.n.clone().lerp(q.n, m),
          side = new T.Vector3().crossVectors(d, n).normalize();
        n.crossVectors(side, d);
        c.matrix.makeBasis(side, n, d.negate()).setPosition(p.addScaledVector(n, 0.1));
        c.matrixWorldNeedsUpdate = true;
      });
    show();
    const seat = new T.Vector3(),
      head = new T.Vector3(),
      nose = new T.Vector3(),
      home = new T.Vector3(x, 0, z);
    train = {
      done: false,
      board() {
        s = 0;
        wait = 2.2;
        this.done = false;
        show();
      },
      // Puts a camera in the front seat, looking where the rails go.
      ride(cam) {
        const e = cars[0].matrix.elements;
        head.set(e[4], e[5], e[6]);
        nose.set(-e[8], -e[9], -e[10]);
        seat.set(e[12], e[13], e[14]).add(home).addScaledVector(head, 1.62).addScaledVector(nose, 0.5);
        cam.position.copy(seat);
        cam.up.copy(head);
        cam.lookAt(seat.addScaledVector(nose, 6).addScaledVector(head, -0.8));
        cam.up.set(0, 1, 0);
      },
    };
    moving.push({
      at: { x, z },
      tick(t) {
        const dt = Math.min(0.1, Math.max(0, t - (last ?? t)));
        last = t;
        if (wait > 0) {
          wait -= dt;
          return;
        }
        // On the chain up to the first summit; after that height is speed.
        const done = s / length,
          { p } = frames[Math.min(N, Math.floor(done * N))];
        s += dt * (done < 0.235 ? 4.2 : done > 0.93 ? 5 : Math.max(5, Math.sqrt(2 * 9.81 * (top - p.y)) * (1 - 0.25 * done)));
        if (s >= length) {
          s = 0;
          wait = 9;
          train.done = true;
        }
        show();
      },
    });
  }

  docks("docks");
  docks("docks2");
  quayside();
  scrap();
  buses();
  services();
  market();
  const eye = fair();
  coaster();
  return {
    tester,
    train,
    update(camera, seconds) {
      eye.update(seconds);
      for (const m of moving) if (Math.hypot(m.at.x - camera.x, m.at.z - camera.z) < 620) m.tick(seconds);
    },
  };
}
