import * as T from "three";
import { deckAt, curve, lower, greenhouse, liners, merge, wheel, box, tube } from "./bodywork.js";

// Builds the body of any car in models.js that has a `spec`. Everything that
// does not move is merged, so a car is about a dozen draws.
export function body(model) {
  const { spec, look } = model,
    root = new T.Group(),
    front = spec.rows[0][0],
    rear = spec.rows.at(-1)[0];
  const width = curve(spec.rows, 1),
    shoulder = curve(spec.rows, 2),
    deck = curve(spec.rows, 3),
    sillOf = curve(spec.cabin, 1),
    roofOf = curve(spec.cabin, 2);
  const paint = new T.MeshPhysicalMaterial({ clearcoat: 1, clearcoatRoughness: 0.05, metalness: 0.32, roughness: 0.3, color: model.colors[0][1], side: T.DoubleSide }),
    rubber = new T.MeshStandardMaterial({ color: 0x17191a, roughness: 0.91, side: T.DoubleSide }),
    dark = new T.MeshStandardMaterial({ color: 0x15161a, metalness: 0.5, roughness: 0.4, side: T.DoubleSide }),
    glass = new T.MeshPhysicalMaterial({ clearcoat: 1, clearcoatRoughness: 0.04, color: 0x05070b, roughness: 0.08, metalness: 0.4, side: T.DoubleSide }),
    silver = new T.MeshStandardMaterial({ color: 0xc3c8cb, metalness: 0.9, roughness: 0.2, side: T.DoubleSide }),
    alloy = new T.MeshStandardMaterial({ color: look.rim ?? 0xafa6a8, metalness: look.rim === 0xf1f3f3 ? 0.1 : 0.85, roughness: 0.28 }),
    stripe = new T.MeshStandardMaterial({ color: look.stripe ?? 0xffffff, roughness: 0.35, side: T.DoubleSide }),
    light = new T.MeshBasicMaterial({ color: 0xff283b }),
    yellow = new T.MeshStandardMaterial({ color: 0xffc400, roughness: 0.4 });
  const sets = new Map();
  const put = (material, ...parts) => {
    if (!sets.has(material)) sets.set(material, []);
    sets.get(material).push(...parts);
  };
  const cabin = greenhouse(spec, 2);
  const add = (g, m) => {
    const o = new T.Mesh(g, m);
    root.add(o);
    return o;
  };
  add(lower(spec, 2), paint);
  add(cabin.panels, paint);
  add(cabin.glass, glass);
  put(rubber, ...liners(spec, width(spec.arches[1]) - 0.28));

  const z0 = spec.cabin[0][0];
  const mid = (spec.arches[0] + spec.arches[1]) / 2,
    gap = spec.arches[1] - spec.arches[0] - 2 * spec.radius - 0.06;
  // Where the side of the car is at a height, for parts that sit on it.
  const side = (z, y) => {
    const u = (y - spec.floor) / (shoulder(z) - spec.floor);
    return width(z) * (1 - 0.085 * (1 - Math.min(1, u / 0.62)) ** 2 - 0.055 * Math.max(0, (u - 0.62) / 0.38) ** 2);
  };
  put(dark, box(width(0) * 1.7, 0.03, 3.1, 0, spec.floor + 0.01, 0));
  for (const s of [-1, 1]) {
    put(dark, box(0.06, 0.09, gap, s * (side(mid, spec.floor + 0.05) - 0.005), spec.floor + 0.04, mid));
    // Doors: two shut lines and a flush handle.
    const a = z0 + 0.36,
      b = Math.min(a + 1.12, spec.arches[1] - spec.radius + 0.12);
    for (const z of [a, b]) {
      const low = spec.floor + 0.12,
        high = shoulder(z) - 0.03;
      const g = new T.PlaneGeometry(0.012, high - low, 1, 8).rotateY((s * Math.PI) / 2);
      const p = g.attributes.position;
      for (let i = 0; i < p.count; i++) {
        const y = low + p.getY(i) + (high - low) / 2;
        p.setXYZ(i, s * (side(z, y) + 0.003), y, z + p.getZ(i));
      }
      g.computeVertexNormals();
      put(dark, g);
    }
    const hy = shoulder(b) - 0.13;
    put(look.chrome ? silver : dark, box(0.022, 0.03, 0.17, s * (side(b - 0.16, hy) + 0.004), hy, b - 0.16));
    // Mirrors: on the wings of the classic, on the doors of the rest.
    const mz = z0 + 0.46,
      my = sillOf(mz) + 0.06 + (look.rack ? 0.08 : 0);
    if (look.chrome) {
      const y = deckAt(spec, 0.7, -1);
      put(silver, box(0.02, 0.1, 0.02, s * (width(-1) - 0.14), y + 0.04, -1), tube(0.055, 0.05, s * (width(-1) - 0.14), y + 0.12, -1, 20, "z"));
    } else {
      put(dark, box(0.16, 0.03, 0.05, s * (width(mz) - 0.02), my - 0.03, mz));
      put(paint, new T.SphereGeometry(1, 16, 10).scale(look.rack ? 0.11 : 0.125, look.rack ? 0.12 : 0.066, 0.075).translate(s * (width(mz) + 0.1), my + 0.02, mz));
      put(glass, box(0.17, look.rack ? 0.16 : 0.085, 0.006, s * (width(mz) + 0.1), my + 0.02, mz + 0.072));
    }
    if (look.flares)
      for (const arch of spec.arches)
        put(dark, new T.TorusGeometry(spec.radius + 0.015, 0.034, 8, 30, Math.PI).rotateY(Math.PI / 2).translate(s * (width(arch) - 0.015), spec.hub, arch));
  }

  // ---- Nose -----------------------------------------------------------------
  const noseY = deck(front),
    noseW = width(front);
  const beams = [];
  // A strip laid on the bonnet between two edges that run across the car.
  const inlay = (s, from, to, edge, depth, lift) => {
    const pts = [],
      idx = [];
    for (let i = 0; i <= 14; i++) {
      const t = i / 14,
        x = from + (to - from) * t,
        z0 = edge(t);
      for (const z of [z0, z0 + depth * (0.55 + 0.8 * t * (1.3 - t))]) pts.push(s * x, deckAt(spec, x, z) + lift, z);
      if (i) idx.push(2 * i - 2, 2 * i - 1, 2 * i, 2 * i, 2 * i - 1, 2 * i + 1);
    }
    const g = new T.BufferGeometry();
    g.setAttribute("position", new T.Float32BufferAttribute(pts, 3));
    g.setIndex(idx);
    g.computeVertexNormals();
    return g;
  };
  for (const s of [-1, 1]) {
    const lit = new T.MeshBasicMaterial({ color: new T.Color(2.6, 2.5, 2.3), side: T.DoubleSide });
    beams.push(lit);
    if (look.lamps === "blade") {
      const limit = width(front + 0.12) - 0.06;
      put(dark, inlay(s, limit - 0.5, limit, (t) => front + 0.085 + 0.3 * t * t, 0.13, 0.004));
      put(lit, inlay(s, limit - 0.47, limit - 0.02, (t) => front + 0.115 + 0.3 * t * t, 0.032, 0.008));
    } else if (look.lamps === "wide") {
      const y = noseY + 0.05;
      put(dark, box(0.46, 0.17, 0.12, 0, 0, 0).rotateY(-s * 0.34).translate(s * (noseW - 0.16), y, front + 0.1));
      put(
        lit,
        box(0.17, 0.11, 0.02, 0, 0, 0).rotateY(-s * 0.34).translate(s * (noseW - 0.25), y, front + 0.005),
        box(0.15, 0.11, 0.02, 0, 0, 0).rotateY(-s * 0.34).translate(s * (noseW - 0.04), y, front + 0.078),
      );
    } else {
      for (const x of look.lamps === "quad" ? [noseW - 0.15, noseW - 0.4] : [look.small ? 0.47 : noseW - 0.2]) {
        const r = look.lamps === "quad" ? 0.095 : look.small ? 0.11 : 0.125,
          z = look.small ? front + 0.24 : front + 0.01,
          y = look.small ? 0.71 : look.lamps === "quad" ? noseY - 0.02 : noseY - 0.13;
        put(look.small ? paint : dark, tube(r + 0.025, look.small ? 0.34 : 0.08, s * x, y, z + (look.small ? 0.17 : 0.01), 28, "z"));
        put(silver, new T.TorusGeometry(r + 0.008, 0.013, 8, 28).translate(s * x, y, z - 0.035));
        put(lit, new T.SphereGeometry(r, 20, 12).scale(1, 1, 0.3).translate(s * x, y, z - 0.03));
      }
    }
  }
  if (look.grille === "slats") {
    put(dark, box(0.98, 0.3, 0.05, 0, noseY - 0.13, front - 0.015));
    for (let i = 0; i < 7; i++) put(alloy, box(0.035, 0.27, 0.04, -0.42 + i * 0.14, noseY - 0.13, front - 0.035));
  } else if (look.grille === "oval") {
    put(dark, new T.SphereGeometry(1, 24, 14).scale(0.27, 0.115, 0.06).translate(0, 0.5, front - 0.002));
    put(silver, new T.TorusGeometry(1, 0.07, 8, 36).scale(0.27, 0.115, 0.14).translate(0, 0.5, front - 0.03));
    for (let i = -4; i <= 4; i++) put(silver, box(0.008, 0.19 * Math.sqrt(1 - (i / 5) ** 2), 0.02, i * 0.05, 0.5, front - 0.055));
  } else if (look.grille) {
    const wide = look.grille === "wide" ? noseW * 1.06 : noseW * 0.86,
      y = noseY - (look.grille === "wide" ? 0.02 : 0);
    put(dark, box(wide, 0.13, 0.05, 0, y, front - 0.012));
    for (let i = 0; i < 3; i++) put(silver, box(wide * 0.96, 0.008, 0.02, 0, y - 0.045 + i * 0.04, front - 0.036));
  }
  if (look.chrome) {
    for (const [z, way] of [[front - 0.04, 1], [rear + 0.04, -1]]) {
      put(silver, tube(0.045, 1.02, 0, 0.36, z, 16));
      for (const s of [-1, 1])
        put(silver, tube(0.045, 0.34, 0, 0, 0, 14).rotateY(-s * way * 0.8).translate(s * 0.61, 0.36, z + way * 0.11), box(0.05, 0.18, 0.06, s * 0.26, 0.37, z - way * 0.02));
    }
  } else {
    put(dark, box(noseW * 1.5, 0.15, 0.06, 0, spec.floor + 0.16, front - 0.008), box(noseW * 1.9, 0.035, 0.34, 0, spec.floor, front + 0.14));
    put(dark, box(width(rear) * 1.72, 0.17, 0.07, 0, spec.floor + 0.15, rear + 0.002));
    for (let i = 0; i < 5; i++) put(dark, box(0.025, 0.13, 0.16, -0.4 + i * 0.2, spec.floor + 0.05, rear - 0.03));
  }
  if (look.splitter) {
    put(dark, box(2.02, 0.03, 0.42, 0, 0.105, front + 0.06));
    for (const s of [-1, 1]) {
      put(dark, box(0.02, 0.2, 0.32, s * 1.01, 0.2, front + 0.12));
      for (const y of [0.3, 0.42]) put(dark, box(0.2, 0.012, 0.16, 0, 0, 0).rotateZ(s * 0.25).translate(s * (width(front + 0.2) + 0.02), y, front + 0.24));
    }
  }
  if (look.bull) {
    for (const s of [-1, 1]) put(dark, box(0.06, 0.62, 0.06, s * 0.42, 0.72, front - 0.14), box(0.06, 0.06, 0.3, s * 0.42, 0.5, front - 0.02));
    put(dark, tube(0.035, 0.9, 0, 1.0, front - 0.14, 12), tube(0.035, 0.9, 0, 0.76, front - 0.14, 12));
    put(dark, box(1.86, 0.2, 0.18, 0, 0.5, front - 0.05), box(1.86, 0.18, 0.16, 0, 0.5, rear + 0.06));
    // Snorkel up the windscreen pillar.
    put(dark, box(0.07, 0.07, 0.4, 0.985, 1.09, -1.1), box(0.07, 0.94, 0.08, 0.985, 1.53, -0.84, 0.1), box(0.1, 0.13, 0.14, 0.985, 2.02, -0.8));
  }

  // ---- Bonnet, roof and tail --------------------------------------------------
  const ribbon = (x, w, from, to, at) => {
    const pts = [],
      idx = [],
      n = 26;
    for (let i = 0; i <= n; i++) {
      const z = from + ((to - from) * i) / n;
      for (const u of [x - w / 2, x + w / 2]) pts.push(u, at(u, z), z);
      if (i) idx.push(2 * i - 2, 2 * i, 2 * i - 1, 2 * i, 2 * i + 1, 2 * i - 1);
    }
    const g = new T.BufferGeometry();
    g.setAttribute("position", new T.Float32BufferAttribute(pts, 3));
    g.setIndex(idx);
    g.computeVertexNormals();
    return g;
  };
  const bonnetY = (x, z) => deckAt(spec, x, z) + 0.006;
  if (look.stripe) {
    const twin = look.lamps === "quad";
    for (const x of twin ? [-0.17, 0.17] : [0.42]) {
      const w = twin ? 0.2 : 0.16;
      put(stripe, ribbon(x, w, front + 0.02, z0 + 0.02, bonnetY));
      put(stripe, ribbon(x, w, spec.roof[0] + 0.02, spec.roof[1] - 0.02, (u, z) => roofOf(z) + 0.022 - 0.05 * u * u));
      if (twin) put(stripe, ribbon(x, w, spec.cabin.at(-1)[0], rear - 0.02, bonnetY));
    }
    for (const s of twin ? [] : [-1, 1]) put(stripe, box(0.006, 0.09, gap * 0.95, s * (side(mid, 0.4) + 0.004), 0.4, mid));
  }
  if (look.scoop) put(dark, box(0.42, 0.05, 0.16, 0, deck(-1.5) + 0.02, -1.5));
  if (look.hood) {
    put(paint, box(0.56, 0.1, 0.72, 0, deck(-1.45) + 0.03, -1.42, 0.05));
    put(dark, box(0.48, 0.075, 0.02, 0, deck(-1.78) + 0.045, -1.785));
  }
  if (look.lip) put(dark, box(1.5, 0.022, 0.12, 0, deck(rear - 0.1) + 0.012, rear - 0.05, -0.12));
  // One sheet of glass from the windscreen to the tail.
  if (look.glassRoof) put(glass, ribbon(0, 0.86, spec.roof[0] + 0.04, spec.roof[1] - 0.04, (x, z) => roofOf(z) + 0.02 - 0.05 * x * x));
  if (look.spoiler === "roof") {
    const y = roofOf(1.55) + 0.02;
    put(paint, box(1.2, 0.035, 0.34, 0, y, 1.74, 0.1));
    for (const s of [-1, 1]) put(dark, box(0.03, 0.09, 0.3, s * 0.6, y - 0.03, 1.74));
  } else if (look.spoiler === "duck") put(paint, box(1.72, 0.07, 0.24, 0, deck(2.1) + 0.04, 2.12, -0.22));
  else if (look.spoiler === "wing") {
    put(dark, box(2.0, 0.03, 0.36, 0, 1.2, 2.2, -0.14), box(2.0, 0.025, 0.14, 0, 1.27, 2.36, -0.45));
    for (const s of [-1, 1]) put(dark, box(0.02, 0.26, 0.52, s, 1.19, 2.22), box(0.03, 0.42, 0.16, s * 0.42, 1.0, 2.12));
  }
  if (look.fin) {
    const fin = new T.Shape([[0.35, 1.06], [2.14, 1.16], [2.2, 0.8], [1.2, 0.84]].map(([z, y]) => new T.Vector2(-z, y)));
    put(paint, new T.ExtrudeGeometry(fin, { depth: 0.02, bevelEnabled: false }).rotateY(Math.PI / 2).translate(-0.01, 0, 0));
    // A snorkel above the windscreen and slats over the engine.
    put(dark, box(0.26, 0.11, 0.36, 0, 1.17, 0.28, 0.05));
    for (let i = 0; i < 5; i++) for (const s of [-1, 1]) put(dark, box(0.26, 0.012, 0.1, s * 0.56, deckAt(spec, 0.56, 0.95 + i * 0.15) + 0.012, 0.95 + i * 0.15));
  }
  if (look.rack) {
    for (const s of [-1, 1]) put(dark, box(0.04, 0.05, 2.3, s * 0.68, 2.0, 0.7), box(0.04, 0.12, 0.05, s * 0.68, 1.94, -0.3), box(0.04, 0.12, 0.05, s * 0.68, 1.94, 1.7));
    for (let i = 0; i < 8; i++) put(dark, box(1.36, 0.025, 0.06, 0, 2.0, -0.4 + i * 0.31));
    put(dark, box(1.1, 0.08, 0.06, 0, 2.06, -0.5));
    for (let i = 0; i < 4; i++) put(stripe, box(0.2, 0.055, 0.02, -0.39 + i * 0.26, 2.06, -0.536));
  }
  if (look.band) {
    const belt = new T.MeshStandardMaterial({ color: look.band, roughness: 0.4 });
    for (const s of [-1, 1]) put(belt, box(0.008, 0.14, gap * 0.98, s * (side(mid, 0.62) + 0.004), 0.62, mid));
  }
  if (look.sign) {
    const c = document.createElement("canvas");
    c.width = 256;
    c.height = 80;
    const ink = c.getContext("2d");
    ink.fillStyle = "#ffb52e";
    ink.fillRect(0, 0, 256, 80);
    ink.fillStyle = "#15100a";
    ink.font = "900 62px Arial";
    ink.textAlign = "center";
    ink.fillText(look.sign, 128, 62);
    const print = new T.CanvasTexture(c);
    print.colorSpace = T.SRGBColorSpace;
    const lit = new T.MeshBasicMaterial({ map: print });
    lit.color.setScalar(1.7);
    const y = roofOf(0.2) + 0.13;
    put(dark, box(0.62, 0.04, 0.2, 0, y - 0.1, 0.2));
    const board = add(new T.BoxGeometry(0.56, 0.18, 0.15), [dark, dark, dark, dark, lit, lit]);
    board.position.set(0, y, 0.2);
  }
  if (look.spare) {
    put(rubber, tube(0.4, 0.24, 0, 1.06, rear + 0.13, 30, "z"));
    put(alloy, tube(0.23, 0.26, 0, 1.06, rear + 0.135, 24, "z"));
  }
  const tailY = shoulder(rear) - 0.1,
    tw = width(rear);
  if (look.tail === "bar") {
    put(dark, box(tw * 1.86, 0.13, 0.03, 0, tailY, rear + 0.006));
    put(light, box(tw * 1.76, 0.026, 0.02, 0, tailY + 0.02, rear + 0.024));
    for (const s of [-1, 1]) put(light, box(0.2, 0.075, 0.02, s * (tw - 0.16), tailY, rear + 0.022));
  } else if (look.tail === "blocks") {
    put(dark, box(tw * 1.84, 0.17, 0.03, 0, tailY, rear + 0.006));
    for (const s of [-1, 1]) for (let i = 0; i < 3; i++) put(light, box(0.105, 0.12, 0.02, s * (tw - 0.12 - i * 0.135), tailY, rear + 0.022));
  } else if (look.tail === "stack") {
    for (const s of [-1, 1]) {
      put(dark, box(0.16, 0.36, 0.04, s * (tw - 0.11), 0.86, rear + 0.01));
      put(light, box(0.11, 0.1, 0.02, s * (tw - 0.11), 0.97, rear + 0.034), box(0.11, 0.1, 0.02, s * (tw - 0.11), 0.76, rear + 0.034));
    }
  } else
    for (const s of [-1, 1]) {
      put(silver, new T.TorusGeometry(0.058, 0.01, 8, 20).translate(s * 0.42, 0.6, rear - 0.03));
      put(light, new T.SphereGeometry(0.055, 16, 10).scale(1, 1, 0.5).translate(s * 0.42, 0.6, rear - 0.03));
    }
  for (const x of look.pipes ?? []) {
    put(silver, tube(0.052, 0.2, x, spec.floor + 0.12, rear + 0.02, 20, "z"));
    put(dark, tube(0.041, 0.21, x, spec.floor + 0.12, rear + 0.022, 18, "z"));
  }
  // Number plate.
  const plate = document.createElement("canvas");
  plate.width = 256;
  plate.height = 60;
  const pen = plate.getContext("2d");
  pen.fillStyle = "#ffd21f";
  pen.fillRect(0, 0, 256, 60);
  pen.fillStyle = "#111";
  pen.font = "900 46px Arial";
  pen.textAlign = "center";
  pen.fillText("RL26 " + model.id.slice(0, 3).toUpperCase(), 128, 47, 236);
  const map = new T.CanvasTexture(plate);
  map.colorSpace = T.SRGBColorSpace;
  const back = add(new T.PlaneGeometry(0.5, 0.115), new T.MeshStandardMaterial({ map, roughness: 0.5 }));
  back.position.set(look.spare ? -0.5 : 0, look.chrome ? 0.5 : look.spare ? 0.66 : Math.max(spec.floor + 0.3, tailY - 0.2), rear + (look.chrome ? 0.01 : 0.045));

  for (const [material, list] of sets) add(merge(list), material);

  // ---- Wheels -----------------------------------------------------------------
  const wheels = [],
    [r, w, spokes] = look.wheel,
    tyre = wheel(r, w, spokes);
  for (const s of [-1, 1])
    for (const z of spec.arches) {
      const assembly = new T.Group();
      assembly.position.set(s * (width(z) - w / 2 - 0.02), r, z);
      for (const [g, m] of [
        [tyre.tire, rubber],
        [tyre.rim, alloy],
        [tyre.disc, look.closed ? alloy : dark],
      ])
        assembly.add(new T.Mesh(g, m));
      root.add(assembly);
      wheels.push(assembly);
      if (!look.chrome) {
        const caliper = add(new T.BoxGeometry(0.06, 0.15, 0.1), yellow);
        caliper.position.set(assembly.position.x + s * (w / 2 - 0.07), r + 0.07, z + 0.15);
        caliper.rotation.x = -0.5;
      }
    }
  return {
    root, paint, light, beams, wheels, radius: r,
    // The highest point of the bonnet, so the view from inside shows all of it.
    top: Math.max(...spec.rows.map((row) => Math.max(row[2], row[3]))) + 0.06,
    tail: [tw - 0.16, look.tail === "stack" ? 0.86 : look.tail === "round" ? 0.6 : tailY, rear + 0.07],
    jets: (look.pipes ?? []).map((x) => [x, spec.floor + 0.12, rear + 0.15]),
    signals: [
      [Math.max(0.36, noseW - 0.07), look.chrome ? 0.56 : noseY - 0.16, front],
      [Math.max(0.3, tw - 0.07), look.tail === "stack" ? 0.64 : tailY - 0.13, rear + 0.01],
    ],
  };
}
// The blurred patch of shade under any car.
export function shade(w = 3.7, l = 6) {
  const o = new T.Mesh(
    new T.PlaneGeometry(w, l),
    new T.ShaderMaterial({
      transparent: true,
      depthWrite: false,
      vertexShader: "varying vec2 v;void main(){v=uv;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}",
      fragmentShader:
        "varying vec2 v;void main(){vec2 q=abs(v-.5);gl_FragColor=vec4(.013,.014,.016,.95*(1.-smoothstep(.3,.5,length(pow(q,vec2(4.)))>0.?pow(dot(q*q,q*q),.25):0.)));}",
    }),
  );
  o.position.y = 0.025;
  o.rotation.x = -Math.PI / 2;
  return o;
}
