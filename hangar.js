import * as T from "three";
import { pedestrian } from "./pedestrian.js";
import { roomCamera } from "./interior.js";
import { bushplane } from "./bushplane.js";
import { makeCar } from "./car.js";

// Somewhere outside the city: a tin hangar at night with one plane in it.
// Nobody says where it is.
const W = 11.5,
  D = 14;
export function hangar() {
  const scene = new T.Scene(),
    avatar = pedestrian(scene);
  scene.background = new T.Color(0x04060a);
  scene.fog = new T.FogExp2(0x070a10, 0.017);
  const mat = (color, roughness = 0.7, metalness = 0) => new T.MeshStandardMaterial({ color, roughness, metalness });
  const lit = (r, g, b) => new T.MeshBasicMaterial({ color: new T.Color(r, g, b) });
  // Ribbed tin, and concrete with years of oil on it.
  const tin = (() => {
    const c = document.createElement("canvas");
    c.width = 256;
    c.height = 256;
    const p = c.getContext("2d");
    for (let x = 0; x < 256; x++) {
      const v = 128 + 52 * Math.sin((x / 256) * Math.PI * 16);
      p.fillStyle = `rgb(${v},${v},${v})`;
      p.fillRect(x, 0, 1, 256);
    }
    const tex = new T.CanvasTexture(c);
    tex.wrapS = tex.wrapT = T.RepeatWrapping;
    return tex;
  })();
  const ribs = (color, u) => {
    const map = tin.clone();
    map.repeat.set(u, 1);
    return new T.MeshStandardMaterial({ color, roughness: 0.55, metalness: 0.35, bumpMap: map, bumpScale: 2.4 });
  };
  const concrete = (() => {
    const c = document.createElement("canvas");
    c.width = c.height = 1024;
    const p = c.getContext("2d");
    p.fillStyle = "#6f706c";
    p.fillRect(0, 0, 1024, 1024);
    let seed = 9;
    const r = () => ((seed = (seed * 16807) % 2147483647) / 2147483647);
    for (let i = 0; i < 9000; i++) {
      const v = 90 + r() * 45;
      p.fillStyle = `rgba(${v},${v},${v - 3},.22)`;
      p.fillRect(r() * 1024, r() * 1024, 1 + r() * 5, 1 + r() * 5);
    }
    for (let i = 0; i < 16; i++) {
      const x = 260 + r() * 520,
        y = 300 + r() * 520,
        s = 16 + r() * 60,
        g = p.createRadialGradient(x, y, 0, x, y, s);
      g.addColorStop(0, "rgba(16,15,14,.6)");
      g.addColorStop(1, "rgba(16,15,14,0)");
      p.fillStyle = g;
      p.fillRect(x - s, y - s, s * 2, s * 2);
    }
    p.strokeStyle = "rgba(20,20,20,.55)";
    p.lineWidth = 2.5;
    for (let i = 1; i < 5; i++) {
      p.beginPath();
      p.moveTo(i * 204.8, 0);
      p.lineTo(i * 204.8, 1024);
      p.moveTo(0, i * 204.8);
      p.lineTo(1024, i * 204.8);
      p.stroke();
    }
    const tex = new T.CanvasTexture(c);
    tex.colorSpace = T.SRGBColorSpace;
    tex.anisotropy = 8;
    return tex;
  })();
  const cube = new T.BoxGeometry(),
    cyl = new T.CylinderGeometry(0.5, 0.5, 1, 24);
  const make = (m, x, y, z, w, h, d, geo = cube) => {
    const o = new T.Mesh(geo, m);
    o.position.set(x, y, z);
    o.scale.set(w, h, d);
    o.castShadow = o.receiveShadow = !m.isMeshBasicMaterial;
    scene.add(o);
    return o;
  };
  const steel = mat(0x3b444b, 0.5, 0.6),
    wood = mat(0x7a5a36, 0.85),
    black = mat(0x15171a, 0.6),
    red = mat(0x8e2a1f, 0.5, 0.2),
    yellow = mat(0xd2a21f, 0.6),
    blue = mat(0x254a6b, 0.5, 0.3),
    canvas = mat(0x59604a, 0.95);
  make(new T.MeshStandardMaterial({ map: concrete, roughness: 0.62 }), 0, -0.05, 0, 2 * W + 1, 0.1, 2 * D + 1);
  // ---- The shell: walls, a round roof on steel arches, and doors ajar -------------
  for (const s of [-1, 1]) make(ribs(0x7c878c, 14), s * (W + 0.1), 2, 0, 0.1, 4, 2 * D).rotation.y = 0;
  make(ribs(0x7c878c, 12), 0, 4.5, D, 2 * W, 9, 0.1);
  const roof = new T.Mesh(new T.CylinderGeometry(W + 1.7, W + 1.7, 2 * D, 44, 1, true, -1.12, 2.24).rotateX(Math.PI / 2), ribs(0x69747a, 30));
  roof.material.side = T.DoubleSide;
  roof.geometry.rotateZ(Math.PI);
  roof.position.y = -1.75;
  roof.receiveShadow = true;
  scene.add(roof);
  roof.scale.y = 0.88;
  roof.position.y = -0.95;
  const rib = new T.TorusGeometry(W + 1.55, 0.09, 8, 40, 2.24).rotateZ(Math.PI / 2 - 1.12);
  for (let z = -D + 1; z <= D; z += 4.2) {
    const arch = new T.Mesh(rib, steel);
    arch.scale.y = 0.88;
    arch.position.set(0, -0.95, z);
    scene.add(arch);
    for (const s of [-1, 1]) make(steel, s * (W - 0.05), 2, z, 0.16, 4.2, 0.2);
  }
  // The big doors stand open by a few metres, and it is night out there.
  for (const s of [-1, 1]) {
    make(ribs(0x5d686e, 7), s * 8.1, 3.6, -D, 6.9, 7.4, 0.14);
    make(steel, s * 4.7, 3.6, -D + 0.02, 0.16, 7.4, 0.22);
    make(yellow, s * 4.7, 0.9, -D + 0.12, 0.2, 1.8, 0.04);
  }
  make(steel, 0, 7.4, -D, 2 * W, 0.3, 0.4);
  const night = new T.Mesh(new T.PlaneGeometry(90, 40), new T.ShaderMaterial({
    fog: false,
    vertexShader: "varying vec2 p;void main(){p=uv;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}",
    fragmentShader: "varying vec2 p;float h(vec2 v){return fract(sin(dot(v,vec2(12.9,78.2)))*43758.5);}void main(){vec3 c=mix(vec3(.05,.075,.12),vec3(.006,.011,.026),smoothstep(.36,.8,p.y));float tree=.36+.02*h(floor(p.xx*140.))+.018*sin(p.x*40.);if(p.y<tree)c=vec3(.004,.007,.009);gl_FragColor=vec4(c,1.);\n#include <colorspace_fragment>\n}",
  }));
  night.position.set(0, 6, -58);
  scene.add(night);
  make(mat(0x1a1d1e, 0.95), 0, -0.08, -38, 60, 0.1, 48);
  for (let i = 0; i < 8; i++) for (const s of [-1, 1]) make(lit(3.2, 1.9, 0.5), s * 6.2, 0.1, -17 - i * 5, 0.13, 0.13, 0.13);

  // ---- The plane, the van, and everything lying about ------------------------------
  const plane = bushplane();
  plane.root.position.set(0.6, 0, -3.6);
  scene.add(plane.root);
  const van = makeCar(scene);
  van.set("van", 0x3a3f45);
  van.car.position.set(-6.6, 0, 8.6);
  van.car.rotation.y = Math.PI - 0.12;
  const solid = [
    [0.6, -6.2, 0.75, 2.4], [0.6, -2.4, 1.0, 2.1], [0.6, 1.6, 0.6, 2.2], [-0.95, -3.25, 0.2, 0.5], [2.15, -3.25, 0.2, 0.5], [-6.6, 8.6, 1.2, 2.8],
    [9.9, -1.6, 1.0, 3.1], [8.6, 8, 1.9, 1.9], [-9.8, -6.4, 1.2, 2.4], [5.4, 10.6, 0.6, 0.6],
  ];
  // Steps up to the cabin door.
  for (let i = 0; i < 3; i++) make(steel, 1.75 + i * 0.28, 0.75 - i * 0.28, -2.0, 0.3, 0.05, 0.75);
  for (const z of [-2.36, -1.64]) make(steel, 2.05, 0.42, z, 0.9, 0.04, 0.04).rotation.z = -0.78;
  // Workbench with a lamp over it.
  make(wood, 9.9, 0.92, -1.6, 1.3, 0.08, 5.6);
  for (const z of [-4.2, -1.6, 1]) for (const x of [9.4, 10.4]) make(steel, x, 0.46, z, 0.08, 0.92, 0.08);
  make(red, 9.9, 1.12, -3.4, 0.6, 0.34, 0.9);
  make(red, 9.9, 0.4, 0, 0.7, 0.76, 1.1);
  for (let i = 0; i < 9; i++) make(i % 3 ? steel : black, 11.28, 1.6 + (i % 2) * 0.3, -3.9 + i * 0.52, 0.04, 0.36 + (i % 3) * 0.12, 0.07);
  make(wood, 11.33, 1.8, -1.8, 0.04, 1.3, 5);
  make(black, 9.8, 1.02, -1.4, 0.4, 0.14, 0.3);
  // Crates and barrels, some under a net.
  for (const [x, y, z, s, r] of [[8, 0.55, 7.4, 1.1, 0.1], [9.3, 0.5, 8.4, 1, -0.2], [8.1, 1.55, 7.6, 0.9, 0.35], [8.4, 0.45, 9.2, 0.9, 0.5]]) {
    const b = make(wood, x, y, z, s, s, s);
    b.rotation.y = r;
    for (const e of [-1, 1]) {
      const band = make(mat(0x5d4429, 0.9), x, y + e * s * 0.42, z, s * 1.03, s * 0.1, s * 1.03);
      band.rotation.y = r;
    }
  }
  make(canvas, 8.5, 0.96, 8.1, 2.6, 0.04, 2.6).rotation.set(0.06, 0.4, -0.1);
  for (const [x, z, m] of [[-9.4, -7.6, blue], [-10.1, -6.9, red], [-9.3, -6.6, blue], [-10, -5.4, blue], [5.4, 10.6, red]]) {
    make(m, x, 0.45, z, 0.58, 0.9, 0.58, cyl);
    for (const y of [0.3, 0.6]) make(m, x, y, z, 0.61, 0.03, 0.61, cyl);
  }
  // A hose from the drums to the wing, and chocks under the wheels.
  const hose = new T.Mesh(new T.TubeGeometry(new T.CatmullRomCurve3([[-9.3, 0.9, -6.6], [-8, 0.1, -5.6], [-6, 0.05, -5.8], [-4, 0.05, -4.6], [-3.4, 1.4, -4], [-3.4, 3.1, -3.9]].map((p) => new T.Vector3(...p))), 60, 0.03, 8), black);
  hose.castShadow = true;
  scene.add(hose);
  for (const x of [-0.95, 2.15]) for (const z of [-3.75, -2.75]) make(yellow, x, 0.1, z, 0.3, 0.18, 0.16);
  // ---- Light -----------------------------------------------------------------------
  scene.add(new T.HemisphereLight(0x9fb4d2, 0x2a2622, 0.5));
  const bulbs = [];
  for (const [x, y, z, power, shadow] of [[0.6, 7.2, -3.4, 190, true], [-6, 6.6, 6.5, 80, false], [9.6, 3, -1.6, 22, false]]) {
    const l = new T.SpotLight(0xffd7a0, power, 24, x > 9 ? 1.0 : 0.95, 0.75, 1.55);
    l.position.set(x, y, z);
    l.target.position.set(x, 0, z);
    l.castShadow = shadow;
    if (shadow) {
      l.shadow.mapSize.set(2048, 2048);
      l.shadow.bias = -0.0006;
      l.shadow.normalBias = 0.03;
    }
    scene.add(l, l.target);
    bulbs.push(l);
    make(black, x, y + 0.28, z, 0.6, 0.34, 0.6, new T.CylinderGeometry(0.22, 0.5, 1, 24, 1, true)).material.side = T.DoubleSide;
    make(lit(4, 3.1, 1.9), x, y + 0.14, z, 0.16, 0.16, 0.16, new T.SphereGeometry(0.5, 14, 10));
    make(black, x, y + 0.9, z, 0.02, 1.2, 0.02);
  }
  const moon = new T.DirectionalLight(0x7fa2dc, 0.8);
  moon.position.set(3, 8, -20);
  scene.add(moon);
  // ---- Him ---------------------------------------------------------------------------
  const still = { steps: 0, progress: 0, remaining: 0, offset: 0, bob: 0 };
  const him = pedestrian(scene, "smuggler"),
    man = { ...still, x: 3.5, z: -0.6, yaw: Math.PI, pose: "" };
  let was = 0,
    talked = false;
  return {
    scene,
    reflections: 0.3,
    start: { x: -4.5, z: 7.4, yaw: -0.5 },
    welcome: " · Walk to the plane and press F to get in the passenger seat",
    man,
    get talked() { return talked; },
    set talked(v) { talked = v; },
    allowed: (x, z) => Math.abs(x) < W - 0.5 && z < D - 0.6 && z > -D + 0.6 && !solid.some(([a, b, w, d]) => Math.abs(x - a) < w + 0.25 && Math.abs(z - b) < d + 0.25),
    spot(w) {
      // Steps on the right OR door on the left side of the plane.
      if (Math.hypot(w.x - 2.6, w.z + 2.0) < 3.4 || Math.hypot(w.x + 1.4, w.z + 2.0) < 3.0)
        return { id: "fly", hint: "Get in the passenger seat & fly" };
      if (Math.hypot(w.x - man.x, w.z - man.z) < 2.4)
        return talked ? { id: "fly", hint: "Get in the passenger seat & fly" } : { id: "smuggler", hint: "Talk to him" };
      return null;
    },
    enter() {},
    draw(w, cam, third, time, pitch, look) {
      const dt = Math.min(0.1, Math.max(0, time - was));
      was = time;
      // The lamp over the plane swings a little in the draught.
      bulbs[0].target.position.x = 0.6 + 0.35 * Math.sin(time * 0.9);
      plane.spin(dt, 0);
      const want = Math.atan2(man.x - w.x, man.z - w.z);
      man.yaw += Math.atan2(Math.sin(want - man.yaw), Math.cos(want - man.yaw)) * Math.min(1, dt * 4);
      him(man, true, time);
      avatar(w, third, time);
      roomCamera(cam, w, third, pitch, look, [-W + 0.5, W - 0.5, -D + 0.5, D - 0.5]);
    },
  };
}
