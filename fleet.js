import * as T from "three";
import { BED, WATER, surface } from "./river.js";

const DROPS = 1100,
  FOAM = 260,
  TRAIL = 70;
// A pointed hull: `rows` are [z, half width, keel depth, deck height], bow first.
function shell(rows) {
  const ring = 9,
    pos = [],
    idx = [];
  for (const [z, w, keel, deck] of rows)
    for (let i = 0; i < ring; i++) {
      const u = (i / (ring - 1)) * 2 - 1, // port rail to starboard rail
        a = Math.abs(u);
      // A V below, with a hard chine where the side begins.
      const x = a < 0.6 ? (a / 0.6) * 0.86 * w : w * (0.86 + (0.14 * (a - 0.6)) / 0.4),
        y = a < 0.6 ? -keel + ((keel * 0.8) * a) / 0.6 : -keel * 0.2 + ((deck + keel * 0.2) * (a - 0.6)) / 0.4;
      pos.push(Math.sign(u) * x, y, z);
    }
  for (let j = 0; j < rows.length - 1; j++)
    for (let i = 0; i < ring - 1; i++) {
      const a = j * ring + i;
      idx.push(a, a + ring, a + 1, a + 1, a + ring, a + ring + 1);
    }
  // The transom.
  const last = (rows.length - 1) * ring;
  for (let i = 1; i < ring - 1; i++) idx.push(last, last + i + 1, last + i);
  const g = new T.BufferGeometry();
  g.setAttribute("position", new T.Float32BufferAttribute(pos, 3));
  g.setIndex(idx);
  const flat = g.toNonIndexed();
  flat.computeVertexNormals();
  return flat;
}

// Everything that belongs to boats: the hull that folds out from under the
// player's car, the police boats, spray, wakes, bubbles and the camera work of
// the dive.
export function fleet(scene, water) {
  const carbon = new T.MeshStandardMaterial({ color: 0x15191d, roughness: 0.36, metalness: 0.45, side: T.DoubleSide }),
    tube = new T.MeshStandardMaterial({ color: 0x2b3238, roughness: 0.62 }),
    steel = new T.MeshStandardMaterial({ color: 0xb9c1c6, roughness: 0.25, metalness: 0.85 }),
    strip = new T.MeshBasicMaterial({ color: 0xcdf23c }),
    port = new T.MeshBasicMaterial({ color: new T.Color(3, 0.1, 0.08) }),
    starboard = new T.MeshBasicMaterial({ color: new T.Color(0.1, 2.6, 0.4) });
  const part = (parent, geo, mat, x = 0, y = 0, z = 0, rx = 0, ry = 0, rz = 0) => {
    const m = new T.Mesh(geo, mat);
    m.position.set(x, y, z);
    m.rotation.set(rx, ry, rz);
    m.castShadow = true;
    m.receiveShadow = true;
    parent.add(m);
    return m;
  };
  // ---- The hull under the car ---------------------------------------------------
  const hull = new T.Group();
  hull.visible = false;
  scene.add(hull);
  const keel = new T.Group(),
    bow = new T.Group();
  hull.add(keel, bow);
  part(keel, shell([[-2.1, 1.02, 0.42, 0.2], [-1, 1.16, 0.5, 0.22], [0.6, 1.2, 0.46, 0.22], [2.5, 1.16, 0.36, 0.22]]), carbon);
  part(bow, shell([[-1.75, 0.04, -0.16, 0.36], [-1.5, 0.3, 0.02, 0.34], [-1.05, 0.62, 0.2, 0.3], [-0.5, 0.88, 0.34, 0.25], [0.15, 1.04, 0.43, 0.2]]), carbon);
  const deck = new T.Shape([[0, 1.72], [0.31, 1.46], [0.63, 1.02], [0.89, 0.48], [1.04, -0.16], [-1.04, -0.16], [-0.89, 0.48], [-0.63, 1.02], [-0.31, 1.46]].map(([x, y]) => new T.Vector2(x, y)));
  // The foredeck takes the colour of the car.
  const enamel = new T.MeshPhysicalMaterial({ color: 0xffffff, roughness: 0.28, metalness: 0.25, clearcoat: 1, clearcoatRoughness: 0.06, side: T.DoubleSide });
  part(bow, new T.ShapeGeometry(deck).rotateX(-Math.PI / 2), enamel, 0, 0.27, 0);
  for (const s of [-1, 1]) {
    part(bow, new T.BoxGeometry(0.022, 0.03, 1.8), strip, s * 0.665, 0.285, -0.63, 0, s * 0.43);
    part(bow, new T.SphereGeometry(0.045, 10, 8), s > 0 ? starboard : port, s * 0.4, 0.31, -1.02);
  }
  // Side floats swing out from under the sills.
  const wings = [-1, 1].map((s) => {
    const arm = new T.Group();
    arm.position.set(s * 0.92, 0.2, 0.1);
    const body = new T.Group();
    body.position.x = s * 0.36;
    arm.add(body);
    part(body, new T.CapsuleGeometry(0.235, 3.3, 8, 18).rotateX(Math.PI / 2), tube);
    part(body, new T.ConeGeometry(0.2, 0.7, 16).rotateX(-Math.PI / 2), tube, 0, 0.02, -2.12);
    part(body, new T.BoxGeometry(0.02, 0.05, 3.2), strip, s * 0.235, 0.05, 0);
    for (const z of [-1.1, 0.2, 1.4]) part(arm, new T.BoxGeometry(0.42, 0.06, 0.16), steel, s * 0.14, 0.03, z);
    hull.add(arm);
    return { arm, s };
  });
  // Twin water jets at the back.
  const jets = new T.Group();
  hull.add(jets);
  for (const s of [-1, 1]) {
    part(jets, new T.CylinderGeometry(0.2, 0.25, 0.75, 20).rotateX(Math.PI / 2), steel, s * 0.48, 0.02, 0.1);
    part(jets, new T.TorusGeometry(0.21, 0.016, 8, 28), strip, s * 0.48, 0.02, 0.48);
    part(jets, new T.BoxGeometry(0.06, 0.42, 0.5), carbon, s * 0.82, 0.05, 0.05);
  }
  part(jets, new T.BoxGeometry(1.8, 0.07, 0.5), carbon, 0, 0.26, 0.05);

  // ---- Police boats --------------------------------------------------------------
  const white = new T.MeshStandardMaterial({ color: 0xeef1f3, roughness: 0.4, side: T.DoubleSide }),
    navy = new T.MeshStandardMaterial({ color: 0x14305f, roughness: 0.5, side: T.DoubleSide }),
    pane = new T.MeshStandardMaterial({ color: 0x0c141b, roughness: 0.08, metalness: 0.6 }),
    skin = new T.MeshStandardMaterial({ color: 0xc08e6d, roughness: 0.8 }),
    vest = new T.MeshStandardMaterial({ color: 0xd8f03a, roughness: 0.8 }),
    uniform = new T.MeshStandardMaterial({ color: 0x141a24, roughness: 0.9 });
  const lettering = document.createElement("canvas");
  lettering.width = 512;
  lettering.height = 96;
  const pen = lettering.getContext("2d");
  pen.fillStyle = "#14305f";
  pen.fillRect(0, 0, 512, 96);
  for (let i = 0; i < 22; i++) {
    pen.fillStyle = i % 2 ? "#d8f03a" : "#1f56b8";
    pen.fillRect(i * 24, 70, 24, 26);
  }
  pen.fillStyle = "#fff";
  pen.font = "900 60px Arial";
  pen.textAlign = "center";
  pen.fillText("POLICE", 256, 57);
  const name = new T.CanvasTexture(lettering);
  name.colorSpace = T.SRGBColorSpace;
  const livery = new T.MeshStandardMaterial({ map: name, roughness: 0.5 });
  const soft = document.createElement("canvas");
  soft.width = soft.height = 64;
  const c2 = soft.getContext("2d"),
    fade = c2.createRadialGradient(32, 32, 0, 32, 32, 32);
  fade.addColorStop(0, "#fff");
  fade.addColorStop(0.25, "#ffffff70");
  fade.addColorStop(1, "#ffffff00");
  c2.fillStyle = fade;
  c2.fillRect(0, 0, 64, 64);
  const glow = new T.CanvasTexture(soft);
  function patrolBoat() {
    const g = new T.Group();
    g.visible = false;
    part(g, shell([[-3.5, 0.05, -0.35, 0.95], [-3.1, 0.42, -0.02, 0.92], [-2.3, 0.92, 0.3, 0.84], [-1.2, 1.2, 0.46, 0.74], [0.5, 1.3, 0.46, 0.68], [2.9, 1.25, 0.38, 0.66]]), navy);
    part(g, new T.BoxGeometry(2.3, 0.08, 4.1), white, 0, 0.56, 0.85);
    const front = new T.Shape([[0, 3.3], [0.46, 2.95], [0.92, 2.2], [1.16, 1.15], [-1.16, 1.15], [-0.92, 2.2], [-0.46, 2.95]].map(([x, y]) => new T.Vector2(x, y)));
    part(g, new T.ShapeGeometry(front).rotateX(-Math.PI / 2), white, 0, 0.8, 0);
    // Rubbing strake, cabin, windows and the arch with the blue lights.
    for (const s of [-1, 1]) {
      part(g, new T.CapsuleGeometry(0.11, 4.2, 6, 12).rotateX(Math.PI / 2), tube, s * 1.28, 0.68, 0.75);
      const plate = part(g, new T.PlaneGeometry(2.2, 0.42), livery, s * 1.302, 0.4, 0.9, 0, (s * Math.PI) / 2);
      plate.rotation.x = 0;
      part(g, new T.BoxGeometry(0.06, 0.85, 1.2), pane, s * 0.79, 1.4, -0.15);
      part(g, new T.BoxGeometry(0.07, 1.25, 0.1), white, s * 0.95, 1.75, 1.25);
    }
    part(g, new T.BoxGeometry(1.6, 0.55, 1.7), white, 0, 0.85, -0.1);
    part(g, new T.BoxGeometry(1.52, 0.8, 0.06), pane, 0, 1.42, -0.86, 0.42);
    part(g, new T.BoxGeometry(1.75, 0.09, 1.75), white, 0, 1.86, -0.02);
    part(g, new T.BoxGeometry(2, 0.12, 0.2), white, 0, 2.35, 1.25);
    const blue = [-1, 1].map((s) => {
      const m = new T.MeshBasicMaterial({ color: 0x0a1a66 });
      part(g, new T.BoxGeometry(0.62, 0.17, 0.24), m, s * 0.5, 2.5, 1.25).castShadow = false;
      return m;
    });
    part(g, new T.SphereGeometry(0.06, 8, 6), port, -0.95, 1.0, -2.1);
    part(g, new T.SphereGeometry(0.06, 8, 6), starboard, 0.95, 1.0, -2.1);
    for (const s of [-1, 1]) {
      part(g, new T.BoxGeometry(0.42, 0.62, 0.5), uniform, s * 0.45, 0.95, 3.05);
      part(g, new T.BoxGeometry(0.16, 0.9, 0.26), uniform, s * 0.45, 0.2, 3.1);
    }
    // Two officers, one at the wheel and one with a rifle.
    const crew = [[-0.32, 0.5], [0.45, 1.75]].map(([x, z], i) => {
      const o = new T.Group();
      o.position.set(x, 0.6, z);
      g.add(o);
      for (const s of [-1, 1]) part(o, new T.CapsuleGeometry(0.085, 0.58, 4, 8), uniform, s * 0.11, 0.38, 0);
      part(o, new T.CapsuleGeometry(0.21, 0.38, 6, 12), vest, 0, 1.02, 0).scale.z = 0.72;
      part(o, new T.SphereGeometry(0.135, 14, 12), skin, 0, 1.5, 0);
      part(o, new T.CylinderGeometry(0.15, 0.145, 0.1, 16), uniform, 0, 1.6, 0);
      part(o, new T.BoxGeometry(0.2, 0.02, 0.12), uniform, 0, 1.56, -0.16);
      for (const s of [-1, 1]) part(o, new T.CapsuleGeometry(0.058, 0.46, 4, 8), uniform, s * 0.25, 1.06, -0.2, i ? -1.45 : -1.1);
      if (i) {
        part(o, new T.BoxGeometry(0.05, 0.09, 0.62), carbon, 0.1, 1.3, -0.42);
        part(o, new T.CylinderGeometry(0.016, 0.016, 0.42, 8).rotateX(Math.PI / 2), carbon, 0.1, 1.32, -0.9);
        part(o, new T.BoxGeometry(0.035, 0.17, 0.06), carbon, 0.1, 1.2, -0.48);
      }
      return o;
    });
    const halo = new T.Sprite(new T.SpriteMaterial({ map: glow, color: 0x2f5cff, blending: T.AdditiveBlending, depthWrite: false, transparent: true }));
    halo.position.set(0, 2.5, 1.25);
    halo.scale.set(5.5, 3.6, 1);
    g.add(halo);
    g.userData = { blue, crew, halo };
    scene.add(g);
    return g;
  }
  const squad = [0, 1, 2, 3].map(() => null);

  // ---- Spray, foam and bubbles: soft discs facing the camera -----------------------
  function discs(count, fragment, blending = T.NormalBlending) {
    const g = new T.InstancedBufferGeometry().copy(new T.PlaneGeometry(1, 1));
    const at = new T.InstancedBufferAttribute(new Float32Array(count * 4), 4),
      look = new T.InstancedBufferAttribute(new Float32Array(count * 2), 2);
    g.setAttribute("at", at);
    g.setAttribute("look", look);
    g.instanceCount = count;
    const uniforms = { light: { value: 1 } };
    const mesh = new T.Mesh(
      g,
      new T.ShaderMaterial({
        transparent: true,
        depthWrite: false,
        blending,
        uniforms,
        vertexShader: `attribute vec4 at;attribute vec2 look;varying vec2 st,kind;
          void main(){st=uv-.5;kind=look;vec4 p=modelViewMatrix*vec4(at.xyz,1.);p.xy+=position.xy*at.w;gl_Position=projectionMatrix*p;}`,
        fragmentShader: `varying vec2 st,kind;uniform float light;
          float h(vec2 p){return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5);}
          float n(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(h(i),h(i+vec2(1,0)),f.x),mix(h(i+vec2(0,1)),h(i+1.),f.x),f.y);}
          void main(){${fragment}}`,
      }),
    );
    mesh.frustumCulled = false;
    mesh.renderOrder = 6;
    mesh.userData.noReflection = true;
    scene.add(mesh);
    return { mesh, at, look, uniforms, list: [], next: 0, count };
  }
  const spray = discs(
      DROPS,
      // Torn sheets of drops, not smoke: hard noise with holes in it.
      `float e=length(st);vec2 q=st*9.+kind.y*57.;float torn=n(q)*.5+n(q*2.7+3.)*.32+n(q*6.1+7.)*.18;
       float a=smoothstep(.38,.62,torn+.34*(1.-e*2.2)-.12)*(1.-smoothstep(.3,.5,e))*kind.x;
       gl_FragColor=vec4(vec3(.8,.87,.88)*light*(.8+.35*torn),a);`,
    ),
    bubbles = discs(
      FOAM,
      `float e=length(st);float rim=smoothstep(.5,.42,e)*(.25+.75*smoothstep(.2,.46,e));
       float spot=smoothstep(.16,.0,length(st-vec2(-.16,.17)));gl_FragColor=vec4(vec3(.5,.86,.84)*light*(rim+spot*1.6),(rim*.5+spot)*kind.x);`,
    );
  const any = () => Math.random() - 0.5;
  const drop = (pool, d) => (pool.list[pool.next++ % pool.count] = d);
  function splash({ x, z, power }) {
    // A crown that stands up round the car, and a column in the middle.
    for (let i = 0; i < 420 * power; i++) {
      const a = Math.random() * 6.283,
        column = i % 4 === 0,
        out = (column ? 0.8 : 3 + Math.random() * 4.5) * power;
      drop(spray, {
        x: x + Math.cos(a) * (column ? 0.6 : 1.7), y: WATER + 0.1, z: z + Math.sin(a) * (column ? 0.6 : 2.3),
        vx: Math.cos(a) * out, vy: (column ? 7.5 + Math.random() * 5 : 4 + Math.random() * 5) * power, vz: Math.sin(a) * out,
        size: 0.12 + Math.random() * (column ? 0.75 : 0.5), grow: 0.6, life: 1 + Math.random() * 0.8, t: 0, fall: 12, a: 0.6 + 0.4 * Math.random(), seed: Math.random(),
      });
    }
    // Mist hangs about a little longer.
    for (let i = 0; i < 16 * power; i++)
      drop(spray, { x: x + any() * 5, y: WATER + 0.3 + Math.random(), z: z + any() * 6, vx: any() * 2, vy: 0.8, vz: any() * 2, size: 1.2 + Math.random() * 1.2, grow: 0.9, life: 0.9 + 0.5 * Math.random(), t: 0, fall: 3, a: 0.14, seed: Math.random() });
  }
  function settle(pool, dt, floor) {
    const { at, look, list } = pool;
    for (let i = 0; i < pool.count; i++) {
      const p = list[i];
      if (!p) continue;
      p.t += dt;
      p.vy -= p.fall * dt;
      p.x += p.vx * dt;
      p.y += p.vy * dt;
      p.z += p.vz * dt;
      p.size += p.grow * dt * 0.6;
      const u = p.t / p.life;
      if (u >= 1 || floor(p)) {
        list[i] = undefined;
        at.setXYZW(i, 0, -50, 0, 0);
        look.setXY(i, 0, 0);
        continue;
      }
      at.setXYZW(i, p.x, p.y, p.z, p.size);
      look.setXY(i, p.a * Math.min(1, p.t * 12) * (1 - u) ** 0.8, p.seed);
    }
    at.needsUpdate = look.needsUpdate = true;
  }

  // ---- Wakes ------------------------------------------------------------------------
  // A ribbon on the surface behind every boat, wider and fainter as it ages.
  function wake() {
    const g = new T.BufferGeometry(),
      at = new T.BufferAttribute(new Float32Array(TRAIL * 2 * 3), 3),
      tone = new T.BufferAttribute(new Float32Array(TRAIL * 2 * 3), 3);
    g.setAttribute("position", at);
    g.setAttribute("tone", tone);
    g.setIndex(Array.from({ length: TRAIL - 1 }, (_, i) => [0, 1, 2, 2, 1, 3].map((k) => i * 2 + k)).flat());
    const uniforms = spray.uniforms;
    const mesh = new T.Mesh(
      g,
      new T.ShaderMaterial({
        transparent: true,
        depthWrite: false,
        side: T.DoubleSide,
        uniforms,
        vertexShader: "attribute vec3 tone;varying vec3 k;varying vec2 w;void main(){k=tone;w=position.xz;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}",
        fragmentShader: `varying vec3 k;varying vec2 w;uniform float light;
          float h(vec2 p){return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5);}
          float n(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(h(i),h(i+vec2(1,0)),f.x),mix(h(i+vec2(0,1)),h(i+1.),f.x),f.y);}
          void main(){
            float e=abs(k.x),churn=n(w*2.3)*.5+n(w*6.1)*.32+n(w*15.)*.18;
            // White water in the middle near the stern, two crests further back.
            float middle=smoothstep(.62,.1,e)*smoothstep(.55,0.,k.y),arms=smoothstep(.16,.0,abs(e-.84))*(1.-k.y);
            float a=(middle*1.15+arms*.75)*smoothstep(.28,.66,churn+.16*(1.-k.y))*k.z;
            gl_FragColor=vec4(vec3(.76,.83,.84)*light,clamp(a,0.,.85));}`,
      }),
    );
    mesh.frustumCulled = false;
    mesh.renderOrder = 4;
    mesh.userData.noReflection = true;
    scene.add(mesh);
    const line = [];
    return (boat, dt, clock, rough) => {
      for (const p of line) p.t += dt;
      while (line.length && line.at(-1).t > 5.5) line.pop();
      if (boat) {
        const stern = { x: boat.x + Math.sin(boat.yaw) * 2.1, z: boat.z + Math.cos(boat.yaw) * 2.1 };
        const head = line[0];
        if (head && Math.hypot(head.x - stern.x, head.z - stern.z) > 25) line.length = 0;
        if (!line.length || Math.hypot(line[0].x - stern.x, line[0].z - stern.z) > 0.9) line.unshift({ ...stern, yaw: boat.yaw, v: Math.min(1, Math.abs(boat.speed) / 14), t: 0 });
        if (line.length > TRAIL) line.length = TRAIL;
      }
      mesh.visible = line.length > 1;
      if (!mesh.visible) return;
      for (let i = 0; i < TRAIL; i++) {
        const p = line[Math.min(i, line.length - 1)],
          age = p.t / 5.5,
          half = 0.9 + 4.6 * age ** 0.8 * (0.4 + 0.6 * p.v);
        for (const s of [0, 1]) {
          const x = p.x + (s ? 1 : -1) * half * Math.cos(p.yaw),
            z = p.z - (s ? 1 : -1) * half * Math.sin(p.yaw);
          at.setXYZ(i * 2 + s, x, surface(x, z, clock, rough).y + 0.045, z);
          tone.setXYZ(i * 2 + s, s * 2 - 1, age, p.v * (1 - age) ** 1.2);
        }
      }
      at.needsUpdate = tone.needsUpdate = true;
    };
  }
  const wakes = [0, 1, 2, 3].map(wake);

  // ---- Under the surface ------------------------------------------------------------
  // Sunlight comes down in slanted shafts that drift and flicker.
  const beam = new T.InstancedBufferGeometry().copy(new T.PlaneGeometry(1, 1).translate(0, -0.5, 0));
  const rays = 16,
    where = new Float32Array(rays * 4);
  for (let i = 0; i < rays; i++) {
    const a = i * 2.4,
      r = 1.5 + 8 * Math.sqrt((i + 0.5) / rays);
    where.set([Math.cos(a) * r, Math.sin(a) * r, 0.5 + 1.3 * ((i * 0.618) % 1), i * 1.7], i * 4);
  }
  beam.setAttribute("at", new T.InstancedBufferAttribute(where, 4));
  beam.instanceCount = rays;
  const depths = { clock: { value: 0 }, centre: { value: new T.Vector3() }, lean: { value: new T.Vector2() }, light: { value: 1 } };
  const shafts = new T.Mesh(
    beam,
    new T.ShaderMaterial({
      transparent: true,
      depthWrite: false,
      side: T.DoubleSide,
      blending: T.AdditiveBlending,
      uniforms: depths,
      vertexShader: `attribute vec4 at;uniform vec3 centre;uniform vec2 lean;varying vec2 st;varying float seed;
        void main(){st=uv;seed=at.w;float down=-position.y;
          vec3 top=vec3(centre.x+at.x,${WATER.toFixed(2)},centre.z+at.y);
          vec3 p=top+vec3(lean.x,-1.,lean.y)*down*6.8;
          vec3 across=normalize(cross(vec3(lean.x,-1.,lean.y),cameraPosition-p));
          p+=across*position.x*at.z*(1.+.8*down);gl_Position=projectionMatrix*viewMatrix*vec4(p,1.);}`,
      fragmentShader: `varying vec2 st;varying float seed;uniform float clock,light;
        void main(){float e=1.-abs(st.x*2.-1.);float flick=(.55+.45*sin(clock*1.3+seed*2.)*sin(clock*.7+seed))*smoothstep(1.,.86,st.y);
          float a=e*e*pow(st.y,1.5)*flick*.2*light;gl_FragColor=vec4(vec3(.32,.95,.82)*a,1.);}`,
    }),
  );
  shafts.frustumCulled = false;
  shafts.visible = false;
  shafts.renderOrder = 7;
  shafts.userData.noReflection = true;
  scene.add(shafts);
  // Silt hanging in the water.
  const silt = discs(220, `float e=length(st);gl_FragColor=vec4(vec3(.42,.62,.5)*light,(1.-smoothstep(.1,.5,e))*kind.x);`);
  for (let i = 0; i < silt.count; i++) {
    silt.at.setXYZW(i, any() * 22, WATER - 0.4 - Math.random() * 6, any() * 22, 0.02 + 0.045 * Math.random());
    silt.look.setXY(i, 0.12 + 0.35 * Math.random(), 0);
  }
  silt.mesh.visible = false;

  let throwing = 0,
    breath = 0;
  const dim = new T.Color();
  return {
    splash,
    // The hull: `k` is how far it is out.
    hull(car, rig, k) {
      hull.visible = k > 0.01;
      enamel.color.setHex(car.userData.paint);
      const { wheels } = rig;
      // The wheels lie down flat into their arches to make room.
      const lie = Math.min(1, k * 2.2);
      for (const w of wheels) {
        const s = Math.sign(w.position.x),
          home = (w.userData.dry ??= w.position.y);
        w.rotation.order = "YXZ";
        w.rotation.z = -s * lie * 1.35;
        w.position.y = home + lie * 0.13;
      }
      if (!hull.visible) return;
      hull.position.copy(car.position);
      hull.rotation.copy(car.rotation);
      const step = (from, to) => {
        const t = Math.max(0, Math.min(1, (k - from) / (to - from)));
        return t * t * (3 - 2 * t);
      };
      keel.position.y = 0.34 - 0.16 * step(0, 0.45);
      keel.scale.set(0.8 + 0.2 * step(0.05, 0.5), 0.12 + 0.88 * step(0, 0.45), 1);
      const b = step(0.35, 0.85);
      bow.position.set(0, 0.2, -0.9 - 1.25 * b);
      bow.scale.setScalar(0.55 + 0.45 * b);
      const w = step(0.3, 0.8);
      for (const { arm, s } of wings) {
        arm.rotation.z = s * (1 - w) * -2.1;
        arm.scale.setScalar(0.35 + 0.65 * w);
        arm.visible = w > 0.02;
      }
      const j = step(0.55, 1);
      jets.position.set(0, 0.14, 1.75 + 0.95 * j);
      jets.scale.setScalar(0.4 + 0.6 * j);
    },
    // Every frame: who is on the water, and how light it is.
    update(dt, clock, { me, police = [], light = 1, rough = 0, sinking = false, unfolding = false, under = false, time = 0 }) {
      shafts.visible = silt.mesh.visible = under;
      if (under) {
        const { x, z } = hull.userData.at;
        depths.centre.value.set(x, 0, z);
        depths.clock.value = clock;
        depths.light.value = silt.uniforms.light.value = 0.08 + light;
        const { x: sx, y: sy, z: sz } = water.direction.value;
        depths.lean.value.set(-sx, -sz).multiplyScalar(Math.min(0.55, 0.5 / Math.max(0.3, sy)));
        silt.mesh.position.set(x, 0, z);
      }
      spray.uniforms.light.value = 0.1 + 0.95 * light;
      bubbles.uniforms.light.value = 0.35 + 0.8 * light;
      const boats = [...(me ? [me] : []), ...police];
      for (let i = 0; i < 6; i++) {
        const b = boats[i];
        // The foam ring in the water's own shader.
        if (b) water.boats.value[i].set(b.x, b.z, b.yaw, 1 + Math.min(1, Math.abs(b.speed) / 16));
        else water.boats.value[i].w = 0;
      }
      wakes[0](me, dt, clock, rough);
      police.slice(0, 3).forEach((b, i) => wakes[i + 1](b, dt, clock, rough));
      for (let i = police.length; i < 3; i++) wakes[i + 1](null, dt, clock, rough);
      // Spray off the bow and the jets, the faster the more.
      throwing += dt;
      if (throwing > 0.03) {
        throwing = 0;
        for (const b of boats) {
          const v = Math.min(1, (Math.abs(b.speed) - 3) / 17);
          if (v <= 0) continue;
          const s = Math.sin(b.yaw),
            c = Math.cos(b.yaw);
          for (const side of [-1, 1])
            for (let n = 0; n < 5; n++) {
              const back = -0.9 + Math.random() * 1.5,
                out = 1.25;
              drop(spray, {
                x: b.x + side * out * c + back * s, y: WATER + 0.08, z: b.z - side * out * s + back * c,
                vx: side * c * (2 + 3.4 * v) - s * b.speed * 0.55 + any(), vy: 0.9 + 2.5 * v * Math.random(), vz: -side * s * (2 + 3.4 * v) - c * b.speed * 0.55 + any(),
                size: 0.06 + 0.24 * v * Math.random(), grow: 0.8, life: 0.3 + 0.35 * Math.random(), t: 0, fall: 8, a: 0.28 + 0.34 * v, seed: Math.random(),
              });
            }
          if (Math.random() < 0.7) drop(spray, { x: b.x + s * 3 + any(), y: WATER + 0.15, z: b.z + c * 3 + any(), vx: s * 4 + any(), vy: 1 + 2.4 * v * Math.random(), vz: c * 4 + any(), size: 0.12 + 0.24 * v, grow: 0.9, life: 0.5, t: 0, fall: 6, a: 0.4 * v, seed: Math.random() });
        }
      }
      settle(spray, dt, (p) => p.y < WATER - 0.25 && p.vy < 0);
      breath += dt;
      if ((sinking || unfolding) && me === undefined && breath > 0.02) {
        breath = 0;
        const { x, y, z } = hull.userData.at ?? { x: 0, y: -50, z: 0 };
        for (let n = 0; n < (unfolding ? 2 : 3); n++)
          drop(bubbles, { x: x + any() * 1.9, y: y + 0.3 + Math.random() * 0.9, z: z + any() * 4.2, vx: any() * 0.5, vy: 1.1 + Math.random() * 1.3, vz: any() * 0.5, size: 0.04 + 0.16 * Math.random() ** 2, grow: 0.05, life: 3, t: 0, fall: -0.4, a: 0.85, seed: Math.random() });
      }
      settle(bubbles, dt, (p) => p.y > WATER - 0.15);
      // Police boats ride the same swell.
      police.slice(0, 4).forEach((b, i) => {
        const g = (squad[i] ??= patrolBoat());
        const w = surface(b.x, b.z, clock, rough),
          s = Math.sin(b.yaw),
          c = Math.cos(b.yaw),
          plane = Math.min(1, b.speed / 22);
        g.visible = true;
        g.position.set(b.x, w.y - 0.02 + 0.16 * plane, b.z);
        g.rotation.set((-w.sx * s - w.sz * c) * (1 + b.speed * 0.05) + 0.075 * plane + 0.02 * Math.sin(clock * 7 + i) * plane, b.yaw, (w.sx * c - w.sz * s) * (1 + b.speed * 0.04) + (b.spin ?? 0) * 0.2 * plane, "YXZ");
        g.userData.blue.forEach((m, j) => {
          const on = b.active && Math.sin(time * 13 + j * Math.PI + i) > -0.1 && Math.sin(time * 52) > -0.6;
          if (!j) g.userData.halo.material.opacity = b.active ? (Math.sin(time * 13 + i) > 0 ? 0.85 : 0.3) * (1.15 - 0.75 * light) : 0;
          m.color.copy(on ? dim.setRGB(0.5, 1.3, 9) : dim.setRGB(0.02, 0.05, 0.3));
        });
      });
      for (let i = police.length; i < 4; i++) if (squad[i]) squad[i].visible = false;
    },
    // Where the car is, for the bubbles.
    at: (p) => (hull.userData.at = p),
    // The shots of the dive. Returns { x, y, z, look:{x,y,z}, fov }.
    shot(sea, vehicle) {
      const { plan, mode, t } = sea,
        n = plan.normal,
        side = { x: -n.z, z: n.x },
        { hit } = plan;
      const place = (out, along, y) => ({ x: hit.x + n.x * out + side.x * along, z: hit.z + n.z * out + side.z * along, y });
      const me = { x: vehicle.x, y: sea.y + 0.7, z: vehicle.z };
      if (mode === "glide" || mode === "fall") {
        // Out over the river, looking back: the railing bursts towards you.
        const e = mode === "fall" ? Math.min(1, t) : 0;
        const p = place(13.5 + e * 2, 6.5 - e * 2.5, 0.9 - e * 1.5);
        return { ...p, look: me, fov: 44 - e * 4 };
      }
      const a = Math.atan2(n.x, n.z) + 0.75;
      if (mode === "sink") {
        if (t < 0.7) return { x: me.x + side.x * 8.5 + n.x * 5.5, y: WATER + 1.5, z: me.z + side.z * 8.5 + n.z * 5.5, look: { ...me, y: WATER + 0.9 }, fov: 50 };
        // Under the surface, drifting down with it.
        const r = 8.4 - t * 0.5,
          b = a + t * 0.1;
        return { x: me.x + Math.sin(b) * r, y: Math.max(BED + 1, Math.min(WATER - 0.9, me.y + 0.4 - t * 0.25)), z: me.z + Math.cos(b) * r, look: me, fov: 50 };
      }
      if (mode === "turn") {
        // Around the front while the hull comes out.
        const u = t / 2.7,
          b = vehicle.yaw + Math.PI - 1.25 + u * 1.05,
          r = 6.3 - 0.7 * Math.sin(u * Math.PI);
        return { x: me.x + Math.sin(b) * r, y: me.y - 0.5 + u * 0.7, z: me.z + Math.cos(b) * r, look: { ...me, y: me.y - 0.2 }, fov: 48 };
      }
      const b = vehicle.yaw + Math.PI - 0.62;
      return { x: me.x + Math.sin(b) * 8.2, y: WATER + 0.75, z: me.z + Math.cos(b) * 8.2, look: { ...me, y: Math.max(WATER + 0.5, me.y) }, fov: 50 };
    },
  };
}
