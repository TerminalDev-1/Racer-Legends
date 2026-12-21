import * as T from "three";
import { eyeball, hairy, skin, wearing } from "./fabric.js";

// What people look like. The shapes were sculpted by tools/sculpt and are kept
// in public/people.bin. This file loads them and puts them on the joints that
// pedestrian.js moves, in more or less detail depending on how close they are.
const inBrowser = typeof document !== "undefined";

// ---- The shapes -------------------------------------------------------------
let raw = null,
  header = {};
const made = new Map(),
  waiting = [];
async function load() {
  if (!inBrowser) return false;
  const reply = await fetch(new URL((import.meta.env?.BASE_URL ?? "/") + "people.bin", location.href));
  if (!reply.ok) throw new Error("people.bin is missing");
  // Some servers unpack the file on the way, so look before doing it twice.
  let bytes = new Uint8Array(await reply.arrayBuffer());
  if (bytes[0] === 0x1f && bytes[1] === 0x8b) bytes = new Uint8Array(await new Response(new Blob([bytes]).stream().pipeThrough(new DecompressionStream("gzip"))).arrayBuffer());
  const size = new DataView(bytes.buffer).getUint32(0, true);
  header = JSON.parse(new TextDecoder().decode(bytes.subarray(4, 4 + size)));
  raw = bytes.subarray(4 + size);
  for (const go of waiting.splice(0)) go();
  return true;
}
export const ready = load().catch((e) => (console.error(e), false));

// Undo the packing that tools/sculpt/index.js does.
export function shape(name, level) {
  const key = name + level;
  if (made.has(key)) return made.get(key);
  const { box, at } = header[name][level],
    get = (k) => at[k] && raw.slice(at[k][0], at[k][0] + at[k][1]);
  const d = get("d"),
    e = get("e"),
    c = get("c"),
    n = e.length / 4;
  const position = new Float32Array(n * 3),
    facing = new Int8Array(n * 4),
    index = new Uint16Array(c.length / 2);
  for (let k = 0; k < 3; k++) {
    const size = (box[k + 3] - box[k]) / 65535;
    for (let i = 0, v = 0; i < n; i++) {
      const z = (d[n * k + i] << 8) | d[n * (3 + k) + i];
      v = (v + ((z >> 1) ^ -(z & 1))) & 65535;
      position[i * 3 + k] = box[k] + v * size;
    }
  }
  for (let k = 0; k < 4; k++) for (let i = 0, v = 0; i < n; i++) facing[i * 4 + k] = v = (v + e[n * k + i]) & 255;
  for (let i = 0, high = 0; i < index.length; i++) {
    const back = (c[i] << 8) | c[index.length + i];
    index[i] = high - back;
    if (!back) high++;
  }
  const g = new T.BufferGeometry(),
    f = new T.InterleavedBuffer(facing, 4);
  g.setIndex(new T.BufferAttribute(index, 1));
  g.setAttribute("position", new T.BufferAttribute(position, 3));
  g.setAttribute("normal", new T.InterleavedBufferAttribute(f, 3, 0, true));
  g.setAttribute("shade", new T.InterleavedBufferAttribute(f, 1, 3, true));
  g.setAttribute("marks", new T.BufferAttribute(get("m") ?? new Uint8Array(n * 4).fill(name.startsWith("hair") ? 255 : 0), 4, true));
  if (at.b) {
    g.setAttribute("skinIndex", new T.BufferAttribute(get("b"), 4));
    g.setAttribute("skinWeight", new T.BufferAttribute(get("w"), 4, true));
  }
  g.computeBoundingSphere();
  made.set(key, g);
  return g;
}

// ---- The joints ---------------------------------------------------------------
export const HIP = 0.955,
  BODY = 0.025, // above the hip
  HEAD = [0, 0.528, -0.018],
  ARM = { x: 0.18, y: 0.42, upper: 0.292 },
  LEG = { x: 0.094, thigh: 0.43, shin: 0.417 },
  WRIST = 0.245;
export const shoulders = (woman) => (woman ? 0.156 : ARM.x);
const OUT = 0.44,
  APART = 0.075; // how the arms and legs stood while they were sculpted
const inverses = {};
export function rest(woman) {
  if (inverses[woman]) return inverses[woman];
  const at = (x, y, z, a = 0) => new T.Matrix4().makeRotationZ(a).setPosition(x, y, z),
    list = [at(0, HIP, 0), at(0, HIP + BODY, 0)];
  for (const s of [-1, 1]) {
    const thigh = at(s * LEG.x, HIP, 0, s * APART),
      shin = thigh.clone().multiply(at(0, -LEG.thigh, 0)),
      foot = shin.clone().multiply(at(0, -LEG.shin, 0)),
      arm = at(s * shoulders(woman), HIP + BODY + ARM.y, 0, s * OUT),
      forearm = arm.clone().multiply(at(0, -ARM.upper, 0));
    list.push(thigh, shin, foot, arm, forearm);
  }
  return (inverses[woman] = list.map((m) => m.invert()));
}

// How far down each top hangs over the trousers.
const covers = { coat: 0.9, tee: 0.915, shirt: 0.905, suit: 0.85, jacket: 0.985, robe: 0.6, kurta: 0.75, hoodie: 0.955, puffer: 0.95, overcoat: 0.72 };

// ---- A person -------------------------------------------------------------------
const everywhere = new T.Sphere(new T.Vector3(0, 0.95, 0), 1.35);
const ball = new T.SphereGeometry(0.0121, 28, 20).rotateX(-Math.PI / 2),
  cap = new T.SphereGeometry(0.0132, 20, 10, 0, Math.PI * 2, 0, Math.PI / 2);
for (const g of [ball, cap]) {
  const n = g.attributes.position.count;
  g.setAttribute("shade", new T.BufferAttribute(new Float32Array(n).fill(1), 1));
  g.setAttribute("marks", new T.BufferAttribute(new Float32Array(n * 4), 4));
}
// Where the pictures are taken from. Whoever is close gets all the detail.
let eye = null;
const spot = new T.Vector3();
export const watch = (camera) => (eye = camera);

// `j` holds the joints: root, hip, body, head and two limbs. `who` says which
// face, hair and clothes, see wardrobe.js.
export function figure(j, who, keen = 1) {
  const woman = !!who.woman,
    speak = { value: 0 },
    parts = [],
    eyes = [],
    lids = [],
    hands = [];
  const grips = ["relaxed", "relaxed"];
  let level = -1,
    pack = null,
    packed = true;
  function build() {
    const bones = [j.hip, j.body, ...j.limbs.flatMap((l) => [l.thigh, l.shin, l.foot, l.arm, l.forearm])],
      skeleton = new T.Skeleton(bones, rest(woman)),
      g = woman ? "-f" : "";
    const add = (name, material, parent, { last = 2, shadow = true, flip } = {}) => {
      const bends = !!header[name][0].at.b,
        m = new (bends ? T.SkinnedMesh : T.Mesh)(shape(name, 1), material);
      m.castShadow = shadow;
      m.receiveShadow = true;
      if (flip) m.scale.x = -1;
      if (bends) {
        j.root.add(m);
        m.bind(skeleton, new T.Matrix4());
        m.boundingSphere = everywhere;
      } else parent.add(m);
      const part = { name, m, last };
      parts.push(part);
      return part;
    };
    const brows = who.browColour ?? who.hairColour,
      flesh = skin(who.skin, brows);
    if (who.blank) {
      // A mannequin's head: smooth, with nothing on the front at all.
      const doll = new T.MeshStandardMaterial({ color: who.skin, roughness: 0.48 });
      const egg = new T.Mesh(new T.SphereGeometry(1, 40, 28), doll),
        neck = new T.Mesh(new T.CylinderGeometry(0.044, 0.06, 0.15, 24), doll);
      egg.scale.set(0.087, 0.115, 0.097);
      egg.position.set(0, 0.13, -0.012);
      neck.position.set(0, 0.0, 0.004);
      for (const m of [egg, neck]) {
        m.castShadow = m.receiveShadow = true;
        j.head.add(m);
      }
    } else if (who.face) add("head-" + who.face, skin(who.skin, brows, { speak }), j.head);
    if (who.face && !who.blank) {
      const white = eyeball(who.iris ?? 0x4a2c18);
      for (const s of [-1, 1]) {
        const m = new T.Mesh(ball, white),
          lid = new T.Mesh(cap, flesh);
        m.position.set(s * 0.0318, 0.148, -0.0822);
        m.receiveShadow = lid.receiveShadow = true;
        lid.position.copy(m.position);
        lid.visible = false;
        j.head.add(m, lid);
        eyes.push(m);
        lids.push(lid);
      }
    }
    const kind = { buzz: 1, curls: 2, afro: 2, long: 6, bob: 6, waves: 6, side: 6, pony: 7, bun: 7, underBun: 7, balaclava: 3, beanie: 3, wig: 4, hijab: 5 }[who.hair] ?? 0;
    if (who.hair && !who.blank) add("hair-" + who.face + "-" + who.hair, hairy(who.hairColour, kind, kind === 3 ? speak : null), j.head);
    if (who.beard) add("beard-" + who.face, hairy(who.beardColour ?? who.hairColour, 1, speak), j.head, { last: 1, shadow: false });
    if (who.hat) add("hat-" + who.hat[0], wearing(who.hat[0], who.hat[1]), j.head);
    if (who.hood) add("hat-hood", wearing("hood", who.hood), j.body).m.position.set(...HEAD);
    const [top, look] = who.top,
      cutOf = look.shape ?? top;
    add("top-" + cutOf + (cutOf === "robe" ? "" : g), wearing(top, { ...look, woman }), null);
    if (["polo", "tee"].includes(cutOf)) add("arms" + g, flesh, null);
    add("legs-" + (who.shoes[0] === "boot" ? "cargo" : "jeans") + g, wearing(who.legs[0], { ...who.legs[1], woman, cover: covers[cutOf] ?? 9 }), null);
    for (const name of ["vest", "belt"]) if (who[name]) add(name + g, wearing(name, who[name]), null);
    if (who.radio) add("radio" + g, wearing("radio", { color: 0x0b0c0e, rough: 0.7 }), null, { last: 1, shadow: false });
    if (who.apron) add("apron", wearing("apron", who.apron), null);
    if (who.pack) pack = add("pack", wearing("pack", who.pack), null);
    const palm = who.gloves ? wearing("glove", who.gloves) : skin(who.skin, brows, { hand: true, rough: 0.56 });
    j.limbs.forEach((l, i) => {
      add(who.shoes[0], wearing(who.shoes[0], who.shoes[1]), l.foot, { flip: !i });
      hands.push(add("hand-" + grips[i], palm, l.hand, { flip: !i, shadow: false }));
    });
    level = -1;
  }
  if (raw) build();
  else waiting.push(build);
  const fits = (p) => {
    p.m.geometry = shape(p.name, level);
    p.m.visible = level <= p.last && (p !== pack || packed);
  };
  return {
    // Every frame: how much detail, whether they talk, and their eyes.
    update(time, { talking = false, asleep = false } = {}) {
      if (!parts.length) return;
      let next = 0;
      if (eye) {
        const d = (j.root.getWorldPosition(spot).distanceTo(eye.position) * eye.fov * keen) / 55;
        next = d < (level === 0 ? 7.8 : 7) ? 0 : d < (level === 1 ? 38 : 34) ? 1 : 2;
      }
      if (next !== level) {
        level = next;
        parts.forEach(fits);
        for (const e of eyes) e.visible = level < 2;
      }
      if (level > 1) return;
      speak.value = talking ? 0.0034 * Math.max(0, 1 + Math.sin(time * 21) * 0.7 + Math.sin(time * 13.3) * 0.5) : 0;
      // Eyes dart about a little and blink.
      const shut = asleep ? 1 : Math.max(0, 1 - Math.abs((time % 4.2) - 3.7) * 9),
        beat = Math.floor(time * 0.8),
        dart = (n) => (asleep ? 0 : Math.sin(beat * n) * Math.sin(beat * n * 2.7));
      for (const e of eyes) e.rotation.set(0.05 * dart(1.7), 0.13 * dart(2.9), 0);
      for (const lid of lids) {
        lid.visible = shut > 0.02;
        // A cap that rolls forward over the eye.
        lid.rotation.x = 0.36 - 0.74 * Math.min(1, shut);
      }
    },
    // What the fingers do: relaxed, flat, or closed around something.
    grip(i, how) {
      if (grips[i] === how) return;
      grips[i] = how;
      if (hands[i]) {
        hands[i].name = "hand-" + how;
        if (level >= 0) fits(hands[i]);
      }
    },
    carry(on) {
      if (packed === on) return;
      packed = on;
      if (pack && level >= 0) fits(pack);
    },
  };
}
