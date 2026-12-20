import * as T from "three";
import { bypasses, links, motorway, divided, SHIFT } from "./network.js";
import { world, laneSign, region } from "./world.js";
import { clearance as roadside, height, terrain } from "./terrain.js";

// Reusable enamel signs, lit like the rest of the street.
export function board(parent, text, x, y, z, width, height, yaw, color = "#16488b", ink = "white") {
  const image = document.createElement("canvas");
  image.width = 1024;
  image.height = Math.max(80, Math.round((1024 * height) / width));
  const c = image.getContext("2d");
  c.fillStyle = color;
  c.fillRect(0, 0, image.width, image.height);
  c.strokeStyle = ink;
  c.lineWidth = 5;
  c.strokeRect(9, 9, 1006, image.height - 18);
  c.fillStyle = ink;
  c.font = "bold " + image.height * 0.62 + "px Arial";
  c.textAlign = "center";
  c.textBaseline = "middle";
  c.fillText(text, 512, image.height * 0.53, 946);
  const map = new T.CanvasTexture(image);
  map.colorSpace = T.SRGBColorSpace;
  map.anisotropy = 8;
  const sign = new T.Mesh(new T.PlaneGeometry(width, height), new T.MeshBasicMaterial({ map }));
  sign.position.set(x, y, z);
  sign.rotation.y = yaw;
  parent.add(sign);
  return sign;
}

export function countryside(scene, group, random, street) {
  terrain(scene);
  for (const edge of links) {
    // Shared vertices on each cross section keep the tarmac closed on bends.
    const xyz = [],
      uv = [],
      idx = [];
    edge.nodes.forEach(({ x, z }, i) => {
      for (const side of [-1, 1]) {
        xyz.push(
          x - street.position.x,
          street.position.z - z - side * edge.width,
          edge.dir ? -0.018 : -0.006,
        );
        uv.push(
          (side * edge.width) / street.geometry.parameters.width,
          x / street.geometry.parameters.height,
        );
      }
      const k = 2 * i;
      if (i) idx.push(k - 2, k - 1, k, k, k - 1, k + 1);
    });
    const geo = new T.BufferGeometry();
    geo.setAttribute("position", new T.Float32BufferAttribute(xyz, 3));
    geo.setAttribute("uv", new T.Float32BufferAttribute(uv, 2));
    geo.setIndex(idx);
    geo.computeVertexNormals();
    const surface = new T.Mesh(geo, street.material);
    surface.receiveShadow = true;
    street.add(surface);
    for (let n = 0; n < edge.nodes.length - 1; n += 6) {
      const origin = edge.nodes[n],
        lot = group(origin.x, origin.z);
      for (let j = n; j < Math.min(edge.nodes.length - 1, n + 6); j++) {
        const a = edge.nodes[j],
          b = edge.nodes[j + 1],
          x = a.x + 10;
        const u = x - origin.x,
          v = (a.z + b.z) / 2 - origin.z;
        const yaw = -Math.atan2(b.z - a.z, 20),
          length = Math.hypot(20, b.z - a.z);
        function strip(color, offset, y, h, w, len = length + 0.05) {
          lot.box(color, u, y, v + offset, len, h, w, undefined, undefined, yaw);
        }
        if (!edge.dir && divided(x, edge)) {
          strip(0xa8adb1, 0, 0.38, 0.76, 0.55);
          strip(0xe6e1d4, 0, 0.81, 0.1, 0.6);
          strip(0xffc04b, 0, 0.58, 0.14, 0.61, 0.4);
        }
        for (const s of [-1, 1]) {
          const merge = links
            .slice(1)
            .some((r) => Math.abs(r.at(x) - edge.at(x)) < 18 && r !== edge && x >= r.start && x <= r.end);
          if (edge.dir && Math.abs(edge.at(x) - motorway.at(x)) < 19) continue;
          if (!merge) strip(0xf5f2da, s * (edge.width - 0.45), 0.008, 0.012, 0.14);
          if (!edge.dir) for (const d of [4.4, 8]) strip(0xf5f4e9, s * d, 0.009, 0.012, 0.14, 6);
          if (x > edge.end - 40 || x < edge.start + 40) continue;
          if (!edge.dir && !merge && divided(x, edge)) {
            strip(0x97a3ab, s * 12.7, 0.72, 0.24, 0.12);
            for (const d of [-5, 5]) {
              const dz = ((b.z - a.z) * d) / 20;
              lot.box(0x55616a, u + d, 0.41, v + dz + s * 12.7, 0.12, 0.82, 0.15);
              lot.box(0xf9fbde, u + d, 0.014, v + dz + s * 11.23, 0.18, 0.04, 0.11);
            }
          }
          const at = v + s * (edge.width + 3 + random() * 6);
          if (
            links.some(
              (r) =>
                r !== edge &&
                x >= r.start - 12 &&
                x <= r.end + 12 &&
                Math.abs(r.at(x) - origin.z - at) < r.width + 6,
            )
          )
            continue;
          if (edge.name && Math.abs(x - SHIFT - (edge.name.startsWith("A") ? 1560 : 1780)) < 25) continue;
          if (j % 3 === 0 && !edge.dir) lot.lamp(u, v + s * 14, -s);
          else if (region === "in") lot.palmTree(u, at);
          else lot.tree(u, at, -0.09);
          if (j % 2 === 0) lot.tree(u + 5, at + s * 7, -0.09);
          for (let k = 0; k < 4; k++) {
            const depth = 25 + random() * 52;
            const across = random() * 15;
            if (
              !links.some(
                (r) =>
                  r !== edge &&
                  x >= r.start - 25 &&
                  x <= r.end + 25 &&
                  Math.abs(r.at(x) - origin.z - at - s * depth) < r.width + 12,
              )
            )
              lot.tree(u + across, at + s * depth, height(origin.x + u + across, origin.z + at + s * depth) - 0.15);
          }
          // A hedgerow of separate bushes, and only where the verge is clear.
          if (j % 5 === 1)
            for (let k = 0; k < 11; k++) {
              const bx = u - 14 + k * 2.7,
                bz = edge.at(origin.x + bx) - origin.z + s * (edge.width + 13 + random());
              if (roadside(origin.x + bx, origin.z + bz) > 8) lot.bush(bx, bz, 2.5 + random());
            }
        }
      }
      lot.finish();
    }
  }
  for (const edge of bypasses) {
    crossing(edge, group);
    for (const dir of [1, -1]) {
      const x = (dir > 0 ? 800 : 2320) + SHIFT,
        z = edge.at(x),
        g = group(x, z);
      for (const side of [-1, 1]) g.box(0x566169, 0, 3.3, side * 13, 0.32, 6.6, 0.32);
      g.box(0x455260, 0, 6.6, 0, 0.35, 0.42, 26);
      g.finish();
      const label = dir < 0 ? "Kingston" : edge.west.z === -960 ? "Hampton Court" : "Twickenham";
      board(
        scene,
        edge.name + "   •   " + label + "  ↑",
        x - dir * 0.24,
        6.6,
        z - dir * 6,
        12,
        2,
        (-dir * Math.PI) / 2,
        edge.name.startsWith("A") ? "#006249" : "#124687",
      );
    }
  }
  for (const [x, dir, label] of [
    [800 + SHIFT, 1, world.road + (region==="uk"?"    Hounslow   ↑":"    ✈  Airport   ↑")],
    [1080 + SHIFT, 1, (laneSign < 0 ? "↖" : "↗") + (region==="uk"?"  Country Road   |   Hounslow ↑":"  Country Road     |     ✈  ↑")],
    [3880 + SHIFT, 1, region==="uk"?"Hounslow    •    High Street ↑":"✈   " + world.code + "   •   Terminal 1"],
    [4000 + SHIFT, -1, world.road + "    " + world.city + "  ↑"],
    [3660 + SHIFT, -1, (laneSign < 0 ? "↖" : "↗") + "  Country Road     |     City   ↑"],
    [895 + SHIFT, -1, "City Center   ↑"],
  ]) {
    const z = motorway.at(x),
      gantry = group(x, z);
    for (const s of [-1, 1]) gantry.box(0x566169, 0, 3.5, 13 * s, 0.34, 7, 0.34);
    gantry.box(0x4c5964, 0, 6.6, 0, 0.34, 0.5, 26);
    gantry.finish();
    board(scene, label, x - dir * 0.25, 6.6, z + dir * laneSign * 6, 12, 2, (-dir * Math.PI) / 2);
  }
}

// The A3 passes below the railway. A bowstring footbridge spans the M3.
function crossing(edge, group) {
  const rail = edge.name.startsWith("A");
  const x = (rail ? 1560 : 1780) + SHIFT;
  const g = group(x, edge.at(x)),
    { box } = g;
  const steel = 0x384955,
    concrete = 0xa89f8f;
  for (const s of [-1, 1]) {
    for (const z of [17, 38, 59]) box(concrete, 0, 3.6, s * z, rail ? 6 : 3, 7.2, 1.6);
  }
  if (rail) {
    box(steel, 0, 7, 0, 7, 1.5, 156);
    for (const side of [-1, 1]) {
      box(concrete, side * 3.5, 7.7, 0, 0.4, 0.55, 156);
      for (let i = 0; i < 9; i++) box(0x826952, 0, 3.7, side * (78 + i * 6), 9, 7.4 - i * 0.8, 6);
    }
    for (let i = -3; i <= 3; i++) {
      const z = i * 19;
      box(0x273748, 0, 8.24, z, 2.65, 0.95, 18.8);
      box(0xf0ece5, 0, 10, z, 3.1, 3.14, 18.6);
      box(0x203854, 0, 10.4, z, 3.15, 1.21, 18.65);
      box(0x268693, 0, 9.01, z, 3.18, 0.61, 18.7);
      for (const end of [-1, 1]) box(0xd77839, 0, 9.9, z + end * 6.5, 3.21, 2.87, 1.8);
      for (let j = -2; j <= 2; j++) box(0xeae8df, 0, 10.4, z + j * 2.2, 3.18, 1.23, 0.13);
    }
  } else {
    box(steel, 0, 7.1, 0, 4, 0.76, 122);
    for (const side of [-1, 1]) {
      for (const h of [8, 8.6]) box(0xdee8e3, side * 1.9, h, 0, 0.1, 0.12, 122);
      for (let j = -30; j <= 30; j++) box(steel, side * 1.9, 8, j * 2, 0.1, 1.16, 0.1);
      // Suspend the deck from the parabolic arch.
      for (let j = -18; j <= 18; j++) {
        const h = 9 * (1 - (j / 19) ** 2);
        box(steel, side * 2, 7.4 + h / 2, j, 0.11, h, 0.11);
      }
      for (let j = 0; j < 38; j++) box(concrete, 0, 7.3 - j * 0.19, side * (61 + j * 0.35), 4, 0.29, 0.38);
    }
    const arch = new T.CatmullRomCurve3(
      Array.from({ length: 39 }, (_, i) => new T.Vector3(0, 16.4 - 9 * ((i - 19) / 19) ** 2, i - 19)),
    );
    const beam = new T.TubeGeometry(arch, 48, 0.34, 8, false);
    for (const side of [-1, 1]) box(0x267e79, side * 2, 0, 0, 1, 1, 1, undefined, beam);
  }
  g.finish();
}
