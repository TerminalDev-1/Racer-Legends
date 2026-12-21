import * as T from "three";
import { links, cityEast } from "./network.js";
import { grids } from "./navigation.js";
import { region } from "./world.js";
import { estate } from "./districts.js";

// Rolling land around the roads, as one real surface. Its height is a function
// of where you are, and it is exactly flat anywhere near a road or a town, so
// no hill can ever end up across the tarmac.
export const CLEAR = 34, // metres beside a road that stay flat
  RISE = 190; // and how much further out the land takes to reach full height
const smooth = (t) => {
  const k = Math.max(0, Math.min(1, t));
  return k * k * (3 - 2 * k);
};
const hash = (x, z) => {
  const n = Math.sin(x * 127.1 + z * 311.7) * 43758.5453;
  return n - Math.floor(n);
};
function noise(x, z) {
  const i = Math.floor(x),
    j = Math.floor(z),
    u = x - i,
    v = z - j,
    a = u * u * (3 - 2 * u),
    b = v * v * (3 - 2 * v);
  return (hash(i, j) * (1 - a) + hash(i + 1, j) * a) * (1 - b) + (hash(i, j + 1) * (1 - a) + hash(i + 1, j + 1) * a) * b;
}
// Metres from a point to the nearest road, pavement or building plot.
export function clearance(x, z) {
  let least = Infinity;
  for (const g of grids) {
    const dx = Math.max(g.west - 11 - x, 0, x - g.east - 11),
      dz = Math.max(g.north - 11 - z, 0, z - g.south - 11);
    least = Math.min(least, Math.hypot(dx, dz));
  }
  least = Math.min(least, Math.hypot(Math.max(estate.west - x, 0, x - estate.east), Math.max(estate.north - z, 0, z - estate.south)));
  for (const edge of links) {
    // The bends are gentle, so a handful of points around here will do.
    for (let k = -6; k <= 6; k++) {
      const at = Math.max(edge.start, Math.min(edge.end, x + k * 40));
      least = Math.min(least, Math.hypot(at - x, edge.at(at) - z) - edge.width);
    }
  }
  // The river and everything beyond it belongs to the waterfront.
  return Math.min(least, x - 11);
}
export function height(x, z) {
  const free = smooth((clearance(x, z) - CLEAR) / RISE);
  if (!free) return 0;
  const broad = noise(x / 310 + 4.3, z / 270 + 9.1),
    folds = noise(x / 118 + 31.7, z / 104 + 2.6);
  return free * (3 + 46 * broad * broad + 13 * folds * folds);
}

export function terrain(scene) {
  const west = 11,
    east = 5900,
    north = -3300,
    south = 3300,
    cell = 26;
  const cols = Math.round((east - west) / cell),
    rows = Math.round((south - north) / cell);
  // In tiles, so the ones behind the camera cost nothing.
  const tiles = new T.Group(),
    across = 10,
    down = 10;
  const dry = region === "pk" || region === "in";
  const material = new T.MeshStandardMaterial({ color: 0xffffff, roughness: 0.96, vertexColors: true });
  material.onBeforeCompile = (shader) => {
    shader.vertexShader =
      "varying vec3 land;\n" + shader.vertexShader.replace("#include <begin_vertex>", "#include <begin_vertex>\n land=(modelMatrix*vec4(position,1.)).xyz;");
    shader.fragmentShader =
      `varying vec3 land;
       float lh(vec2 p){return fract(sin(dot(p,vec2(43.31,17.77)))*4673.17);}
       float ln(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);
         return mix(mix(lh(i),lh(i+vec2(1.,0.)),f.x),mix(lh(i+vec2(0.,1.)),lh(i+vec2(1.,1.)),f.x),f.y);}
      ` +
      shader.fragmentShader.replace(
        "#include <color_fragment>",
        `#include <color_fragment>
         float far=length(land-cameraPosition);
         // Mown stripes, tufts and blades, each fading out with distance.
         float tufts=ln(land.xz*1.7)*.6+ln(land.xz*5.3)*.4;
         float blades=ln(land.xz*vec2(23.,19.));
         diffuseColor.rgb*=mix(1.,.72+.5*tufts,1.-smoothstep(60.,260.,far));
         diffuseColor.rgb*=mix(1.,.8+.42*blades,1.-smoothstep(8.,42.,far));
         diffuseColor.rgb=mix(diffuseColor.rgb,diffuseColor.rgb*vec3(1.22,1.08,.72),smoothstep(.55,.85,ln(land.xz*.035)));`,
      );
  };
  const low = new T.Color(dry ? 0x6d6134 : 0x34441d),
    high = new T.Color(dry ? 0x85774a : 0x4c552a),
    field = [0x5c6430, 0x3a4c22, 0x75693a, 0x2f421f].map((c) => new T.Color(c)),
    tone = new T.Color();
  const wide = Math.ceil(cols / across),
    long = Math.ceil(rows / down);
  for (let tx = 0; tx < across; tx++)
    for (let tz = 0; tz < down; tz++) {
      const c0 = tx * wide,
        c1 = Math.min(cols, c0 + wide),
        r0 = tz * long,
        r1 = Math.min(rows, r0 + long);
      if (c1 <= c0 || r1 <= r0) continue;
      const n = c1 - c0 + 1,
        m = r1 - r0 + 1,
        pos = new Float32Array(n * m * 3),
        nor = new Float32Array(n * m * 3),
        col = new Float32Array(n * m * 3),
        idx = [];
      const ox = west + ((c0 + c1) / 2) * cell,
        oz = north + ((r0 + r1) / 2) * cell;
      for (let j = 0; j < m; j++)
        for (let i = 0; i < n; i++) {
          const k = (j * n + i) * 3,
            x = west + (c0 + i) * cell,
            z = north + (r0 + j) * cell,
            y = height(x, z);
          pos.set([x - ox, y, z - oz], k);
          const sx = (height(x + 4, z) - height(x - 4, z)) / 8,
            sz = (height(x, z + 4) - height(x, z - 4)) / 8,
            l = Math.hypot(sx, 1, sz);
          nor.set([-sx / l, 1 / l, -sz / l], k);
          // A patchwork of fields on the higher ground.
          const plot = field[Math.floor(hash(Math.floor((x + z * 0.3) / 140), Math.floor((z - x * 0.2) / 110)) * field.length)];
          tone.copy(low).lerp(high, Math.min(1, y / 42));
          if (!dry) tone.lerp(plot, 0.55 * smooth((y - 2) / 8));
          col.set([tone.r, tone.g, tone.b], k);
        }
      for (let j = 0; j < m - 1; j++)
        for (let i = 0; i < n - 1; i++) {
          const a = j * n + i,
            u = west + (c0 + i) * cell,
            v = north + (r0 + j) * cell;
          // Nothing under the streets themselves.
          if (grids.some((g) => u > g.west - 9 && u + cell < g.east + 9 && v > g.north - 9 && v + cell < g.south + 9)) continue;
          idx.push(a, a + n, a + 1, a + 1, a + n, a + n + 1);
        }
      if (!idx.length) continue;
      const g = new T.BufferGeometry();
      g.setAttribute("position", new T.BufferAttribute(pos, 3));
      g.setAttribute("normal", new T.BufferAttribute(nor, 3));
      g.setAttribute("color", new T.BufferAttribute(col, 3));
      g.setIndex(idx);
      const tile = new T.Mesh(g, material);
      tile.position.set(ox, -0.09, oz);
      tile.receiveShadow = true;
      tiles.add(tile);
    }
  scene.add(tiles);
  return tiles;
}
