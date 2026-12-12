import { links } from "./network.js";
import { laneSign, region, world } from "./world.js";
import * as T from "three";
import { east, north, south, block, limitAt } from "./navigation.js";

function paint(width, height, draw) {
  const canvas = document.createElement("canvas");
  canvas.width = width;
  canvas.height = height;
  draw(canvas.getContext("2d"));
  const map = new T.CanvasTexture(canvas);
  map.colorSpace = T.SRGBColorSpace;
  map.anisotropy = 4;
  return new T.MeshBasicMaterial({ map, alphaTest: 0.4 });
}
export function signs(scene) {
  const face = paint(256, 256, (c) => {
    c.fillStyle = "#c5251e";
    c.lineWidth = 8;
    c.strokeStyle = "white";
    c.beginPath();
    for (let j = 0; j < 8; j++) {
      const a = ((j + 0.5) * Math.PI) / 4;
      c.lineTo(128 + 123 * Math.cos(a), 128 + 123 * Math.sin(a));
    }
    c.closePath();
    c.fill();
    c.stroke();
    c.fillStyle = "white";
    c.font = "bold 71px Arial";
    c.textAlign = "center";
    c.fillText("STOP", 128, 153, 199);
  });
  const posts = [],
    dummy = new T.Object3D();
  for (let x = 0; x <= east; x += block)
    for (let z = north; z <= south; z += block) {
      for (let i = 0; i < 4; i++) {
        const yaw = (i * Math.PI) / 2;
        const u = Math.round(Math.sin(yaw)),
          v = Math.round(Math.cos(yaw));
        if (x + u * block < 0 || x + u * block > east || z + v * block < north || z + v * block > south)
          continue;
        posts.push({ x: x + u * 13 + v * laneSign * 9.4, z: z + v * 13 - u * laneSign * 9.4, yaw });
      }
    }
  const pole = new T.InstancedMesh(
    new T.BoxGeometry(0.07, 2.6, 0.07),
    new T.MeshStandardMaterial({ color: 0x818790 }),
    posts.length,
  );
  const sign = new T.InstancedMesh(new T.PlaneGeometry(1.18, 1.18), face, posts.length);
  posts.forEach(({ x, z, yaw }, i) => {
    dummy.rotation.y = yaw;
    dummy.position.set(x, 1.3, z);
    dummy.updateMatrix();
    pole.setMatrixAt(i, dummy.matrix);
    dummy.position.y = 2.58;
    dummy.translateZ(0.06);
    dummy.updateMatrix();
    sign.setMatrixAt(i, dummy.matrix);
  });
  scene.add(pole, sign);
}
// A speed limit sign after every junction, for each direction of travel.
export function limits(scene) {
  const faces = new Map(),
    posts = [],
    dummy = new T.Object3D();
  for (let x = 0; x <= east; x += block)
    for (let z = north; z <= south; z += block)
      for (let i = 0; i < 4; i++) {
        const yaw = (i * Math.PI) / 2,
          u = -Math.round(Math.sin(yaw)),
          v = -Math.round(Math.cos(yaw));
        const next = { x: x + u * block, z: z + v * block };
        if (next.x < 0 || next.x > east || next.z < north || next.z > south) continue;
        // On the near kerb, facing the cars that just came through.
        const post = { x: x + u * 30 - v * laneSign * 9.1, z: z + v * 30 + u * laneSign * 9.1, yaw };
        const limit = limitAt({ x: x + u * 30, z: z + v * 30, yaw });
        if (!faces.has(limit)) faces.set(limit, []);
        faces.get(limit).push(post);
        posts.push(post);
      }
  for (const edge of links) {
    for (const dir of edge.dir ? [edge.dir] : [-1, 1]) {
      const positions = edge.dir ? [1370, 2310, 3330] : [780, 935, 1600, 2600, 3150, 3940, 4110];
      for (const x of positions) {
        const z = edge.at(x);
        const yaw = Math.atan2(-dir, z - edge.at(x + dir));
        const post = { x, z: z + dir * laneSign * (edge.width + 1.1), yaw };
        const limit = limitAt({ x, z: z + dir * laneSign * edge.lanes[0], yaw });
        if (!faces.has(limit)) faces.set(limit, []);
        faces.get(limit).push(post);
        posts.push(post);
      }
    }
  }
  const steel = new T.MeshStandardMaterial({ color: 0x818790 });
  const pole = new T.InstancedMesh(new T.BoxGeometry(0.08, 3.2, 0.08), steel, posts.length),
    back = new T.InstancedMesh(
      region === "us" ? new T.BoxGeometry(1.2, 1.5, 0.04) : new T.CircleGeometry(0.6, 32).rotateY(Math.PI),
      steel,
      posts.length,
    );
  const put = (mesh, i, { x, z, yaw }, y, out) => {
    dummy.rotation.y = yaw;
    dummy.position.set(x, y, z);
    dummy.translateZ(out);
    dummy.updateMatrix();
    mesh.setMatrixAt(i, dummy.matrix);
  };
  posts.forEach((post, i) => {
    put(pole, i, post, 1.6, 0);
    put(back, i, post, 2.55, 0.06);
  });
  scene.add(pole, back);
  for (const [limit, list] of faces) {
    const face = paint(256, 320, (c) => {
      if (region !== "us") {
        c.scale(1, 1.25);
        c.fillStyle = "white";
        c.beginPath();
        c.arc(128, 128, 115, 0, 2 * Math.PI);
        c.fill();
        c.lineWidth = 22;
        c.strokeStyle = "#d11728";
        c.stroke();
        c.fillStyle = "#101216";
        c.font = "bold 130px Arial";
        c.textAlign = "center";
        c.fillText(limit, 128, 172, 175);
        return;
      }
      c.fillStyle = "#f7f7f2";
      c.fillRect(0, 0, 256, 320);
      c.strokeStyle = c.fillStyle = "#15181c";
      c.lineWidth = 8;
      c.strokeRect(13, 13, 230, 294);
      c.textAlign = "center";
      c.font = "bold 50px Arial";
      c.fillText("SPEED", 128, 70);
      c.fillText("LIMIT", 128, 120);
      c.font = "bold " + (limit > 99 ? 124 : 158) + "px Arial";
      c.fillText(limit, 128, 270, 212);
    });
    const sign = new T.InstancedMesh(
      new T.PlaneGeometry(1.2, region === "us" ? 1.5 : 1.2),
      face,
      list.length,
    );
    list.forEach((post, i) => put(sign, i, post, 2.55, 0.09));
    scene.add(sign);
  }
}
export function garage(scene, box, bulb) {
  // The forecourt faces west on the first avenue.
  box(0x313b40, -29, 3.8, 0, 24, 7.6, 28);
  box(0x191e25, -41, 3.6, 0, 0.18, 7.2, 27.9);
  box(0x232a31, -29, 7.67, 0, 25, 0.34, 29);
  box(0xd55124, -41.65, 5.34, 0, 1, 0.34, 28.8);
  box(0xffdfac, -41.2, 5.11, 0, 1.45, 0.1, 28.4, bulb);
  for (let bay of [-9, 0, 9]) {
    box(0x101720, -41.25, 2.52, bay, 0.4, 4.95, 8.35);
    for (let i = 0; i < 16; i++)
      box(i === 10 || i === 11 ? 0x203743 : 0x59616a, -41.55, 0.29 + i * 0.296, bay, 0.12, 0.273, 7.78);
    for (let k = -3; k <= 3; k++) box(0x81929b, -41.46, 3.4, bay + k, 0.06, 0.58, 0.052);
    for (let side of [-1, 1]) {
      box(0xc3bca8, -41.45, 2.48, bay + side * 4.25, 0.52, 4.92, 0.47);
      box(0xfdad22, -42.6, 0.56, bay + side * 3.85, 0.25, 1.12, 0.25);
      box(0x312e2c, -42.6, 0.83, bay + side * 3.85, 0.26, 0.18, 0.26);
      box(0xfff0b6, -46.3, 0.13, bay + side * 3.65, 10, 0.025, 0.1);
    }
  }
  const fascia = paint(2048, 160, (c) => {
    c.fillStyle = "#16202b";
    c.fillRect(0, 0, 2048, 160);
    c.font = "italic 900 126px Arial";
    c.fillStyle = "#ff692c";
    c.fillText("///", 64, 125);
    c.fillStyle = "white";
    c.fillText(world.code + "    GARAGE", 284, 125);
    c.font = "bold 41px Arial";
    c.fillStyle = "#ffaf64";
    c.fillText("SERVICE", 1750, 71);
    c.fillText("01 – 03", 1750, 122);
  });
  const board = new T.Mesh(new T.PlaneGeometry(26, 2), fascia);
  board.position.set(136.8, 6.57, -60);
  board.rotation.y = -Math.PI / 2;
  scene.add(board);
}

// A different silhouette above the first shopping street in each city.
export function skyline(scene, group, round, region, board) {
  const block = group(120, region === "in" || region === "pk" ? -48 : -32),
    { box } = block;
  const sandstone = 0xe6c38a,
    slate = 0x284048,
    gold = 0xe1ad50;
  const dome = new T.SphereGeometry(0.5, 24, 16);
  if (region === "uk") {
    const u = -21;
    box(0x9d4934, u, 14, 0, 7.2, 28, 7.2);
    for (const x of [-3.5, 3.5])
      for (const z of [-3.5, 3.5]) {
        box(0xddb78a, u + x, 14, z, 0.58, 28, 0.58);
        box(slate, u + x, 28.8, z, 0.63, 1.7, 0.63);
      }
    for (const y of [18, 21, 27, 28]) box(0xefdbb0, u, y, 0, 8, 0.36, 8);
    box(slate, u, 32, 0, 10, 8, 10, undefined, new T.ConeGeometry(0.5, 1, 4).rotateY(Math.PI / 4));
    box(gold, u, 36, 0, 0.12, 3, 0.12);
    box(gold, u, 37.5, 0, 0.75, 0.75, 0.75, undefined, dome);
    const dial = paint(256, 256, (c) => {
      c.fillStyle = "#ffefc1";
      c.beginPath();
      c.arc(128, 128, 127, 0, 2 * Math.PI);
      c.fill();
      c.translate(128, 128);
      c.fillStyle = "#182632";
      for (let i = 0; i < 12; i++) {
        c.fillRect(-4, -122, 8, 19);
        c.rotate(Math.PI / 6);
      }
      c.rotate(-Math.PI / 3);
      c.fillRect(-6, -68, 12, 73);
      c.rotate((2 * Math.PI) / 3);
      c.fillRect(-4, -94, 8, 99);
    });
    for (let i = 0; i < 4; i++) {
      const face = new T.Mesh(new T.PlaneGeometry(4.9, 4.9), dial);
      face.position.set(120 + u, 24, -32);
      face.rotation.y = (i * Math.PI) / 2;
      face.translateZ(3.64);
      scene.add(face);
    }
  } else if (region === "us") {
    for (let i = 0; i < 7; i++) {
      const width = 23 - 2.9 * i;
      box(0x657589, -27, 12 + i * 19, 0, width, 24, width);
      for (let j = -2; j <= 2; j++)
        box(0xb3b8c2, -27 + j * width * 0.19, 12 + i * 19, width / 2, 0.38, 24, 0.42);
    }
    box(0xffc066, -27, 148, 0, 0.7, 34, 0.7);
    for (const [i, label] of ["BROADWAY", "N Y C", "MIDTOWN"].entries()) {
      const side = i % 2 ? 1 : -1;
      box(slate, side * 13.5, 15, -i * 33, 0.5, 12, 11);
      board(
        scene,
        label,
        120 + side * 13.1,
        15,
        -32 - i * 33,
        11,
        9,
        (-side * Math.PI) / 2,
        ["#bd294c", "#144bb5", "#ffd143"][i],
        i === 2 ? "black" : "white",
      );
    }
  } else {
    const brick = region === "pk" ? 0xb04a2e : 0xc49963;
    const cap = region === "pk" ? 0xf9e4b2 : slate;
    // A masonry span with a semicircular opening and flanking towers.
    const arch = new T.Shape();
    arch.moveTo(-11, 5);
    arch.lineTo(-9, 5);
    arch.absarc(0, 5, 9, Math.PI, 0, true);
    arch.lineTo(11, 5);
    arch.lineTo(11, 17);
    arch.lineTo(-11, 17);
    arch.closePath();
    const span = new T.ExtrudeGeometry(arch, { depth: 3, bevelEnabled: false });
    box(brick, 0, 0, -1.5, 1, 1, 1, undefined, span);
    for (const y of [15, 17]) box(sandstone, 0, y, 0, 23, 0.34, 3.7);
    for (let j = -9; j <= 9; j += 1.5) box(sandstone, j, 17.6, 0, 0.7, 1, 1.3);
    for (const s of [-1, 1]) {
      const u = s * 11;
      box(brick, u, 10, 0, 4, 20, 4, undefined, round);
      for (const y of [1, 5, 14, 18, 20]) box(sandstone, u, y, 0, 4.6, 0.45, 4.6, undefined, round);
      for (const a of [-1, 1])
        for (const b of [-1, 1]) box(sandstone, u + a * 1.15, 21.5, b * 1.15, 0.3, 3, 0.3);
      box(cap, u, 23, 0, 4.5, 4, 4.5, undefined, dome);
      box(gold, u, 25.1, 0, 0.16, 2, 0.16);
      box(gold, u, 26.1, 0, 0.55, 0.55, 0.55, undefined, dome);
    }
    if (region === "in") box(slate, 0, 17, 0, 13, 9, 5, undefined, dome);
  }
  block.finish();
}
