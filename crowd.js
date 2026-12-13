import * as T from "three";
import { grids, block, north, south, road, district } from "./navigation.js";
import { bridgeAt, bridges, wick } from "./river.js";
import { merge } from "./bodywork.js";
import { Dash, doorways, shelterOnFoot } from "./shelter.js";

// People walk laps of their block. Positions are a pure function of time, so
// only the blocks near the camera cost anything. When a tornado comes they
// stop, look, and run for the nearest door until it has gone.
const half = 46;
const lap = half * 8;
export function lapPoint(s, inset = 0) {
  const r = half - inset;
  const t = ((s % lap) + lap) % lap,
    side = Math.floor(t / (half * 2)),
    u = (t / (half * 2) - side) * 2 * r - r;
  return side === 0
    ? { x: r, z: u, yaw: Math.PI }
    : side === 1
      ? { x: -u, z: r, yaw: Math.PI / 2 }
      : side === 2
        ? { x: -r, z: -u, yaw: 0 }
        : { x: u, z: -r, yaw: -Math.PI / 2 };
}
const hash = (n) => {
  const v = Math.sin(n * 127.1) * 43758.5453;
  return v - Math.floor(v);
};
export function crowd(scene, shops) {
  const ball = (r, x, y, z, sx = 1, sy = 1, sz = 1) =>
    new T.SphereGeometry(r, 10, 7).scale(sx, sy, sz).translate(x, y, z);
  const rod = (a, b, l) => new T.CapsuleGeometry(a, l, 2, 7).scale(1, 1, b).translate(0, -l / 2, 0);
  const torso = new T.LatheGeometry(
    [
      [0, 0],
      [0.15, 0.0],
      [0.165, 0.08],
      [0.15, 0.2],
      [0.18, 0.38],
      [0.185, 0.46],
      [0.12, 0.53],
      [0, 0.55],
    ].map(([x, y]) => new T.Vector2(x, y)),
    14,
  ).scale(1, 1, 0.66);
  const parts = {
    torso,
    skin: merge([ball(0.1, 0, 0.14, 0, 0.92, 1.18, 1), ball(0.05, 0, 0.0, 0, 1, 1.6, 1)]),
    hair: merge([ball(0.108, 0, 0.17, 0.018, 0.97, 1.02, 1), ball(0.07, 0, 0.1, 0.055, 1.1, 1.2, 0.8)]),
    thigh: rod(0.078, 1.05, 0.36),
    shin: rod(0.056, 1, 0.36),
    shoe: new T.SphereGeometry(0.07, 10, 7).scale(0.78, 0.6, 1.75).translate(0, -0.43, -0.045),
    arm: rod(0.048, 1, 0.25),
  };
  const fabric = new T.MeshStandardMaterial({ roughness: 0.85 });
  const max = 110;
  const mesh = {};
  for (const [name, g] of Object.entries(parts)) {
    const per = ["torso", "skin", "hair"].includes(name) ? 1 : name === "arm" ? 4 : 2;
    const m = (mesh[name] = new T.InstancedMesh(g, fabric, max * per));
    m.frustumCulled = false;
    m.castShadow = ["torso", "thigh", "shin"].includes(name);
    m.userData.noReflection = true;
    m.receiveShadow = true;
    m.instanceMatrix.setUsage(T.DynamicDrawUsage);
    scene.add(m);
  }
  const shirts = [0xb8402f, 0xe9e4d8, 0x2c4a63, 0x31343a, 0x7d8f69, 0xd9a441, 0x6b4a7a, 0x4f8fa3, 0xc9b79c],
    trousers = [0x26303f, 0x3c3a37, 0x58606b, 0x8a7a61, 0x191b1f],
    skins = [0xf0c9a8, 0xc98f68, 0x8f5d3d, 0x5f3b27, 0xddb08c],
    hairs = [0x1b1411, 0x3b2619, 0x7a5430, 0x0f0f12, 0xb59a6a];
  const root = new T.Object3D(),
    joint = new T.Object3D(),
    matrix = new T.Matrix4(),
    hip = new T.Matrix4(),
    tone = new T.Color();
  function add(name, parent, color, y, x = 0, rx = 0, rz = 0) {
    const m = mesh[name];
    joint.position.set(x, y, 0);
    joint.rotation.set(rx, 0, rz);
    joint.updateMatrix();
    matrix.multiplyMatrices(parent, joint.matrix);
    m.setMatrixAt(m.count, matrix);
    m.setColorAt(m.count++, tone.setHex(color));
    return matrix;
  }
  // `gone` is how many metres they have covered, which moves their legs.
  function person(x, z, yaw, id, pace, gone, height, ground = 0.11, filming = false) {
    const jog = pace > 2,
      sprint = pace > 4,
      stride = gone / (sprint ? 1.5 : jog ? 1.15 : 0.74) + hash(id) * 9,
      phase = stride * Math.PI,
      swing = pace ? (sprint ? 0.95 : jog ? 0.75 : 0.46) : 0;
    root.position.set(x, ground + height * (0.9 + (pace ? 0.022 * Math.abs(Math.cos(phase)) : 0)), z);
    root.rotation.set(0, yaw, 0);
    root.scale.setScalar(height);
    root.updateMatrix();
    const shirt = shirts[Math.floor(hash(id + 3) * shirts.length)],
      cloth = trousers[Math.floor(hash(id + 5) * trousers.length)],
      skin = skins[Math.floor(hash(id + 8) * skins.length)],
      hair = hairs[Math.floor(hash(id + 13) * hairs.length)];
    const lean = sprint ? -0.24 : jog ? -0.14 : -0.03;
    add("torso", root.matrix, shirt, -0.02, 0, lean);
    add("skin", root.matrix, skin, 0.56, 0, lean * 0.3);
    add("hair", root.matrix, hair, 0.56, 0, lean * 0.3);
    for (const s of [-1, 1]) {
      const a = s * Math.sin(phase) * swing;
      hip.copy(add("thigh", root.matrix, cloth, 0, s * 0.085, a));
      const bend = -Math.max(0, Math.cos(phase) * -s) * (pace ? (sprint ? 1.6 : jog ? 1.25 : 0.75) : 0) - 0.06;
      const knee = add("shin", hip, cloth, -0.41, 0, bend);
      hip.copy(knee);
      add("shoe", hip, hash(id + 21) > 0.5 ? 0xe8e6e0 : 0x1c1d21, 0);
      const sleeves = hash(id + 17) > 0.45 ? shirt : skin;
      hip.copy(add("arm", root.matrix, shirt, 0.44, s * 0.215, filming ? 1.05 : -a * 0.8, s * (filming ? -0.12 : 0.1)));
      add("arm", hip, sleeves, -0.28, 0, filming ? 0.85 : jog ? 1.3 : 0.3, filming ? -s * 0.35 : 0);
    }
  }
  // Down on one knee with both arms up to shield their head.
  function cower(x, z, yaw, id, height, ground) {
    root.position.set(x, ground + height * 0.5, z);
    root.rotation.set(0, yaw, 0);
    root.scale.setScalar(height);
    root.updateMatrix();
    const shirt = shirts[Math.floor(hash(id + 3) * shirts.length)],
      cloth = trousers[Math.floor(hash(id + 5) * trousers.length)],
      skin = skins[Math.floor(hash(id + 8) * skins.length)],
      hair = hairs[Math.floor(hash(id + 13) * hairs.length)];
    const back = add("torso", root.matrix, shirt, -0.02, 0, -0.42).clone();
    add("skin", back, skin, 0.56, 0, -0.3);
    add("hair", back, hair, 0.56, 0, -0.3);
    for (const s of [-1, 1]) {
      hip.copy(add("thigh", root.matrix, cloth, 0, s * 0.1, s > 0 ? 0.1 : 1.5));
      hip.copy(add("shin", hip, cloth, -0.41, 0, s > 0 ? -1.65 : -1.45));
      add("shoe", hip, hash(id + 21) > 0.5 ? 0xe8e6e0 : 0x1c1d21, 0);
      hip.copy(add("arm", back, shirt, 0.44, s * 0.2, 1.9, s * 0.25));
      add("arm", hip, hash(id + 17) > 0.45 ? shirt : skin, -0.28, 0, 1.45, s * -0.5);
    }
  }

  // ---- Doors that open for them ---------------------------------------------
  const slabs = new T.InstancedMesh(new T.BoxGeometry(), new T.MeshStandardMaterial({ roughness: 0.35, metalness: 0.2 }), 500),
    // A lit hallway behind the open door, followed into depth from any angle.
    hallway = { value: 1 },
    glows = new T.InstancedMesh(
      new T.PlaneGeometry(),
      new T.ShaderMaterial({
        uniforms: { glow: hallway },
        vertexShader: `
          varying vec3 spot,eye;flat varying float own;
          void main(){
            mat4 m=modelMatrix*instanceMatrix;
            vec3 size=vec3(length(m[0].xyz),length(m[1].xyz),1.);
            spot=position*size;
            mat3 turn=mat3(m[0].xyz/size.x,m[1].xyz/size.y,normalize(m[2].xyz));
            eye=(cameraPosition-m[3].xyz)*turn;
            own=fract(m[3].z*.0137+m[3].x*.0071);
            gl_Position=projectionMatrix*viewMatrix*m*vec4(position,1.);
          }`,
        fragmentShader: `
          uniform float glow;varying vec3 spot,eye;flat varying float own;
          void main(){
            vec3 d=normalize(spot-eye),wall=vec3(1.42,1.34,5.);
            vec3 t=vec3((sign(d.x)*wall.x-spot.x)/d.x,(sign(d.y)*wall.y-spot.y)/d.y,-wall.z/min(d.z,-.001));
            float far=min(t.x,min(t.y,t.z));
            vec3 p=spot+d*far;
            vec3 paint=mix(vec3(.5,.42,.32),vec3(.36,.42,.4),step(.5,own));
            vec3 c;
            if(far==t.y)c=d.y<0.?mix(vec3(.2,.12,.07),vec3(.28,.18,.1),step(.5,fract(p.x*3.))):mix(vec3(.5),vec3(6.,5.,3.6),step(abs(p.x),.3)*step(.35,fract(p.z*.5)));
            else if(far==t.x){c=paint*(p.y<-.5?.55:1.);c*=1.-.5*step(abs(p.y+.5),.03);}
            else{
              // A further door at the end.
              vec2 q=abs(vec2(p.x-.2,p.y+.35));
              c=paint*.8;
              if(max(q.x/.52,q.y/1.)<1.)c=vec3(.1,.06,.035);
            }
            float light=.22+.5*exp(-.9*length(vec2(p.y-1.2,0.)))+.25*exp(p.z*.5);
            gl_FragColor=vec4(c*light*glow,1.);
          }`,
      }),
      40,
    );
  for (const m of [slabs, glows]) {
    m.frustumCulled = false;
    m.count = 0;
    m.instanceMatrix.setUsage(T.DynamicDrawUsage);
    scene.add(m);
  }
  const doors = doorways(shops),
    ajar = new Map(),
    frame = new T.Object3D(),
    hinge = new T.Object3D(),
    slab = new T.Object3D();
  frame.add(hinge);
  hinge.add(slab);
  function piece(mesh, color, x, y, z, w, h, l) {
    if (mesh.count >= mesh.instanceMatrix.count) return;
    slab.position.set(x, y, z);
    slab.scale.set(w, h, l);
    slab.updateWorldMatrix(true, false);
    mesh.setMatrixAt(mesh.count, slab.matrixWorld);
    mesh.setColorAt(mesh.count++, tone.set(color));
  }
  function showDoors(wanted, dt, day) {
    slabs.count = glows.count = 0;
    hallway.value = 0.75 + 0.35 * (1 - day);
    for (const door of wanted.keys()) if (!ajar.has(door)) ajar.set(door, 0);
    for (const [door, was] of ajar) {
      const open = was + Math.max(-dt * 2.2, Math.min(dt * 4.5, (wanted.get(door) ?? 0) - was));
      if (open < 0.01 && !wanted.get(door)) {
        ajar.delete(door);
        continue;
      }
      ajar.set(door, open);
      // Seen from the street: x runs along the wall and z comes out of it.
      frame.position.set(door.x - door.side * 0.66, 0, door.z);
      frame.rotation.y = (door.side * Math.PI) / 2;
      hinge.position.set(0, 0, 0);
      hinge.rotation.y = 0;
      piece(glows, 0xffffff, 0, 1.43, 0.015, 2.84, 2.68, 1);
      piece(slabs, 0x6f5a41, 0, 0.1, 0.03, 2.84, 0.05, 0.04);
      for (const s of [-1, 1]) {
        hinge.position.set(s * 1.41, 0, 0.05);
        hinge.rotation.y = s * 1.42 * open;
        piece(slabs, 0x142b38, -s * 0.7, 1.43, 0, 1.36, 2.6, 0.03);
        for (const y of [0.16, 2.7]) piece(slabs, 0x8b939a, -s * 0.7, y, 0, 1.4, 0.1, 0.06);
        for (const x of [0.04, 1.37]) piece(slabs, 0x8b939a, -s * x, 1.43, 0, 0.07, 2.6, 0.06);
        for (const z of [-0.07, 0.07]) piece(slabs, 0xc9cfcf, -s * 1.24, 1.3, z, 0.04, 0.76, 0.04);
      }
    }
    for (const m of [slabs, glows]) {
      m.visible = m.count > 0;
      m.instanceMatrix.needsUpdate = true;
      if (m.instanceColor) m.instanceColor.needsUpdate = true;
    }
  }

  // Who is away from their walk, and how long each person has been away before,
  // so that everybody carries on from the very spot where they stopped.
  const away = new Map(),
    lost = new Map(),
    // Whoever has stopped to look at a crash, and which one they have seen.
    staring = new Map();
  let alarm = -1,
    over = -1,
    each = 7,
    then = 0;
  // `drivers` are people who left their cars, as { id, dash }.
  return (camera, time, player, fair, twister, drivers = [], crash = null) => {
    for (const m of Object.values(mesh)) m.count = 0;
    const dt = Math.max(0, Math.min(0.2, time - then)),
      wanted = new Map();
    then = time;
    if (twister?.alarm) {
      if (alarm < 0) alarm = time;
      over = -1;
    } else if (alarm >= 0) {
      alarm = -1;
      over = time;
    }
    let n = 0;
    if (alarm < 0 && !away.size) each = fair > 0.5 ? 7 : 4;
    const near = (p) => Math.hypot(p.x - camera.x, p.z - camera.z) < 95;
    // The road, the pavement, or the grass beside a motorway.
    const floor = (p) => (road(p.x, p.z) ? 0.02 : district(p.x, p.z) ? 0.11 : -0.09);
    const tall = (id) => 0.94 + hash(id + 2) * 0.13;
    // Out of its reach. Nobody stays on their feet inside a tornado.
    const safe = (p) => !twister?.grip || Math.hypot(p.x - twister.x, p.z - twister.z) > 30 * twister.grip;
    function runner(id, dash) {
      if (dash.door && dash.opening) wanted.set(dash.door, Math.max(wanted.get(dash.door) ?? 0, dash.opening));
      if (dash.hidden || n >= max) return;
      const p = dash.place;
      if (!near(p) || !safe(p)) return;
      n++;
      if (dash.arrived && !dash.door) cower(p.x, p.z, p.yaw, id, tall(id), floor(p));
      else person(p.x, p.z, p.yaw, id, dash.back ? 1.5 : dash.pace, dash.back ? -dash.s : dash.s, tall(id), floor(p));
    }
    // `walk` gives the place for a time, and `centre` the block it goes round.
    const step = (walk, id, pace, centre) => {
      let trip = away.get(id);
      const strolled = time - (lost.get(id) ?? 0);
      if (!trip && alarm >= 0) {
        const at = walk(alarm - (lost.get(id) ?? 0));
        if (!near(at)) return;
        // A moment to see what is coming, then they run.
        trip = { since: alarm, seen: alarm + 0.7 + hash(id + 31) * 1.9, at, dash: new Dash(shelterOnFoot(doors, at, centre?.x, centre?.z), 4.6 + hash(id + 37) * 1.2) };
        away.set(id, trip);
      }
      if (trip) {
        const { dash } = trip;
        if (over >= 0) trip.seen = Math.max(trip.seen, over + 2 + hash(id + 41) * 9);
        const passed = time - trip.seen;
        if (passed > 0) {
          trip.seen = time;
          if (over < 0) dash.flee(passed);
          else if (dash.home(passed)) {
            lost.set(id, (lost.get(id) ?? 0) + time - trip.since);
            away.delete(id);
          }
        }
        if (dash.s > 0 || (dash.arrived && over < 0 && passed > 0)) return runner(id, dash);
        // Rooted to the spot, looking at it.
        if (n >= max || !near(trip.at)) return;
        n++;
        const { x, z } = trip.at;
        return person(x, z, Math.atan2(x - twister.x, z - twister.z), id, 0, 0, tall(id));
      }
      const stare = staring.get(id);
      if (stare?.since !== undefined) {
        if (crash === stare.crash && time - stare.since < stare.left) {
          if (n >= max || !near(stare.at)) return;
          n++;
          const { x, z } = stare.at;
          return person(x, z, Math.atan2(x - crash.x, z - crash.z), id, 0, 0, tall(id), 0.11, stare.film && time - stare.since > 1.5);
        }
        // Seen enough: on from the very same spot.
        lost.set(id, (lost.get(id) ?? 0) + time - stare.since);
        staring.set(id, { crash: stare.crash });
        return;
      }
      const p = walk(strolled);
      if (crash && stare?.crash !== crash && near(p) && Math.hypot(p.x - crash.x, p.z - crash.z) < 21)
        staring.set(id, { crash, since: time, at: p, left: 14 + hash(id + 51) * 16, film: hash(id + 53) < 0.6 });
      let { x, z } = p;
      if (n >= max || !near(p) || !safe(p)) return;
      // Make room for the player instead of walking through them.
      if (player) {
        const dx = x - player.x,
          dz = z - player.z,
          d = Math.hypot(dx, dz);
        if (d < 1.1) {
          x += (dx / (d || 1)) * (1.1 - d);
          z += (dz / (d || 1)) * (1.1 - d);
        }
      }
      n++;
      person(x, z, p.yaw, id, pace, strolled * pace, tall(id));
    };
    for (const {west,east,north,south} of grids) for (let bx = west+60; bx < east; bx += block) {
      if (Math.abs(bx - camera.x) > 150) continue;
      for (let bz = north + 60; bz < south; bz += block) {
        if (Math.abs(bz - camera.z) > 150) continue;
        const seed = bx * 7 + bz * 13;
        // The garage forecourt stays clear.
        const garage = bx === 180 && bz === -60;
        for (let i = 0; i < each; i++) {
          const id = seed + i * 31,
            way = i % 2 ? 1 : -1,
            pace = 1.15 + hash(id) * 0.45;
          const walk = (t) => {
            const p = lapPoint(hash(id + 1) * lap + way * pace * t, i % 2 ? 0 : 0.55);
            return { x: bx + p.x, z: bz + p.z, yaw: p.yaw + (way > 0 ? 0 : Math.PI) };
          };
          if (garage) {
            const p = walk(alarm < 0 ? time - (lost.get(id) ?? 0) : alarm - (lost.get(id) ?? 0));
            if (p.x < bx - 40 && Math.abs(p.z - bz) < 18 && !away.has(id)) continue;
          }
          step(walk, id, pace, { x: bx, z: bz });
        }
      }
    }
    // Joggers and strollers along the seafront promenade.
    const strip = (count, first, x, from, to) => {
      for (let i = 0; i < count; i++) {
        const jogger = i % 3 === 0,
          pace = jogger ? 3.1 : 1.25,
          way = i % 2 ? 1 : -1,
          length = to - from - 40;
        step((time) => {
          const t = (((hash(i + first - 500) * length + pace * time) % length) + length) % length;
          return { x: x + (jogger ? 1 : 0), z: way > 0 ? from + 20 + t : to - 20 - t, yaw: way > 0 ? Math.PI : 0 };
        }, i + first, pace);
      }
    };
    if (camera.x < 90 && camera.x > -120) strip(34, 900, -11.7, north, south);
    if (wick && camera.x < -130) strip(30, 1000, -229.3, wick.north, wick.south);
    // And over the bridges, on both pavements.
    if (camera.x < 60 && camera.x > -300)
      for (const [k, b] of bridges.entries()) {
        if (Math.abs(b.z - camera.z) > 110) continue;
        for (let i = 0; i < 14; i++) {
          const way = i % 2 ? 1 : -1,
            pace = 1.2 + hash(i + 70 * k) * 0.4;
          step((time) => {
            const t = (((hash(i + 1500 + 20 * k) * 214 + pace * time) % 214) + 214) % 214;
            return { x: way > 0 ? -13 - t : -227 + t, z: b.z + way * 9.95, yaw: (way * Math.PI) / 2 };
          }, i + 1100 + 20 * k, pace);
        }
      }
    for (const { id, dash } of drivers) if (near(dash.spot(dash.s))) runner(id + 70000, dash);
    // Far away nobody sees them walk home, so they are simply back at it.
    if (over >= 0 && time - over > 75) {
      for (const [id, trip] of away) lost.set(id, (lost.get(id) ?? 0) + time - trip.since);
      away.clear();
      over = -1;
    }
    showDoors(wanted, dt, fair);
    for (const m of Object.values(mesh)) {
      m.instanceMatrix.needsUpdate = true;
      if (m.instanceColor) m.instanceColor.needsUpdate = true;
    }
  };
}
