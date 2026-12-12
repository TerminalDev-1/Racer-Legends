import * as T from "three";
import { links, motorway, divided } from "./network.js";
import { world, laneSign, region } from "./world.js";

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

export function countryside(scene, group, random) {
  const grass = new T.Mesh(
    new T.PlaneGeometry(5200, 5200),
    new T.MeshStandardMaterial({ color: region === "pk" ? 0x948c52 : 0x678044 }),
  );
  grass.rotation.x = -Math.PI / 2;
  grass.position.set(3329, -0.09, -700);
  grass.receiveShadow = true;
  scene.add(grass);
  // Soft overlapping hills, alternating rows of crops and distant shelterbelts.
  const hills = new T.InstancedMesh(new T.SphereGeometry(1, 18, 12), new T.MeshLambertMaterial(), 160);
  const stamp = new T.Object3D();
  for (let i = 0; i < 160; i++) {
    const x = 850 + random() * 3600,
      sign = i % 2 ? -1 : 1;
    const outer = links.find((edge) => edge.dir === laneSign * sign);
    const z = (x > 1100 && x < 3640 ? outer : motorway).at(x);
    stamp.position.set(x, -12, z + sign * (165 + random() * 95));
    stamp.scale.set(100 + random() * 150, 28 + random() * 44, 60 + random() * 55);
    stamp.updateMatrix();
    hills.setMatrixAt(i, stamp.matrix);
    hills.setColorAt(i, new T.Color().setHSL(0.21 + random() * 0.08, 0.29, 0.15 + random() * 0.11));
  }
  scene.add(hills);
  grass.material.onBeforeCompile = (shader) => {
    shader.fragmentShader = shader.fragmentShader.replace(
      "#include <color_fragment>",
      `
      #include <color_fragment>
      vec2 field=vViewPosition.xy;
      vec3 wp=cameraPosition-(vec4(vViewPosition,0.)*viewMatrix).xyz;
      float grain=fract(sin(dot(floor(wp.xz*14.),vec2(43.,17.)))*4673.);
      diffuseColor.rgb*=.9+.11*sin(wp.x*.21+wp.z*.37)+.19*grain+.15*sin(wp.z*.045);
    `,
    );
  };
  for (const edge of links) {
    // Shared vertices on each cross section keep the tarmac closed on bends.
    const xyz = [],
      idx = [];
    edge.nodes.forEach(({ x, z }, i) => {
      for (const side of [-1, 1]) xyz.push(x, edge.dir ? -0.018 : -0.006, z + side * edge.width);
      const k = 2 * i;
      if (i) idx.push(k - 2, k - 1, k, k, k - 1, k + 1);
    });
    const geo = new T.BufferGeometry();
    geo.setAttribute("position", new T.Float32BufferAttribute(xyz, 3));
    geo.setIndex(idx);
    geo.computeVertexNormals();
    const surface = new T.Mesh(geo, new T.MeshStandardMaterial({ color: 0x42464a, roughness: 0.81 }));
    surface.receiveShadow = true;
    scene.add(surface);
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
        if (!edge.dir && divided(x)) {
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
          if (x > 4260) continue;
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
          if (j % 3 === 0 && !edge.dir) lot.lamp(u, v + s * 14, -s);
          else if (region === "in") lot.palmTree(u, at);
          else lot.tree(u, at);
          if (j % 2 === 0) lot.tree(u + 5, at + s * 7);
          for (let k = 0; k < 4; k++) {
            const depth = 25 + random() * 52;
            if (
              !links.some(
                (r) =>
                  r !== edge &&
                  x >= r.start - 25 &&
                  x <= r.end + 25 &&
                  Math.abs(r.at(x) - origin.z - at - s * depth) < r.width + 12,
              )
            )
              lot.tree(u + random() * 15, at + s * depth);
          }
          if (j % 5 === 1) lot.box(0x516f3c, u, 1, at + s * 9, 28, 2, 4);
        }
      }
      lot.finish();
    }
  }
  for (const [x, dir, label] of [
    [800, 1, world.road + "    ✈  Airport   ↑"],
    [1080, 1, (laneSign < 0 ? "↖" : "↗") + "  Country Road     |     ✈  ↑"],
    [3880, 1, "✈   " + world.code + "   •   Terminal 1"],
    [4000, -1, world.road + "    " + world.city + "  ↑"],
    [3660, -1, (laneSign < 0 ? "↖" : "↗") + "  Country Road     |     City   ↑"],
    [895, -1, "City Center   ↑"],
  ]) {
    const z = motorway.at(x),
      gantry = group(x, z);
    for (const s of [-1, 1]) gantry.box(0x566169, 0, 3.5, 13 * s, 0.34, 7, 0.34);
    gantry.box(0x4c5964, 0, 6.6, 0, 0.34, 0.5, 26);
    gantry.finish();
    board(scene, label, x - dir * 0.25, 6.6, z + dir * laneSign * 6, 12, 2, (-dir * Math.PI) / 2);
  }
}
