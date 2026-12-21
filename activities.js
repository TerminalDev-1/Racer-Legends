import * as T from "three";
import { RoundedBoxGeometry } from "three/addons/geometries/RoundedBoxGeometry.js";
import { mergeGeometries } from "three/addons/utils/BufferGeometryUtils.js";
import { Events, MEDALS, Supplies, clock, headline, ordinal, reward, target, through } from "./events.js";
import { forge } from "./car.js";
import { modelOf } from "./models.js";
import { sweep } from "./collisions.js";
import { distance, road } from "./navigation.js";
import { names } from "./districts.js";
import { pedestrian } from "./pedestrian.js";
import { Walker } from "./explore.js";
import { currency, world } from "./world.js";
import { cityChase, mode } from "./mode.js";

// Everything you see and touch of the events in events.js: the rings at the
// places, the board you pick from, rivals, crates, cones, passengers and the
// panel with the clock. main.js asks this file who is in the way and whether
// the car is being held on the grid.
const LIFE = { civilian: 0x2fd07c, criminal: 0xff3b4e, police: 0x3f8cff, anthropic: 0xe08a5b, chase: 0xffb02e }[mode] ?? 0x2fd07c;
const MEDAL = { gold: "#f6c945", silver: "#cfd8de", bronze: "#d58b52" };
const $ = (id) => document.getElementById(id);
const el = (tag, name, text) => {
  const e = document.createElement(tag);
  if (name) e.className = name;
  if (text !== undefined) e.textContent = text;
  return e;
};
const flat = (g) => {
  const out = g.index ? g.toNonIndexed() : g;
  for (const name of Object.keys(out.attributes)) if (!["position", "normal", "uv", "color"].includes(name)) out.deleteAttribute(name);
  return out;
};
const tinted = (g, hex) => {
  const out = flat(g),
    c = new T.Color(hex),
    n = out.attributes.position.count;
  out.setAttribute("color", new T.BufferAttribute(new Float32Array(n * 3).map((_, i) => [c.r, c.g, c.b][i % 3]), 3));
  return out;
};

// A ring of light on the ground with a soft curtain rising from it.
function beacon(scene, colour, r = 6, high = 9) {
  const root = new T.Group(),
    fade = (uniforms, code) =>
      new T.ShaderMaterial({
        uniforms: { tint: { value: new T.Color(colour) }, time: { value: 0 }, power: { value: 1 }, ...uniforms },
        transparent: true, depthWrite: false, side: T.DoubleSide, blending: T.AdditiveBlending,
        vertexShader: "varying vec2 st,look;varying vec3 at;void main(){st=uv;at=position;look=cameraPosition.xz-(modelMatrix*vec4(position,1.)).xz;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}",
        fragmentShader: "varying vec2 st,look;varying vec3 at;uniform vec3 tint;uniform float time,power;void main(){" + code + "}",
      });
  const disc = new T.Mesh(
    new T.CircleGeometry(r, 64).rotateX(-Math.PI / 2),
    fade({}, `
      float d=length(at.xz)/${r.toFixed(2)},a=atan(at.z,at.x);
      float rim=smoothstep(.86,.9,d)*smoothstep(1.,.965,d);
      float dash=smoothstep(.72,.745,d)*smoothstep(.8,.775,d)*step(.5,fract(a*3.8197+time*.35));
      float fill=.1*d*d;
      gl_FragColor=vec4(tint*(rim*1.5+dash*.9+fill)*power,1.);`),
  );
  disc.position.y = 0.07;
  const curtain = new T.Mesh(
    new T.CylinderGeometry(r * 0.96, r * 0.96, high, 64, 1, true).translate(0, high / 2, 0),
    // Thin where you look along it, or it would have corners.
    fade({}, "float v=1.-st.y,face=smoothstep(.05,.75,abs(dot(normalize(at.xz),normalize(look))));gl_FragColor=vec4(tint*face*(pow(v,3.)*.42+.05*v)*(.86+.14*sin(st.x*150.+time*2.))*power,1.);"),
  );
  root.add(disc, curtain);
  root.visible = false;
  scene.add(root);
  return {
    root,
    show(x, z, time, power = 1, eye = null) {
      root.visible = true;
      // From inside, the curtain would only be a tint over everything.
      const near = eye ? Math.min(1, Math.max(0, (Math.hypot(eye.x - x, eye.z - z) - r - 2) / 10)) : 1;
      curtain.visible = near > 0;
      root.position.set(x, 0, z);
      for (const m of [disc, curtain]) {
        m.material.uniforms.time.value = time;
        m.material.uniforms.power.value = m === curtain ? power * near : power;
      }
    },
    tint(hex) {
      for (const m of [disc, curtain]) m.material.uniforms.tint.value.setHex(hex);
    },
    hide: () => (root.visible = false),
  };
}
// Two lit posts and a banner of light between them, to drive through.
function gateway(scene) {
  const root = new T.Group(),
    lit = new T.MeshBasicMaterial({ color: 0xffffff }),
    dark = new T.MeshStandardMaterial({ color: 0x15191d, roughness: 0.5 });
  const posts = [-1, 1].map((s) => {
    const g = new T.Group();
    const base = new T.Mesh(new T.CylinderGeometry(0.42, 0.55, 0.3, 20), dark);
    base.position.y = 0.15;
    const tube = new T.Mesh(new T.CapsuleGeometry(0.13, 3.6, 6, 14), lit);
    tube.position.y = 2.1;
    g.add(base, tube);
    g.userData.side = s;
    root.add(g);
    return g;
  });
  root.visible = false;
  scene.add(root);
  return {
    show({ x, z, yaw = 0 }, half, colour, glow) {
      root.visible = true;
      root.position.set(x, 0, z);
      root.rotation.y = yaw;
      for (const p of posts) p.position.x = p.userData.side * half;
      lit.color.setHex(colour).multiplyScalar(glow);
    },
    hide: () => (root.visible = false),
  };
}

// ---- Things that go flying -------------------------------------------------------
function yard(scene) {
  const wood = (() => {
    const c = document.createElement("canvas");
    c.width = c.height = 256;
    const g = c.getContext("2d");
    g.fillStyle = "#a87c4c";
    g.fillRect(0, 0, 256, 256);
    let seed = 5;
    const next = () => (seed = (seed * 16807) % 2147483647) / 2147483647;
    for (let i = 0; i < 6; i++) {
      g.fillStyle = `hsl(${29 + next() * 6} ${34 + next() * 10}% ${40 + next() * 13}%)`;
      g.fillRect(0, i * 43, 256, 41);
      g.strokeStyle = "#5a3d2266";
      for (let k = 0; k < 7; k++) {
        const y = i * 43 + next() * 41;
        g.beginPath();
        g.moveTo(0, y);
        g.bezierCurveTo(80, y + next() * 8 - 4, 170, y + next() * 8 - 4, 256, y);
        g.stroke();
      }
    }
    g.fillStyle = "#8d6438";
    for (const [x, y, w, h] of [[0, 0, 256, 26], [0, 230, 256, 26], [0, 0, 26, 256], [230, 0, 26, 256]]) g.fillRect(x, y, w, h);
    g.strokeStyle = "#4b321b";
    g.lineWidth = 3;
    g.strokeRect(26, 26, 204, 204);
    g.fillStyle = "#3d2a18";
    for (const x of [13, 243]) for (const y of [13, 70, 128, 186, 243]) g.fillRect(x - 3, y - 3, 6, 6);
    g.font = "bold 30px Arial";
    g.textAlign = "center";
    g.fillStyle = "#2b1c0fcc";
    g.fillText("RECALLED", 128, 122);
    g.font = "bold 22px Arial";
    g.fillText("DO NOT PLUG IN", 128, 154);
    const map = new T.CanvasTexture(c);
    map.colorSpace = T.SRGBColorSpace;
    map.anisotropy = 8;
    return map;
  })();
  const SIZE = 1.35,
    batch = (geo, mat, count) => {
      const m = new T.InstancedMesh(geo, mat, count);
      m.castShadow = m.receiveShadow = true;
      m.frustumCulled = false;
      m.count = 0;
      scene.add(m);
      return m;
    };
  const crates = batch(new T.BoxGeometry(SIZE, SIZE, SIZE), new T.MeshStandardMaterial({ map: wood, roughness: 0.85 }), 20),
    planks = batch(new RoundedBoxGeometry(SIZE, 0.05, 0.22, 2, 0.015), new T.MeshStandardMaterial({ color: 0xa37748, roughness: 0.9 }), 20 * 8),
    toasters = batch(
      mergeGeometries([tinted(new RoundedBoxGeometry(0.34, 0.22, 0.2, 3, 0.05), 0xd3d8dc), tinted(new T.BoxGeometry(0.24, 0.02, 0.035).translate(0, 0.11, 0.04), 0x181a1c), tinted(new T.BoxGeometry(0.24, 0.02, 0.035).translate(0, 0.11, -0.04), 0x181a1c), tinted(new T.BoxGeometry(0.03, 0.06, 0.05).translate(0.18, 0.03, 0), 0x181a1c)]),
      new T.MeshStandardMaterial({ vertexColors: true, metalness: 0.75, roughness: 0.25 }),
      20 * 3,
    ),
    cones = batch(
      mergeGeometries([
        tinted(new RoundedBoxGeometry(0.46, 0.045, 0.46, 2, 0.02).translate(0, 0.022, 0), 0x22262a),
        tinted(new T.CylinderGeometry(0.115, 0.17, 0.25, 20).translate(0, 0.16, 0), 0xff5a14),
        tinted(new T.CylinderGeometry(0.075, 0.115, 0.2, 20).translate(0, 0.385, 0), 0xf6f7f4),
        tinted(new T.CylinderGeometry(0.035, 0.075, 0.24, 20).translate(0, 0.605, 0), 0xff5a14),
      ]),
      new T.MeshStandardMaterial({ vertexColors: true, roughness: 0.55 }),
      26,
    );
  const at = new T.Object3D();
  let flying = [];
  const put = (mesh, x, y, z, rx = 0, ry = 0, rz = 0) => {
    at.position.set(x, y, z);
    at.rotation.set(rx, ry, rz);
    at.updateMatrix();
    mesh.setMatrixAt(mesh.count++, at.matrix);
  };
  let seed = 11;
  const next = () => (seed = (seed * 16807) % 2147483647) / 2147483647;
  return {
    clear() {
      flying = [];
    },
    // What a hit leaves behind.
    knock(p, cone) {
      const fly = (mesh, spread, lift, rest) =>
        flying.push({
          mesh, rest, x: p.x + (next() - 0.5) * spread, y: cone ? 0.05 : 0.3 + next() * 0.9, z: p.z + (next() - 0.5) * spread,
          vx: p.down.x * (0.55 + next() * 0.5) + (next() - 0.5) * 5, vy: lift * (0.5 + next()), vz: p.down.z * (0.55 + next() * 0.5) + (next() - 0.5) * 5,
          rx: next() * 3, ry: next() * 3, rz: next() * 3, wx: (next() - 0.5) * 14, wy: (next() - 0.5) * 9, wz: (next() - 0.5) * 14, down: cone ? Math.PI / 2 - 0.2 : 0,
        });
      if (cone) return fly(cones, 0, 2.4, 0.17);
      for (let i = 0; i < 8; i++) fly(planks, 1, 4.2, 0.03);
      for (let i = 0; i < 3; i++) fly(toasters, 0.6, 5, 0.11);
    },
    draw(dt, run) {
      for (const m of [crates, planks, toasters, cones]) m.count = 0;
      if (run) {
        const slalom = run.event.kind === "slalom";
        for (const p of run.props) if (!p.down) slalom ? put(cones, p.x, 0.02, p.z, 0, p.x) : put(crates, p.x, SIZE / 2, p.z, 0, (p.i * 1.7) % 1.2);
      }
      for (const f of flying) {
        if (f.vx || f.vy || f.vz) {
          f.vy -= 9.81 * dt;
          f.x += f.vx * dt;
          f.y += f.vy * dt;
          f.z += f.vz * dt;
          f.rx += f.wx * dt;
          f.ry += f.wy * dt;
          f.rz += f.wz * dt;
          if (f.y < f.rest) {
            f.y = f.rest;
            f.vy = Math.abs(f.vy) > 1.2 ? -f.vy * 0.32 : 0;
            f.vx *= 0.62;
            f.vz *= 0.62;
            f.wx *= 0.45;
            f.wy *= 0.6;
            f.wz *= 0.45;
          }
          if (!f.vy && Math.hypot(f.vx, f.vz) < 0.25) f.vx = f.vz = 0;
        }
        // Whatever has come to rest lies flat.
        if (f.y <= f.rest + 0.02) {
          const ease = Math.min(1, dt * 9),
            half = (a, to) => a + (Math.round((a - to) / Math.PI) * Math.PI + to - a) * ease;
          f.rx = half(f.rx, f.down);
          f.rz = half(f.rz, 0);
        }
        if (f.mesh.count < f.mesh.instanceMatrix.count) put(f.mesh, f.x, f.y, f.z, f.rx, f.ry, f.rz);
      }
      for (const m of [crates, planks, toasters, cones]) m.instanceMatrix.needsUpdate = true;
    },
  };
}
// The road ahead, painted on the tarmac: green to go, red to brake.
function trail(scene) {
  const COUNT = 22,
    shape = new T.Shape();
  for (const [i, [x, y]] of [[0, 0.95], [0.85, 0], [0.85, -0.55], [0, 0.4], [-0.85, -0.55], [-0.85, 0]].entries()) shape[i ? "lineTo" : "moveTo"](x, y);
  const mesh = new T.InstancedMesh(
    new T.ShapeGeometry(shape).rotateX(-Math.PI / 2),
    new T.MeshBasicMaterial({ transparent: true, opacity: 0.8, depthWrite: false, polygonOffset: true, polygonOffsetFactor: -2, polygonOffsetUnits: -2 }),
    COUNT,
  );
  mesh.frustumCulled = false;
  mesh.count = 0;
  scene.add(mesh);
  const at = new T.Object3D(),
    tone = new T.Color();
  return {
    clear: () => (mesh.count = 0),
    // `points` are { x, z, yaw, heat } with heat from 0 (go) to 1 (brake).
    draw(points) {
      mesh.count = Math.min(COUNT, points.length);
      points.slice(0, COUNT).forEach((p, i) => {
        at.position.set(p.x, 0.045, p.z);
        at.rotation.y = p.yaw;
        at.updateMatrix();
        mesh.setMatrixAt(i, at.matrix);
        const fade = Math.min(1, (COUNT - i) / 7);
        tone.setHSL(0.4 - 0.4 * Math.min(1, Math.max(0, p.heat)), 0.95, 0.5).multiplyScalar(1.25 * fade);
        mesh.setColorAt(i, tone);
      });
      mesh.instanceMatrix.needsUpdate = true;
      if (mesh.instanceColor) mesh.instanceColor.needsUpdate = true;
    },
  };
}

export function activities(scene, town, vehicle, life, api) {
  let storage;
  try {
    storage = localStorage;
  } catch {}
  const prefixed = {
    getItem: (k) => storage?.getItem((mode === "civilian" ? "" : mode + "-") + k),
    setItem: (k, v) => storage?.setItem((mode === "civilian" ? "" : mode + "-") + k, v),
  };
  const events = new Events({ mode, storage: prefixed, car: () => modelOf(life.garage.current.id), emit: hear }),
    supplies = cityChase ? new Supplies(supply) : null;
  const rings = events.nodes.map((n) => ({ n, light: beacon(scene, LIFE, 6.5, 8) })),
    aid = (supplies?.list ?? []).map((s) => ({ s, light: beacon(scene, s.colour, 7, 14) })),
    stopAt = beacon(scene, 0xffd23a, 7, 12),
    gates = [gateway(scene), gateway(scene)],
    props = yard(scene),
    arrows = trail(scene),
    fair = town.quarter;
  let board = null, // the place whose board is open
    pick = 0,
    cut = null, // { t, then, done }: a cut to black and back
    after = null, // the result card
    plan = null, // the road to the next stop
    planAge = 0,
    grid = [], // rivals' cars, built the first time there is a race
    rider = null,
    riders = [],
    pressed = 0, // how far in the punch pad is
    level = 0;

  // ---- Cars to race against --------------------------------------------------------
  function garage() {
    if (grid.length) return;
    for (const [id, tint] of [["apex", 0], ["pike", 1], ["brute", 2], ["legend", 1], ["bramley", 0]]) {
      const rig = forge(id),
        { colors } = modelOf(id);
      rig.paint.color.setHex(colors[tint % colors.length][1]);
      for (const b of rig.beams) b.color.setRGB(2.2, 2.1, 1.9);
      const root = new T.Group();
      root.add(rig.root);
      root.visible = false;
      scene.add(root);
      grid.push({ rig, root, tag: null });
    }
  }
  function name(car, text) {
    if (car.tag?.userData.text === text) return;
    if (car.tag) car.root.remove(car.tag);
    const c = document.createElement("canvas");
    c.width = 256;
    c.height = 64;
    const g = c.getContext("2d");
    g.font = "800 34px Barlow, Arial";
    const w = g.measureText(text).width + 30;
    g.fillStyle = "#0c1512d9";
    g.beginPath();
    g.roundRect(128 - w / 2, 8, w, 48, 9);
    g.fill();
    g.fillStyle = "#fff";
    g.textAlign = "center";
    g.fillText(text, 128, 44);
    const map = new T.CanvasTexture(c);
    map.colorSpace = T.SRGBColorSpace;
    car.tag = new T.Sprite(new T.SpriteMaterial({ map, transparent: true, depthWrite: false, toneMapped: false }));
    car.tag.scale.set(2.6, 0.65, 1);
    car.tag.position.y = 2.05;
    car.tag.userData.text = text;
    car.root.add(car.tag);
  }
  function drawRivals(run, camera) {
    grid.forEach((car, i) => {
      const r = run?.rivals[i];
      car.root.visible = !!r;
      if (!r) return;
      car.root.position.set(r.x, 0, r.z);
      car.root.rotation.y = r.yaw;
      name(car, r.name);
      const away = Math.hypot(camera.position.x - r.x, camera.position.z - r.z);
      car.tag.material.opacity = Math.max(0, Math.min(1, (away - 7) / 5, (95 - away) / 25));
      const slowing = r.speed < (r.was ?? r.speed) - 0.02;
      car.rig.light.color.setHex(slowing ? 0xffabb0 : 0xff2034).multiplyScalar(slowing ? 5 : 1.8);
      for (const w of car.rig.wheels) w.rotation.x -= ((r.speed - 0) * run.dt) / car.rig.radius;
      r.was = r.speed;
    });
  }

  // ---- What the rules tell us --------------------------------------------------------
  function hear(what, data) {
    if (what === "count") {
      flash(String(data));
      api.tone(440, 0.16);
      if (events.run.origin) town.track?.lights(6 - data * 2 + 1);
    }
    if (what === "go") {
      flash("GO", true);
      api.tone(880, 0.5);
      if (data.origin) town.track?.lights("go");
    }
    if (what === "prop") {
      props.knock(data, events.run.event.kind === "slalom");
      api.thud(events.run.event.kind === "slalom" ? 0.12 : 0.34);
    }
    if (what === "found") {
      api.say("That is the one · Take it to " + names.scrap);
      api.tone(660, 0.3);
    }
    if (what === "tipoff") {
      life.police.truce = false;
      life.police.cooldown = 0;
      if (!life.police.unit) life.police.start("Smuggling", "Night cargo", undefined, 110);
      api.say("Somebody talked · Police on the way");
    }
    if (what === "gate") {
      const { gate, run } = data;
      api.tone(gate.stop ? 620 : 740, 0.18);
      if (run.event.kind === "fare") {
        api.say(run.gate % 2 ? "“" + ["Step on it, please.", "Is this thing insured?", "Take the scenic route. Actually, don’t."][(run.gate >> 1) % 3] + "”" : "“" + ((run.bumps ?? 0) ? "My neck. My actual neck." : "Smoothest ride in " + world.city + ".") + "”");
      } else if (gate.stop) api.say((run.event.kind === "blue" ? "Dealt with · " : "Delivered · ") + (run.gates.length - run.gate) + " to go");
      if (gate.line && run.laps > 1) flash("LAP " + run.lap);
      plan = null;
    }
    if (what === "finish") ended(data);
    if (what === "clear") tidy();
  }
  function supply(s) {
    const { police, chase } = life;
    api.tone(880, 0.25);
    api.tone(1320, 0.35);
    if (s.effect === "repair") api.repair();
    if (s.effect === "boost") api.boost(10);
    if (s.effect === "stun") for (const u of police.units) u.stun = 7;
    if (s.effect === "heat" && chase) {
      chase.chased = Math.max(0, chase.chased - 45);
      chase.heat = Math.max(1, chase.heat - 1);
    }
    if (s.effect === "lose" && police.unit) {
      police.finish();
      const line = chase?.hear("lost");
      if (line) api.say(line);
    }
    flash(s.title.toUpperCase(), true);
  }

  // ---- Setting off, and what comes after -----------------------------------------------
  function dark(then, done) {
    cut = { t: 0, then, done };
    $("curtain").classList.add("on");
  }
  const closeBoard = () => {
    board = null;
    $("board").hidden = true;
    document.body.classList.remove("reading");
  };
  function open(node) {
    board = node;
    pick = 0;
    after = null;
    $("result").hidden = true;
    api.halt();
    document.body.classList.add("reading");
    const list = $("boardList");
    $("boardPlace").textContent = node.name;
    list.replaceChildren(
      ...node.list.map((e, i) => {
        const best = events.best[e.id],
          b = el("button", "offer");
        b.type = "button";
        b.append(el("kbd", "", String(i + 1)));
        const text = el("div");
        text.append(el("b", "", e.title), el("p", "", e.line), el("small", "", [target(e), record(e, best)].filter(Boolean).join("  ·  ")));
        const side = el("aside");
        side.append(el("strong", "", reward(e)));
        const m = el("i", best?.medal ?? "none");
        m.title = best?.medal ? best.medal + " medal" : "No medal yet";
        if (e.kind !== "ride") side.append(m);
        b.append(text, side);
        b.onclick = () => choose(i);
        b.onpointerenter = () => mark(i);
        return b;
      }),
    );
    mark(0);
    $("board").hidden = false;
  }
  const record = (e, best) => (!best ? "" : best.time ? "Best " + clock(best.time) : best.place ? "Best " + ordinal(best.place) : best.score ? "Best " + best.score : "");
  function mark(i) {
    pick = i;
    [...$("boardList").children].forEach((b, k) => b.classList.toggle("on", k === i));
  }
  function choose(i) {
    const event = board?.list[i];
    if (!event) return;
    if (life.police.unit && !life.police.custody) {
      closeBoard();
      return api.say("Lose the police first");
    }
    if (event.price && !life.ledger.pay(event.title, event.price)) return api.say("You need " + currency + event.price);
    closeBoard();
    begin(event);
  }
  let last = null;
  function begin(event) {
    last = event;
    after = null;
    $("result").hidden = true;
    dark(() => {
      const from = { x: vehicle.x, z: vehicle.z, yaw: vehicle.yaw },
        node = events.nodes.find((n) => n.list.includes(event));
      // Another go at a trip through town starts where the first one did.
      const run = events.begin(event, run0(event, node, from));
      props.clear();
      if (run.rivals.length) garage();
      if (event.kind === "strike") {
        const { tester } = fair;
        api.onFoot(new Walker(tester.x, tester.z, tester.yaw));
        level = pressed = 0;
      } else if (event.kind === "ride") fair.train.board();
      else {
        api.seat();
        if (run.grid) api.place(run.grid);
        else if (distance(node, from) > 25) api.place({ x: node.x, z: node.z, yaw: vehicle.yaw });
        api.halt();
      }
      if (event.kind === "fare" && !riders.length) riders = [0, 1, 2].map((k) => pedestrian(scene, "passenger" + k));
      plan = null;
      $("raceName").textContent = event.title;
      if (run.origin) town.track?.lights(0);
    });
  }
  const run0 = (event, node, from) => (distance(node, from) > 25 ? { x: node.x, z: node.z, yaw: from.yaw } : from);
  function ended(run) {
    const { result, event } = run;
    if (event.kind === "ride") return dark(() => (events.quit(), api.view()));
    if (result.pay) life.ledger.earn(event.title, result.pay);
    // The car belongs to the yard now.
    if (event.kind === "order" && result.won) api.handOver();
    after = { t: 0 };
    const card = $("result"),
      head = result.medal ? result.medal.toUpperCase() : result.won ? "NO MEDAL" : (result.reason ?? "OVER").toUpperCase();
    card.className = result.medal ?? "none";
    const rows = [];
    if (event.kind === "race" && result.won) rows.push(["Finished", ordinal(result.place)]);
    if (event.kind === "strike") rows.push(["Best punch", run.score]);
    else if (result.won) rows.push(["Time", clock(result.time)]);
    if (event.kind === "slalom" && result.won) rows.push(["Cones hit", run.hits]);
    if (["fare", "order"].includes(event.kind) && result.won) rows.push(["Bumps", run.bumps ?? 0]);
    if (run.targets && result.won && result.medal !== "gold" && event.kind !== "race") {
      const next = MEDALS.indexOf(result.medal ?? "none") - 1,
        aim = result.medal ? next : 2;
      if (run.targets[aim]) rows.push([MEDALS[aim][0].toUpperCase() + MEDALS[aim].slice(1) + " at", clock(run.targets[aim])]);
    }
    if (result.pay) rows.push(["Paid", currency + result.pay]);
    const table = el("dl");
    for (const [a, b] of rows) table.append(el("dt", "", a), el("dd", "", String(b)));
    const again = el("button", "", ""),
      go = el("button", "", "");
    again.append(el("kbd", "", "R"), "Again");
    go.append(el("kbd", "", "F"), "Carry on");
    again.onclick = () => begin(event);
    go.onclick = dismiss;
    const foot = el("footer");
    foot.append(again, go);
    card.replaceChildren(el("i", "disc"), el("small", "", event.title), el("h2", "", head), ...(result.record && result.won ? [el("em", "", "New best")] : []), table, foot);
    card.hidden = false;
    api.tone(result.medal ? 660 : 330, 0.3);
    if (result.medal) api.tone(result.medal === "gold" ? 990 : 830, 0.6);
    api.say(result.medal ? event.title + " · " + head[0] + head.slice(1).toLowerCase() + (result.pay ? " · +" + currency + result.pay : "") : event.title + " · " + (result.reason ?? "No medal"));
    if (run.origin) town.track?.lights(0);
  }
  function dismiss() {
    after = null;
    $("result").hidden = true;
    const { run } = events;
    if (run) events.quit();
  }
  function tidy() {
    for (const g of gates) g.hide();
    stopAt.hide();
    arrows.clear();
    for (const r of riders) r({ x: 0, z: 0, yaw: 0, steps: 0, progress: 0, remaining: 0, offset: 0, bob: 0, pose: "" }, false, 0);
    fair.tester.set(0);
    $("race").hidden = true;
    document.body.classList.remove("racing");
    town.track?.lights(0);
  }
  function flash(text, green = false) {
    const box = $("countdown");
    box.textContent = text;
    box.className = (green ? "go" : "") + (text.length > 6 ? " words" : "");
    void box.offsetWidth;
    box.classList.add("on");
  }

  // ---- The panel with the clock -----------------------------------------------------------
  const write = (id, text) => {
    const e = $(id);
    if (e.textContent !== text) e.textContent = text;
  };
  function panel(run) {
    const { event } = run,
      show = !!run && run.stage !== "over" && event.kind !== "ride" && !cut;
    $("race").hidden = !show;
    document.body.classList.toggle("racing", show);
    if (!show) return;
    write("raceLine", run.stage === "strike" ? "Punch " + Math.min(3, run.swings.length + 1) + " of 3" : headline(run));
    const race = event.kind === "race";
    $("racePlace").hidden = !race;
    if (race) {
      write("racePos", String(run.place || run.rivals.length + 1));
      write("raceOf", "/" + (run.rivals.length + 1));
    }
    const timed = run.stage !== "strike";
    $("raceClock").hidden = !timed;
    if (timed) {
      write("raceClock", clock(run.stage === "find" ? run.left : run.time));
      $("raceClock").classList.toggle("late", run.left !== null && run.left < 20);
    }
    const gate = run.gates[run.gate],
      away = gate && !run.road ? Math.round(run.road ? 0 : plan ? plan.left : distance(gate, api.me())) : 0;
    write("raceAway", away > 12 ? (away >= 1000 ? (away / 1000).toFixed(1) + " km" : away + " m") : "");
    const aims = $("raceAims"),
      list = race || !run.targets ? "" : run.targets.map((t, i) => MEDALS[i] + clock(t) + (run.time > t ? "x" : "")).join();
    if (aims.dataset.list !== list) {
      aims.dataset.list = list;
      aims.replaceChildren(
        ...(race || !run.targets ? [] : run.targets).map((t, i) => {
          const s = el("span", run.time > t ? "gone" : "", clock(t));
          s.style.setProperty("--medal", MEDAL[MEDALS[i]]);
          return s;
        }),
      );
    }
    if (race) {
      // Who is right in front, and by how much.
      const ahead = run.rivals.filter((r) => !r.done && r.s > run.s).sort((a, b) => a.s - b.s)[0],
        text = run.stage === "count" ? "" : ahead ? ahead.name + "  +" + Math.max(0.1, (ahead.s - run.s) / Math.max(8, api.me().v)).toFixed(1) + " s" : run.place === 1 ? "Leading" : "";
      write("raceAway", text);
    }
  }
  // The way to the next stop, worked out again now and then in case of a detour.
  function lead(run, me, dt) {
    const gate = run.gates[run.gate];
    if (run.road && run.stage !== "over") {
      const { road } = run,
        from = Math.round((run.s + run.origin) / road.step),
        list = [];
      let far = 0;
      for (let i = from + 3; i < from + 25 && (road.loop || i < road.pts.length - 1); i++) {
        far += road.step;
        const p = road.pick(i),
          n = road.pts.length,
          allowed = Math.sqrt(run.plan[road.loop ? ((i % n) + n) % n : Math.min(n - 1, i)] ** 2 + 2 * run.perf.stop * far),
          heat = (me.v * 1.04 - allowed) / 9 + 0.5;
        list.push({ x: p.x, z: p.z, yaw: p.yaw, heat });
      }
      return arrows.draw(list);
    }
    if (!gate?.stop || run.stage !== "run") return arrows.clear();
    planAge -= dt;
    if (!plan || planAge <= 0) {
      planAge = 0.8;
      const path = through({ x: me.x, z: me.z, yaw: me.yaw }, [gate]);
      plan = { path, left: path.length };
    }
    const list = [],
      ahead = Math.min(plan.path.length, 96);
    // From the car to wherever the road is, then along it.
    let start = 0,
      least = Infinity;
    for (let s = 0; s < Math.min(60, plan.path.length); s += 3) {
      const d = distance(plan.path.at(s), me);
      if (d < least) {
        least = d;
        start = s;
      }
    }
    plan.left = Math.max(distance(me, gate) * 0.9, plan.path.length - start);
    for (let s = start + 9; s < start + ahead && s < plan.path.length - 4; s += 5) {
      const p = plan.path.at(s),
        q = plan.path.at(Math.min(plan.path.length, s + 2));
      list.push({ x: p.x, z: p.z, yaw: Math.atan2(p.x - q.x, p.z - q.z), heat: 0 });
    }
    arrows.draw(list);
  }
  function markers(run, me, time) {
    const gate = run.gates[run.gate],
      going = run.stage === "run" || run.stage === "count";
    stopAt.hide();
    for (const g of gates) g.hide();
    if (!gate || !going) return;
    if (gate.stop) return stopAt.show(gate.x, gate.z, time, 1, me.eye);
    const half = run.event.kind === "slalom" ? 3.1 : run.origin ? 9.2 : 9;
    gates[0].show(gate, half, gate.line && run.gate === run.gates.length - 1 ? 0xffffff : 0xffc81e, 2.2);
    const next = run.gates[run.gate + 1];
    if (next) gates[1].show(next, half, 0x3a6fd0, 0.8);
  }
  function passengers(run, time) {
    if (run?.event.kind !== "fare") return;
    const i = Math.floor(run.gate / 2),
      gate = run.gates[i * 2];
    riders.forEach((draw, k) => {
      const waiting = k === i && run.gate % 2 === 0 && run.stage === "run" && gate;
      // On the nearest pavement, watching for the car.
      if (waiting && rider?.gate !== gate) {
        rider = { gate, x: gate.x, z: gate.z };
        search: for (let r = 5; r < 16; r += 0.7)
          for (let a = 0; a < 12; a++) {
            const x = gate.x + r * Math.cos(a * 0.5236),
              z = gate.z + r * Math.sin(a * 0.5236);
            if (road(x, z) || !town.walkable(x, z)) continue;
            Object.assign(rider, { x, z });
            break search;
          }
      }
      const at = rider ?? { x: 0, z: 0 };
      draw({ x: at.x, z: at.z, yaw: Math.atan2(at.x - vehicle.x, at.z - vehicle.z), steps: 0, progress: 0, remaining: 0, offset: 0, bob: 0, pose: "waiting" }, !!waiting, time);
    });
  }

  const wheel = new Set(["ArrowUp", "ArrowDown", "KeyW", "KeyS"]);
  return {
    events,
    get closed() {
      return events.closed;
    },
    get active() {
      return events.active;
    },
    // The car waits on the grid, behind the board and during a cut.
    get holding() {
      return !!board || !!cut || (!!events.run && (events.run.stage === "count" || ["strike", "ride"].includes(events.run.event.kind)));
    },
    get riding() {
      return events.run?.event.kind === "ride" && events.run.stage !== "over";
    },
    hint(w) {
      if (board || cut || after || events.run || cityChase || life.police.custody) return "";
      const at = w ?? vehicle,
        node = events.near(at, w ? 9 : 11);
      if (!node || (!w && api.me().v > 7)) return "";
      return node.name + " · " + (node.list.length === 1 ? node.list[0].title : node.list.length + " events");
    },
    use(w) {
      if (!this.hint(w)) return false;
      open(events.near(w ?? vehicle, w ? 9 : 11));
      return true;
    },
    key(code, repeat) {
      if (board) {
        const digit = /^(?:Digit|Numpad)([1-9])$/.exec(code);
        if (repeat) return true;
        if (digit) choose(+digit[1] - 1);
        else if (wheel.has(code)) mark((pick + (code === "ArrowUp" || code === "KeyW" ? -1 : 1) + board.list.length) % board.list.length);
        else if (code === "Enter" || code === "Space" || code === "KeyF") choose(pick);
        else if (code === "Escape" || code === "Backspace") closeBoard();
        else return !["KeyG", "KeyP", "KeyM"].includes(code);
        return true;
      }
      if (repeat) return false;
      const { run } = events;
      if (after && (code === "KeyF" || code === "Enter" || code === "Escape")) return dismiss(), true;
      if ((after || events.active) && code === "KeyR" && last && last.kind !== "ride") return begin(last), true;
      if (!run || run.stage === "over") return false;
      if (code === "Backspace") return events.fail("Left early"), true;
      if (run.stage === "strike" && ["Space", "KeyF", "KeyQ", "Enter"].includes(code)) {
        if (events.light > 0 && run.t >= 0.6) {
          life.punch();
          pressed = 1;
          const power = events.swing();
          if (power !== null) {
            level = power;
            flash(Math.round(power * 100) + "", power > 0.85);
            api.tone(300 + power * 800, 0.25);
            if (power > 0.95) api.tone(1560, 0.8);
          }
        }
        return true;
      }
      if (run.stage === "ride") {
        if (code === "Space") events.finish(3);
        return true;
      }
      return false;
    },
    // Rivals are solid.
    contact: (from, to) => (events.run?.rivals.length ? sweep(from, to, events.run.rivals) : undefined),
    bump: (other, closing) => events.bump(other?.rival ? other : null, closing),
    // Where the picture is taken from, during the ride and the punches.
    shot(cam) {
      const { run } = events;
      if (this.riding && !(cut && cut.t < 0.3)) {
        fair.train.ride(cam);
        return 78;
      }
      if (run?.stage === "strike") {
        const { x, z } = fair.tester;
        cam.position.set(x + 2.5, 2.05, z - 3.7);
        cam.lookAt(x - 0.15, 3.15, z + 1.6);
        return 66;
      }
      return 0;
    },
    update(dt, time, camera) {
      const me = { ...api.me(), eye: camera.position },
        { run } = events;
      if (cut) {
        const before = cut.t;
        cut.t += dt;
        if (before < 0.34 && cut.t >= 0.34) {
          cut.then?.();
          $("curtain").classList.remove("on");
        }
        if (cut.t > 0.7) cut = null;
      }
      if (run) run.dt = dt;
      if (!cut || cut.t > 0.34) {
        events.sense(me);
        events.update(dt, { ...me, chased: !!life.police.unit, busted: !!life.police.custody });
      }
      const now = events.run,
        far = (p) => Math.hypot(p.x - camera.position.x, p.z - camera.position.z);
      // The rings are out of the way while something is on.
      for (const { n, light } of rings) {
        const d = far(n);
        if (now || d > 330 || life.room) light.hide();
        else light.show(n.x, n.z, time, Math.min(1, (330 - d) / 80) * (0.55 + 0.45 * Math.min(1, d / 30)), camera.position);
      }
      if (supplies) {
        const chasing = life.chase?.stage !== "over" && !api.walker();
        supplies.update(dt, vehicle, chasing);
        if (life.chase?.stage === "ready") supplies.restart();
        for (const { s, light } of aid) far(s) > 420 ? light.hide() : light.show(s.x, s.z, time, s.wait ? 0.12 : 1, camera.position);
      }
      if (after && (after.t += dt) > 14) dismiss();
      if (now) {
        panel(now);
        markers(now, me, time);
        if (now.stage !== "over") lead(now, me, dt);
        else arrows.clear();
        if (now.stage === "strike" || (now.event.kind === "strike" && now.stage === "over")) {
          pressed = Math.max(0, pressed - dt * 3);
          fair.tester.set(now.stage === "strike" && now.t >= 0.6 ? events.light : level, Math.sin(pressed * Math.PI));
        }
        if (now.stage === "ride" && !cut && fair.train.done) events.finish(3);
      }
      passengers(events.run, time);
      props.draw(dt, events.run);
      drawRivals(events.run, camera);
    },
    reset() {
      if (board) closeBoard();
      after = cut = null;
      $("curtain").classList.remove("on");
      $("result").hidden = true;
      props.clear();
      if (events.run) events.quit();
      supplies?.restart();
    },
    // City Chase has places that help instead of events.
    supplies: supplies?.list ?? [],
  };
}
