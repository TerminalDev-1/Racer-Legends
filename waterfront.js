import * as T from "three";
import { merge } from "./bodywork.js";
import { BED, EAST, NORTH, RUN, SLIP, SOUTH, SPAN, WATER, WEST, bridges, slipHeight, slips, wick } from "./river.js";
import { places } from "./navigation.js";
import { region } from "./world.js";

const cube = (w, h, l, x, y, z) => new T.BoxGeometry(w, h, l).translate(x, y, z);
const near = (list, z, reach) => list.some((v) => Math.abs(v - z) < reach);

// Both banks of the river: promenade, quay walls, railings that give way,
// ramps into the water, landings, moored boats and the bridges.
export function waterfront(scene, { group, random, street, board, stone, round }) {
  const panels = [];
  const iron = new T.MeshStandardMaterial({ color: 0x2c3a3c, metalness: 0.5, roughness: 0.5 }),
    ashlar = new T.MeshStandardMaterial({ color: 0xcfc6b2, roughness: 0.9 });
  const rail = merge([
    ...[-1.95, -1.15, -0.35, 0.45, 1.25].map((z) => cube(0.05, 0.86, 0.05, 0, 0.68, z)),
    cube(0.11, 1.28, 0.11, 0, 0.64, -1.95),
    cube(0.17, 0.09, 0.17, 0, 1.3, -1.95),
    cube(0.075, 0.07, 4, 0, 1.14, 0),
    cube(0.06, 0.06, 4, 0, 0.24, 0),
  ]);
  const baluster = new T.CylinderGeometry(0.085, 0.12, 0.6, 7);
  const parapet = merge([
    cube(0.42, 0.22, 4, 0, 0.2, 0),
    cube(0.5, 0.16, 4, 0, 1, 0),
    cube(0.46, 1.16, 0.5, 0, 0.6, -1.85),
    ...[-1.2, -0.7, -0.2, 0.3, 0.8, 1.3].map((z) => baluster.clone().translate(0, 0.6, z)),
  ].map((g) => (g.index ? g.toNonIndexed() : g)));
  const dummy = new T.Object3D();
  // A row of 4 m panels from a to b, along x or along z.
  function fence(root, geometry, material, origin, list) {
    const mesh = new T.InstancedMesh(geometry, material, list.length);
    list.forEach(({ x, z, turn }, i) => {
      dummy.position.set(x - origin.x, 0, z - origin.z);
      dummy.rotation.y = turn;
      dummy.scale.setScalar(1);
      dummy.updateMatrix();
      mesh.setMatrixAt(i, dummy.matrix);
      panels.push({ x, z, turn, mesh, i, matrix: dummy.matrix.clone(), stone: material === ashlar, broken: false });
    });
    mesh.castShadow = mesh.receiveShadow = true;
    mesh.userData.detail = true;
    root.add(mesh);
  }
  const crossings = bridges.map((b) => b.z);
  const ramp = new T.ExtrudeGeometry(
    new T.Shape([
      [0, 0.02],
      [RUN, slipHeight(RUN)],
      [RUN, BED],
      [0, BED],
    ].map(([x, y]) => new T.Vector2(x, y))),
    { depth: SLIP * 2, bevelEnabled: false },
  ).translate(0, 0, -SLIP);
  const concrete = new T.MeshStandardMaterial({ color: 0x8d8a80, roughness: 0.95 });
  concrete.onBeforeCompile = (s) => {
    s.vertexShader = "varying vec3 at;\n" + s.vertexShader.replace("#include <begin_vertex>", "#include <begin_vertex>\n at=(modelMatrix*vec4(position,1.)).xyz;");
    s.fragmentShader =
      "varying vec3 at;\n" +
      s.fragmentShader.replace(
        "#include <color_fragment>",
        `#include <color_fragment>
 float groove=smoothstep(.36,.5,abs(fract(at.x*1.6)-.5))*step(-40.,at.x-cameraPosition.x);
 diffuseColor.rgb*=1.-.22*groove;
 // Weed and wet stone below the tide line.
 diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.045,.062,.03),smoothstep(${(WATER + 1.0).toFixed(2)},${(WATER + 0.2).toFixed(2)},at.y));`,
      );
  };

  function bank(x0, s, from, to) {
    const rampsHere = slips.filter((p) => p.out === s).map((p) => p.z);
    for (let z = from + 60; z < to; z += 120) {
      const coast = group(x0, z),
        under = group(x0, z);
      under.root.userData.noReflection = true;
      const u = (n) => s * n;
      // Landings and moored boats on either side of the marina.
      const pier = s < 0 && z === places["North Pier"].z + 60;
      if (s < 0 && (Math.abs(z - places.Marina.z) === 60 || pier)) {
        const length = pier ? 92 : 46,
          end = -15 - length;
        coast.box(0x816552, -15 - length / 2, -0.18, -39, length, 0.34, 5);
        for (let i = -17; i > end; i -= 5)
          for (const side of [-1, 1]) {
            coast.box(0x584739, i, WATER / 2 - 1, -39 + side * 2.23, 0.3, -WATER + 2, 0.3);
            coast.box(0xf1ead3, i, 1, -39 + side * 2.23, 0.29, 0.13, 0.29);
          }
        if (pier) {
          coast.box(0xb1b9bc, end, 1.5, -39, 7, 3.2, 6);
          coast.box(0x426273, end, 3.25, -39, 8, 0.45, 7);
          coast.box(0x26495c, end + 3.55, 1.7, -39, 0.2, 1.2, 5.8);
        } else
          for (let i = -24; i > end; i -= 10)
            for (const side of [-1, 1]) {
              const v = -39 + side * 10,
                y = WATER + 0.42;
              coast.box([0x1c3043, 0x5b1f22, 0x24443a][Math.abs(i + side) % 3], i, y - 0.25, v, 3, 0.9, 10);
              coast.box(0xe3e5e4, i, y + 0.3, v, 3.3, 0.3, 11);
              coast.box(0xb98d5c, i, y + 0.47, v, 2.9, 0.06, 10.4);
              coast.box(0xd4d9d6, i, y + 0.85, v, 2.2, 0.75, 4.1);
              coast.box(0x243d4a, i, y + 0.95, v, 2.26, 0.28, 3.5);
              coast.box(0xa9b6b7, i, y + 5.9, v, 0.1, 11, 0.1);
              coast.box(0xe5ded5, i, y + 2.3, v + 1.9, 0.22, 0.24, 4);
            }
      }
      // The promenade, cut open where a bridge comes in.
      const cuts = crossings.filter((b) => Math.abs(b - z) <= 72).map((b) => b - z);
      const lo = cuts.includes(-60) ? -50.7 : -60,
        hi = cuts.includes(60) ? 50.7 : 60;
      coast.box(0xa5998a, u(12), 0.025, (lo + hi) / 2, 6, 0.14, hi - lo);
      coast.box(0xd9d1c0, u(9.15), 0.03, (lo + hi) / 2, 0.3, 0.15, hi - lo);
      // Wall, capping stones and a dark tide mark.
      const gap = rampsHere.find((r) => Math.abs(r - z) < 60),
        stretches = gap === undefined ? [[-60, 60]] : [[-60, gap - z - SLIP], [gap - z + SLIP, 60]];
      for (const [a, b] of stretches) {
        under.box(0x8f8775, u(15.1), BED / 2 - 0.1, (a + b) / 2, 0.8, -BED, b - a);
        coast.box(0xc9c0ac, u(15), -0.02, (a + b) / 2, 1.15, 0.26, b - a);
        under.box(0x3a4030, u(15.53), WATER - 1.2, (a + b) / 2, 0.08, 3.6, b - a);
      }
      const posts = [];
      for (let j = -58; j < 60; j += 4) {
        const at = z + j;
        if (near(crossings, at, 12.6) || near(rampsHere, at, SLIP + 2)) continue;
        posts.push({ x: x0 + u(14.6), z: at, turn: 0 });
      }
      fence(coast.root, rail, iron, { x: x0, z }, posts);
      for (let j = -40; j <= 40; j += 40) {
        coast.lamp(u(9.6), j, -s);
        for (const k of [j + 8, j - 12]) if (!near(crossings, z + k, 19)) (region === "in" ? coast.palmTree : coast.tree)(u(13), k);
        // Life rings, red and white, where everybody can reach them.
        if (j === 0 && !near(rampsHere, z + j, 9)) {
          coast.box(0xd8341f, u(14.35), 0.86, j + 4, 0.09, 0.62, 0.62);
          coast.box(0xf4efe4, u(14.31), 0.86, j + 4, 0.1, 0.3, 0.3);
        }
      }
      // Ladders down to the water.
      for (const k of [-30, 34]) {
        for (const side of [-0.2, 0.2]) coast.box(0x9aa3a5, u(15.62), WATER / 2, k + side, 0.05, -WATER + 0.6, 0.05);
        for (let y = -0.3; y > WATER; y -= 0.33) coast.box(0x9aa3a5, u(15.62), y, k, 0.04, 0.04, 0.4);
      }
      if (gap !== undefined) {
        const slope = new T.Mesh(ramp, concrete);
        slope.position.set(u(14.6), 0, gap - z);
        if (s < 0) slope.rotation.y = Math.PI;
        slope.receiveShadow = true;
        slope.userData.detail = false;
        under.root.add(slope);
        for (const side of [-1, 1]) {
          coast.box(0xf2c230, u(14.5), 0.62, gap - z + side * (SLIP + 0.25), 0.24, 1.24, 0.24);
          coast.box(0x23272b, u(14.5), 0.78, gap - z + side * (SLIP + 0.25), 0.25, 0.2, 0.25);
        }
        board(scene, "SLIPWAY   ↓", x0 + u(14.2), 2.5, gap + (SLIP + 1.7) * -1, 3.2, 0.74, (-s * Math.PI) / 2, "#0e4c86");
        coast.box(0x3f4a50, u(14.35), 1.1, gap - z - SLIP - 1.7, 0.1, 2.2, 0.1);
      }
      coast.finish();
      under.finish();
    }
  }
  bank(0, -1, NORTH - 8, SOUTH + 8);
  if (wick) bank(-240, 1, wick.north, wick.south);

  for (const { z, name } of bridges) {
    const east = -9,
      west = -231,
      long = east - west,
      mid = (east + west) / 2;
    const deck = group(mid, z, name);
    // Flat arches between the piers, cut out of one block of stone.
    const shape = new T.Shape();
    shape.moveTo(EAST - 0.2 - mid, BED);
    shape.lineTo(EAST - 0.2 - mid, -0.02);
    shape.lineTo(WEST + 0.2 - mid, -0.02);
    shape.lineTo(WEST + 0.2 - mid, BED);
    for (let a = WEST + 1.5; a < EAST - 2; ) {
      const b = Math.min(EAST - 1.5, a + (a < WEST + 2 ? EAST - SPAN * 4 - 1.6 - WEST - 1.5 : SPAN - 3.2));
      const l = a - mid,
        r = b - mid,
        spring = -1.62,
        crown = -0.42;
      shape.lineTo(l, BED);
      shape.lineTo(l, spring);
      for (let k = 1; k < 12; k++) {
        const t = k / 12;
        shape.lineTo(l + (r - l) * t, spring + (crown - spring) * Math.sin(Math.PI * t) ** 0.8);
      }
      shape.lineTo(r, spring);
      shape.lineTo(r, BED);
      a = b + 3.2;
    }
    const body = new T.Mesh(new T.ExtrudeGeometry(shape, { depth: 21.6, bevelEnabled: false }).translate(0, 0, -10.8), ashlar);
    body.castShadow = body.receiveShadow = true;
    deck.root.add(body);
    for (const side of [-1, 1]) {
      deck.box(0xa5998a, 0, 0.025, side * 9.9, long, 0.14, 1.9);
      deck.box(0xd9d1c0, 0, 0.03, side * 9.02, long, 0.15, 0.28);
      deck.box(0xbab09a, 0, -0.12, side * 11.02, EAST - WEST, 0.34, 0.5);
      for (let x = EAST - SPAN; x > WEST + 10; x -= SPAN) {
        // Cutwaters, and a pair of lamps on top of each pier.
        deck.box(0xb9af9b, x - mid, BED / 2 - 0.5, side * 11.3, 2.6, -BED - 1, 2.6, stone, round);
        deck.box(0x354049, x - mid, 2.3, side * 10.55, 0.16, 4.5, 0.16);
        deck.box(0xfff0cb, x - mid, 4.75, side * 10.55, 0.42, 0.55, 0.42, deck.bulb);
        deck.box(0x2b3439, x - mid, 5.08, side * 10.55, 0.52, 0.1, 0.52);
      }
      const row = [];
      for (let x = EAST - 2.2; x > WEST + 2; x -= 4) row.push({ x, z: z + side * 10.95, turn: Math.PI / 2 });
      fence(deck.root, parapet, ashlar, { x: mid, z }, row);
    }
    board(scene, name.toUpperCase(), -2, 4.4, z + 12.6, 5.4, 0.9, -Math.PI / 2, "#123e2d");
    board(scene, name.toUpperCase(), -238, 4.4, z - 12.6, 5.4, 0.9, Math.PI / 2, "#123e2d");
    for (const [x, side] of [[0, 1], [-240, -1]]) deck.box(0x3f4a50, x + (x ? 2.1 : -2.1) - mid, 2.2, side * 12.6, 0.12, 4.4, 0.12);
    deck.finish();
    // Its roadway shares the wet tarmac of every other street.
    const g = new T.PlaneGeometry(long + 2, 18);
    const uv = g.attributes.uv,
      { width, height } = street.geometry.parameters;
    for (let i = 0; i < uv.count; i++) uv.setXY(i, (uv.getX(i) * (long + 2)) / width, (uv.getY(i) * 18) / height);
    const surface = new T.Mesh(g, street.material);
    surface.position.set(mid - street.position.x, street.position.z - z, 0);
    surface.receiveShadow = true;
    street.add(surface);
  }
  // Weirs close off both ends, with a line of buoys in front of them.
  for (const [z, way] of [[NORTH, -1], [SOUTH, 1]]) {
    const width = Math.min(EAST - WEST, 420),
      weir = group(EAST - width / 2, z);
    weir.box(0x7d7a70, 0, WATER - 0.9, way * 6, width, 3, 2.4);
    for (let x = -width / 2 + 12; x < width / 2; x += 24) {
      weir.box(0x8d897d, x, WATER / 2 - 2, way * 6, 1.6, 5.4, 4.6);
      weir.box(0x3f5a4b, x + 12, WATER - 0.1, way * 5.2, 20, 1.9, 0.3);
    }
    weir.box(0x51605c, 0, 0.1, way * 6, width, 0.14, 1.4);
    for (let x = -width / 2 + 3; x < width / 2; x += 6) weir.box(0xff6a14, x, WATER + 0.12, way * -1.5, 0.75, 0.75, 0.75, stone, new T.SphereGeometry(0.5, 12, 8));
    weir.finish();
  }
  // Land on the far side that is not part of town.
  if (region !== "in") {
    const from = -2400,
      to = SOUTH + 8;
    for (let z = from + 60; z < to; z += 120) {
      if (wick && z > wick.north && z < wick.south) continue;
      const bank = group(WEST - 13, z);
      bank.box(0x5d6f38, -72, -6.02, 0, 170, 12, 120);
      bank.box(0x8f8775, 13.2, -5.6, 0, 0.8, 11.2, 120);
      for (let j = -55; j < 60; j += 12) bank.tree(-1 + random() * 7, j);
      for (let j = -40; j < 60; j += 40) bank.house(-39, j, 12 + random() * 15);
      bank.finish();
    }
  }
  if (wick) {
    const meadow = new T.Mesh(new T.PlaneGeometry(1500, 5200).rotateX(-Math.PI / 2), new T.MeshStandardMaterial({ color: 0x46572a, roughness: 1 }));
    meadow.position.set(WEST - 0.8 - 750, -0.07, -700);
    meadow.receiveShadow = true;
    scene.add(meadow);
    for (let z = wick.north - 60; z <= wick.south + 60; z += 120) {
      const edge = group(wick.west - 60, z);
      for (let k = 0; k < 13; k++) edge.tree(-20 - random() * 90, -60 + random() * 120, -0.07);
      for (let k = 0; k < 10; k++) edge.bush(30 + random() * 8, -60 + k * 12, 2 + random(), -0.07);
      edge.finish();
    }
  }

  const gone = new T.Matrix4().makeScale(0, 0, 0);
  return {
    panels,
    // Takes the panels around a point out of the railing and says which.
    smash(hit, reach = 3.4) {
      const out = panels.filter((p) => !p.broken && Math.hypot(p.x - hit.x, p.z - hit.z) < reach);
      for (const p of out) {
        p.broken = true;
        p.mesh.setMatrixAt(p.i, gone);
        p.mesh.instanceMatrix.needsUpdate = true;
      }
      return out;
    },
    // The council comes round once nobody is looking.
    mend(from = null, far = 260) {
      for (const p of panels) {
        if (!p.broken || (from && Math.hypot(p.x - from.x, p.z - from.z) < far)) continue;
        p.broken = false;
        p.mesh.setMatrixAt(p.i, p.matrix);
        p.mesh.instanceMatrix.needsUpdate = true;
      }
    },
    broken: (z, x) => panels.some((p) => p.broken && Math.hypot(p.x - x, p.z - z) < 3),
  };
}
