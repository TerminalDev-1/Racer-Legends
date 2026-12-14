import { mergeGeometries } from "three/addons/utils/BufferGeometryUtils.js";
import { lampLight } from "./facade.js";
import * as T from "three";

// How hard a storm is shaking the trees, from 0 to 1.
export const gale = { value: 0 };
// Leaves share one sway so a gust moves down the street.
function sway(mat, clock, amount, phase) {
  mat.onBeforeCompile = (s) => {
    s.uniforms.gust = clock;
    s.uniforms.gale = gale;
    if (phase) s.uniforms.phase = phase;
    s.vertexShader =
      "uniform float gust,gale;varying vec3 world;varying vec3 leaf;\n" +
      s.vertexShader.replace(
        "#include <begin_vertex>",
        `#include <begin_vertex>
 vec3 root=instanceMatrix[3].xyz;
 leaf=position;
 world=(modelMatrix*instanceMatrix*vec4(position,1.)).xyz;
 float wave=sin(gust*1.3+root.x*.21+root.z*.17)+.45*sin(gust*3.1+root.z*.6+position.x*3.);
 wave=mix(wave,1.6+1.7*sin(gust*8.+root.x*.4+position.z*2.)+.9*sin(gust*13.+root.z+position.x*4.),gale);
 transformed.xz+=wave*${amount.toFixed(3)}*(.35+length(position.xz))*vec2(1.,.6);`,
      );
    if (!phase) return;
    // The heart of the crown stays dark, the outer leaves catch the light,
    // and street lamps light the underside after dark.
    s.fragmentShader =
      "varying vec3 world;varying vec3 leaf;uniform float phase;" +
      lampLight +
      s.fragmentShader
        .replace("#include <color_fragment>", `#include <color_fragment>
 float outer=smoothstep(.16,.5,length(leaf*vec3(1.,1.15,1.)));
 // Gaps between the boughs, sunlit tips, and no two trees quite alike.
 float bough=sin(leaf.x*17.+world.x)*sin(leaf.y*19.+1.)*sin(leaf.z*16.+world.z);
 diffuseColor.rgb*=(.34+1.05*outer)*(.66+.62*smoothstep(-.42,.4,leaf.y))*(1.+.3*bough);
 diffuseColor.rgb*=mix(vec3(1.06,1.,.82),vec3(.9,1.02,1.),.5+.5*sin(dot(floor(world.xz/9.),vec2(3.1,5.7))));`)
        .replace("#include <opaque_fragment>", `outgoingLight+=diffuseColor.rgb*lampGlow(world)*smoothstep(.15,-.65,phase)*.3;
 #include <opaque_fragment>`);
  };
  return mat;
}
function texture(canvas) {
  const map = new T.CanvasTexture(canvas);
  map.colorSpace = T.SRGBColorSpace;
  map.anisotropy = 4;
  return map;
}
function cards(list) {
  const pos = [],
    nor = [],
    uv = [],
    idx = [];
  for (const { p, q, n, w, h } of list) {
    const base = pos.length / 3;
    for (const [x, y] of [
      [-0.5, -0.5],
      [0.5, -0.5],
      [0.5, 0.5],
      [-0.5, 0.5],
    ]) {
      const v = new T.Vector3(x * w, y * h, 0).applyQuaternion(q).add(p);
      pos.push(v.x, v.y, v.z);
      // Round normals shade the whole crown as one soft volume.
      const m = n.clone().multiplyScalar(0.7).add(v.clone().normalize()).normalize();
      nor.push(m.x, m.y, m.z);
      uv.push(x + 0.5, y + 0.5);
    }
    idx.push(base, base + 1, base + 2, base, base + 2, base + 3);
  }
  const g = new T.BufferGeometry();
  g.setAttribute("position", new T.Float32BufferAttribute(pos, 3));
  g.setAttribute("normal", new T.Float32BufferAttribute(nor, 3));
  g.setAttribute("uv", new T.Float32BufferAttribute(uv, 2));
  g.setIndex(idx);
  return g;
}
export function crown(random, clock, phase) {
  // A spray of small leaves on twigs, denser towards the stem.
  const c = document.createElement("canvas");
  c.width = c.height = 512;
  const ctx = c.getContext("2d");
  ctx.strokeStyle = "#4b4230";
  for (let i = 0; i < 11; i++) {
    const a = random() * 6.283;
    ctx.lineWidth = 2 + random() * 2.5;
    ctx.beginPath();
    ctx.moveTo(256, 256);
    ctx.quadraticCurveTo(256 + 90 * Math.cos(a + 0.4), 256 + 90 * Math.sin(a + 0.4), 256 + 200 * Math.cos(a), 256 + 200 * Math.sin(a));
    ctx.stroke();
  }
  for (let i = 0; i < 1150; i++) {
    const a = random() * 6.283,
      r = random() ** 0.62 * (188 + 46 * Math.sin(a * 5 + 1)),
      x = 256 + r * Math.cos(a),
      y = 256 + r * Math.sin(a);
    const light = 17 + (i / 1150) * 20 + random() * 10,
      size = 8 + random() * 6;
    ctx.fillStyle = `hsl(${76 + random() * 28} ${32 + random() * 16}% ${light}%)`;
    ctx.save();
    ctx.translate(x, y);
    ctx.rotate(a + (random() - 0.5) * 2.2);
    ctx.beginPath();
    ctx.moveTo(-size, 0);
    ctx.quadraticCurveTo(-size * 0.1, -size * 0.75, size, 0);
    ctx.quadraticCurveTo(-size * 0.1, size * 0.75, -size, 0);
    ctx.fill();
    ctx.restore();
  }
  // Clumps of foliage on separate boughs, rather than one round ball.
  const list = [],
    boughs = [
      [0, 0.25, 0.02, 0.24],
      [0.17, 0.15, 0.13, 0.21],
      [-0.16, 0.18, -0.12, 0.22],
      [0.28, 0.0, -0.04, 0.2],
      [-0.27, 0.01, 0.1, 0.21],
      [0.06, 0.02, -0.28, 0.2],
      [-0.04, 0.0, 0.29, 0.2],
      [0.18, -0.16, -0.18, 0.16],
      [-0.2, -0.17, -0.13, 0.17],
      [0.1, -0.18, 0.19, 0.17],
    ];
  for (const [bx, by, bz, size] of boughs)
    for (let i = 0; i < 9; i++) {
      const y = 1 - (2 * (i + 0.5)) / 9,
        a = i * 2.39996 + bx * 20,
        r = Math.sqrt(1 - y * y),
        n = new T.Vector3(r * Math.cos(a), y, r * Math.sin(a)),
        p = new T.Vector3(bx, by, bz).addScaledVector(n, size * (0.5 + random() * 0.34));
      const look = n.clone().add(new T.Vector3(random() - 0.5, random() * 0.6, random() - 0.5)).normalize(),
        q = new T.Quaternion().setFromUnitVectors(new T.Vector3(0, 0, 1), look),
        w = size * (1.2 + random() * 0.45);
      list.push({ p, q, n, w, h: w });
    }
  // Trunk in metres across and one unit tall, forking into the crown.
  const limb = (from, to, r0, r1) => {
    const a = new T.Vector3(...from),
      d = new T.Vector3(...to).sub(a);
    return new T.CylinderGeometry(r1, r0, d.length(), 7, 1, true)
      .translate(0, d.length() / 2, 0)
      .applyQuaternion(new T.Quaternion().setFromUnitVectors(new T.Vector3(0, 1, 0), d.normalize()))
      .translate(a.x, a.y, a.z);
  };
  const trunk = mergeGeometries([
    limb([0, 0, 0], [0.02, 0.14, 0], 0.23, 0.145),
    limb([0.02, 0.12, 0], [0.05, 0.95, 0.03], 0.145, 0.105),
    limb([0.05, 0.9, 0.03], [0.5, 1.45, 0.2], 0.08, 0.03),
    limb([0.05, 0.86, 0.03], [-0.55, 1.4, 0.15], 0.075, 0.03),
    limb([0.05, 0.92, 0.03], [0.05, 1.5, -0.5], 0.07, 0.025),
  ]);
  return {
    trunk,
    geometry: cards(list),
    material: sway(
      new T.MeshLambertMaterial({ map: texture(c), alphaTest: 0.42, side: T.DoubleSide }),
      clock,
      0.011,
      phase,
    ),
  };
}
export function palm(random, clock) {
  const c = document.createElement("canvas");
  c.width = 512;
  c.height = 128;
  const ctx = c.getContext("2d");
  ctx.lineCap = "round";
  for (let i = 0; i < 62; i++)
    for (const s of [-1, 1]) {
      const x = 14 + i * 7.9,
        reach = 59 * Math.sin(Math.min(1, (x + 40) / 210) * 1.57) * (1 - (x / 540) ** 3);
      ctx.strokeStyle = `hsl(${78 + random() * 22} ${40 + random() * 14}% ${24 + random() * 20}%)`;
      ctx.lineWidth = 5.4;
      ctx.beginPath();
      ctx.moveTo(x, 64);
      ctx.quadraticCurveTo(x + 14, 64 + s * reach * 0.5, x + 34, 64 + s * reach);
      ctx.stroke();
    }
  ctx.strokeStyle = "#8a8b4b";
  ctx.lineWidth = 7;
  ctx.beginPath();
  ctx.moveTo(0, 64);
  ctx.lineTo(500, 64);
  ctx.stroke();
  const pos = [],
    nor = [],
    uv = [],
    idx = [];
  // Arched fronds in three tiers, drooping further with age.
  for (let f = 0; f < 19; f++) {
    const a = f * 2.39996,
      tier = f / 19,
      rise = 0.95 - tier * 1.15,
      length = 0.86 + random() * 0.2;
    const dx = Math.cos(a),
      dz = Math.sin(a),
      base = pos.length / 3;
    for (let i = 0; i <= 6; i++) {
      const t = i / 6,
        out = length * t * (1 - 0.17 * t),
        y = rise * t * 0.55 - t * t * (0.5 + tier * 0.35);
      for (const s of [-1, 0, 1]) {
        const w = s * 0.165;
        pos.push(dx * out - dz * w, y - Math.abs(s) * 0.055, dz * out + dx * w);
        nor.push(dx * 0.35 - dz * s * 0.35, 0.86, dz * 0.35 + dx * s * 0.35);
        uv.push(t, 0.5 + s * 0.5);
      }
      if (i)
        for (const k of [0, 1]) {
          const b = base + i * 3 + k;
          idx.push(b - 3, b, b - 2, b - 2, b, b + 1);
        }
    }
  }
  const g = new T.BufferGeometry();
  g.setAttribute("position", new T.Float32BufferAttribute(pos, 3));
  g.setAttribute("normal", new T.Float32BufferAttribute(nor, 3));
  g.setAttribute("uv", new T.Float32BufferAttribute(uv, 2));
  g.setIndex(idx);
  // Unit-height trunk with ring scars and a gentle lean.
  const trunk = new T.CylinderGeometry(0.13, 0.2, 1, 9, 12, true).translate(0, 0.5, 0);
  const tp = trunk.attributes.position;
  for (let i = 0; i < tp.count; i++) {
    const y = tp.getY(i),
      ring = 1 + 0.09 * (Math.round(y * 12) % 2) + 0.35 * Math.max(0, 0.08 - y) * 8;
    tp.setXYZ(i, tp.getX(i) * ring + 0.55 * y * y, y, tp.getZ(i) * ring);
  }
  trunk.computeVertexNormals();
  return {
    trunk,
    geometry: g,
    material: sway(
      new T.MeshLambertMaterial({ map: texture(c), alphaTest: 0.4, side: T.DoubleSide }),
      clock,
      0.02,
    ),
  };
}
