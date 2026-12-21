import * as T from "three";
import { grids, block, north, south, road, district } from "./navigation.js";
import { bridgeAt, bridges, wick } from "./river.js";
import { pedestrian } from "./pedestrian.js";
import { ARM, BODY, HEAD, HIP, LEG, ready, rest, shape, shoulders } from "./people.js";
import { passers } from "./wardrobe.js";
import { locomote } from "./locomotion.js";
import { umbrellas } from "./umbrella.js";

// People walk laps of their block. Positions are a pure function of time, so
// only the blocks near the camera cost anything. Whoever is close by is a full
// person from pedestrian.js. Everybody further off is drawn in a few big
// batches that bend on the same joints, in the same clothes.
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
const ease01 = (t) => {
  const u = Math.max(0, Math.min(1, t));
  return u * u * (3 - 2 * u);
};
// How far somebody turns their head towards the player as they come past.
const glance = (p, player) => {
  if (!player || hash(p.id + 91) > 0.7) return 0;
  const dx = player.x - p.x,
    dz = player.z - p.z,
    far = Math.hypot(dx, dz),
    turn = Math.atan2(-dx, -dz) - p.yaw,
    side = Math.atan2(Math.sin(turn), Math.cos(turn));
  if (Math.abs(side) > 1.9) return 0;
  return Math.max(-1, Math.min(1, side)) * 0.85 * ease01((6.5 - far) / 2.5) * ease01((1.9 - Math.abs(side)) / 0.5);
};
const lookOf = (id) => Math.floor(hash(id + 3) * passers.length);

// ---- Everybody in the distance ------------------------------------------------
// Each batch is one build: a head, hair and a cut of clothes. The bones of
// everybody in it are in a texture, with the colours they wear behind them.
const BONES = 17, // the twelve that bend, then the head, the feet and the hands
  WIDE = BONES * 3 + 5,
  ROOM = 170;
const buildOf = (who) => [who.face, who.hair, who.top[0], !!who.woman].join();
function body(who) {
  const g = who.woman ? "-f" : "",
    top = who.top[0];
  const list = [["head-" + who.face, 0, 12], ["hair-" + who.face + "-" + who.hair, 1, 12], ["top-" + top + g, 2], ["legs-jeans" + g, 3]];
  if (top === "tee") list.push(["arms" + g, 0]);
  for (const s of [0, 1]) list.push(["shoe", 4, 13 + s, !s], ["hand-relaxed", 0, 15 + s, !s]);
  const position = [], normal = [], shade = [], bone = [], weight = [], slot = [], index = [];
  for (const [name, colour, rigid, flip] of list) {
    // Hands and shoes are a few pixels from this far, so they stay at the
    // lightest cut. Everything else keeps its rounded outline.
    const part = shape(name, rigid > 12 ? 3 : 2),
      { position: p, normal: n, shade: d, skinIndex: b, skinWeight: w } = part.attributes,
      first = slot.length,
      side = flip ? -1 : 1;
    for (let i = 0; i < p.count; i++) {
      position.push(p.getX(i) * side, p.getY(i), p.getZ(i));
      normal.push(n.getX(i) * side, n.getY(i), n.getZ(i));
      shade.push(d.getX(i));
      if (rigid) {
        bone.push(rigid, 0, 0, 0);
        weight.push(1, 0, 0, 0);
      } else {
        bone.push(b.getX(i), b.getY(i), b.getZ(i), b.getW(i));
        weight.push(w.getX(i), w.getY(i), w.getZ(i), w.getW(i));
      }
      slot.push(colour);
    }
    const { array } = part.index;
    for (let i = 0; i < array.length; i += 3) index.push(first + array[i], first + array[i + (flip ? 2 : 1)], first + array[i + (flip ? 1 : 2)]);
  }
  const geometry = new T.InstancedBufferGeometry();
  geometry.setIndex(index);
  for (const [name, list, size] of [["position", position, 3], ["normal", normal, 3], ["shade", shade, 1], ["bone", bone, 4], ["weight", weight, 4], ["slot", slot, 1]])
    geometry.setAttribute(name, new T.Float32BufferAttribute(list, size));
  return geometry;
}
const bend = (material, bones, coloured) => {
  material.onBeforeCompile = (s) => {
    s.uniforms.bones = { value: bones };
    s.vertexShader = s.vertexShader
      .replace(
        "#include <common>",
        `#include <common>
        uniform highp sampler2D bones;attribute vec4 bone,weight;attribute float slot,shade;
        varying vec3 worn;varying float closed;
        vec4 texel(float x){return texelFetch(bones,ivec2(int(x),gl_InstanceID),0);}
        mat4 turn(float b){vec4 r=texel(b*3.),s=texel(b*3.+1.),t=texel(b*3.+2.);
          return transpose(mat4(r,s,t,vec4(0.,0.,0.,1.)));}`,
      )
      .replace(
        coloured ? "#include <beginnormal_vertex>" : "#include <begin_vertex>",
        `mat4 carry=turn(bone.x)*weight.x;
        if(weight.y>0.)carry+=turn(bone.y)*weight.y;
        if(weight.z>0.)carry+=turn(bone.z)*weight.z;
        if(weight.w>0.)carry+=turn(bone.w)*weight.w;
        ${coloured ? "vec3 objectNormal=mat3(carry)*normal;worn=texel(" + BONES * 3 + ".+slot).rgb;closed=shade;" : "vec3 transformed=(carry*vec4(position,1.)).xyz;"}`,
      );
    if (!coloured) return;
    s.vertexShader = s.vertexShader.replace("#include <begin_vertex>", "vec3 transformed=(carry*vec4(position,1.)).xyz;");
    s.fragmentShader = s.fragmentShader
      .replace("#include <common>", "#include <common>\nvarying vec3 worn;varying float closed;")
      .replace("#include <color_fragment>", "diffuseColor.rgb*=worn*(.55+.45*closed);")
      .replace("#include <aomap_fragment>", "reflectedLight.indirectDiffuse*=closed;reflectedLight.indirectSpecular*=closed*closed;");
  };
  material.customProgramCacheKey = () => "crowd" + !!coloured;
  return material;
};
function batch(scene, who) {
  const data = new Float32Array(WIDE * ROOM * 4),
    map = new T.DataTexture(data, WIDE, ROOM, T.RGBAFormat, T.FloatType);
  const mesh = new T.Mesh(body(who), bend(new T.MeshStandardMaterial({ roughness: 0.82 }), map, true));
  mesh.customDepthMaterial = bend(new T.MeshDepthMaterial({ depthPacking: T.RGBADepthPacking }), map, false);
  mesh.frustumCulled = false;
  mesh.castShadow = mesh.receiveShadow = true;
  mesh.userData.noReflection = true;
  scene.add(mesh);
  let count = 0;
  return {
    get full() {
      return count >= ROOM;
    },
    // Takes the place of the joints as they are right now.
    add(joints, colours) {
      const { hip, body, head, limbs, inverses } = joints;
      let at = count++ * WIDE * 4;
      const put = (m) => {
        const e = m.elements;
        for (let r = 0; r < 3; r++) for (let c = 0; c < 4; c++) data[at++] = e[c * 4 + r];
      };
      [hip, body, ...limbs.flatMap((l) => [l.thigh, l.shin, l.foot, l.arm, l.forearm])].forEach((j, i) => put(held.multiplyMatrices(j.matrixWorld, inverses[i])));
      put(head.matrixWorld);
      for (const key of ["foot", "forearm"]) for (const l of limbs) put(l[key].matrixWorld);
      for (const c of colours) {
        data[at++] = c.r;
        data[at++] = c.g;
        data[at++] = c.b;
        at++;
      }
    },
    start() {
      count = 0;
    },
    done() {
      mesh.visible = count > 0;
      mesh.geometry.instanceCount = count;
      if (count) map.needsUpdate = true;
    },
  };
}
const held = new T.Matrix4();

// One set of joints that everybody in the distance borrows in turn.
function puppet(woman) {
  const joint = (parent, x, y, z) => {
    const o = new T.Object3D();
    o.position.set(x, y, z);
    parent?.add(o);
    return o;
  };
  const root = joint(null, 0, 0, 0),
    hip = joint(root, 0, HIP, 0),
    body = joint(hip, 0, BODY, 0),
    head = joint(body, ...HEAD),
    limbs = [-1, 1].map((s) => {
      const thigh = joint(hip, s * LEG.x, 0, 0),
        shin = joint(thigh, 0, -LEG.thigh, 0),
        foot = joint(shin, 0, -LEG.shin, 0),
        arm = joint(body, s * shoulders(woman), ARM.y, 0);
      return { s, thigh, shin, foot, arm, forearm: joint(arm, 0, -ARM.upper, 0) };
    });
  return { root, hip, body, head, limbs, inverses: rest(woman) };
}
// The walk of pedestrian.js, without everything else that it can do.
function stride(joints, p, tall, time) {
  const { root, hip, limbs } = joints,
    run = p.pace > 2;
  root.position.set(p.x, p.floor, p.z);
  root.rotation.y = p.yaw;
  root.scale.setScalar(tall);
  hip.position.y = locomote(joints, { cycle: p.gait, go: p.pace > 0 ? 1 : 0, pace: run ? 1 : 0, size: run ? 1.05 : 1, time, seed: p.id % 10 });
  if (p.film)
    for (const { s, arm, forearm } of limbs) {
      arm.rotation.set(1.02, 0, -s * 0.16);
      forearm.rotation.set(0.82, 0, -s * 0.3);
    }
  if (p.umbrella) {
    limbs[1].arm.rotation.set(0.62, 0, 0.1);
    limbs[1].forearm.rotation.set(1.62, 0, -0.16);
  }
  root.updateMatrixWorld(true);
}

const CLOSE = 26, // metres within which somebody is drawn in full
  FULL = 14; // and how many of them at most
export function crowd(scene) {
  // Standing in for people who have not been loaded yet would look worse than
  // an empty street for a moment.
  let batches = null;
  const brollies = umbrellas(scene, ROOM);
  const looks = passers.map((who) => ({
    who,
    build: buildOf(who),
    tall: (who.woman ? 0.945 : 1) * (who.tall ?? 1),
    // Stripes and checks blur into one colour from this far.
    colours: [who.skin, who.hairColour, who.top[1].color, who.legs[1].color, who.shoes[1].color].map((hex, i) => {
      const c = new T.Color(hex),
        { pattern, second } = who.top[1];
      return i === 2 && pattern && pattern < 3 ? c.lerp(new T.Color(second), 0.35) : c;
    }),
    stage: [],
  }));
  const puppets = { false: puppet(false), true: puppet(true) };
  ready.then((ok) => {
    if (!ok) return;
    batches = new Map();
    for (const { who, build } of looks) if (!batches.has(build)) batches.set(build, batch(scene, who));
  });

  const lost = new Map(),
    // Whoever has stopped to look at a crash, and which one they have seen.
    staring = new Map(),
    // Who is drawn in full, and by which figure.
    cast = new Map(),
    // Whoever the player has stopped to talk to, or knocked over.
    met = new Map();
  // Seconds to go over, the whole time down, and to get back up; metres run.
  const FALL = 0.45, KNOCKED = 4, RISE = 1.3, FLED = 40, STROLL = 1.45;
  let seen = [],
    now = 0;
  let each = 11;
  // `siren` is a police car coming through.
  const update = (camera, time, player, fair, crash = null, siren = null, rain = 0) => {
    if (!batches) return;
    each = fair > 0.5 ? 11 : 6;
    const here = [];
    const near = (p) => Math.hypot(p.x - camera.x, p.z - camera.z) < 95;
    const show = (id, x, z, yaw, pace, gone, film = false, pose = null) => {
      here.push({
        id, x, z, yaw, pace, film, pose,
        gait: (pace ? gone / (pace > 2 ? 1.15 : 0.74) : 0) + hash(id) * 9 + 50,
        // The road, the pavement, or the grass beside a motorway.
        floor: road(x, z) ? 0.02 : district(x, z) || bridgeAt(x, z) ? 0.11 : -0.09,
        far: Math.hypot(x - camera.x, z - camera.z),
      });
    };
    // `walk` gives the place for a time.
    // One stretch of a walk off their usual route: towards the player, or back.
    const stroll = (meet, to, dt) => {
      const dx = to.x - meet.pos.x,
        dz = to.z - meet.pos.z,
        d = Math.hypot(dx, dz),
        s = Math.min(d, STROLL * dt);
      if (d > 1e-6) {
        meet.pos.x += (dx / d) * s;
        meet.pos.z += (dz / d) * s;
        meet.heading = Math.atan2(-dx, -dz);
      }
      meet.gone += s;
      return d - s;
    };
    const step = (walk, id, pace) => {
      const meet = met.get(id);
      if (meet) {
        meet.since ??= time;
        const dt = Math.min(0.1, time - (meet.last ?? time));
        meet.last = time;
        // Somebody who has spotted the player and comes over to talk.
        if (meet.kind === "approach") {
          const far = player ? Math.hypot(player.x - meet.pos.x, player.z - meet.pos.z) : Infinity;
          if (far > 30 || time - meet.since > 25) Object.assign(meet, { kind: "return", since: time });
          else if (far <= meet.stop)
            Object.assign(meet, { kind: "talk", since: time, at: { ...meet.pos }, yaw: Math.atan2(meet.pos.x - player.x, meet.pos.z - player.z), left: meet.hold, talking: false, arrived: true });
          else {
            stroll(meet, { x: player.x, z: player.z }, dt);
            if (here.length >= ROOM || !near(meet.pos)) return;
            return show(id, meet.pos.x, meet.pos.z, meet.heading, STROLL, meet.gone);
          }
        }
        // Done talking, a few steps back to where they left their route.
        if (meet.kind === "talk" && meet.home && time - meet.since >= meet.left)
          Object.assign(meet, { kind: "return", since: time, pos: { ...meet.at } });
        if (meet.kind === "return") {
          if (stroll(meet, meet.home, dt) > 0.05) {
            if (here.length >= ROOM || !near(meet.pos)) return;
            return show(id, meet.pos.x, meet.pos.z, meet.heading, STROLL, meet.gone);
          }
          lost.set(id, (lost.get(id) ?? 0) + time - meet.start);
          met.delete(id);
          return step(walk, id, pace);
        }
        const t = time - meet.since,
          { at } = meet;
        if (meet.kind === "talk" && t < meet.left) {
          if (here.length >= ROOM || !near(at)) return;
          return show(id, at.x, at.z, meet.yaw, 0, 0, false, { talking: meet.talking });
        }
        if (meet.kind === "knock") {
          // Over, flat for a moment, back up, and away from whoever did it.
          if (t < KNOCKED) {
            if (here.length >= ROOM || !near(at)) return;
            const fall = Math.min(1, t / FALL),
              rise = Math.max(0, (t - (KNOCKED - RISE)) / RISE);
            return show(id, at.x, at.z, meet.yaw, 0, 0, false, { pose: "down", fall, rise });
          }
          const ran = Math.min(FLED, (t - KNOCKED) * 4.6);
          if (ran < FLED) {
            const x = at.x + meet.away.x * ran,
              z = at.z + meet.away.z * ran;
            if (here.length >= ROOM || !near({ x, z })) return;
            return show(id, x, z, Math.atan2(-meet.away.x, -meet.away.z), 4.6, ran);
          }
          // Gone until the player has moved on.
          if (!player || Math.hypot(player.x - at.x, player.z - at.z) < 70) return;
        }
        // Back to their walk from the very spot they stopped at.
        lost.set(id, (lost.get(id) ?? 0) + t);
        met.delete(id);
      }
      const strolled = time - (lost.get(id) ?? 0);
      const stare = staring.get(id);
      if (stare?.since !== undefined) {
        if (crash === stare.crash && time - stare.since < stare.left) {
          if (here.length >= ROOM || !near(stare.at)) return;
          const { x, z } = stare.at;
          return show(id, x, z, Math.atan2(x - crash.x, z - crash.z), 0, 0, stare.film && time - stare.since > 1.5);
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
      if (here.length >= ROOM || !near(p)) return;
      // Back from the road when a police car comes past in a hurry.
      if (siren) {
        const dx = x - siren.x,
          dz = z - siren.z,
          ahead = -dx * Math.sin(siren.yaw) - dz * Math.cos(siren.yaw),
          side = dx * Math.cos(siren.yaw) - dz * Math.sin(siren.yaw);
        const near = ease01(1 - Math.abs(side) / 24) * ease01((46 - ahead) / 24) * ease01((ahead + 16) / 12) * Math.min(1, siren.v / 8) * 0.5;
        x += Math.sign(side) * Math.cos(siren.yaw) * near;
        z -= Math.sign(side) * Math.sin(siren.yaw) * near;
      }
      // Make room for the player instead of walking through them, and more of it
      // for somebody at full speed.
      if (player) {
        const dx = x - player.x,
          dz = z - player.z,
          d = Math.hypot(dx, dz);
        const room = player.sprint && player.remaining ? 1.5 : 1.1;
        if (d < room) {
          x += (dx / (d || 1)) * (room - d);
          z += (dz / (d || 1)) * (room - d);
        }
      }
      show(id, x, z, p.yaw, pace, strolled * pace);
    };
    for (const { west, east, north, south } of grids)
      for (let bx = west + 60; bx < east; bx += block) {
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
              const p = walk(time - (lost.get(id) ?? 0));
              if (p.x < bx - 40 && Math.abs(p.z - bz) < 18) continue;
            }
            step(walk, id, pace);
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

    // The nearest few are drawn in full. Once they are, they stay so a little
    // longer, so that nobody flickers between the two.
    here.sort((a, b) => a.far - b.far);
    const wanted = new Map();
    for (const p of here) if (wanted.size < FULL && p.far < (cast.has(p.id) ? CLOSE + 3 : CLOSE)) wanted.set(p.id, p);
    for (const [id, actor] of cast)
      if (!wanted.has(id)) {
        actor.busy = false;
        actor.draw(actor.walker, false, time);
        cast.delete(id);
      }
    let hired = false;
    for (const b of batches.values()) b.start();
    seen = here;
    now = time;
    brollies.start();
    for (const p of here) {
      const look = looks[lookOf(p.id)];
      // Two in three have an umbrella with them, and need a free hand for it.
      p.umbrella = rain > 0.25 && p.pace < 2.5 && !p.film && !p.pose?.pose && hash(p.id + 77) < 0.66;
      if (p.umbrella) brollies.add(p, look.tall, p.id);
      // Lying in the road is only drawn in full.
      if (p.pose?.pose && !wanted.has(p.id)) continue;
      if (wanted.has(p.id)) {
        let actor = cast.get(p.id) ?? look.stage.find((a) => !a.busy);
        // Dressing somebody new takes a moment, so one at a time.
        if (!actor && !hired) {
          hired = true;
          look.stage.push((actor = { draw: pedestrian(scene, look.who, { keen: 1.7 }), walker: {} }));
        }
        if (actor) {
          actor.busy = true;
          cast.set(p.id, actor);
          const steps = Math.floor(p.gait);
          Object.assign(actor.walker, { x: p.x, z: p.z, yaw: p.yaw, offset: 0, steps, progress: p.gait - steps, remaining: p.pace ? 1 : 0, run: p.pace > 2, sprint: p.pace > 4, stride: p.pace > 2 ? 1.15 : 0.74, pose: p.pose?.pose ?? (p.film ? "film" : ""), fall: p.pose?.fall, rise: p.pose?.rise, talking: !!p.pose?.talking, umbrella: p.umbrella, look: glance(p, player) });
          actor.draw(actor.walker, true, time + (p.id % 17));
          continue;
        }
      }
      const b = batches.get(look.build);
      if (b.full) continue;
      const joints = puppets[!!look.who.woman];
      stride(joints, p, look.tall, time + (p.id % 17));
      b.add(joints, look.colours);
    }
    for (const b of batches.values()) b.done();
    brollies.done();
  };
  // An empty street: nobody is drawn at all.
  update.hide = () => {
    if (batches) for (const b of batches.values()) b.start(), b.done();
    brollies.start();
    brollies.done();
  };
  // Whoever is drawn in full right now, by id: for tags over their heads.
  update.cast = cast;
  // The person nearest to a spot, if anyone is within reach and on their feet.
  update.nearest = (x, z, reach = 2) => {
    let best = null;
    for (const p of seen) {
      const d = Math.hypot(p.x - x, p.z - z),
        meet = met.get(p.id);
      if (d < reach && (!best || d < best.d) && !(meet && meet.kind === "knock"))
        best = { id: p.id, x: p.x, z: p.z, d, woman: !!looks[lookOf(p.id)].who.woman };
    }
    return best;
  };
  // Stop somebody for a chat. They face `from` and stand there for `seconds`.
  update.talk = (who, from, seconds = 6) => {
    const meet = met.get(who.id);
    if (meet?.kind === "knock") return null;
    if (meet) {
      meet.left = (meet.since === undefined ? 0 : now - meet.since) + seconds;
      return meet;
    }
    const at = { x: who.x, z: who.z };
    met.set(who.id, { kind: "talk", at, yaw: Math.atan2(at.x - from.x, at.z - from.z), left: seconds, talking: false });
    return met.get(who.id);
  };
  // A punch: they go over backwards, away from `from`, then run for it.
  update.knock = (who, from) => {
    const at = { x: who.x, z: who.z },
      dx = at.x - from.x,
      dz = at.z - from.z,
      d = Math.hypot(dx, dz) || 1;
    met.set(who.id, { kind: "knock", at, yaw: Math.atan2(dx, dz), away: { x: dx / d, z: dz / d } });
  };
  update.meeting = (id) => met.get(id);
  // Somebody walks over to `player` and stops `stop` metres away to talk for up
  // to `hold` seconds. Nobody crosses a road for it.
  update.approach = (who, player, { stop = 1.3, hold = 45 } = {}) => {
    if (met.has(who.id)) return null;
    for (let i = 1; i < 8; i++) {
      const f = i / 8;
      if (road(who.x + (player.x - who.x) * f, who.z + (player.z - who.z) * f)) return null;
    }
    const home = { x: who.x, z: who.z };
    met.set(who.id, { kind: "approach", home, pos: { ...home }, start: now, stop, hold, gone: 0 });
    return met.get(who.id);
  };
  // End a chat now. Whoever came over walks back to their route.
  update.release = (id) => {
    const meet = met.get(id);
    if (meet?.kind === "talk") meet.left = meet.since === undefined ? 0 : now - meet.since;
    if (meet?.kind === "approach") Object.assign(meet, { kind: "return", since: now });
  };
  // Everyone near a spot who is just walking by, for somebody to come over.
  update.around = (x, z, from, to) =>
    seen.filter((p) => !met.has(p.id) && !p.pose && p.pace > 0 && p.pace < 2 && Math.hypot(p.x - x, p.z - z) > from && Math.hypot(p.x - x, p.z - z) < to)
      .map((p) => ({ id: p.id, x: p.x, z: p.z, woman: !!looks[lookOf(p.id)].who.woman }));
  return update;
}
