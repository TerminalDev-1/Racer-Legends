import * as T from "three";
import { box, tube, merge, wheel, lower, greenhouse } from "./bodywork.js";
import { region } from "./world.js";

// Long-roof response estate. The wheel centres use the traffic rig's 33 cm hubs.
export const interceptor = {
  floor: 0.18,
  hub: 0.33,
  radius: 0.386,
  arches: [-1.42, 1.41],
  w: 0.95,
  front: -2.34,
  back: 2.32,
  nose: 0.736,
  tail: 0.91,
  mirror: 1.06,
  rows: [
    [-2.36, 0.8, 0.71, 0.77],
    [-2.23, 0.904, 0.77, 0.83],
    [-1.52, 0.952, 0.91, 0.94],
    [-1.08, 0.955, 0.95, 0.98],
    [0.15, 0.948, 0.98, 1.01],
    [1.4, 0.957, 1.04, 1.06],
    [2.12, 0.94, 1.035, 1.06],
    [2.34, 0.855, 0.99, 1.02],
  ],
  cabin: [
    [-1.13, 0.94, 0.95, 0.82, 0.7],
    [-0.66, 0.96, 1.32, 0.86, 0.685],
    [-0.23, 0.97, 1.55, 0.873, 0.674],
    [0.52, 1, 1.594, 0.88, 0.671],
    [1.69, 1.032, 1.56, 0.858, 0.672],
    [2.18, 1.033, 1.07, 0.798, 0.68],
  ],
  roof: [-0.24, 1.74],
  pillars: [
    [0.26, 0.349],
    [1.1, 1.19],
    [1.58, 1.78],
  ],
};

// Project one atlas in local coordinates so the paint follows the wheel openings,
// creases, bonnet and tailgate. No floating side panels or per-car textures.
export function policePaint(paint) {
  const image = document.createElement("canvas");
  image.width = image.height = 1024;
  const ctx = image.getContext("2d");
  const blue = region === "pk" ? "#13523e" : "#103c9d",
    hi = region === "in" ? "#ffac27" : region === "pk" ? "#f6f6ee" : "#dcff24";
  const us = region === "us",
    white = "#f4f7ff",
    dark = "#101722";
  function rect(color, x, y, w, h) {
    ctx.fillStyle = color;
    ctx.fillRect(x, y, w, h);
  }
  function label(text, ink, x, y, size, width) {
    ctx.fillStyle = ink;
    ctx.textAlign = "center";
    ctx.textBaseline = "middle";
    ctx.font = "900 " + size + "px Arial";
    ctx.fillText(text, x, y, width);
  }
  rect(white, 0, 0, 1024, 1024);
  // Side strip, from belt line to sill.
  if (us) {
    rect(dark, 0, 0, 315, 256);
    rect(dark, 709, 0, 315, 256);
    rect(blue, 315, 159, 394, 13);
    label("POLICE", dark, 512, 106, 88, 360);
  } else {
    for (let i = 0; i < 10; i++)
      for (let j = 0; j < 2; j++) rect((i + j) % 2 ? blue : hi, i * 103, 58 + j * 72, 103, 72);
    rect(blue, 0, 43, 1024, 7);
    rect(hi, 0, 207, 1024, 8);
    rect(white, 409, 61, 206, 66);
    label("POLICE", blue, 512, 96, 51, 193);
    label(region === "in" ? "112" : region === "pk" ? "15" : "999", white, 878, 97, 37, 77);
  }
  for (const x of [313, 512, 711]) rect("#465460", x, 30, 2, 194);
  // Chevron tailgate with number plate and blue header.
  rect(us ? dark : hi, 0, 256, 512, 256);
  if (!us)
    for (let k = -6; k <= 7; k++) {
      ctx.lineWidth = 28;
      ctx.strokeStyle = "#ff3421";
      ctx.save();
      ctx.beginPath();
      ctx.rect(0, 256, 512, 256);
      ctx.clip();
      ctx.beginPath();
      ctx.moveTo(0, 320 + 61 * k);
      ctx.lineTo(256, 198 + 61 * k);
      ctx.lineTo(512, 320 + 61 * k);
      ctx.stroke();
      ctx.restore();
    }
  rect(blue, 142, 270, 228, 64);
  label("POLICE", white, 256, 304, 50, 208);
  rect(dark, 172, 366, 168, 44);
  rect("#ffdd45", 177, 370, 158, 36);
  label("RL  2217", dark, 256, 390, 31, 138);
  rect(us ? dark : white, 512, 256, 512, 256);
  label("POLICE", us ? white : blue, 768, 383, 102, 438);
  if (!us) for (const y of [274, 477]) rect(hi, 532, y, 472, 14);
  label("R 21", dark, 256, 724, 154, 402);
  label("✶", blue, 256, 880, 119, 146);
  const map = new T.CanvasTexture(image);
  map.colorSpace = T.SRGBColorSpace;
  map.flipY = false;
  map.anisotropy = 8;
  const mat = paint.clone();
  mat.roughness = 0.26;
  mat.onBeforeCompile = (shader) => {
    shader.uniforms.fleetAtlas = { value: map };
    shader.vertexShader =
      "varying vec3 panelPos;\n" +
      shader.vertexShader.replace("#include <begin_vertex>", "#include <begin_vertex>\npanelPos=position;");
    shader.fragmentShader =
      "varying vec3 panelPos; uniform sampler2D fleetAtlas;\n" +
      shader.fragmentShader.replace(
        "#include <color_fragment>",
        `
      #include <color_fragment>
      vec3 p=panelPos;
      vec2 panel=vec2(.78,.73);
      if(p.z>2.325 && p.y<1.0)
        panel=vec2(.25+p.x*.28,.25+.25*clamp((1.-p.y)/.82,.01,.99));
      else if(abs(p.x)>.78 && p.y<.98 && p.z>-2.23)
        panel=vec2(.5-sign(p.x)*p.z*.207,clamp((1.075-p.y)*.26,.002,.247));
      else if(p.z< -1.21 && p.z> -2.26 && p.y>.77 && abs(p.x)<.77)
        panel=vec2(.75-p.x*.318,.25+(-p.z-1.21)*.233);
      else if(p.y>1.49 && p.z>.49 && p.z<1.7 && abs(p.x)<.63)
        panel=vec2(.25+p.x*.39,.5+(1.7-p.z)*.4);
      diffuseColor.rgb*=texture2D(fleetAtlas,panel).rgb;
    `,
      );
  };
  return mat;
}

export function fittings() {
  const dark = [
    box(1.34, 0.044, 0.327, 0, 1.683, 0.135),
    box(1.32, 0.022, 0.31, 0, 1.798, 0.135),
    box(1.41, 0.047, 0.23, 0, 1.582, 1.755),
    box(0.024, 0.26, 0.024, 0, 1.697, 1.36, -0.35),
    box(0.87, 0.208, 0.062, 0, 0.568, -2.365),
    box(1.65, 0.09, 0.11, 0, 0.207, -2.33),
    box(1.61, 0.103, 0.095, 0, 0.235, 2.32),
    box(0.91, 0.05, 0.024, 0, 1.117, 2.136, 0.07, -0.065),
  ];
  const bright = [
    box(0.53, 0.125, 0.025, 0, 0.378, -2.394),
    box(0.842, 0.018, 0.022, 0, 0.671, -2.4),
    tube(0.063, 0.025, 0, 0.579, -2.407, 24, "z"),
  ];
  for (let i = -2; i <= 2; i++) bright.push(box(0.79, 0.008, 0.016, 0, 0.567 + i * 0.033, -2.396));
  for (const s of [-1, 1]) {
    dark.push(
      box(0.094, 0.089, 0.2, s * 0.432, 1.637, 0.135),
      box(0.042, 0.044, 1.68, s * 0.565, 1.566, 0.64),
      box(0.4, 0.145, 0.102, s * 0.6, 0.665, -2.336),
      box(0.44, 0.164, 0.071, s * 0.619, 0.87, 2.33),
      box(0.264, 0.132, 0.069, s * 0.655, 0.363, -2.352),
      box(0.045, 0.074, 2, s * 0.911, 0.225, 0),
      box(0.038, 0.052, 0.26, s * 0.942, 1.035, -0.61),
    );
    for (const z of [-0.03, 0.846]) dark.push(box(0.025, 0.038, 0.169, s * 0.94, 0.818, z));
    for (const z of interceptor.arches) {
      dark.push(
        new T.TorusGeometry(0.383, 0.025, 7, 30, Math.PI).rotateY(Math.PI / 2).translate(s * 0.922, 0.33, z),
      );
    }
    bright.push(
      tube(0.05, 0.028, s * 0.614, 0.667, -2.399, 18, "z"),
      tube(0.051, 0.11, s * 0.637, 0.219, 2.356, 16, "z"),
      box(0.155, 0.019, 0.028, s * 0.94, 0.827, -0.032),
    );
  }
  const parts = wheel(0.33, 0.233, 12);
  return { dark, chrome: merge(bright), rim: parts.rim };
}

// Trim every triangle to a door's outline, so the edges come out straight.
export function cutDoor(geometry, side, low, from, to) {
  const g = geometry.index ? geometry.toNonIndexed() : geometry,
    { position, normal } = g.attributes;
  const pts = [],
    nor = [];
  const planes = [(v) => v[2] - from, (v) => to - v[2], (v) => v[1] - low, (v) => v[0] * side - 0.5];
  for (let i = 0; i < position.count; i += 3) {
    let shape = [0, 1, 2].map((k) => [position, normal].flatMap((a) => [a.getX(i + k), a.getY(i + k), a.getZ(i + k)]));
    for (const inside of planes) {
      const kept = [];
      shape.forEach((v, k) => {
        const next = shape[(k + 1) % shape.length],
          d = inside(v),
          e = inside(next);
        if (d >= 0) kept.push(v);
        if (d * e < 0) kept.push(v.map((n, j) => n + ((next[j] - n) * d) / (d - e)));
      });
      shape = kept;
    }
    for (let k = 2; k < shape.length; k++)
      for (const v of [shape[0], shape[k - 1], shape[k]]) {
        pts.push(...v.slice(0, 3));
        nor.push(...v.slice(3));
      }
  }
  const out = new T.BufferGeometry();
  out.setAttribute("position", new T.Float32BufferAttribute(pts, 3));
  out.setAttribute("normal", new T.Float32BufferAttribute(nor, 3));
  return out;
}
// The rear door of a parked cruiser, which opens to put somebody in the back.
// Cut out of the same body, so it closes flush with the paint around it.
export function rearDoor(scene, livery, tint) {
  const from = 0.37,
    to = 1.1,
    hinge = from,
    cut = (geometry, side, low) => cutDoor(geometry, side, low, from, to);
  const body = lower(interceptor, 4),
    cabin = greenhouse(interceptor, 3);
  const inside = new T.MeshStandardMaterial({ color: 0x050608, roughness: 0.95, side: T.DoubleSide }),
    lining = new T.MeshStandardMaterial({ color: 0x14171c, roughness: 0.9, side: T.BackSide });
  const doors = [-1, 1].map((side) => {
    const root = new T.Group(),
      leaf = new T.Group();
    root.visible = false;
    scene.add(root);
    root.add(leaf);
    leaf.position.set(side * 0.94, 0, hinge);
    const panel = cut(body, side, 0.24),
      window = cut(cabin.glass, side, 0.99),
      frame = cut(cabin.panels, side, 0.99);
    for (const [geometry, material, out] of [
      [panel, inside, 0.006],
      [window, inside, 0.016],
    ]) {
      const hole = new T.Mesh(geometry, material);
      hole.position.x = side * out;
      root.add(hole);
    }
    for (const [geometry, material] of [
      [panel, livery],
      [panel, lining],
      [window, tint],
      [frame, livery],
    ]) {
      const mesh = new T.Mesh(geometry, material);
      mesh.position.set(-side * 0.94 + side * 0.02, 0, -hinge);
      mesh.castShadow = material !== lining;
      leaf.add(mesh);
    }
    return { side, root, leaf };
  });
  return (unit) => {
    for (const { side, root, leaf } of doors) {
      root.visible = unit?.door?.side === side && unit.door.open > 0.002;
      if (!root.visible) continue;
      root.position.set(unit.x, 0, unit.z);
      root.rotation.y = unit.yaw;
      leaf.rotation.y = side * 1.15 * unit.door.open;
    }
  };
}
