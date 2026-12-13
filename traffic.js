import {sweep,pose,clearance,slide} from "./collisions.js";
import {dentable} from "./wreck.js";
import {polish} from "./mirrors.js";
import {interceptor,policePaint,fittings,rearDoor,cutDoor} from "./interceptor.js";
import {Dash, doorways, driverSide, shelterFromCar} from "./shelter.js";
import { links } from "./network.js";
import { laneSign, region } from "./world.js";
import * as T from "three";
import { lower, greenhouse, liners, merge, wheel, box } from "./bodywork.js";
import { grids, block, snap, road } from "./navigation.js";
import { bridgeAt, bridges, wick } from "./river.js";

const DOOR = [-0.74, 0.34]; // where the driver's door begins and ends
export const patrolRadius = 58;
export const patrolNearby = (cars,p) => cars.some(c=>c.police && Math.hypot(c.x-p.x,c.z-p.z)<patrolRadius);

export function signal(time, vertical) {
  const phase = (time + (vertical ? 0 : 8)) % 16;
  return phase < 5.5 ? "green" : phase < 6.7 ? "amber" : "red";
}

export function fleet() {
  const cars = [];
  for (const grid of grids) for (const vertical of [true, false]) {
    const {west,east,north,south} = grid;
    let lo = vertical ? north : west;
    const hi = vertical ? south : east;
    for (
      let axis = vertical ? west : north;
      axis <= (vertical ? east : south);
      axis += block
    ) {
      // Streets with a bridge run on across the river, as one road.
      const bridge = !vertical && bridges.some((b) => b.z === axis);
      if (bridge && grid === wick) continue;
      if (!vertical) lo = bridge && west === 0 ? wick.west : west;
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

// Knock a car out of its lane. It slides, stays where it stops with its
// hazards on, and steers back into the lane once the scene is cleared.
export function knock(c, motion, dent) {
  if (!c.motion && !(c.stalled > 0)) c.lawful = c.yaw;
  c.motion = { ...motion };
  c.stalled = 20;
  c.stray = null;
  if (dent && dent.power > (c.dent?.power ?? 0)) c.dent = dent;
}
const wayBack = 13; // metres it takes to steer back into the lane
function rejoin(c, dt) {
  const { stray } = c;
  if (!stray) return;
  stray.left -= (c.speed * dt) / wayBack;
  if (stray.left <= 0) {
    c.stray = null;
    c.yaw = c.lawful;
    return;
  }
  const t = stray.left * stray.left * (3 - 2 * stray.left);
  if (!c.edge) c.yaw = c.lawful;
  c.x += stray.x * t;
  c.z += stray.z * t;
  c.yaw += stray.yaw * t;
}
// ---- Leaving the car behind ---------------------------------------------------
// A tornado is coming: the driver pulls over, gets out, leaves the door open
// and runs. `c.left` holds where the driver is until they are back.
const abandon = (c) => {
  c.lawful ??= c.yaw;
  c.speed = 0;
  c.stalled = 1;
  c.left = { t: 0, open: 0, dash: null, calm: 0 };
};
function driverAway(c, dt, alarm, doors) {
  const { left } = c;
  left.t += dt;
  left.calm = alarm ? 0 : left.calm + dt;
  const wait = 0.5 + (c.id % 5) * 0.22;
  if (alarm) {
    left.open = Math.max(left.open, Math.min(1, (left.t - wait) / 0.45));
    if (left.t < wait + 0.5) return;
    left.dash ??= new Dash(shelterFromCar(doors, c), 4.7 + (c.id % 7) * 0.17);
    left.dash.flee(dt);
    left.homeward = false;
    return;
  }
  // All clear. They walk back to wherever the car is now and drive on.
  if (left.dash && !left.homeward) {
    if (left.calm < 2 + ((c.id * 5) % 9)) return;
    const share = left.dash.s / (left.dash.length || 1);
    left.dash = new Dash(shelterFromCar(doors, c), 1);
    left.dash.s = left.dash.length * share;
    left.homeward = true;
  }
  if (left.dash && !left.dash.home(dt, 2)) return;
  left.dash = null;
  left.open = Math.max(0, left.open - dt / 0.5);
  if (!left.open) {
    c.left = null;
    c.stalled = 0.01;
  }
}
const toKerb = 1.15; // metres they pull over to the side
// `van` is an ambulance with its siren on, and `people` are others in the road.
export function advanceTraffic(cars, dt, time, player, walker, alarm = false, doors = new Map(), van = null, people = []) {

  const lanes = new Map();
  for (const c of cars) {
    const key = c.vertical ? c.lane : c.lane + 5000;
    if (!lanes.has(key)) lanes.set(key, []);
    lanes.get(key).push(c);
  }
  const onFoot = [walker, ...people];
  for (const c of cars) {
    if(c.motion){
      const to=slide(c,c.motion,dt);
      if(road(to.x,to.z))Object.assign(c,to);
      else c.motion.still=true;
      c.s=c.edge||!c.vertical?c.x:c.z;
      c.speed=0;
      if(c.motion.still)c.motion=null;
      continue;
    }
    if(c.stalled>0){
      c.speed=0;
      // The driver of a wreck runs as well.
      if(alarm && !c.left && !c.police && !c.casualty && !c.empty)abandon(c);
      if(c.empty)continue;
      if(c.left){
        c.stalled=1;
        driverAway(c,dt,alarm,doors);
        continue;
      }
      c.stalled-=dt;
      if(c.stalled<=0 && c.lawful!==undefined){
        const turn=c.yaw-c.lawful;
        c.stray={left:1,yaw:Math.atan2(Math.sin(turn),Math.cos(turn)),
          x:c.edge||!c.vertical?0:c.x-c.lane, z:c.edge?c.z-c.edge.at(c.s)-c.lane:c.vertical?0:c.z-c.lane};
      }
      continue;
    }
    const { vertical, dir, lane, s } = c;
    if (c.edge) {
      const {edge}=c;
      c.x=s; c.z=edge.at(s)+lane;
      c.yaw=Math.atan2(-dir,edge.at(s)-edge.at(s+dir));
      rejoin(c,dt);
      let gap=100;
      for (const p of [player,...onFoot]) if (p && (p.x-s)*dir>0 && Math.abs(p.z-edge.at(p.x)-lane)<2.3)
        gap=Math.min(gap,(p.x-s)*dir-6);
      for(const other of lanes.get(lane+5000)){
        if(other.edge!==edge || other.dir!==dir)continue;
        const ahead=(other.s-s)*dir;
        if(ahead>0)gap=Math.min(gap,ahead-6);
      }
      const before=c.speed;
      const cruise=edge.dir?19:s>(edge.name?2260:4080)||s<860?13:27;
      c.speed=Math.min(cruise,c.speed+dt*3,Math.sqrt(10*Math.max(0,gap)));
      if(alarm && !c.police && s>edge.start+60 && s<edge.end-60)c.speed=Math.min(c.speed,Math.max(0,before-(7+c.id%3)*dt));
      c.s+=dir*Math.min(Math.max(0,gap),c.speed*dt);
      if(c.s>edge.end-40)c.s=edge.start+40;
      if(c.s<edge.start+40)c.s=edge.end-40;
      if(alarm && !c.police && c.speed<.05)abandon(c);

      continue;
    }
    c.x = vertical ? lane : s;
    c.z = vertical ? s : lane;
    rejoin(c,dt);
    // Nobody leaves a car in the middle of a junction: up to the line, or past it.
    const afloat = !vertical && bridgeAt(s, lane),
      junction = afloat ? (dir > 0 ? 0 : -240) : snap(s);
    const until = (junction - s) * dir,
      leaving = alarm && !c.police && (until > 10.5 || until < -13.5);
    if (leaving || c.pull) {
      c.pull = Math.max(0, Math.min(1, (c.pull ?? 0) + ((leaving ? 1 : -1) * c.speed * dt) / 9));
      const out = Math.sign(lane - snap(lane)) * toKerb,
        side = out * c.pull * c.pull * (3 - 2 * c.pull),
        drift = ((leaving ? 1 : -1) * out * 6 * c.pull * (1 - c.pull)) / 9;
      if (vertical) c.x += side;
      else c.z += side;
      c.yaw = vertical ? Math.atan2(-drift, -dir) : Math.atan2(-dir, -drift);
    }
    // Opposing lanes share a green phase with a short all-red interval.
    const street = snap(lane);
    // Once the player reaches the approach, hold new arrivals at the line.
    // Vehicles already in the junction retain priority and can clear it.
    const reserved = Math.abs((vertical?player.z:player.x)-junction)<16 &&
      Math.abs((vertical?player.x:player.z)-street)<16;
    // Everybody waits for an ambulance at the junction.
    const giveWay = van && Math.hypot(van.x - (vertical ? street : junction), van.z - (vertical ? junction : street)) < 42;
    const red = reserved || giveWay || signal(time, vertical) === "red";
    let gap = red && until > 10 && until < 55 ? until - 11.5 : 99;
    for (const p of [player, ...onFoot]) {
      if (!p) continue;
      const ahead = ((vertical ? p.z : p.x) - s) * dir;
      if (ahead > 0 && Math.abs((vertical ? p.x : p.z) - lane) < 2.2)
        gap = Math.min(gap, ahead - (p === player ? 5.1 : 3.2));
    }
    for (const other of lanes.get(vertical ? lane : lane + 5000)) {
      if (other === c || c.vertical !== other.vertical || other.lane !== lane)
        continue;
      const ahead = (other.s - s) * dir;
      if (ahead > 0) gap = Math.min(gap, ahead - 5.8);
    }
    const target = Math.min(9 + (c.id % 5), Math.sqrt(8 * Math.max(0, gap)));
    c.speed = Math.max(c.speed - 7 * dt, Math.min(leaving ? 0 : target, c.speed + 3.3 * dt));
    if (leaving && c.speed < 0.05) {
      c.lawful = vertical ? (dir === 1 ? Math.PI : 0) : (-dir * Math.PI) / 2;
      c.pull = 0;
      abandon(c);
      continue;
    }
    c.s += dir * Math.min(Math.max(0, gap), c.speed * dt);
    if (c.s > c.hi + 4) c.s = c.lo - 4;
    if (c.s < c.lo - 4) c.s = c.hi + 4;

  }
  return patrolNearby(cars,walker??player);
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
  police: interceptor,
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

export function traffic(scene, shops = []) {
  const cars = fleet(),
    shelters = doorways(shops),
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
  const livery=dentable(policePaint(paint),{instanced:true}), kit=fittings();
  dentable(paint,{instanced:true});
  const glass = new T.MeshStandardMaterial({
    color: 0x0a0f14,
    metalness: 0,
    roughness: 0.07,
    side: T.DoubleSide,
  });
  dentable(glass,{instanced:true,glass:true});
  for (const m of [paint, livery]) polish(m, { gain: 1.2, coat: 1.9 });
  polish(glass, { gain: 2.4 });
  const trim = new T.MeshStandardMaterial({ color: 0x0d0f12, roughness: 0.7 });
  const skirt=dentable(trim.clone(),{instanced:true});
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
    if ([paint, livery, glass, skirt].includes(material)) {
      const dents = new T.InstancedBufferAttribute(new Float32Array(capacity * 4), 4);
      dents.setUsage(T.DynamicDrawUsage);
      geometry.setAttribute("dent", dents);
    }
    scene.add(mesh);
    return mesh;
  }
  const glow = new T.MeshBasicMaterial();
  // The driver's door, cut out of the very bodywork it hangs on.
  function openDoor(spec, cabin) {
    const side = driverSide,
      cut = (geometry, low) => cutDoor(geometry, side, low, DOOR[0], DOOR[1]),
      shift = (g, x) => g.clone().translate(side * x, 0, 0),
      panel = cut(lower(spec), 0.31),
      sill = spec.cabin.reduce((low, row) => Math.min(low, row[1]), 9) - 0.01,
      pane = cut(cabin.glass, sill);
    // The inside of the door faces the other way.
    const lining = shift(panel, -0.035);
    const { position, normal } = lining.attributes;
    for (let i = 0; i < position.count; i += 3)
      for (const a of [position, normal]) {
        const [x, y, z] = [a.getX(i), a.getY(i), a.getZ(i)];
        a.setXYZ(i, a.getX(i + 1), a.getY(i + 1), a.getZ(i + 1));
        a.setXYZ(i + 1, x, y, z);
      }
    for (let i = 0; i < normal.count; i++) normal.setXYZ(i, -normal.getX(i), -normal.getY(i), -normal.getZ(i));
    return {
      hole: instanced(merge([shift(panel, 0.006), shift(pane, 0.017)]), skirt, 40),
      leaf: instanced(merge([shift(panel, 0.012), cut(cabin.panels, sill)]), paint, 40),
      lining: instanced(lining, skirt, 40),
      pane: instanced(pane, glass, 40),
    };
  }
  const models = Object.fromEntries(
    Object.entries(shapes).map(([name, spec]) => {
      const cabin = greenhouse(spec);
      const { w, front, back, nose, tail } = spec;
      const body = merge([lower(spec), cabin.panels]);
      const dark = merge([
        ...liners(spec, w - 0.26),
        box(w * 0.92, 0.11, 0.05, 0, nose - 0.13, front - 0.025),
        box(w * 1.3, 0.1, 0.07, 0, 0.3, front - 0.015),
        box(w * 1.5, 0.12, 0.08, 0, 0.32, back + 0.0),
        ...[-1, 1].flatMap((s) => [
          box(0.04, 0.09, 1.9, s * (w - 0.035), 0.25, (spec.arches[0] + spec.arches[1]) / 2),
          box(0.2, 0.12, 0.09, s * (w + 0.06), spec.mirror, spec.cabin[0][0] + 0.52),
        ]),
        ...(name === "police" ? kit.dark : []),
      ]);
      return [
        name,
        {
          spec,
          body: instanced(body, name === "police" ? livery : paint, 90),
          glass: instanced(cabin.glass, glass, 90),
          dark: instanced(dark, skirt, 90),
          door: name === "police" ? null : openDoor(spec, cabin),
        },
      ];
    }),
  );
  const metal=instanced(kit.chrome,alloy,90), policeHubs=instanced(kit.rim,alloy,360);
  const shadow=instanced(new T.PlaneGeometry(1.89,4.52).rotateX(-Math.PI/2).translate(0,.019,0),
    new T.MeshBasicMaterial({color:0x050817,transparent:true,opacity:.35,depthWrite:false}),90);
  const parts = wheel(0.33, 0.22, 7);
  const tires = instanced(merge([parts.tire, parts.disc]), trim, 500),
    hubs = instanced(parts.rim, alloy, 500),
    bulbs = instanced(new T.BoxGeometry(), glow, 1800);
  const fleetMeshes = [
    metal,policeHubs,shadow,tires,
    hubs,
    bulbs,
    ...Object.values(models).flatMap((m) => [m.body, m.glass, m.dark, ...Object.values(m.door ?? {})]),
  ];
  const kind = (c) =>
    c.police ? "police" : ["suv", "sedan", "hatch", "sedan", "van", "hatch", "suv"][c.id % 7];
  const paintOf = (c) => region==="us"&&c.id%4===0?0xffb71b: region==="pk"&&c.id%4===0?0xe8e7d8: colors[(c.id * 7) % colors.length];
  const root = new T.Matrix4(),
    swing = new T.Matrix4(),
    turned = new T.Matrix4(),
    turned2 = new T.Matrix4();
  let dent = null; // of the car being drawn
  function stamp(mesh, color) {
    if (mesh.count >= mesh.instanceMatrix.count) return;
    mesh.setMatrixAt(mesh.count, root);
    if (color !== undefined) mesh.setColorAt(mesh.count, tone.setHex(color));
    const dents = mesh.geometry.attributes.dent;
    if (dents) dents.setXYZW(mesh.count, ...(dent ? [dent.x, dent.z, dent.power, Math.atan2(dent.nx, dent.nz)] : [0, 0, 0, 0]));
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
    for (const {west,east,north,south} of grids) for (let x = west; x <= east; x += block)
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
  const door = rearDoor(scene, livery, glass);
  let visible = [];
  return {
    cars,
    // Drivers who are out of their cars, for the crowd to draw.
    get drivers() {
      return visible.filter((c) => c.left?.dash).map((c) => ({ id: c.id, dash: c.left.dash }));
    },
    update(dt, time, car, walker, day, units = [], onTrafficImpact, alarm = false, rescue = null) {
      const near = advanceTraffic(cars, dt, time, car, walker, alarm, shelters, rescue?.van?.siren ? rescue.van : null, rescue?.people);
      lights(walker ?? car, time);
      visible = cars.filter(
        (c) => {
          const here = Math.hypot(c.x - (walker ?? car).x, c.z - (walker ?? car).z) < 205;
          // Out of sight it gets towed away and comes back fixed.
          if (!here && (c.dent || c.empty)) {
            c.dent = c.motion = c.stray = c.left = c.casualty = null;
            c.ajar = 0;
            c.empty = false;
            if (c.lawful !== undefined) c.yaw = c.lawful;
            c.stalled = 0;
            c.active = false;
          }
          return here;
        },
      );
      // Stop cross traffic at occupied space too, including parked radar cars.
      if(rescue?.van)units=[...units,rescue.van];
      const occupied=[car,...units];
      visible=visible.filter(c=>{
        const previous=c.previous;
        const wrapped=!previous||Math.hypot(c.x-previous.x,c.z-previous.z)>15;
        if(wrapped){
          if(occupied.some(p=>Math.abs(c.x-p.x)<6 && Math.abs(c.z-p.z)<6 && clearance(c,p)<0))return false;
        }else{
          const hit=sweep(previous,c,occupied);
          if(hit){
            Object.assign(c,hit.at);
            if(c.motion)c.motion=null;
            else if(hit.other===car && c.speed>3)onTrafficImpact?.(c);
            c.s=c.edge||!c.vertical?c.x:c.z;
            c.speed=0;
          }
        }
        c.previous=pose(c);
        occupied.push(c);
        return true;
      });
      visible.push(...units.filter(c=>Math.hypot(c.x-(walker??car).x,c.z-(walker??car).z)<220));
      door(units.find((u) => u.door));
      for (const mesh of fleetMeshes) mesh.count = 0;
      for (const c of visible) {
        // The ambulance is drawn with its crew.
        if (c.ambulance) continue;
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
        dent = c.dent;
        stamp(model.body, c.police ? 0xffffff : paintOf(c));
        stamp(model.glass);
        stamp(model.dark);
        const open = c.left?.open || c.ajar;
        if (open && model.door) {
          const { hole, leaf, lining, pane } = model.door;
          stamp(hole);
          // Swing it about its front edge.
          swing.makeTranslation(driverSide * (w - 0.02), 0, DOOR[0])
            .multiply(turned.makeRotationY(driverSide * 1.12 * open))
            .multiply(turned2.makeTranslation(-driverSide * (w - 0.02), 0, -DOOR[0]));
          root.multiply(swing);
          stamp(leaf, paintOf(c));
          stamp(lining);
          stamp(pane);
          root.copy(dummy.matrix);
        }
        if(c.police){ stamp(metal); stamp(shadow); }
        c.spin = ((c.spin ?? 0) - (c.speed * dt) / 0.33) % (Math.PI * 2);
        const stopping = c.speed < 3 || c.pitch > 0.004;
        // Lamps behind a hard hit are gone.
        const broken=(side,z)=>dent && dent.power>.16 && Math.hypot(dent.x-side*.65,dent.z-z)<.75+.6*dent.power;
        for (const side of [-1, 1]) {
          for (const z of arches) {
            put(tires, c, 0xffffff, side * (w - 0.13), 0.33, z, 1, 1, 1, 1, c.spin);
            put(c.police?policeHubs:hubs, c, 0xffffff, side * (w - 0.13), 0.33, z, 1, 1, 1, 1, c.spin);
          }
          if(!broken(side,back))put(bulbs, c, 0xff1018, side * (w - 0.25), tail - 0.02, back + (c.police ? .032:.005), 0.36, 0.095, 0.07, stopping ? 5 : 1.3);
          if(!broken(side,front))put(bulbs, c, 0xfff1d4, side * (w - 0.31), nose - 0.04, front + (c.police?-.042:.03), 0.34, 0.075, 0.1, 1.1 + 5 * (1 - day));
          if(c.stalled>0 && Math.sin(time*9)>0){
            for(const z of [front-.055,back+.05])if(!broken(side,z))put(bulbs,c,0xff8e09,side*.78,.58,z,.135,.1,.035,6);
          }
          if (c.police) {
            const pulse=(time*2.15+(side>0 ? .5:0))%1;
            const flash=c.active && (pulse<.128 || (pulse>.208 && pulse<.336));
            const beacon=side===1 && region!=="uk"?0xff1028:0x155aff;
            for(let j=0;j<4;j++){
              const color=j===0?0xd3eeff:beacon;
              put(bulbs,c,color,side*(.09+.159*j),1.742,.135,.15,.084,.303,flash?14:.49);
            }
            put(bulbs,c,beacon,side*.298,.569,-2.414,.144,.054,.023,flash?12:.32);
            put(bulbs,c,beacon,side*.52,1.144,2.111,.186,.046,.032,flash?9:.26);
            put(bulbs,c,0xe3f7ff,side*.614,.724,-2.396,.354,.022,.016,1.6);
            put(bulbs,c,0xe3f7ff,side*.778,.687,-2.396,.022,.096,.016,1.6);
            put(bulbs,c,0xff1828,side*.617,.926,2.369,.4,.024,.014,stopping?6:1.5);
            put(bulbs,c,0xff1828,side*.796,.86,2.369,.028,.13,.014,stopping?6:1.5);
            put(bulbs,c,0xff2323,side*.153,1.571,1.876,.301,.021,.012,stopping?5:.23);
          }
        }
        if (!c.police) put(bulbs, c, 0xdfe6df, 0, 0.56, back + 0.02, 0.46, 0.11, 0.02, 0.35 + 0.35 * day);
      }
      for (const mesh of fleetMeshes) {
        mesh.instanceMatrix.needsUpdate = true;
        if (mesh.instanceColor) mesh.instanceColor.needsUpdate = true;
        if (mesh.geometry.attributes.dent) mesh.geometry.attributes.dent.needsUpdate = true;
      }
      return near;
    },
    paintOf: (c) => (c.police ? 0xf4f7ff : colors[(c.id * 7) % colors.length]),
    // Everybody back to normal, for a restart.
    recover() {
      for (const c of cars) {
        if (!c.dent && !(c.stalled > 0) && !c.stray) continue;
        c.dent = c.motion = c.stray = c.left = c.casualty = null;
        c.ajar = 0;
        c.empty = false;
        c.stalled = 0;
        c.active = false;
        if (c.lawful !== undefined) c.yaw = c.lawful;
        c.previous = null;
      }
    },
    nearbyCars:()=>visible.filter(c=>c.id>=0),
    yieldAtJunction(from,to) {
      const x=snap(from.x),z=snap(from.z);
      const d=Math.max(Math.abs(from.x-x),Math.abs(from.z-z));
      if(d<10 || d>15 || Math.max(Math.abs(to.x-x),Math.abs(to.z-z))>=d)return false;
      return visible.some(c=>!c.edge && c.id>=0 && Math.abs(c.x-x)<10 && Math.abs(c.z-z)<10);
    },
    contact(from,to) {
      return sweep(from,to,visible);
    },
  };
}
