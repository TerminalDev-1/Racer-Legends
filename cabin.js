import { laneSign } from "./world.js";
import { RoundedBoxGeometry } from "three/addons/geometries/RoundedBoxGeometry.js";
import * as T from "three";
export function cockpit(scene) {
  const root = new T.Group();
  scene.add(root);
  root.scale.x = laneSign;
  const leather = new T.MeshStandardMaterial({
    color: 0x151620,
    roughness: 0.62,
  });
  // A fine pebbled hide, shared by the dashboard and steering wheel.
  const grain = new Uint8Array(256 * 256);
  for (let i = 0; i < grain.length; i++) grain[i] = Math.random() * 255;
  const hide = new T.DataTexture(grain, 256, 256, T.RedFormat);
  hide.wrapS = hide.wrapT = T.RepeatWrapping;
  hide.minFilter = T.LinearMipmapLinearFilter;
  hide.magFilter = T.LinearFilter;
  hide.generateMipmaps = true;
  hide.repeat.set(7, 2);
  hide.needsUpdate = true;
  leather.bumpMap = hide;
  leather.bumpScale = 0.19;
  leather.color.setHex(0x222630);
  const trim = new T.MeshStandardMaterial({
    color: 0x666b78,
    metalness: 0.85,
    roughness: 0.23,
  });
  const gold = new T.MeshStandardMaterial({
    color: 0xffae19,
    metalness: 0.52,
    roughness: 0.22,
  });
  function part(parent, g, m, x, y, z) {
    const o = new T.Mesh(g, m);
    o.position.set(x, y, z);
    parent.add(o);
    return o;
  }
  const box = (parent, m, x, y, z, w, h, d) =>
    part(parent, new T.BoxGeometry(w, h, d), m, x, y, z);
  part(
    root,
    new RoundedBoxGeometry(2.22, 0.34, 0.61, 4, 0.075),
    leather,
    0.28,
    -0.455,
    -0.78,
  );
  const dashLight = new T.MeshBasicMaterial({ color: 0xff9b39 });
  box(root, dashLight, 0.28, -0.369, -0.455, 2.2, 0.002, 0.008);
  // Recessed instrument binnacle with an aluminum edge.
  part(
    root,
    new RoundedBoxGeometry(0.388, 0.143, 0.144, 4, 0.032),
    leather,
    0,
    -0.22,
    -0.625,
  );
  part(
    root,
    new RoundedBoxGeometry(0.344, 0.12, 0.024, 3, 0.01),
    trim,
    0,
    -0.214,
    -0.563,
  );
  part(
    root,
    new RoundedBoxGeometry(0.337, 0.116, 0.027, 3, 0.009),
    leather,
    0,
    -0.214,
    -0.562,
  );
  const inset = new T.MeshStandardMaterial({
    color: 0x06080b,
    roughness: 0.83,
  });
  for (const s of [-1, 1]) {
    part(
      root,
      new RoundedBoxGeometry(0.129, 0.065, 0.028, 3, 0.012),
      trim,
      s * 0.345,
      -0.312,
      -0.48,
    );
    part(
      root,
      new RoundedBoxGeometry(0.122, 0.06, 0.031, 3, 0.011),
      inset,
      s * 0.345,
      -0.312,
      -0.479,
    );
    box(root, trim, s * 0.345, -0.31, -0.45, 0.016, 0.02, 0.01);
  }
  box(root, trim, 0.28, -0.35, -0.466, 2.22, 0.012, 0.01);
  box(root, gold, 0.28, -0.368, -0.462, 2.22, 0.004, 0.01);
  for (const s of [-1, 1]) {
    const x = 0.3 + s * 0.98;
    const pillar = box(root, leather, x, 0.09, -0.69, 0.071, 1.14, 0.092);
    pillar.rotation.x = 0.68;
    pillar.rotation.z = s * 0.19;
    box(root, leather, x, -0.44, 0, 0.09, 0.55, 1.9);
    box(root, trim, x, -0.17, 0, 0.095, 0.01, 1.9);
    for (let i = 0; i < 6; i++)
      box(root, trim, s * 0.345, -0.325 + i * 0.006, -0.464, 0.09, 0.002, 0.01);
  }
  box(root, leather, 0.3, 0.52, 0, 2.1, 0.07, 1.12);
  const wheel = new T.Group();
  root.add(wheel);
  wheel.position.set(0, -0.274, -0.441);
  wheel.rotation.x = -0.22;
  part(wheel, new T.TorusGeometry(0.166, 0.017, 16, 72), leather, 0, 0, 0);
  part(wheel, new T.TorusGeometry(0.146, 0.0025, 8, 72), trim, 0, 0, 0);
  part(
    wheel,
    new T.TorusGeometry(0.166, 0.0177, 12, 8, 0.083),
    gold,
    0,
    0,
    0,
  ).rotation.z = Math.PI / 2 - 0.0415;
  const seam = new T.LineDashedMaterial({
    color: 0xbb7639,
    dashSize: 0.004,
    gapSize: 0.003,
  });
  const stitch = new T.Line(
    new T.BufferGeometry().setFromPoints(
      Array.from(
        { length: 181 },
        (_, i) =>
          new T.Vector3(
            0.155 * Math.cos((i * Math.PI) / 90),
            0.155 * Math.sin((i * Math.PI) / 90),
            0.0135,
          ),
      ),
    ),
    seam,
  );
  stitch.computeLineDistances();
  wheel.add(stitch);
  for (const side of [-1, 1]) {
    part(
      root,
      new RoundedBoxGeometry(0.029, 0.092, 0.009, 3, 0.004),
      trim,
      side * 0.116,
      -0.23,
      -0.478,
    );
    part(
      wheel,
      new RoundedBoxGeometry(0.049, 0.032, 0.016, 3, 0.005),
      inset,
      side * 0.093,
      -0.02,
      0.015,
    );
    for (let j = -1; j <= 1; j++)
      box(
        wheel,
        trim,
        side * 0.093 + j * 0.012,
        -0.02,
        0.024,
        0.007,
        0.012,
        0.003,
      );
  }
  box(wheel, trim, 0, -0.02, 0, 0.314, 0.039, 0.014);
  box(wheel, leather, 0, -0.02, 0.009, 0.31, 0.032, 0.012);
  box(wheel, trim, 0, -0.098, 0, 0.036, 0.12, 0.014);
  part(
    wheel,
    new T.CylinderGeometry(0.062, 0.067, 0.043, 8),
    leather,
    0,
    -0.013,
    0.014,
  ).rotation.x = Math.PI / 2;
  part(
    wheel,
    new T.CylinderGeometry(0.018, 0.018, 0.006, 6),
    gold,
    0,
    -0.013,
    0.039,
  ).rotation.x = Math.PI / 2;
  const panel = document.createElement("canvas");
  panel.width = 768;
  panel.height = 256;
  const tex = new T.CanvasTexture(panel);
  tex.colorSpace = T.SRGBColorSpace;
  const ctx = panel.getContext("2d");
  part(
    root,
    new T.PlaneGeometry(0.32, 0.107),
    new T.MeshBasicMaterial({ map: tex }),
    0,
    -0.212,
    -0.547,
  ).scale.x = laneSign;
  let last;
  return {
    root,
    // The car's own bonnet, in its place in front of the driver.
    // `eye` is how high the driver sits.
    fit(bonnet, eye = 1.12) {
      if (this.bonnet) root.remove(this.bonnet);
      this.bonnet = bonnet;
      bonnet.position.set(0.31, -eye, 0);
      bonnet.scale.x = laneSign;
      root.add(bonnet);
    },
    update(speed, bend) {
      wheel.rotation.z = laneSign * bend;
      if (last === speed) return;
      last = speed;
      const dial = ctx.createLinearGradient(0, 0, 0, 256);
      dial.addColorStop(0, "#182330");
      dial.addColorStop(0.7, "#030609");
      dial.addColorStop(1, "#10151b");
      ctx.fillStyle = dial;
      ctx.fillRect(0, 0, 768, 256);
      ctx.textAlign = "center";
      ctx.font = "bold 112px Arial";
      ctx.fillStyle = "white";
      ctx.fillText(speed, 384, 144);
      ctx.fillStyle = "#caff73";
      ctx.font = "bold 25px Arial";
      ctx.fillText("M P H", 384, 185);
      for (let i = 0; i < 40; i++) {
        ctx.fillStyle = i < speed / 3 ? "#caff73" : "#3b4653";
        ctx.fillRect(64 + 16 * i, 211, 11, 13);
      }
      for (const x of [123, 645]) {
        for (let i = 0; i <= 32; i++) {
          const a = 2.36 + (4.69 * i) / 32;
          ctx.lineWidth = i % 4 ? 2 : 4;
          ctx.strokeStyle = i > 27 ? "#ff5147" : "#c2d2e2";
          const inner = i % 4 ? 77 : 71;
          ctx.beginPath();
          ctx.moveTo(x + inner * Math.cos(a), 106 + inner * Math.sin(a));
          ctx.lineTo(x + 83 * Math.cos(a), 106 + 83 * Math.sin(a));
          ctx.stroke();
        }
        ctx.lineWidth = 6;
        ctx.strokeStyle = "#ffae35";
        ctx.beginPath();
        ctx.arc(x, 106, 66, 2.36, 7.05);
        ctx.stroke();
        ctx.fillStyle = "white";
        ctx.fillText(x === 123 ? (speed ? "D" : "P") : "HD", x, 115);
      }
      tex.needsUpdate = true;
    },
  };
}
