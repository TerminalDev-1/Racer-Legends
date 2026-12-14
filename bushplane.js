import * as T from "three";
import { mergeGeometries } from "three/addons/utils/BufferGeometryUtils.js";
import { tube } from "./bodywork.js";

// A smuggler's plane: one big engine, a high wing on struts, fat tyres and no
// markings anywhere. Nose towards -z, the wheels stand on y = 0.
const SPAN = 7.6;
// Cross-sections from nose to tail: z, half width, bottom, top.
const hull = [
  [-4.55, 0.3, 1.42, 1.98], [-4.35, 0.5, 1.2, 2.16], [-3.6, 0.6, 1.02, 2.28], [-2.75, 0.7, 0.92, 2.36], [-2.3, 0.8, 0.88, 2.5], [-1.75, 0.84, 0.86, 2.86],
  [-0.9, 0.86, 0.86, 2.95], [1.4, 0.86, 0.88, 2.95], [2.4, 0.78, 1.05, 2.9], [3.8, 0.5, 1.52, 2.76], [5.4, 0.22, 2.02, 2.62], [6.3, 0.07, 2.3, 2.54],
];
function at(z) {
  const i = Math.max(1, hull.findIndex((h) => h[0] >= z)),
    [a, b] = [hull[i - 1], hull[i] ?? hull.at(-1)],
    t = Math.min(1, Math.max(0, (z - a[0]) / (b[0] - a[0] || 1)));
  return a.map((v, k) => v + (b[k] - v) * t);
}
// A point on the skin: `a` goes round from the top (0) by the right side.
function skin(z, a, out = 0) {
  const [, w, low, top] = at(z),
    h = (top - low) / 2,
    p = 2.9,
    c = Math.cos(a),
    s = Math.sin(a),
    r = 1 / (Math.abs(s) ** p + Math.abs(c) ** p) ** (1 / p);
  return [s * r * (w + out), low + h + c * r * (h + out), z];
}
function panel(z0, z1, a0, a1, out = 0.012, n = 8, m = 6) {
  const pts = [],
    idx = [];
  for (let i = 0; i <= n; i++)
    for (let j = 0; j <= m; j++) pts.push(...skin(z0 + ((z1 - z0) * i) / n, a0 + ((a1 - a0) * j) / m, out));
  const w = m + 1;
  for (let i = 0; i < n; i++)
    for (let j = 0; j < m; j++) idx.push(i * w + j, i * w + j + 1, (i + 1) * w + j, i * w + j + 1, (i + 1) * w + j + 1, (i + 1) * w + j);
  const g = new T.BufferGeometry();
  g.setAttribute("position", new T.Float32BufferAttribute(pts, 3));
  g.setIndex(idx);
  g.computeVertexNormals();
  return g;
}
// A wing or fin: an aerofoil drawn out along x, with a taper.
function foil(span, root, tip, thick, sweep = 0) {
  const pts = [],
    idx = [],
    ring = 18;
  for (let i = 0; i <= 10; i++) {
    const t = i / 10,
      chord = root + (tip - root) * t,
      fat = thick * (i === 10 ? 0.35 : 1 - 0.35 * t);
    for (let j = 0; j < ring; j++) {
      const a = (j / ring) * Math.PI * 2,
        x = (1 - Math.cos(a)) / 2; // 0 at the leading edge
      const y = Math.sin(a) * fat * (1.15 * Math.sqrt(x) - 1.15 * x + 0.04) * (Math.sin(a) > 0 ? 1.25 : 0.7);
      pts.push(span * t, y, (x - 0.3) * chord + sweep * t);
    }
  }
  for (let i = 0; i < 10; i++)
    for (let j = 0; j < ring; j++) {
      const k = (j + 1) % ring,
        w = ring;
      idx.push(i * w + j, (i + 1) * w + j, i * w + k, i * w + k, (i + 1) * w + j, (i + 1) * w + k);
    }
  const g = new T.BufferGeometry();
  g.setAttribute("position", new T.Float32BufferAttribute(pts, 3));
  g.setIndex(idx);
  g.computeVertexNormals();
  return g;
}
const bare = (g) => {
  const n = g.index ? g.toNonIndexed() : g;
  for (const k of Object.keys(n.attributes)) if (k !== "position" && k !== "normal") n.deleteAttribute(k);
  return n;
};
// A round bar between two points.
function strut(a, b, r, flat = 1) {
  const from = new T.Vector3(...a),
    to = new T.Vector3(...b),
    g = new T.CylinderGeometry(r, r, from.distanceTo(to), 12).scale(1, 1, flat);
  g.applyQuaternion(new T.Quaternion().setFromUnitVectors(new T.Vector3(0, 1, 0), to.clone().sub(from).normalize()));
  return g.translate((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, (a[2] + b[2]) / 2);
}
export function bushplane() {
  const root = new T.Group();
  const mat = (color, roughness = 0.45, metalness = 0.25) => new T.MeshStandardMaterial({ color, roughness, metalness, side: T.DoubleSide });
  const body = mat(0xd8d5ca, 0.42),
    stripe = mat(0x5d2a24, 0.5),
    glass = new T.MeshPhysicalMaterial({ color: 0x0b1216, roughness: 0.08, metalness: 0.3, clearcoat: 1, side: T.DoubleSide }),
    steel = mat(0x8d9498, 0.35, 0.8),
    dark = mat(0x1b1d1f, 0.7, 0.1),
    rubber = mat(0x141516, 0.95, 0),
    primer = mat(0x8b8f86, 0.8, 0.1);
  const add = (material, ...parts) => {
    const m = new T.Mesh(parts.length > 1 ? mergeGeometries(parts.map(bare)) : parts[0], material);
    m.castShadow = m.receiveShadow = true;
    root.add(m);
    return m;
  };
  const shell = panel(-4.55, 6.3, 0, Math.PI * 2, 0, 60, 40);
  const nose = new T.SphereGeometry(1, 24, 14, 0, Math.PI * 2, 0, Math.PI / 2).rotateX(-Math.PI / 2).scale(0.3, 0.28, 0.14).translate(0, 1.7, -4.55);
  const wings = [-1, 1].map((s) => {
    const g = foil(SPAN, 1.72, 1.3, 0.62);
    if (s < 0) g.scale(-1, 1, 1);
    return g.rotateZ(s * 0.025).translate(s * 0.3, 3.02, -0.45);
  });
  add(body, shell, nose, ...wings, new T.BoxGeometry(1.2, 0.22, 1.75).translate(0, 2.98, -0.28));
  add(body, ...[-1, 1].map((s) => foil(2.5, 1.15, 0.75, 0.3, 0.16).scale(s, 1, 1).translate(0, 2.5, 5.55)), foil(2.1, 1.7, 0.85, 0.3, 0.85).rotateZ(Math.PI / 2).translate(0, 2.5, 5.35));
  // Where the name of an owner should be, somebody has been over it with primer.
  add(primer, ...[-1, 1].map((s) => panel(2.5, 3.9, s * 1.15, s * 1.85, 0.014)));
  add(stripe, ...[-1, 1].map((s) => panel(-4.3, 5.6, s * 1.62, s * 1.8, 0.01, 40, 2)), ...[-1, 1].map((s) => new T.BoxGeometry(0.02, 0.5, 0.8).translate(s * 0.075, 4.1, 6.15)));
  // Windscreen, doors and five windows a side.
  add(glass, panel(-2.28, -1.74, -0.98, 0.98, 0.014, 6, 16), ...[-1, 1].flatMap((s) => [[-1.62, -0.9], [-0.55, 0.0], [0.25, 0.8], [1.05, 1.55]].map(([a, b]) => panel(a, b, s * 0.92, s * 1.34, 0.014))));
  add(dark, ...[-1, 1].flatMap((s) => [-1.68, -0.8].map((z) => panel(z, z + 0.02, s * 0.9, s * 2.3, 0.013, 1, 12))), panel(0.95, 0.97, 0.9, 2.35, 0.013, 1, 12), panel(2.2, 2.22, 0.9, 2.35, 0.013, 1, 12));
  // Struts, gear, exhaust and the air intake under the nose.
  add(
    steel,
    ...[-1, 1].flatMap((s) => [strut([s * 0.8, 1.05, -0.35], [s * 4.1, 3.05, -0.5], 0.055, 2.2), strut([s * 0.78, 1.05, 0.15], [s * 4.1, 3.05, 0.2], 0.04, 2), strut([s * 0.55, 0.95, 0.35], [s * 1.5, 0.42, 0.35], 0.07, 1.6)]),
    strut([0, 1.2, -3.2], [0, 0.4, -3.35], 0.06),
    tube(0.075, 0.5, 0.42, 1.2, -3.75, 16, "z"),
    tube(0.075, 0.5, -0.42, 1.2, -3.75, 16, "z"),
  );
  add(dark, new T.BoxGeometry(0.5, 0.16, 0.1).translate(0, 1.2, -4.42), new T.BoxGeometry(0.16, 0.5, 0.02).translate(0, 3.05, 6.32));
  add(rubber, ...[[-1.55, 0.35], [1.55, 0.35]].map(([x, z]) => new T.TorusGeometry(0.26, 0.15, 12, 26).rotateY(Math.PI / 2).translate(x, 0.41, z)), new T.TorusGeometry(0.2, 0.12, 12, 24).rotateY(Math.PI / 2).translate(0, 0.32, -3.35));
  add(steel, ...[[-1.55, 0.35, 0.41, 0.16], [1.55, 0.35, 0.41, 0.16], [0, -3.35, 0.32, 0.12]].map(([x, z, y, r]) => tube(r, 0.14, x, y, z, 18)));
  // The propeller: three blades, or a blur.
  const prop = new T.Group();
  prop.position.set(0, 1.7, -4.72);
  const spinner = new T.Mesh(new T.ConeGeometry(0.2, 0.42, 22).rotateX(-Math.PI / 2).translate(0, 0, -0.16), steel);
  prop.add(spinner);
  for (let i = 0; i < 3; i++) {
    const blade = new T.Mesh(new T.BoxGeometry(0.15, 1.28, 0.028).translate(0, 0.7, 0), dark);
    blade.rotation.order = "ZYX";
    blade.rotation.set(0, 0.45, (i * Math.PI * 2) / 3);
    blade.castShadow = true;
    prop.add(blade);
  }
  const blur = new T.Mesh(
    new T.CircleGeometry(1.34, 40),
    new T.ShaderMaterial({
      transparent: true, depthWrite: false, side: T.DoubleSide, uniforms: { a: { value: 0 } },
      vertexShader: "varying vec2 p;void main(){p=position.xy;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}",
      fragmentShader: "varying vec2 p;uniform float a;void main(){float r=length(p)/1.34;gl_FragColor=vec4(vec3(.16,.17,.18)+.25*smoothstep(.93,.95,r),a*(.16+.07*sin(atan(p.y,p.x)*6.))*(1.-smoothstep(.97,1.,r)));}",
    }),
  );
  prop.add(blur);
  root.add(prop);
  // Lights: red and green on the tips, white on the tail.
  const lamps = [[-SPAN - 0.3, 3.22, -0.6, 0xff2a1c], [SPAN + 0.3, 3.22, -0.6, 0x21ff7c], [0, 2.6, 6.4, 0xffffff]].map(([x, y, z, color]) => {
    const m = new T.Mesh(new T.SphereGeometry(0.055, 12, 8), new T.MeshBasicMaterial({ color: new T.Color(color).multiplyScalar(4) }));
    m.position.set(x, y, z);
    root.add(m);
    return m;
  });
  return {
    root,
    lamps,
    // `rate` is 0 standing still, 1 flat out.
    spin(dt, rate) {
      prop.rotation.z += dt * (rate > 0.15 ? 31 : rate * 60);
      blur.material.uniforms.a.value = Math.min(1, rate * 1.6);
      for (const m of prop.children) if (m !== blur && m !== spinner) m.visible = rate < 0.6;
    },
  };
}
