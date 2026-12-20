import * as T from "three";
import { mergeGeometries } from "three/addons/utils/BufferGeometryUtils.js";

// Big Ben, on the corner of High Street. Every side is the same, so one side
// is modelled and turned four times. Heights are metres above the pavement.
const DIAL = 38,
  RADIUS = 3.5;
const stone = 0xc7a873,
  pale = 0xddc595,
  shade = 0x8f7149,
  slot = 0x1a1d1f,
  iron = 0x343d42,
  gilt = 0xe0a63a,
  blue = 0x14294a;

// Roman numerals as strokes: thick and thin, like the cast-iron originals.
function numeral(text, height) {
  const parts = [],
    wide = { I: 0.2, V: 0.46, X: 0.46 };
  const total = [...text].reduce((n, ch) => n + wide[ch], 0);
  let x = -total / 2;
  const bar = (u, w, lean = 0) =>
    parts.push(new T.BoxGeometry(w, height / Math.cos(lean), 0.07).rotateZ(lean).translate(u, 0, 0));
  for (const ch of text) {
    const mid = x + wide[ch] / 2,
      lean = Math.atan(0.3 / height);
    if (ch === "I") bar(mid, 0.1);
    if (ch === "V") {
      bar(mid - 0.085, 0.1, lean * 0.55);
      bar(mid + 0.085, 0.05, -lean * 0.55);
    }
    if (ch === "X") {
      bar(mid, 0.1, lean);
      bar(mid, 0.05, -lean);
    }
    x += wide[ch];
  }
  for (const s of [-1, 1]) parts.push(new T.BoxGeometry(total, 0.045, 0.07).translate(0, (s * height) / 2, 0));
  return mergeGeometries(parts);
}
const band = (inner, outer, depth, segments = 96) => {
  const shape = new T.Shape();
  shape.absarc(0, 0, outer, 0, Math.PI * 2);
  const hole = new T.Path();
  hole.absarc(0, 0, inner, 0, Math.PI * 2, true);
  shape.holes.push(hole);
  return new T.ExtrudeGeometry(shape, { depth, bevelEnabled: false, curveSegments: segments / 4 });
};
function handShape(points, depth) {
  const shape = new T.Shape();
  points.forEach(([x, y], i) => (i ? shape.lineTo(x, y) : shape.moveTo(x, y)));
  for (const [x, y] of [...points].reverse()) if (x) shape.lineTo(-x, y);
  return new T.ExtrudeGeometry(shape, { depth, bevelThickness: 0.025, bevelSize: 0.025, bevelSegments: 1, curveSegments: 1 });
}

export function clockTower(scene, phase) {
  const x = 90,
    z = -30,
    root = new T.Group();
  root.name = "Clock Court";
  root.position.set(x, 0, z);
  scene.add(root);
  const tint = new T.Color();
  const batches = { stone: [], gilt: [] };
  function put(geometry, color, kind = "stone", turns = 1) {
    const g = geometry.index ? geometry.toNonIndexed() : geometry;
    g.deleteAttribute("uv");
    tint.setHex(color);
    g.setAttribute("color", new T.Float32BufferAttribute(Array.from({ length: g.attributes.position.count }, () => tint.toArray()).flat(), 3));
    for (let i = 0; i < turns; i++) batches[kind].push(i ? g.clone().rotateY((i * Math.PI) / 2) : g);
  }
  const block = (w, h, d, u, y, v) => new T.BoxGeometry(w, h, d).translate(u, y, v);
  const square = (y, w, h, color, kind) => put(block(w, h, w, 0, y, 0), color, kind);
  // On one side, `out` metres from the centre, and on the three others.
  const side = (color, u, y, w, h, out, d = 0.2, kind) => put(block(w, h, d, u, y, out), color, kind, 4);
  const pyramid = (w, h, y, u = 0, v = 0, top = 0) =>
    new T.CylinderGeometry(top * Math.SQRT1_2, w * Math.SQRT1_2, h, 4).rotateY(Math.PI / 4).translate(u, y + h / 2, v);
  const finial = (u, y, v, size) => {
    put(new T.SphereGeometry(size, 10, 8).translate(u, y, v), gilt, "gilt", u || v ? 4 : 1);
    put(new T.CylinderGeometry(size * 0.16, size * 0.3, size * 5, 6).translate(u, y + size * 2.6, v), gilt, "gilt", u || v ? 4 : 1);
  };
  // A moulding: a projecting course with a shadow line below.
  const course = (y, w, h = 0.4) => {
    square(y, w, h, pale);
    square(y - h * 0.75, w - 0.22, h * 0.5, shade);
    square(y + h * 0.62, w - 0.3, h * 0.25, stone);
  };
  // A tall lancet with a stone surround, set into the wall.
  const lancet = (u, low, high, w, out) => {
    side(shade, u, (low + high) / 2, w + 0.22, high - low + 0.2, out - 0.02, 0.12);
    side(slot, u, (low + high) / 2, w, high - low, out + 0.05, 0.08);
    put(new T.CylinderGeometry(0.001, (w + 0.1) * 0.62, w * 1.25, 4, 1).rotateY(Math.PI / 4).scale(1, 1, 0.2).translate(u, high + w * 0.6, out + 0.06), slot, "stone", 4);
    side(pale, u, (low + high) / 2, 0.055, high - low, out + 0.1, 0.06);
    for (let y = low + 1.4; y < high - 0.4; y += 1.4) side(pale, u, y, w, 0.06, out + 0.1, 0.06);
  };

  // ---- Plinth and shaft ------------------------------------------------------
  square(0.16, 22, 0.22, 0xb9b1a0);
  for (let i = 0; i < 3; i++) square(0.36 + i * 0.2, 13.2 - i * 0.7, 0.22, 0xc9bd9f);
  square(3.4, 11, 5.6, stone);
  course(1.35, 11.8, 0.5);
  course(6.2, 11.5, 0.5);
  square(19.5, 9.5, 27, stone);
  for (const y of [12.8, 19.6, 26.4]) course(y, 10.1, 0.32);
  for (const [low, high] of [
    [7.6, 11.6],
    [14, 18.4],
    [20.8, 25.2],
    [27.6, 31.4],
  ])
    for (let i = -2; i <= 2; i++) lancet(i * 1.36, low, high, 0.52, 4.75);
  for (let i = -3; i <= 2; i++) side(pale, (i + 0.5) * 1.36, 19.4, 0.24, 26, 4.82, 0.34);
  // A dark oak door under a pointed arch on every side.
  side(shade, 0, 2.6, 2.7, 3.5, 5.52, 0.16);
  side(0x2e2016, 0, 2.45, 2, 3, 5.6, 0.12);
  put(new T.CylinderGeometry(1.05, 1.05, 0.14, 20, 1, false, -Math.PI / 2, Math.PI).rotateX(-Math.PI / 2).translate(0, 3.9, 5.6), 0x2e2016, "stone", 4);
  for (const i of [-3, -2, 2, 3]) lancet(i * 1.3, 2.4, 4.8, 0.5, 5.5);
  // Octagonal turrets run up all four corners, ringed at every course.
  const turret = (r, h, y, color = stone) =>
    put(new T.CylinderGeometry(r, r, h, 8).rotateY(Math.PI / 8).translate(4.75, y + h / 2, 4.75), color, "stone", 4);
  turret(1.05, 33, 0.4);
  for (const y of [1.2, 6, 12.6, 19.4, 26.2, 32]) turret(1.2, 0.5, y, pale);
  for (let j = 0; j < 8; j++) {
    const a = (j * Math.PI) / 4;
    put(block(0.12, 31, 0.12, 4.75 + 1.02 * Math.cos(a), 16.5, 4.75 + 1.02 * Math.sin(a)), pale, "stone", 4);
  }

  // ---- Clock stage -----------------------------------------------------------
  for (let i = 0; i < 4; i++) square(32.5 + i * 0.34, 10.1 + i * 0.42, 0.36, i % 2 ? pale : stone);
  square(38.2, 10.9, 9.4, stone);
  for (let i = -8; i <= 8; i++) side(gilt, i * 0.55, 33.95, 0.26, 0.4, 5.62, 0.12, "gilt");
  // A gilded square frame with a carved quarter in every corner.
  for (const s of [-1, 1]) {
    side(pale, s * 4.42, DIAL, 0.66, 8.7, 5.5, 0.5);
    side(gilt, s * 4.02, DIAL, 0.12, 8, 5.66, 0.16, "gilt");
    side(gilt, 0, DIAL + s * 4.02, 8.16, 0.12, 5.66, 0.16, "gilt");
    side(pale, 0, DIAL + s * 4.28, 9.4, 0.42, 5.5, 0.5);
    for (const t of [-1, 1]) {
      const at = (r) => [s * r, DIAL + t * r];
      const [u, y] = at(3.2);
      put(new T.TorusGeometry(0.5, 0.07, 6, 20).translate(u, y, 5.6), gilt, "gilt", 4);
      put(new T.CylinderGeometry(0.3, 0.3, 0.1, 4).rotateX(Math.PI / 2).translate(u, y, 5.6), gilt, "gilt", 4);
      for (const [a, b] of [[0.62, 0], [0, 0.62]])
        put(new T.SphereGeometry(0.12, 8, 6).translate(u + s * a, y + t * b, 5.6), gilt, "gilt", 4);
    }
  }
  side(blue, 0, DIAL, 8, 8, 5.46, 0.12);
  turret(1.18, 10.4, 33.2);
  for (const y of [33, 43]) turret(1.36, 0.5, y, pale);
  course(43.2, 12, 0.55);
  for (let i = -8; i <= 8; i++) side(pale, i * 0.64, 43.9, 0.34, 0.72, 5.78, 0.3);
  put(new T.CylinderGeometry(0, 1.1, 4.4, 8).rotateY(Math.PI / 8).translate(4.75, 45.8, 4.75), iron, "stone", 4);
  finial(4.75, 48.1, 4.75, 0.2);

  // ---- Belfry ----------------------------------------------------------------
  square(44.1, 9.4, 1, stone);
  square(50.6, 9.4, 0.9, stone);
  course(51.1, 10.1, 0.4);
  for (let i = -4; i <= 4; i++) {
    const u = i * 1.06;
    side(pale, u, 47.2, 0.24, 5.6, 4.5, 0.46);
    if (i < 4) {
      put(new T.TorusGeometry(0.46, 0.1, 6, 12, Math.PI).scale(1, 1.5, 1).translate(u + 0.53, 49.1, 4.5), pale, "stone", 4);
      side(pale, u + 0.53, 45.1, 0.9, 0.7, 4.5, 0.2);
    }
  }
  // The bell itself hangs behind the arches.
  put(
    new T.LatheGeometry(
      [[0, 48.9], [0.62, 48.8], [0.82, 48.2], [0.98, 47.2], [1.2, 46.5], [1.42, 46.15], [1.36, 46.1], [0, 46.3]].map(([a, b]) => new T.Vector2(a * 1.15, b)),
      28,
    ),
    0x8a6a3c,
    "gilt",
  );
  put(block(8.6, 0.36, 0.36, 0, 49.2, 0), 0x2a2420);
  square(44.75, 8.2, 0.2, 0x2a2926);

  // ---- Roof, lantern and spire -------------------------------------------------
  put(pyramid(10, 7.2, 51.3, 0, 0, 4.9), iron);
  for (let i = 1; i < 7; i++) square(51.3 + i * 1.02, 10.06 - i * 0.724, 0.07, 0x59666b);
  for (const [u, y, out, h] of [[-2.2, 51.8, 4.5, 1.5], [0, 51.8, 4.5, 1.5], [2.2, 51.8, 4.5, 1.5], [-1.1, 54.4, 3.6, 1.2], [1.1, 54.4, 3.6, 1.2]]) {
    side(iron, u, y + h / 2, 0.86, h, out - 0.25, 0.9);
    side(slot, u, y + h / 2, 0.5, h * 0.8, out + 0.21, 0.04);
    side(gilt, u, y + h, 0.98, 0.08, out + 0.1, 0.3, "gilt");
    put(pyramid(0.9, 0.9, y + h, u, out - 0.2), iron, "stone", 4);
    put(new T.SphereGeometry(0.1, 8, 6).translate(u, y + h + 0.98, out - 0.2), gilt, "gilt", 4);
  }
  square(58.6, 5.5, 0.4, gilt, "gilt");
  square(62.1, 5.3, 0.4, gilt, "gilt");
  for (let i = -2; i <= 2; i++) side(gilt, i * 1.1, 60.4, 0.16, 3.4, 2.35, 0.16, "gilt");
  for (let i = -2; i < 2; i++)
    put(new T.TorusGeometry(0.47, 0.06, 5, 10, Math.PI).scale(1, 1.4, 1).translate((i + 0.5) * 1.1, 61.2, 2.35), gilt, "gilt", 4);
  put(pyramid(5.4, 9, 62.3, 0, 0, 0.25), iron);
  for (let i = 1; i < 7; i++) square(62.3 + i * 1.28, 5.44 - i * 0.735, 0.06, 0x59666b);
  for (const i of [-1.3, 0, 1.3]) {
    side(iron, i, 63.1, 0.5, 1, 2.2, 0.6);
    side(gilt, i, 63.65, 0.58, 0.07, 2.3, 0.6, "gilt");
  }
  finial(0, 71.5, 0, 0.42);
  put(block(1.1, 0.12, 0.12, 0, 73, 0), gilt, "gilt");

  // Masonry courses, weathering under every ledge and soot towards the foot.
  const masonry = new T.MeshStandardMaterial({ vertexColors: true, roughness: 0.88, envMapIntensity: 0.35 });
  masonry.onBeforeCompile = (s) => {
    s.vertexShader = "varying vec3 at;varying vec3 face;\n" + s.vertexShader.replace("#include <begin_vertex>", "#include <begin_vertex>\nat=position;face=normal;");
    s.fragmentShader =
      "varying vec3 at;varying vec3 face;\nfloat grain(vec2 p){vec3 q=fract(p.xyx*.1031);q+=dot(q,q.yzx+33.33);return fract((q.x+q.y)*q.z);}\n" +
      s.fragmentShader.replace(
        "#include <color_fragment>",
        `#include <color_fragment>
        if(diffuseColor.r>.12){
          vec2 wall=vec2(abs(face.x)>.5?at.z:at.x,at.y);
          vec2 ashlar=wall/vec2(.92,.46);ashlar.x+=.5*step(1.,mod(ashlar.y,2.));
          vec2 joint=abs(fract(ashlar)-.5);
          float near=1.-smoothstep(25.,85.,length(vViewPosition));
          diffuseColor.rgb*=1.+near*((grain(floor(ashlar))-.5)*.2-.2*max(smoothstep(.45,.49,joint.y),smoothstep(.47,.495,joint.x)));
          float rain=grain(vec2(floor(wall.x*5.),3.))*.6+grain(vec2(floor(wall.x*13.),9.))*.4;
          diffuseColor.rgb*=.8+.2*smoothstep(.0,.8,rain)+.08*smoothstep(4.,40.,at.y);
          diffuseColor.rgb*=.72+.28*smoothstep(.0,5.,at.y);
        }`,
      );
  };
  const gold = new T.MeshStandardMaterial({ vertexColors: true, metalness: 0.75, roughness: 0.34, envMapIntensity: 1.1 });
  for (const [name, material] of [["stone", masonry], ["gilt", gold]]) {
    const mesh = new T.Mesh(mergeGeometries(batches[name]), material);
    mesh.castShadow = mesh.receiveShadow = true;
    root.add(mesh);
  }

  // ---- The dials ---------------------------------------------------------------
  // Opal glass in an iron frame, lit from inside after dark.
  // The dial is a stack of flat layers seen from hundreds of metres away, so
  // each layer is pulled towards the camera in depth as well as in space:
  // otherwise the blue backing and the numerals flicker through the glass.
  const layer = (n) => ({ polygonOffset: true, polygonOffsetFactor: -n, polygonOffsetUnits: -4 * n });
  const glass = new T.MeshStandardMaterial({ color: 0xf4ecd8, roughness: 0.35, emissive: 0xffe9b8, emissiveIntensity: 0.1, ...layer(1) }),
    frame = new T.MeshStandardMaterial({ color: blue, roughness: 0.42, metalness: 0.35, ...layer(2) }),
    lantern = new T.MeshBasicMaterial({ color: 0xfff0c2 });
  const R = RADIUS,
    work = [],
    trim = [];
  for (const [a, b] of [[R - 0.06, R + 0.2], [R * 0.865, R * 0.885], [R * 0.6, R * 0.625], [R * 0.3, R * 0.32], [0.3, 0.42]]) work.push(band(a, b, 0.07));
  const spoke = (w, from, to, angle, depth = 0.05) => new T.BoxGeometry(w, to - from, depth).translate(0, (from + to) / 2, 0.03).rotateZ(-angle);
  for (let i = 0; i < 60; i++) {
    const a = (i * Math.PI) / 30;
    work.push(spoke(i % 5 ? 0.035 : 0.09, R * 0.885, R - 0.04, a));
    // Between the minutes the glass sits in small square panes.
    if (i % 5 === 0) {
      work.push(spoke(0.04, R * 0.32, R * 0.6, a), spoke(0.03, 0.4, R * 0.3, a + Math.PI / 12));
      const petal = band(0.34, 0.375, 0.05, 32).scale(0.62, 1.25, 1).translate(0, R * 0.46, 0);
      work.push(petal.rotateZ(-a - Math.PI / 12));
      work.push(spoke(0.03, R * 0.625, R * 0.865, a + Math.PI / 12));
    }
  }
  for (const [i, text] of ["XII", "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X", "XI"].entries())
    work.push(
      numeral(text, 0.68)
        .translate(0, R * 0.745, 0.05)
        .rotateZ((-i * Math.PI) / 6),
    );
  trim.push(band(R + 0.2, R + 0.36, 0.2), band(R * 0.885, R * 0.9, 0.09), band(R * 0.625, R * 0.64, 0.09), band(R * 0.585, R * 0.6, 0.09));
  const plain = (list) =>
    mergeGeometries(
      list.map((g) => {
        const flat = g.index ? g.toNonIndexed() : g;
        flat.deleteAttribute("uv");
        return flat;
      }),
    );
  const dialWork = plain(work),
    dialTrim = plain(trim),
    plate = new T.CircleGeometry(R + 0.1, 72),
    brass = new T.MeshStandardMaterial({ color: gilt, metalness: 0.75, roughness: 0.32, ...layer(2) });
  const minuteHand = handShape([[0.2, -1.15], [0.2, -0.75], [0.07, -0.3], [0.12, 0], [0.15, 0.4], [0.1, 2.35], [0.17, 2.6], [0, 3.18]], 0.06),
    hourHand = handShape([[0.15, -0.8], [0.22, -0.55], [0.13, -0.1], [0.2, 0.3], [0.12, 1.25], [0.34, 1.62], [0, 2.2]], 0.07);
  const clock = new T.Group();
  clock.position.y = DIAL;
  root.add(clock);
  const hands = [];
  for (let i = 0; i < 4; i++) {
    const face = new T.Group();
    face.rotation.y = (i * Math.PI) / 2;
    face.translateZ(5.54);
    clock.add(face);
    const add = (geometry, material, out, cast = true) => {
      const mesh = new T.Mesh(geometry, material);
      mesh.position.z = out;
      mesh.castShadow = cast;
      mesh.receiveShadow = true;
      face.add(mesh);
      return mesh;
    };
    add(plate, glass, 0.04, false);
    add(dialWork, frame, 0.08);
    add(dialTrim, brass, 0.08);
    hands.push([add(hourHand, frame, 0.21), 12], [add(minuteHand, frame, 0.33), 1]);
    add(new T.CylinderGeometry(0.19, 0.24, 0.2, 20).rotateX(Math.PI / 2), brass, 0.44);
    const glow = new T.Mesh(new T.PlaneGeometry(4.2, 2.9), lantern);
    glow.position.set(0, 60.4 - DIAL, 1.9 - 5.54);
    face.add(glow);
  }
  return (camera, hour, economy) => {
    root.visible = Math.hypot(camera.x - x, camera.z - z) < (economy ? 264 : 520);
    if (!root.visible) return;
    const night = Math.max(0, Math.min(1, 0.35 - phase.value * 2.2));
    glass.emissiveIntensity = 0.06 + 1.15 * night;
    lantern.color.setRGB(1, 0.86, 0.6).multiplyScalar(0.14 + 2.4 * night);
    // The movement lets go once a minute: the hands jump on and settle.
    const beat = hour * 60,
      into = beat - Math.floor(beat);
    const settle = 1 - Math.exp(-into * 9) * Math.cos(into * 26);
    const shown = (Math.floor(beat) - 1 + settle) / 60;
    for (const [hand, per] of hands) hand.rotation.z = (-2 * Math.PI * shown) / per;
  };
}
