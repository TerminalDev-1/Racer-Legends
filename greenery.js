import * as T from "three";

// Leaves share one sway so a gust moves down the street.
function sway(mat, clock, amount) {
  mat.onBeforeCompile = (s) => {
    s.uniforms.gust = clock;
    s.vertexShader =
      "uniform float gust;\n" +
      s.vertexShader.replace(
        "#include <begin_vertex>",
        `#include <begin_vertex>
 vec3 root=instanceMatrix[3].xyz;
 float wave=sin(gust*1.3+root.x*.21+root.z*.17)+.45*sin(gust*3.1+root.z*.6+position.x*3.);
 transformed.xz+=wave*${amount.toFixed(3)}*(.35+length(position.xz))*vec2(1.,.6);`,
      );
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
export function crown(random, clock) {
  const c = document.createElement("canvas");
  c.width = c.height = 256;
  const ctx = c.getContext("2d");
  for (let i = 0; i < 210; i++) {
    const a = random() * 6.283,
      r = Math.sqrt(random()) * 104;
    const x = 128 + r * Math.cos(a),
      y = 128 + r * Math.sin(a) * 0.86;
    const light = 24 + random() * 24 + (128 - y) * 0.07;
    ctx.fillStyle = `hsl(${72 + random() * 34} ${38 + random() * 16}% ${light}%)`;
    ctx.save();
    ctx.translate(x, y);
    ctx.rotate(random() * 6.283);
    ctx.beginPath();
    ctx.moveTo(-13, 0);
    ctx.quadraticCurveTo(0, -7.5, 13, 0);
    ctx.quadraticCurveTo(0, 7.5, -13, 0);
    ctx.fill();
    ctx.restore();
  }
  const list = [];
  for (let i = 0; i < 26; i++) {
    // Spread sprays evenly over a flattened ball.
    const y = 1 - (2 * (i + 0.5)) / 26,
      a = i * 2.39996,
      r = Math.sqrt(1 - y * y);
    const n = new T.Vector3(r * Math.cos(a), y, r * Math.sin(a));
    const p = n.clone().multiplyScalar(0.3 + 0.07 * random());
    p.y *= 0.84;
    const look = n.clone().add(new T.Vector3(random() - 0.5, random() * 0.5, random() - 0.5).multiplyScalar(1.1)).normalize();
    const q = new T.Quaternion().setFromUnitVectors(new T.Vector3(0, 0, 1), look);
    const size = 0.46 + random() * 0.16;
    list.push({ p, q, n, w: size, h: size });
  }
  return {
    geometry: cards(list),
    material: sway(
      new T.MeshLambertMaterial({
        map: texture(c),
        alphaTest: 0.45,
        side: T.DoubleSide,
      }),
      clock,
      0.011,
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
