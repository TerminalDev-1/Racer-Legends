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
        if (
          x + u * block < 0 ||
          x + u * block > east ||
          z + v * block < north ||
          z + v * block > south
        )
          continue;
        posts.push({ x: x + u * 13 + v * laneSign * 9.4, z: z + v * 13 - u * laneSign * 9.4, yaw });
      }
    }
  const pole = new T.InstancedMesh(
    new T.BoxGeometry(0.07, 2.6, 0.07),
    new T.MeshStandardMaterial({ color: 0x818790 }),
    posts.length,
  );
  const sign = new T.InstancedMesh(
    new T.PlaneGeometry(1.18, 1.18),
    face,
    posts.length,
  );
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
  const steel = new T.MeshStandardMaterial({ color: 0x818790 });
  const pole = new T.InstancedMesh(new T.BoxGeometry(0.08, 3.2, 0.08), steel, posts.length),
    back = new T.InstancedMesh(region==="us" ? new T.BoxGeometry(1.2, 1.5, 0.04) : new T.CircleGeometry(0.6,32).rotateY(Math.PI), steel, posts.length);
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
        c.scale(1,1.25);
        c.fillStyle="white";
        c.beginPath(); c.arc(128,128,115,0,2*Math.PI); c.fill();
        c.lineWidth=22; c.strokeStyle="#d11728"; c.stroke();
        c.fillStyle="#101216"; c.font="bold 130px Arial"; c.textAlign="center";
        c.fillText(limit,128,172,175);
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
    const sign = new T.InstancedMesh(new T.PlaneGeometry(1.2, region==="us"?1.5:1.2), face, list.length);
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
      box(
        i === 10 || i === 11 ? 0x203743 : 0x59616a,
        -41.55,
        0.29 + i * 0.296,
        bay,
        0.12,
        0.273,
        7.78,
      );
    for (let k = -3; k <= 3; k++)
      box(0x81929b, -41.46, 3.4, bay + k, 0.06, 0.58, 0.052);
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
    c.fillText(world.code+"    GARAGE", 284, 125);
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
