import * as T from "three";
import { mergeGeometries } from "three/examples/jsm/utils/BufferGeometryUtils.js";
import { SOUTH, TRACK, VERGE, circuit, names, onEstate, paddock } from "./districts.js";
import { world } from "./world.js";

// The race circuit in the fields south of town: the tarmac, its kerbs and
// barriers, the grandstands, the pits and the lights. districts.js has the
// line it follows, so what you see is what the cars drive on.
const { nodes, length, at, bend } = circuit;
export const START = circuit.nearest(300, SOUTH + 130).s; // the chequered line

const normalAt = (s) => {
  const { yaw } = at(s);
  return { x: Math.cos(yaw), z: -Math.sin(yaw) }; // to the right of the way round
};
// A strip that runs along the track between two distances from its middle.
function ribbon(from, to, inner, outer, y, colour, { step = 4, high = 0 } = {}) {
  const pos = [],
    uv = [],
    col = [],
    idx = [],
    count = Math.max(1, Math.round((to - from) / step)),
    tone = new T.Color();
  for (let i = 0; i <= count; i++) {
    const s = from + ((to - from) * i) / count,
      p = at(s),
      n = normalAt(s);
    for (const [k, off] of [inner, outer].entries()) {
      pos.push(p.x + n.x * off, y + (k ? high : 0), p.z + n.z * off);
      uv.push(off / 8, s / 8);
      tone.set(colour ? colour(s, k) : 0xffffff);
      col.push(tone.r, tone.g, tone.b);
    }
    if (i) idx.push(2 * i - 2, 2 * i - 1, 2 * i, 2 * i, 2 * i - 1, 2 * i + 1);
  }
  const g = new T.BufferGeometry();
  g.setAttribute("position", new T.Float32BufferAttribute(pos, 3));
  g.setAttribute("uv", new T.Float32BufferAttribute(uv, 2));
  g.setAttribute("color", new T.Float32BufferAttribute(col, 3));
  g.setIndex(idx);
  g.computeVertexNormals();
  return g;
}
function grain(base, spread, dots) {
  const c = document.createElement("canvas");
  c.width = c.height = 256;
  const g = c.getContext("2d");
  g.fillStyle = `rgb(${base},${base},${base})`;
  g.fillRect(0, 0, 256, 256);
  let seed = 7;
  const next = () => (seed = (seed * 16807) % 2147483647) / 2147483647;
  for (let i = 0; i < dots; i++) {
    const v = base + (next() - 0.5) * spread;
    g.fillStyle = `rgb(${v},${v},${v})`;
    g.fillRect(next() * 256, next() * 256, 1 + next() * 2, 1 + next() * 2);
  }
  const map = new T.CanvasTexture(c);
  map.wrapS = map.wrapT = T.RepeatWrapping;
  map.colorSpace = T.SRGBColorSpace;
  map.anisotropy = 8;
  return map;
}

export function speedwayScene(scene, { group, board, round, bulb, solid, clock, phase }) {
  const tarmac = new T.MeshStandardMaterial({ map: grain(196, 90, 9000), vertexColors: true, roughness: 0.88, side: T.DoubleSide }),
    painted = new T.MeshStandardMaterial({ vertexColors: true, roughness: 0.6, side: T.DoubleSide }),
    steel = new T.MeshStandardMaterial({ vertexColors: true, roughness: 0.42, metalness: 0.55, side: T.DoubleSide });
  // The floodlights reach the tarmac and the grass beside it after dark.
  tarmac.emissive = new T.Color(0x5a5c62);
  tarmac.emissiveMap = tarmac.map;
  const lit = () => (tarmac.emissiveIntensity = Math.max(0, Math.min(1, -phase.value * 2)) * 0.34);
  // Everything of one kind in one stretch of track is a single mesh.
  const bins = new Map();
  const put = (geo, mat) => void bins.set(mat, [...(bins.get(mat) ?? []), geo]);
  const flush = () => {
    for (const [mat, list] of bins) {
      const m = new T.Mesh(mergeGeometries(list), mat);
      m.receiveShadow = true;
      m.castShadow = mat === steel;
      if (mat === tarmac) m.onBeforeRender = lit;
      scene.add(m);
    }
    bins.clear();
  };
  // The racing line is darker with rubber, and wanders to the inside of bends.
  const PIECE = length / 12;
  for (let k = 0; k < 12; k++) {
    const a = k * PIECE,
      b = a + PIECE;
    const lanes = [-TRACK, -5, -2.5, 0, 2.5, 5, TRACK];
    for (let i = 0; i < 6; i++)
      put(
        ribbon(a, b, lanes[i], lanes[i + 1], 0.004, (s, side) => {
          const off = lanes[i + side],
            line = Math.max(-4, Math.min(4, -bend(s + 6) * 190)),
            worn = Math.exp(-(((off - line) / 2.4) ** 2));
          return new T.Color(0x5b5e62).multiplyScalar(1 - 0.38 * worn);
        }),
        tarmac,
      );
    for (const s of [-1, 1]) {
      put(ribbon(a, b, s * TRACK, s * (VERGE + 0.4), -0.022, () => 0x8b7f66), tarmac);
      put(ribbon(a, b, s * (TRACK - 0.42), s * (TRACK - 0.18), 0.02, () => 0xf4f3ec), painted);
      // Two rails of armco with a gap where the road comes in.
      for (const y of [0.34, 0.72])
        for (let q = a; q < b - 0.1; q += PIECE / 4) {
          const end = Math.min(b, q + PIECE / 4);
          const clear = (t) => {
            const p = at(t),
              n = normalAt(t);
            return Math.abs(p.x + n.x * s * VERGE - 360) < 10 && p.z + n.z * s * VERGE < SOUTH + 126;
          };
          let from = q;
          for (let t = q; t <= end + 0.01; t += 2) {
            if (!clear(t)) continue;
            if (t - from > 2) put(ribbon(from, t, s * (VERGE + 0.4), s * (VERGE + 0.4), y, () => 0xc9ced1, { high: 0.27, step: 3 }), steel);
            from = t + 2;
          }
          if (end - from > 0.5) put(ribbon(from, end, s * (VERGE + 0.4), s * (VERGE + 0.4), y, () => 0xc9ced1, { high: 0.27, step: 3 }), steel);
        }
    }
    flush();
  }
  // Red and white kerbs, wherever it bends.
  for (const s of [-1, 1]) {
    let from = null;
    for (let d = 0; d <= length + 4; d += 4) {
      const sharp = Math.abs(bend(d)) > 0.0062 && d <= length;
      if (sharp && from === null) from = d;
      if (!sharp && from !== null) {
        if (d - from > 10)
          for (let q = from; q < d; q += 2)
            put(ribbon(q, q + 2, s * (TRACK - 0.1), s * (TRACK + 1.15), 0.03, () => (Math.round(q / 2) % 2 ? 0xd42a24 : 0xf5f4ee), { step: 2 }), painted);
        from = null;
        flush();
      }
    }
    flush();
  }
  // The road in from the grid, and the paddock beside it.
  const lot = group(360, SOUTH + 66),
    grey = 0x67696b;
  lot.box(grey, 0, -0.05, 0, 16.4, 0.1, 118);
  for (const s of [-1, 1]) {
    lot.box(0xe9e6da, s * 7.6, 0.004, 0, 0.16, 0.012, 112);
    for (let v = -50; v <= 44; v += 4) {
      if (s > 0 && Math.abs(v) < 10) continue;
      lot.box(0xf4f4ef, s * 8.7, 0.5, v, 0.14, 1, 0.14);
      if (!(s > 0 && Math.abs(v + 4) < 10 ) && v < 44) lot.box(0xf4f4ef, s * 8.7, 0.8, v + 2, 0.09, 0.14, 4);
    }
  }
  for (let v = -50; v < 50; v += 8) lot.box(0xe9e6da, 0, 0.004, v, 0.14, 0.012, 3.4);
  const px = (paddock.west + paddock.east) / 2 - 360,
    pw = paddock.east - paddock.west;
  lot.box(0x737578, px - 2.6, -0.05, 0, pw + 5.4, 0.1, paddock.south - paddock.north);
  for (let i = 0; i <= 12; i++) lot.box(0xe9e6da, 18 + i * 6, 0.006, -24, 0.14, 0.012, 11);
  // The pits: seven garages under one roof, with a row of lights.
  for (let i = 0; i < 7; i++) {
    const u = 21 + i * 10.4;
    lot.box(0x2b3135, u, 2.1, 40.5, 9.4, 4.2, 0.4);
    lot.box([0xc7342b, 0x1f5a86, 0xe0a62f, 0x2f7050, 0x7a4c8c, 0xdadfe1, 0xd9702c][i], u, 4.7, 36, 10.3, 0.9, 0.3);
    lot.box(0xffe9c4, u, 3.9, 37.6, 5, 0.1, 0.5, bulb);
    lot.box(0x3f484d, u, 0.9, 39.8, 7, 1.6, 0.8);
    lot.box(0xb63a2c, u - 1.8, 1.95, 39.7, 1.6, 0.5, 0.6);
    lot.box(0xe8ebec, u - 5.2, 2.2, 38.4, 0.24, 4.4, 5);
  }
  lot.box(0xe8ebec, 52.2, 5.3, 38.4, 74, 0.4, 7);
  lot.box(0x9aa3a8, 52.2, 7, 38.8, 60, 3, 5);
  for (let i = -9; i <= 9; i++) lot.box(0x16232c, 52.2 + i * 3.1, 7.1, 36.26, 2.5, 1.7, 0.1);
  for (const s of [-1, 1]) lot.box(0xf4f4f0, 52.2, 7 + s * 1.5, 38.8, 60.5, 0.2, 5.5);
  solid(360 + 52.2, SOUTH + 66 + 39, 74, 5);
  lot.finish();
  board(scene, names.speedway.toUpperCase() + "   •   PADDOCK", 412.2, 9.7, SOUTH + 66 + 36.2, 36, 2, Math.PI, "#111518");

  // The gate on the edge of town.
  const door = group(360, SOUTH + 13, "tall");
  for (const s of [-1, 1]) {
    door.box(0x1a1f23, s * 11, 5, 0, 1.6, 10, 1.6);
    for (let k = 0; k < 10; k++) door.box(k % 2 ? 0xf4f4f0 : 0xd42a24, s * 11, 0.5 + k, 0, 1.68, 0.5, 1.68);
  }
  door.box(0x111518, 0, 9.4, 0, 24, 3.4, 1);
  for (let i = 0; i < 24; i++) for (const s of [-1, 1]) for (const j of [0, 1]) door.box((i + j) % 2 ? 0xf4f4f0 : 0x15181a, -11.5 + i, 11.35 + j * 0.5, s * 0.3, 1, 0.5, 0.5);
  door.finish();
  for (const s of [-1, 1]) board(scene, names.speedway.toUpperCase(), 360, 9.4, SOUTH + 13 + s * 0.52, 22, 2.6, s > 0 ? 0 : Math.PI, "#111518", "#ffffff");

  // The line: chequers on the road, a gantry above it and boxes for the grid.
  const home = at(START),
    line = group(home.x, home.z, "tall"),
    right = normalAt(START),
    ahead = { x: -Math.sin(home.yaw), z: -Math.cos(home.yaw) };
  const spot = (across, along) => [right.x * across + ahead.x * along, right.z * across + ahead.z * along];
  for (let i = 0; i < 15; i++)
    for (let j = 0; j < 3; j++) {
      const [u, v] = spot(-7 + i, j - 1);
      line.box((i + j) % 2 ? 0xf5f5f0 : 0x17191b, u, 0.014, v, 1, 0.012, 1, undefined, undefined, home.yaw);
    }
  for (const s of [-1, 1]) {
    const [u, v] = spot(s * 13.4, 0);
    line.box(0x2a3035, u, 4.6, v, 0.8, 9.2, 0.8);
  }
  for (const y of [8.2, 9.6]) line.box(0x2a3035, 0, y, 0, 27.6, 0.3, 0.8, undefined, undefined, home.yaw);
  line.box(0x111518, 0, 8.9, 0, 20, 1.5, 0.5, undefined, undefined, home.yaw);
  line.finish();
  for (const s of [-1, 1]) board(scene, "START   •   FINISH", home.x - ahead.x * s * 0.27, 8.9, home.z - ahead.z * s * 0.27, 12, 1.2, home.yaw + (s > 0 ? 0 : Math.PI), "#111518");
  const lampGeo = new T.SphereGeometry(0.34, 16, 12),
    lamps = [0, 1, 2, 3, 4].map((i) => {
      const m = new T.Mesh(lampGeo, new T.MeshBasicMaterial({ color: 0x220503 })),
        [u, v] = spot(-3.2 + i * 1.6, -0.5);
      m.position.set(home.x + u, 7.6, home.z + v);
      scene.add(m);
      return m;
    });
  for (let i = 0; i < 6; i++) {
    const s = START - 8 - i * 7,
      p = at(s),
      n = normalAt(s),
      box = group(p.x + n.x * (i % 2 ? 3 : -3), p.z + n.z * (i % 2 ? 3 : -3));
    box.box(0xf4f3ec, -Math.sin(p.yaw) * 2.6, 0.014, -Math.cos(p.yaw) * 2.6, 2.6, 0.012, 0.16, undefined, undefined, p.yaw);
    for (const q of [-1, 1]) box.box(0xf4f3ec, Math.cos(p.yaw) * q * 1.22 - Math.sin(p.yaw) * 2, 0.014, -Math.sin(p.yaw) * q * 1.22 - Math.cos(p.yaw) * 2, 0.16, 0.012, 1.3, undefined, undefined, p.yaw);
    box.finish();
  }

  // Tyre walls on the outside of the sharper bends.
  const tyres = [];
  for (let s = 0; s < length; s += 1.25) {
    const b = bend(s);
    if (Math.abs(b) < 0.0085) continue;
    const p = at(s),
      n = normalAt(s),
      out = Math.sign(b) * (VERGE + 1);
    for (let k = 0; k < 3; k++) tyres.push([p.x + n.x * out, 0.16 + k * 0.29, p.z + n.z * out, (Math.floor(s / 5) + 0) % 2]);
  }
  const wall = new T.InstancedMesh(new T.TorusGeometry(0.42, 0.19, 7, 14).rotateX(Math.PI / 2), new T.MeshStandardMaterial({ roughness: 0.8 }), tyres.length),
    place = new T.Matrix4(),
    tone = new T.Color();
  tyres.forEach(([x, y, z, k], i) => {
    wall.setMatrixAt(i, place.makeTranslation(x, y, z));
    wall.setColorAt(i, tone.set(k ? 0xc9302a : 0xe9e9e4));
  });
  wall.frustumCulled = false;
  scene.add(wall);

  // Grandstands with people in them, along the start straight and at the hairpin.
  const fans = [];
  function stand(s, side, rows, wide) {
    const p = at(s),
      n = normalAt(s),
      off = side * (VERGE + 4),
      g = group(p.x + n.x * off, p.z + n.z * off, "tall"),
      face = p.yaw + (side > 0 ? 0 : Math.PI), // local +x leads away from the track
      ax = { x: n.x * side, z: n.z * side },
      al = { x: -Math.sin(p.yaw), z: -Math.cos(p.yaw) };
    const box = (color, out, y, along, w, h, l, m, geo) => g.box(color, ax.x * out + al.x * along, y, ax.z * out + al.z * along, w, h, l, m, geo, face);
    for (let r = 0; r < rows; r++) {
      box(r % 2 ? 0xa9aeb0 : 0xb7bcbe, r * 0.95, 0.5 + r * 0.24, 0, 0.98, 1 + r * 0.48, wide);
      box(world.paint, r * 0.95 + 0.15, 1.12 + r * 0.48, 0, 0.42, 0.12, wide - 1);
      for (let k = 0; k < (wide - 2) / 0.62; k++) {
        const h = Math.abs(Math.sin(k * 12.9898 + r * 78.233 + s) * 43758.5453) % 1;
        if (h > 0.74) continue;
        const along = -wide / 2 + 1.2 + k * 0.62;
        fans.push([g.root.position.x + ax.x * (r * 0.95 + 0.16) + al.x * along, 1.18 + r * 0.48, g.root.position.z + ax.z * (r * 0.95 + 0.16) + al.z * along, h]);
      }
    }
    const back = rows * 0.95 + 0.3,
      high = rows * 0.48 + 4.4;
    box(0x4f585d, back, high / 2, 0, 0.5, high, wide);
    box(0xeef0f0, back / 2 - 0.4, high, 0, back + 3, 0.3, wide + 2);
    box(world.paint, -1.9, high - 0.1, 0, 0.3, 0.7, wide + 2);
    for (let k = -2; k <= 2; k++) box(0xdfe3e4, 0.4, high / 2, (k * (wide - 2)) / 4, 0.22, high, 0.22, undefined, round);
    for (let k = -2; k <= 2; k++) box(0xfff3da, back / 2, high - 0.2, (k * (wide - 4)) / 4, 3, 0.1, 0.5, bulb);
    box(0xe8ebec, -0.75, 0.62, 0, 0.12, 1.2, wide);
    solid(g.root.position.x + ax.x * (back / 2), g.root.position.z + ax.z * (back / 2), Math.abs(ax.x) * (back + 2) + Math.abs(al.x) * wide, Math.abs(ax.z) * (back + 2) + Math.abs(al.z) * wide);
    g.finish();
  }
  const infield = Math.sign(normalAt(START).z) || 1;
  stand(START - 20, infield, 12, 62);
  stand(START + 52, infield, 12, 62);
  stand(circuit.nearest(729, SOUTH + 230).s, -Math.sign(bend(circuit.nearest(729, SOUTH + 230).s)) * -1, 9, 40);
  stand(circuit.nearest(470, SOUTH + 484).s, Math.sign(bend(circuit.nearest(530, SOUTH + 450).s)), 9, 50);
  const bob = (m) => {
    m.onBeforeCompile = (shader) => {
      shader.uniforms.clock = clock;
      shader.vertexShader =
        "uniform float clock;\n" +
        shader.vertexShader.replace(
          "#include <begin_vertex>",
          "#include <begin_vertex>\n float mood=fract(float(gl_InstanceID)*.618);transformed.y+=.07*max(0.,sin(clock*(2.5+mood*2.)+mood*40.))*step(.55,mood);",
        );
    };
    return m;
  };
  const bodies = new T.InstancedMesh(new T.CapsuleGeometry(0.2, 0.42, 3, 8).translate(0, 0.42, 0), bob(new T.MeshStandardMaterial({ roughness: 0.9 })), fans.length),
    heads = new T.InstancedMesh(new T.SphereGeometry(0.125, 10, 8).scale(0.9, 1.15, 1).translate(0, 0.96, 0), bob(new T.MeshStandardMaterial({ roughness: 0.75 })), fans.length),
    hair = new T.InstancedMesh(new T.SphereGeometry(0.137, 10, 6, 0, Math.PI * 2, 0, 1.45).scale(0.95, 1.15, 1.04).translate(0, 0.98, 0), bob(new T.MeshStandardMaterial({ roughness: 0.9 })), fans.length);
  const shirts = [0xc7342b, 0xf1efe8, 0x1f4d78, 0xe0a62f, 0x2f6a4a, 0x2b2f33, 0x8a5a9c, 0xd97b52, 0x7fa3b8],
    skins = [0xe8bd9a, 0xc68c62, 0x8a5a3c, 0x5d3a28, 0xf0cfb2],
    manes = [0x1a1412, 0x3a2418, 0x6b4628, 0x9c7a4c, 0x2b2b2e, 0xc7342b];
  fans.forEach(([x, y, z, h], i) => {
    place.makeTranslation(x, y, z);
    for (const m of [bodies, heads, hair]) m.setMatrixAt(i, place);
    bodies.setColorAt(i, tone.set(shirts[Math.floor(h * 997) % shirts.length]));
    heads.setColorAt(i, tone.set(skins[Math.floor(h * 6733) % skins.length]));
    hair.setColorAt(i, tone.set(manes[Math.floor(h * 3571) % manes.length]));
  });
  for (const m of [bodies, heads, hair]) {
    m.computeBoundingSphere();
    m.castShadow = m === bodies;
    scene.add(m);
  }

  // Hoardings, floodlights and trees, clear of the track everywhere.
  const free = (x, z, r) => {
    for (let i = 0; i < nodes.length; i += 2) if (Math.hypot(nodes[i].x - x, nodes[i].z - z) < r) return false;
    return !(Math.abs(x - 360) < r - 3 && z < SOUTH + 134) && !(x > 360 && x < 460 && z < SOUTH + 112);
  };
  const sponsors = [["CROWN JEWELERS", "#0e1524", "#f2c14e"], ["LEGENDS MOTORS", "#0d0f12", "#ffffff"], ["NORTH BANK", "#192a41", "#ffffff"], ["RLN SPORT", "#b3211a", "#ffffff"], ["STATION COFFEE", "#193c37", "#ffd697"], ["PORT GOODS", "#e0912a", "#141414"]];
  for (let i = 0; i < 18; i++) {
    const s = (i * length) / 18 + 14,
      side = i % 2 ? 1 : -1,
      p = at(s),
      n = normalAt(s),
      x = p.x + n.x * side * (VERGE + 2.6),
      z = p.z + n.z * side * (VERGE + 2.6);
    if (!free(x, z, VERGE + 2) || (Math.abs(s - START) < 100 && side === infield)) continue;
    const [text, color, ink] = sponsors[i % 6];
    board(scene, text, x, 1.25, z, 11, 1.5, p.yaw - (side * Math.PI) / 2, color, ink).material.side = T.DoubleSide;
  }
  for (let i = 0; i < 14; i++) {
    const s = (i * length) / 14 + 30,
      p = at(s),
      n = normalAt(s),
      side = i % 2 ? 1 : -1,
      x = p.x + n.x * side * 17.5,
      z = p.z + n.z * side * 17.5;
    if (!free(x, z, 15.5) || (Math.abs(s - START) < 110 && side === infield)) continue;
    const g = group(x, z, "tall");
    g.box(0x8f999d, 0, 9, 0, 0.36, 18, 0.36, undefined, round);
    g.box(0x596268, 0, 18.4, 0, 4.4, 2, 0.4, undefined, undefined, p.yaw - Math.PI / 2);
    for (let k = -2; k <= 2; k++)
      for (const j of [-0.45, 0.45]) {
        const [c, q] = [Math.cos(p.yaw - Math.PI / 2), Math.sin(p.yaw - Math.PI / 2)];
        g.box(0xfff6e2, c * k * 0.82 + q * -side * 0.24, 18.4 + j, -q * k * 0.82 + c * -side * 0.24, 0.66, 0.66, 0.12, bulb, undefined, p.yaw - Math.PI / 2);
      }
    g.finish();
  }
  // Posts behind the armco.
  const posts = [];
  for (let s = 0; s < length; s += 4)
    for (const side of [-1, 1]) {
      const p = at(s),
        n = normalAt(s),
        x = p.x + n.x * side * (VERGE + 0.5),
        z = p.z + n.z * side * (VERGE + 0.5);
      if (!(Math.abs(x - 360) < 10 && z < SOUTH + 126)) posts.push([x, z]);
    }
  const pegs = new T.InstancedMesh(new T.BoxGeometry(0.12, 1.05, 0.12), new T.MeshStandardMaterial({ color: 0x7c858a, roughness: 0.6 }), posts.length);
  posts.forEach(([x, z], i) => pegs.setMatrixAt(i, place.makeTranslation(x, 0.5, z)));
  pegs.computeBoundingSphere();
  scene.add(pegs);
  let seed = 41;
  const random = () => (seed = (seed * 16807) % 2147483647) / 2147483647;
  for (let gx = 80; gx < 790; gx += 90)
    for (let gz = SOUTH + 60; gz < SOUTH + 540; gz += 90) {
      const g = group(gx, gz);
      let any = false;
      for (let k = 0; k < 7; k++) {
        const u = (random() - 0.5) * 88,
          v = (random() - 0.5) * 88;
        if (!onEstate(gx + u, gz + v, 4) || !free(gx + u, gz + v, 27)) continue;
        any = true;
        if (k < 4) g.tree(u, v, -0.09);
        else g.bush(u, v, 1.6 + random() * 1.4);
      }
      if (any) g.finish();
      else scene.remove(g.root);
    }
  // Woods all round, so the circuit sits in a clearing.
  for (let k = 0; k < 26; k++) {
    const south = k < 15,
      g = group(south ? 20 + k * 58 : k % 2 ? 6 : 832, south ? SOUTH + 566 : SOUTH + 60 + (k - 15) * 46);
    for (let i = 0; i < 11; i++) g.tree((random() - 0.5) * (south ? 56 : 26) + (k % 2 && !south ? 14 : 0), (random() - 0.5) * (south ? 34 : 46), -0.09);
    for (let i = 0; i < 4; i++) g.bush((random() - 0.5) * 40, south ? -20 + random() * 5 : (random() - 0.5) * 46, 2 + random() * 1.6);
    g.finish();
  }

  return {
    // How many red lights are lit, or "go" for all green, or nothing.
    lights(state) {
      lamps.forEach((m, i) => m.material.color.set(state === "go" ? 0x2bff6a : i < (state ?? 0) ? 0xff1f12 : 0x220503).multiplyScalar(state === "go" || i < (state ?? 0) ? 2.4 : 1));
    },
  };
}
