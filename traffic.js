import { links } from "./network.js";
import { laneSign, region, world } from "./world.js";
import * as T from "three";
import { lower, greenhouse, liners, merge, wheel, box } from "./bodywork.js";
import { block, east, north, south, snap } from "./navigation.js";

export function signal(time, vertical) {
  const phase = (time + (vertical ? 0 : 8)) % 16;
  return phase < 5.5 ? "green" : phase < 6.7 ? "amber" : "red";
}

export function fleet() {
  const cars = [];
  for (const vertical of [true, false]) {
    const lo = vertical ? north : 0,
      hi = vertical ? south : east;
    for (
      let axis = vertical ? 0 : north;
      axis <= (vertical ? east : south);
      axis += block
    ) {
      for (const dir of [-1, 1]) {
        const lane = axis + (vertical ? -dir : dir) * laneSign * 5.2;
        const stride = vertical ? 145 : 179;
        for (let i = 0; i < Math.floor((hi - lo) / stride); i++) {
          const s =
            lo + i * stride + ((((axis * 13 + 19 * dir) % 83) + 83) % 83) + 20;
          const id = cars.length;
          cars.push({
            id,
            vertical,
            dir,
            lane,
            s,
            lo,
            hi,
            speed: 8,
            police:
              id % 13 === 3 ||
              (axis === 120 && vertical && dir === 1 && i === 16),
            yaw: vertical ? (dir === 1 ? Math.PI : 0) : (-dir * Math.PI) / 2,
          });
        }
      }
    }
  }
  for (const edge of links) for (const dir of edge.dir?[edge.dir]:[-1,1]) {
    for (let x=edge.start+80; x<edge.end-80; x+=185) {
      const id=cars.length, lane=dir*laneSign*(edge.dir?0:edge.lanes[id%2?2:0]);
      cars.push({id,edge,dir,lane,s:x,speed:edge.dir?19:27,police:id%19===0});
    }
  }
  return cars;
}

export function advanceTraffic(cars, dt, time, player, walker) {
  let patrol = false;
  const lanes = new Map();
  for (const c of cars) {
    const key = c.vertical ? c.lane : c.lane + 5000;
    if (!lanes.has(key)) lanes.set(key, []);
    lanes.get(key).push(c);
  }
  for (const c of cars) {
    const { vertical, dir, lane, s } = c;
    if (c.edge) {
      const {edge}=c;
      c.x=s; c.z=edge.at(s)+lane;
      c.yaw=Math.atan2(-dir,edge.at(s)-edge.at(s+dir));
      let gap=100;
      for (const p of [player,walker]) if (p && (p.x-s)*dir>0 && Math.abs(p.z-edge.at(p.x)-lane)<2.3)
        gap=Math.min(gap,(p.x-s)*dir-6);
      for(const other of lanes.get(lane+5000)){
        if(other.edge!==edge || other.dir!==dir)continue;
        const ahead=(other.s-s)*dir;
        if(ahead>0)gap=Math.min(gap,ahead-6);
      }
      const cruise=edge.dir?19:s>4080||s<860?13:27;
      c.speed=Math.min(cruise,c.speed+dt*3,Math.sqrt(10*Math.max(0,gap)));
      c.s+=dir*Math.min(Math.max(0,gap),c.speed*dt);
      if(c.s>edge.end-40)c.s=edge.start+40;
      if(c.s<edge.start+40)c.s=edge.end-40;
      if(c.police && Math.hypot(c.x-player.x,c.z-player.z)<58) patrol=true;
      continue;
    }
    c.x = vertical ? lane : s;
    c.z = vertical ? s : lane;
    // Opposing lanes share a green phase with a short all-red interval.
    const until = (snap(s) - s) * dir;
    const red = signal(time, vertical) === "red";
    let gap = red && until > 10 && until < 55 ? until - 11.5 : 99;
    for (const p of [player, walker]) {
      if (!p) continue;
      const ahead = ((vertical ? p.z : p.x) - s) * dir;
      if (ahead > 0 && Math.abs((vertical ? p.x : p.z) - lane) < 2.2)
        gap = Math.min(gap, ahead - (p === walker ? 3.2 : 5.1));
    }
    for (const other of lanes.get(vertical ? lane : lane + 5000)) {
      if (other === c || c.vertical !== other.vertical || other.lane !== lane)
        continue;
      const ahead = (other.s - s) * dir;
      if (ahead > 0) gap = Math.min(gap, ahead - 5.8);
    }
    const target = Math.min(9 + (c.id % 5), Math.sqrt(8 * Math.max(0, gap)));
    c.speed = Math.max(c.speed - 7 * dt, Math.min(target, c.speed + 3.3 * dt));
    c.s += dir * Math.min(Math.max(0, gap), c.speed * dt);
    if (c.s > c.hi + 4) c.s = c.lo - 4;
    if (c.s < c.lo - 4) c.s = c.hi + 4;
    if (c.police && Math.hypot(c.x - player.x, c.z - player.z) < 58)
      patrol = true;
  }
  return patrol;
}

const sedan = {
  floor: 0.2, hub: 0.33, radius: 0.385, arches: [-1.36, 1.34],
  w: 0.92, front: -2.24, back: 2.26, nose: 0.62, tail: 0.78, mirror: 0.98,
  rows: [
    [-2.28, 0.72, 0.56, 0.6], [-2.18, 0.86, 0.66, 0.7], [-1.7, 0.91, 0.79, 0.81],
    [-1.0, 0.92, 0.88, 0.91], [0, 0.925, 0.92, 0.95], [1.2, 0.92, 0.95, 0.97],
    [1.9, 0.9, 0.94, 0.96], [2.2, 0.85, 0.87, 0.89], [2.28, 0.76, 0.8, 0.8],
  ],
  cabin: [
    [-1.12, 0.88, 0.885, 0.76, 0.66], [-0.6, 0.9, 1.22, 0.83, 0.64], [-0.2, 0.91, 1.41, 0.84, 0.62],
    [0.35, 0.92, 1.45, 0.84, 0.61], [0.95, 0.93, 1.38, 0.83, 0.6], [1.75, 0.95, 0.97, 0.74, 0.6],
  ],
  roof: [-0.2, 1.0], pillars: [[0.36, 0.45], [1.0, 1.14]],
};
const shapes = {
  sedan,
  police: sedan,
  hatch: {
    ...sedan, arches: [-1.22, 1.22], front: -1.96, back: 1.93, nose: 0.66, tail: 0.9, w: 0.9, mirror: 1.02,
    rows: [
      [-2.0, 0.72, 0.6, 0.64], [-1.9, 0.84, 0.7, 0.74], [-1.4, 0.89, 0.83, 0.86], [-0.8, 0.9, 0.92, 0.95],
      [0.4, 0.905, 0.96, 0.99], [1.4, 0.9, 0.99, 1.0], [1.85, 0.86, 0.96, 0.97], [1.95, 0.8, 0.9, 0.9],
    ],
    cabin: [
      [-1.0, 0.92, 0.925, 0.75, 0.66], [-0.5, 0.94, 1.27, 0.82, 0.64], [-0.1, 0.95, 1.47, 0.83, 0.63],
      [0.5, 0.96, 1.52, 0.83, 0.62], [1.4, 0.98, 1.44, 0.82, 0.62], [1.86, 0.98, 1.02, 0.79, 0.66],
    ],
    roof: [-0.1, 1.45], pillars: [[0.3, 0.39], [1.2, 1.45]],
  },
  suv: {
    ...sedan, floor: 0.27, w: 0.96, nose: 0.82, tail: 1.02, mirror: 1.2, front: -2.26, back: 2.23,
    rows: [
      [-2.3, 0.78, 0.76, 0.82], [-2.2, 0.9, 0.88, 0.94], [-1.7, 0.95, 1.0, 1.03], [-1.0, 0.96, 1.06, 1.09],
      [0.4, 0.965, 1.09, 1.12], [1.7, 0.96, 1.11, 1.13], [2.15, 0.92, 1.08, 1.1], [2.25, 0.86, 1.0, 1.0],
    ],
    cabin: [
      [-1.14, 1.06, 1.065, 0.82, 0.72], [-0.7, 1.08, 1.43, 0.88, 0.71], [-0.35, 1.09, 1.68, 0.89, 0.7],
      [0.5, 1.1, 1.75, 0.89, 0.7], [1.75, 1.11, 1.67, 0.88, 0.69], [2.14, 1.11, 1.16, 0.85, 0.72],
    ],
    roof: [-0.32, 1.8], pillars: [[0.22, 0.32], [1.16, 1.28], [1.6, 1.8]],
  },
  van: {
    ...sedan, floor: 0.25, w: 0.97, nose: 0.8, tail: 0.95, mirror: 1.25, front: -2.3, back: 2.36,
    rows: [
      [-2.34, 0.82, 0.8, 0.86], [-2.24, 0.93, 0.96, 1.02], [-1.8, 0.96, 1.1, 1.15], [-0.9, 0.97, 1.17, 1.2],
      [1, 0.975, 1.2, 1.22], [2.3, 0.96, 1.2, 1.22], [2.38, 0.92, 1.15, 1.17],
    ],
    cabin: [
      [-1.85, 1.1, 1.11, 0.85, 0.78], [-1.3, 1.15, 1.62, 0.9, 0.78], [-0.95, 1.17, 1.92, 0.92, 0.78],
      [0, 1.19, 2.02, 0.93, 0.78], [2, 1.2, 1.98, 0.93, 0.78], [2.34, 1.2, 1.8, 0.91, 0.76],
    ],
    roof: [-0.95, 2.2], pillars: [[-0.5, -0.38], [0.5, 2.24]],
  },
};

export function traffic(scene) {
  const cars = fleet(),
    dummy = new T.Object3D(),
    tone = new T.Color();
  const colors = [
    0xe4e6e6, 0x1d2733, 0x8f1f1a, 0x24463c, 0xb9ab92, 0x24477f, 0x5a5f66,
    0x101215, 0xc9ccd0, 0x6d1830,
  ];
  // Every model shares four materials, so a busy street stays at a couple of
  // dozen draws however many cars are on it.
  const paint = new T.MeshPhysicalMaterial({
    metalness: 0.25,
    roughness: 0.34,
    clearcoat: 0.9,
    clearcoatRoughness: 0.08,
    side: T.DoubleSide,
  });
  const livery = paint.clone();
  livery.vertexColors = true;
  const glass = new T.MeshStandardMaterial({
    color: 0x0a0f14,
    metalness: 0.55,
    roughness: 0.07,
    side: T.DoubleSide,
  });
  const trim = new T.MeshStandardMaterial({ color: 0x0d0f12, roughness: 0.7 });
  const alloy = new T.MeshStandardMaterial({
    color: 0xb9bec4,
    metalness: 0.85,
    roughness: 0.3,
  });
  function instanced(geometry, material, capacity) {
    const mesh = new T.InstancedMesh(geometry, material, capacity);
    mesh.frustumCulled = false;
    mesh.castShadow = material === paint || material === livery || material === glass;
    mesh.receiveShadow = true;
    mesh.instanceMatrix.setUsage(T.DynamicDrawUsage);
    mesh.count = 0;
    scene.add(mesh);
    return mesh;
  }
  const glow = new T.MeshBasicMaterial();
  const models = Object.fromEntries(
    Object.entries(shapes).map(([name, spec]) => {
      const cabin = greenhouse(spec);
      const { w, front, back, nose, tail } = spec;
      const body = merge([lower(spec), cabin.panels]);
      if (name === "police") {
        // Black body with white doors and roof.
        const p = body.attributes.position,
          tint = new Float32Array(p.count * 3);
        for (let i = 0; i < p.count; i++) {
          const white = (Math.abs(p.getZ(i) - 0.15) < 1.02 && p.getY(i) > 0.3) || p.getY(i) > 1.2;
          tint.fill(region!=="us" || white ? 0.92 : 0.015, i * 3, i * 3 + 3);
        }
        body.setAttribute("color", new T.BufferAttribute(tint, 3));
      }
      const dark = merge([
        ...liners(spec, w - 0.26),
        box(w * 0.92, 0.11, 0.05, 0, nose - 0.13, front - 0.025),
        box(w * 1.3, 0.1, 0.07, 0, 0.3, front - 0.015),
        box(w * 1.5, 0.12, 0.08, 0, 0.32, back + 0.0),
        ...[-1, 1].flatMap((s) => [
          box(0.04, 0.09, 1.9, s * (w - 0.035), 0.25, (spec.arches[0] + spec.arches[1]) / 2),
          box(0.2, 0.12, 0.09, s * (w + 0.06), spec.mirror, spec.cabin[0][0] + 0.52),
        ]),
        ...(name === "police" ? [box(1.2, 0.05, 0.3, 0, 1.475, 0.1), box(0.74, 0.04, 0.05, 0, 0.62, front - 0.1), box(0.74, 0.04, 0.05, 0, 0.4, front - 0.1), box(0.05, 0.36, 0.05, -0.3, 0.49, front - 0.09), box(0.05, 0.36, 0.05, 0.3, 0.49, front - 0.09)] : []),
      ]);
      return [
        name,
        {
          spec,
          body: instanced(body, name === "police" ? livery : paint, 90),
          glass: instanced(cabin.glass, glass, 90),
          dark: instanced(dark, trim, 90),
        },
      ];
    }),
  );
  const parts = wheel(0.33, 0.22, 7);
  const tires = instanced(merge([parts.tire, parts.disc]), trim, 500),
    hubs = instanced(parts.rim, alloy, 500),
    bulbs = instanced(new T.BoxGeometry(), glow, 1800);
  const fleetMeshes = [
    tires,
    hubs,
    bulbs,
    ...Object.values(models).flatMap((m) => [m.body, m.glass, m.dark]),
  ];
  const kind = (c) =>
    c.police ? "police" : ["suv", "sedan", "hatch", "sedan", "van", "hatch", "suv"][c.id % 7];
  const root = new T.Matrix4();
  function stamp(mesh, color) {
    if (mesh.count >= mesh.instanceMatrix.count) return;
    mesh.setMatrixAt(mesh.count, root);
    if (color !== undefined) mesh.setColorAt(mesh.count, tone.setHex(color));
    mesh.count++;
  }
  function put(mesh, c, color, x, y, z, w, h, d, intensity = 1, spin = 0) {
    if (mesh.count >= mesh.instanceMatrix.count) return;
    const co = Math.cos(c.yaw),
      si = Math.sin(c.yaw);
    dummy.position.set(c.x + co * x + si * z, y, c.z + co * z - si * x);
    dummy.rotation.set(spin, c.yaw, 0, "YXZ");
    dummy.scale.set(w, h, d);
    dummy.updateMatrix();
    mesh.setMatrixAt(mesh.count, dummy.matrix);
    mesh.setColorAt(
      mesh.count++,
      tone.setHex(color).multiplyScalar(intensity),
    );
  }
  const poles = new T.InstancedMesh(
    new T.BoxGeometry(),
    new T.MeshStandardMaterial({ color: 0x344150 }),
    200,
  );
  const lenses = new T.InstancedMesh(
    new T.SphereGeometry(1, 8, 6),
    new T.MeshBasicMaterial(),
    200,
  );
  for (const mesh of [poles, lenses]) {
    mesh.frustumCulled = false;
    scene.add(mesh);
  }
  function lights(pos, time) {
    poles.count = lenses.count = 0;
    for (let x = 0; x <= east; x += block)
      for (let z = north; z <= south; z += block) {
        if (Math.hypot(x - pos.x, z - pos.z) > 180) continue;
        for (let j = 0; j < 4; j++) {
          const origin = { x, z, yaw: (j * Math.PI) / 2 };
          put(poles, origin, 0xffffff, laneSign * 9.42, 2.86, -9.42, 0.14, 5.72, 0.14);
          put(poles, origin, 0xffffff, laneSign * 6.6, 5.66, -9.42, 5.7, 0.12, 0.12);
          put(poles, origin, 0x9a9a9a, laneSign * 4.05, 5.14, -9.42, 0.55, 1.44, 0.32);
          const phase = signal(time, j % 2 === 0);
          for (const [i, light] of ["red", "amber", "green"].entries())
            put(
              lenses,
              origin,
              [0xff3122, 0xffaf1a, 0x24ee98][i],
              laneSign * 4.05,
              5.57 - 0.43 * i,
              -9.24,
              0.164,
              0.164,
              0.072,
              phase === light ? 3 : 0.035,
            );
        }
      }
    for (const mesh of [poles, lenses]) {
      mesh.instanceMatrix.needsUpdate = true;
      if (mesh.instanceColor) mesh.instanceColor.needsUpdate = true;
    }
  }
  let visible = [];
  return {
    cars,
    update(dt, time, car, walker, day, units = []) {
      const near = advanceTraffic(cars, dt, time, car, walker);
      lights(walker ?? car, time);
      visible = cars.filter(
        (c) =>
          Math.hypot(c.x - (walker ?? car).x, c.z - (walker ?? car).z) < 205,
      );
      visible.push(...units);
      for (const mesh of fleetMeshes) mesh.count = 0;
      for (const c of visible) {
        const name = kind(c),
          model = models[name],
          { w, front, nose, tail, arches, rows } = model.spec,
          back = rows.at(-1)[0];
        dummy.position.set(c.x, 0, c.z);
        // Weight shifts forward under braking.
        c.pitch = (c.pitch ?? 0) + (Math.max(-0.02, Math.min(0.02, ((c.before ?? c.speed) - c.speed) * 0.12)) - (c.pitch ?? 0)) * 0.12;
        c.before = c.speed;
        dummy.rotation.set(-c.pitch, c.yaw, 0, "YXZ");
        dummy.scale.setScalar(1);
        dummy.updateMatrix();
        root.copy(dummy.matrix);
        stamp(model.body, c.police ? 0xffffff : region==="us"&&c.id%4===0?0xffb71b: region==="pk"&&c.id%4===0?0xe8e7d8: colors[(c.id * 7) % colors.length]);
        stamp(model.glass);
        stamp(model.dark);
        c.spin = ((c.spin ?? 0) - (c.speed * dt) / 0.33) % (Math.PI * 2);
        const stopping = c.speed < 3 || c.pitch > 0.004;
        for (const side of [-1, 1]) {
          for (const z of arches) {
            put(tires, c, 0xffffff, side * (w - 0.13), 0.33, z, 1, 1, 1, 1, c.spin);
            put(hubs, c, 0xffffff, side * (w - 0.13), 0.33, z, 1, 1, 1, 1, c.spin);
          }
          put(bulbs, c, 0xff1018, side * (w - 0.25), tail - 0.02, back + 0.005, 0.36, 0.095, 0.07, stopping ? 5 : 1.3);
          put(bulbs, c, 0xfff1d4, side * (w - 0.31), nose - 0.04, front + 0.03, 0.34, 0.075, 0.1, 1.1 + 5 * (1 - day));
          if (c.police) {
            if(region!=="us")for(let k=0;k<6;k++)for(let row=0;row<2;row++)
              put(bulbs,c,(k+row)%2?world.police:0x1543a3,side*.925,.53+row*.19,(k-2.5)*.49,.028,.185,.485,.85);
            const on = Math.sin(time * 17 + (side > 0 ? 0 : Math.PI)) > 0,
              strobe = Math.sin(time * 41) > -0.3;
            put(bulbs, c, side === 1 && region!=="uk" ? 0xff0c20 : 0x1050ff, 0.32 * side, 1.535, 0.1, 0.52, 0.1, 0.24, c.active ? (on && strobe ? 16 : 0.3) : 0.5);
            if (c.active)
              put(bulbs, c, side === 1 && region!=="uk" ? 0xff0c20 : 0x1050ff, 0.3 * side, 0.55, front - 0.11, 0.16, 0.06, 0.03, on ? 12 : 0.2);
          }
        }
        if (!c.police) put(bulbs, c, 0xdfe6df, 0, 0.56, back + 0.02, 0.46, 0.11, 0.02, 0.35 + 0.35 * day);
      }
      for (const mesh of fleetMeshes) {
        mesh.instanceMatrix.needsUpdate = true;
        if (mesh.instanceColor) mesh.instanceColor.needsUpdate = true;
      }
      return near;
    },
    blocked(x, z) {
      return visible.some(
        (c) =>
          Math.abs(c.x - x) < (c.vertical ? 1.75 : 2.88) &&
          Math.abs(c.z - z) < (c.vertical ? 2.88 : 1.75),
      );
    },
  };
}
