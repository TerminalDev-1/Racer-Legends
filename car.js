import * as T from "three";
import { deckAt, lower, greenhouse, liners, merge, wheel, box } from "./bodywork.js";
import { body, shade } from "./rig.js";
import { modelOf } from "./models.js";
import { cruiser, patrolcar } from "./patrolcar.js";
import { bodyshop, bonnet } from "./wreck.js";
import { lights } from "./effects.js";
import { polish } from "./mirrors.js";

// The Legend R1, built by hand.
function legend() {
  const car = new T.Group();
  const paint = new T.MeshPhysicalMaterial({
    clearcoat: 1,
    clearcoatRoughness: 0.05,
    color: 0xff5a00,
    metalness: 0.32,
    roughness: 0.3,
  });
  const tires = new T.MeshStandardMaterial({
    color: 0x17191a,
    roughness: 0.91,
  });
  const dark = new T.MeshStandardMaterial({
    color: 0x16131d,
    metalness: 0.6,
    roughness: 0.35,
  });
  const glass = new T.MeshPhysicalMaterial({
    clearcoat: 1,
    clearcoatRoughness: 0.04,
    color: 0x05070b,
    roughness: 0.08,
    metalness: 0.4,
  });
  const light = new T.MeshBasicMaterial({ color: 0xff283b });
  const silver = new T.MeshStandardMaterial({
    color: 0xafa6a8,
    metalness: 0.85,
    roughness: 0.26,
  });
  function mesh(g, m, x = 0, y = 0, z = 0) {
    const o = new T.Mesh(g, m);
    car.add(o);
    o.position.set(x, y, z);
    return o;
  }
  function block(m, x, y, z, w, h, d) {
    return mesh(new T.BoxGeometry(w, h, d), m, x, y, z);
  }
  function strip(m, x, y, X, Y, z, h, d = 0.025) {
    let o = block(
      m,
      (x + X) / 2,
      (y + Y) / 2,
      z,
      Math.hypot(x - X, y - Y),
      h,
      d,
    );
    o.rotation.z = Math.atan2(Y - y, X - x);
    return o;
  }
  const spec = {
    floor: 0.15,
    hub: 0.373,
    radius: 0.41,
    arches: [-1.47, 1.46],
    //  z, half width, shoulder, centre height
    rows: [
      [-2.42, 0.7, 0.36, 0.4],
      [-2.37, 0.83, 0.45, 0.485],
      [-2.2, 0.94, 0.585, 0.585],
      [-1.9, 0.995, 0.75, 0.68],
      [-1.47, 1.02, 0.865, 0.765],
      [-0.95, 0.985, 0.825, 0.825],
      [-0.2, 0.955, 0.79, 0.84],
      [0.55, 0.99, 0.83, 0.86],
      [1.05, 1.06, 0.9, 0.89],
      [1.5, 1.1, 0.94, 0.92],
      [1.95, 1.08, 0.91, 0.9],
      [2.18, 1.03, 0.87, 0.865],
      [2.25, 0.99, 0.83, 0.84],
    ],
    //  z, sill, roof, half width at the sill, half width at the roof
    cabin: [
      [-1.28, 0.75, 0.755, 0.72, 0.62],
      [-0.9, 0.79, 0.96, 0.8, 0.62],
      [-0.42, 0.8, 1.165, 0.835, 0.6],
      [0.0, 0.8, 1.235, 0.845, 0.585],
      [0.45, 0.81, 1.225, 0.835, 0.57],
      [1.05, 0.86, 1.07, 0.78, 0.53],
      [1.75, 0.88, 0.9, 0.62, 0.47],
    ],
    roof: [-0.3, 0.6],
    pillars: [[0.5, 0.66]],
  };
  const cabin = greenhouse(spec, 2);
  for (const [g, m] of [
    [lower(spec, 2), paint],
    [cabin.panels, paint],
    [cabin.glass, glass],
    [merge(liners(spec, 0.72)), tires],
  ]) {
    m.side = T.DoubleSide;
    mesh(g, m);
  }
  // Engine cover louvres follow the falling roofline.
  for (let i = 0; i < 5; i++)
    block(dark, 0, 1.155 - i * 0.058, 0.82 + i * 0.185, 0.98 - i * 0.03, 0.018, 0.14).rotation.x = 0.1;
  // Nose: splitter, side intakes, slim headlights and a bonnet crease.
  mesh(
    merge([
      box(1.62, 0.028, 0.5, 0, 0.135, -2.26),
      box(0.54, 0.1, 0.05, 0, 0.25, -2.415),
      ...[-1, 1].flatMap((s) => [
        box(0.36, 0.15, 0.1, 0, 0, 0).rotateY(-s * 0.3).translate(s * 0.53, 0.265, -2.39),
        box(0.055, 0.09, 1.95, s * 0.955, 0.165, 0),
        // Intake ahead of the rear wheel and a shut line for the door.
        box(0.03, 0.13, 0.46, s * 0.968, 0.6, 0.66, 0.42),
        box(0.008, 0.46, 0.01, s * 0.957, 0.55, -0.82, 0.1),
        box(0.008, 0.03, 0.17, s * 0.958, 0.7, 0.12),
      ]),
    ]),
    dark,
  );
  block(dark, 0, 0.636, 2.239, 1.96, 0.262, 0.041);
  block(dark, 0, 0.306, 2.22, 1.89, 0.243, 0.102);
  block(dark, 0, 0.148, 2.17, 2.07, 0.06, 0.28);
  block(paint, 0, 0.863, 2.109, 1.99, 0.046, 0.175);
  block(dark, 0, 0.887, 2.163, 2.05, 0.023, 0.09);
  const beams = [];
  const wheels = [],
    tyre = wheel(0.373, 0.32, 10),
    yellow = new T.MeshStandardMaterial({ color: 0xffc400, roughness: 0.4 });
  for (let s of [-1, 1]) {
    for (let z of [-1.47, 1.46]) {
      const assembly = new T.Group();
      assembly.position.set(s * (z > 0 ? 0.94 : 0.87), 0.373, z);
      car.add(assembly);
      for (const [g, m] of [
        [tyre.tire, tires],
        [tyre.rim, silver],
        [tyre.disc, dark],
      ])
        assembly.add(new T.Mesh(g, m));
      const caliper = block(yellow, assembly.position.x + s * 0.085, 0.45, z + 0.16, 0.09, 0.17, 0.1);
      caliper.rotation.x = -0.5;
      wheels.push(assembly);
    }
    const beam = new T.MeshBasicMaterial({ color: new T.Color(2.6, 2.5, 2.3) });
    beams.push(beam);
    // Swept headlamps laid flush into the falling bonnet.
    for (const [m, lift, from, to, depth] of [
      [dark, 0.003, 0.42, 0.85, 0.15],
      [beam, 0.007, 0.45, 0.83, 0.03],
    ]) {
      const pts = [],
        idx = [];
      for (let i = 0; i <= 12; i++) {
        const t = i / 12,
          x = from + (to - from) * t,
          front = -2.31 + 0.36 * t * t + (m === beam ? 0.035 : 0);
        for (const z of [front, front + depth * (0.55 + 0.7 * t * (1.3 - t))])
          pts.push(s * x, deckAt(spec, x, z) + lift, z);
        if (i) idx.push(2 * i - 2, 2 * i - 1, 2 * i, 2 * i, 2 * i - 1, 2 * i + 1);
      }
      const g = new T.BufferGeometry();
      g.setAttribute("position", new T.Float32BufferAttribute(pts, 3));
      g.setIndex(idx);
      g.computeVertexNormals();
      m.side = T.DoubleSide;
      mesh(g, m);
    }
    // Mirror on a thin stalk.
    block(dark, s * 0.94, 0.865, -0.56, 0.22, 0.025, 0.05).rotation.z = s * 0.25;
    const mirror = mesh(new T.SphereGeometry(1, 16, 10), paint, s * 1.07, 0.93, -0.55);
    mirror.scale.set(0.13, 0.065, 0.08);
    strip(dark, s * 0.82, 0.49, s * 1.046, 0.74, 2.222, 0.119, 0.07);
    for (let i = 0; i < 3; i++) {
      let x = s * (0.351 + i * 0.205);
      strip(light, x, 0.58, x + 0.076 * s, 0.655, 2.268, 0.025);
      strip(light, x + 0.076 * s, 0.655, x + 0.017 * s, 0.715, 2.268, 0.026);
      strip(light, x + 0.076 * s, 0.655, x + 0.204 * s, 0.675, 2.269, 0.029);
    }
    for (let i = 0; i < 2; i++) {
      let x = s * (0.596 + i * 0.2);
      mesh(
        new T.CylinderGeometry(0.098, 0.098, 0.16, 28),
        silver,
        x,
        0.318,
        2.264,
      ).rotation.x = Math.PI / 2;
      mesh(
        new T.CylinderGeometry(0.081, 0.081, 0.17, 28),
        dark,
        x,
        0.318,
        2.266,
      ).rotation.x = Math.PI / 2;
    }
    for (let i = 0; i < 3; i++)
      block(dark, s * (0.16 + i * 0.14), 0.204, 2.282, 0.028, 0.178, 0.19);
  }
  // Recessed heat shield and perforated rear grille.
  const vent = document.createElement("canvas");
  vent.width = 64;
  vent.height = 36;
  const brush = vent.getContext("2d");
  brush.fillStyle = "#424954";
  brush.fillRect(0, 0, 64, 36);
  brush.fillStyle = "#080a0c";
  for (let i = -1; i < 3; i++)
    for (let j = 0; j <= 2; j++) {
      brush.beginPath();
      for (let k = 0; k < 6; k++) {
        const a = (k * Math.PI) / 3;
        brush.lineTo(
          i * 32 + (j % 2) * 16 + 15 * Math.cos(a),
          18 * j + 10 * Math.sin(a),
        );
      }
      brush.fill();
    }
  const grille = new T.CanvasTexture(vent);
  grille.colorSpace = T.SRGBColorSpace;
  grille.wrapS = grille.wrapT = T.RepeatWrapping;
  grille.repeat.set(23, 3);
  mesh(
    new T.PlaneGeometry(1.84, 0.227),
    new T.MeshStandardMaterial({ map: grille, roughness: 0.55 }),
    0,
    0.319,
    2.274,
  );
  block(silver, 0, 0.484, 2.251, 1.76, 0.009, 0.016);
  let c = document.createElement("canvas");
  c.width = 384;
  c.height = 96;
  let ctx = c.getContext("2d");
  ctx.fillStyle = "#13121b";
  ctx.fillRect(0, 0, 384, 96);
  ctx.fillStyle = "white";
  ctx.textAlign = "center";
  ctx.font = "italic bold 65px Arial";
  ctx.fillText("RACER LEGENDS", 192, 71, 355);
  mesh(
    new T.PlaneGeometry(0.495, 0.124),
    new T.MeshBasicMaterial({ map: new T.CanvasTexture(c) }),
    0,
    0.64,
    2.272,
  );
  return {
    root: car, paint, light, beams, wheels, radius: 0.373, top: 1,
    tail: [0.64, 0.66, 2.31],
    jets: [-1, 1].flatMap((s) => [0.596, 0.796].map((x) => [x * s, 0.32, 2.42])),
    signals: [[0.78, 0.434, -2.385], [0.78, 0.68, 2.285]],
  };
}
// One car, ready to look at: for the showroom as well as the road.
export function forge(id) {
  const rig = id === "legend" ? legend() : id === patrolcar.id ? cruiser() : body(modelOf(id));
  rig.root.add(shade());
  rig.root.traverse((o) => {
    if (o.isMesh && !o.material.transparent) o.castShadow = o.receiveShadow = true;
  });
  return rig;
}

// The player's car. `car` stays the same object whichever model is inside it,
// so nothing else has to know when it changes.
export function makeCar(scene) {
  const car = new T.Group(),
    built = {};
  scene.add(car);
  let rig;
  function build(id) {
    const r = forge(id);
    r.bend = bodyshop(r.root, r.wheels);
    r.shine = lights(r.root, r);
    r.bonnet = bonnet(r.root, r.wheels, r.top);
    r.hazards = new T.Group();
    const amber = new T.MeshBasicMaterial({ color: new T.Color(6, 1.6, 0.02) });
    for (const [x, y, z] of r.signals)
      for (const s of [-1, 1]) {
        const lamp = new T.Mesh(new T.BoxGeometry(0.14, 0.066, 0.048), amber);
        lamp.position.set(x * s, y, z);
        r.hazards.add(lamp);
      }
    r.hazards.visible = false;
    r.root.add(r.hazards);
    r.glow = r.beams[0].color.clone();
    // Everything shiny reflects the street around it.
    const finish = new Set();
    r.root.traverse((o) => {
      if (o.material?.isMeshPhysicalMaterial) finish.add(o.material);
    });
    for (const m of finish) polish(m, m.color.getHex() === 0x05070b ? { gain: 2.6, coat: 1.5 } : { gain: 1.25, coat: 2, flakes: true });
    return r;
  }
  return {
    car,
    set(id, color) {
      if (rig) car.remove(rig.root);
      // Every stolen shape is its own body, though they share the one id.
      rig = built[id === "stolen" ? "stolen " + modelOf(id).name : id] ??= build(id);
      car.add(rig.root);
      rig.paint.color.setHex(color);
      car.userData.paint = color;
      return rig;
    },
    get rig() {
      return rig;
    },
    roll(distance, steering) {
      for (const wheel of rig.wheels) {
        wheel.rotation.order = "YXZ";
        wheel.rotation.x -= distance / rig.radius;
        if (wheel.position.z < 0) wheel.rotation.y = steering * 0.41;
      }
    },
  };
}
