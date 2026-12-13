import * as T from "three";
import { TessellateModifier } from "three/addons/modifiers/TessellateModifier.js";
import { bend } from "./damage.js";

// ---- Bodywork ---------------------------------------------------------------
// `own` is a point of the car before anything hit it, in the car's frame, and
// `harm` is how badly it was hit, from 0 to 1. Both drive the look of the metal.
const noise = `
  float shard(vec3 p){return fract(sin(dot(p,vec3(12.9898,78.233,37.719)))*43758.5453);}
  float crumple(vec3 p){
    vec3 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);
    return mix(mix(mix(shard(i),shard(i+vec3(1,0,0)),f.x),mix(shard(i+vec3(0,1,0)),shard(i+vec3(1,1,0)),f.x),f.y),
      mix(mix(shard(i+vec3(0,0,1)),shard(i+vec3(1,0,1)),f.x),mix(shard(i+vec3(0,1,1)),shard(i+vec3(1,1,1)),f.x),f.y),f.z);
  }`;
// One dent per car in traffic, bent in the vertex shader: where it is (x, z),
// how deep, and the direction it was pushed.
const bendHere = `
  own=position;
  harm=0.;
  if(dent.z>.001){
    vec2 push=vec2(sin(dent.w),cos(dent.w)),from=position.xz-dent.xy;
    float inward=dot(from,push),along=dot(from,vec2(-push.y,push.x));
    float reach=.4+.8*dent.z,zone=.45+1.05*dent.z;
    harm=max(0.,1.-max(0.,inward)/zone)*exp(-pow(along/reach,2.))*exp(-pow((position.y-.62)/.75,2.));
    float buckle=crumple(position*6.5)-.5,by=(.05+.5*dent.z)*pow(harm,1.25)*(1.+.95*buckle);
    transformed.xz+=push*by+vec2(-push.y,push.x)*by*.28*buckle;
    transformed.y+=dent.z*harm*(position.y>.5?.17*sin(inward*7.5+along*1.4)+.12*buckle:-.05);
    harm*=.3+.7*dent.z;
  }`;
export function dentable(material, { instanced = false, glass = false } = {}) {
  const before = material.onBeforeCompile?.bind(material);
  material.onBeforeCompile = (shader, renderer) => {
    before?.(shader, renderer);
    shader.vertexShader =
      (instanced ? "attribute vec4 dent;" + noise : "attribute vec3 ownAt;attribute float harmAt;") +
      "varying vec3 own;varying float harm;\n" +
      shader.vertexShader.replace(
        "#include <begin_vertex>",
        "#include <begin_vertex>\n" + (instanced ? bendHere : "own=ownAt;harm=harmAt;"),
      );
    shader.fragmentShader =
      noise +
      "varying vec3 own;varying float harm;\n" +
      shader.fragmentShader
        .replace(
          "#include <color_fragment>",
          "#include <color_fragment>\nfloat torn=0.;\nif(harm>.015){\n" +
            (glass
              ? `float web=min(abs(crumple(own*9.)-.5),abs(crumple(own*17.+3.)-.5));
                 torn=smoothstep(.05,.0,web)*smoothstep(.04,.2,harm)+.35*smoothstep(.2,.7,harm)*crumple(own*60.);
                 diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.62,.68,.7),clamp(torn,0.,.9));`
              : `float coarse=crumple(own*vec3(11.,24.,11.)),fine=crumple(own*vec3(60.,130.,60.));
                 float scrape=smoothstep(.6,.8,crumple(own*vec3(14.,230.,14.))+.2*harm)*smoothstep(.45,.7,coarse+.3*harm)*smoothstep(.05,.3,harm);
                 torn=smoothstep(.5,.78,.8*min(harm,1.)+.7*(coarse-.5)+.2*(fine-.5));
                 diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.4,.39,.38),scrape*.75);
                 diffuseColor.rgb=mix(diffuseColor.rgb,mix(vec3(.045,.043,.042),vec3(.3,.29,.28),fine),torn);
                 diffuseColor.rgb*=1.-.45*smoothstep(.25,.9,harm)*coarse;`) +
            "\n}",
        )
        .replace(
          "#include <normal_fragment_begin>",
          `#include <normal_fragment_begin>
          if(harm>.015){
            vec3 fold=normalize(cross(dFdx(vViewPosition),dFdy(vViewPosition)));
            vec3 dimple=vec3(crumple(own*15.),crumple(own*15.+7.),crumple(own*15.+19.))-.5;
            normal=normalize(mix(normal,fold,smoothstep(.02,.3,harm)*.85)+dimple*.55*harm);
          }`,
        )
        .replace(
          "#include <metalnessmap_fragment>",
          "#include <metalnessmap_fragment>\nroughnessFactor=mix(roughnessFactor,.68,clamp(torn,0.,1.));",
        )
        .replace(
          "#include <lights_physical_fragment>",
          "#include <lights_physical_fragment>\n#ifdef USE_CLEARCOAT\nmaterial.clearcoat*=1.-clamp(torn+.4*harm,0.,1.);\n#endif",
        );
  };
  material.customProgramCacheKey = () => "dent" + instanced + glass + (before ? material.uuid : "");
  return material;
}

// Bends the player's car. Fine enough to fold, and it keeps every original
// point, so a repair gives back the exact same car.
export function bodyshop(car, wheels) {
  const turning = new Set(wheels.flatMap((w) => [w, ...w.children]));
  const split = new TessellateModifier(0.17, 5),
    panels = [],
    seen = new Map();
  car.updateMatrixWorld(true);
  const home = new T.Matrix4().copy(car.matrixWorld).invert();
  car.traverse((mesh) => {
    if (!mesh.isMesh || turning.has(mesh) || mesh.material.isShaderMaterial) return;
    const flat = mesh.geometry.index ? mesh.geometry.toNonIndexed() : mesh.geometry.clone();
    for (const name of Object.keys(flat.attributes)) if (!["position", "normal", "uv"].includes(name)) flat.deleteAttribute(name);
    const geometry = split.modify(flat);
    const at = new T.Matrix4().multiplyMatrices(home, mesh.matrixWorld);
    const position = geometry.attributes.position,
      p = new T.Vector3(),
      own = new Float32Array(position.count * 3);
    for (let i = 0; i < position.count; i++) p.fromBufferAttribute(position, i).applyMatrix4(at).toArray(own, i * 3);
    geometry.setAttribute("ownAt", new T.BufferAttribute(own, 3));
    geometry.setAttribute("harmAt", new T.BufferAttribute(new Float32Array(position.count), 1));
    mesh.geometry = geometry;
    const { material } = mesh;
    if (!seen.has(material))
      seen.set(material, material.isMeshStandardMaterial ? dentable(material, { glass: material.color.getHex() === 0x05070b }) : material);
    panels.push({ geometry, own, start: position.array.slice(), back: at.clone().invert() });
  });
  return (dents) => {
    const p = new T.Vector3();
    for (const { geometry, own, start, back } of panels) {
      const { position, harmAt } = geometry.attributes;
      for (let i = 0; i < position.count; i++) {
        const x = own[i * 3],
          y = own[i * 3 + 1],
          z = own[i * 3 + 2];
        let harm = 0;
        for (const d of dents) {
          const inward = (x - d.x) * d.nx + (z - d.z) * d.nz,
            along = (z - d.z) * d.nx - (x - d.x) * d.nz;
          harm = Math.max(
            harm,
            Math.max(0, 1 - Math.max(0, inward) / (0.45 + 1.05 * d.power)) *
              Math.exp(-((along / (0.4 + 0.8 * d.power)) ** 2) - ((y - 0.62) / 0.75) ** 2) *
              (0.3 + 0.7 * d.power),
          );
        }
        harmAt.array[i] = harm;
        if (harm < 0.003) position.setXYZ(i, start[i * 3], start[i * 3 + 1], start[i * 3 + 2]);
        else {
          p.copy(bend({ x, y, z }, dents)).applyMatrix4(back);
          position.setXYZ(i, p.x, p.y, p.z);
        }
      }
      position.needsUpdate = harmAt.needsUpdate = true;
      geometry.computeBoundingSphere();
    }
  };
}

// The bodywork ahead of the windscreen, for the view from the driver's seat.
// It shares its corners and paint with the car, so every dent shows there too.
export function bonnet(car, wheels, limit = 1) {
  const group = new T.Group(),
    turning = new Set(wheels);
  for (const mesh of car.children) {
    const own = mesh.isMesh && !turning.has(mesh) && mesh.geometry.attributes.ownAt;
    if (!own) continue;
    // The windscreen and roof are part of the cockpit already.
    let top = 0;
    for (let i = 0; i < own.count; i++) top = Math.max(top, own.getY(i));
    if (top > limit) continue;
    const ahead = [];
    for (let i = 0; i < own.count; i += 3)
      if (Math.max(own.getZ(i), own.getZ(i + 1), own.getZ(i + 2)) < -1.12) ahead.push(i, i + 1, i + 2);
    if (!ahead.length) continue;
    const g = new T.BufferGeometry();
    for (const [name, attribute] of Object.entries(mesh.geometry.attributes)) g.setAttribute(name, attribute);
    g.setIndex(ahead);
    const part = new T.Mesh(g, mesh.material);
    part.position.copy(mesh.position);
    part.quaternion.copy(mesh.quaternion);
    part.scale.copy(mesh.scale);
    part.receiveShadow = true;
    // Its outline moves with every crash.
    part.frustumCulled = false;
    group.add(part);
  }
  return group;
}

// ---- What a crash leaves behind ---------------------------------------------
const PIECES = 260,
  PUFFS = 70,
  MARKS = 700;
export function aftermath(scene) {
  const root = new T.Group();
  scene.add(root);
  // Broken glass, plastic and paint. It flies, bounces and then stays there.
  const shape = new T.BufferGeometry();
  shape.setAttribute("position", new T.Float32BufferAttribute([-0.6, 0, -0.4, 0.7, 0.04, -0.2, 0.1, 0.12, 0.6, -0.6, 0, -0.4, 0.1, 0.12, 0.6, -0.2, -0.08, 0.5], 3));
  shape.computeVertexNormals();
  const litter = new T.InstancedMesh(
    shape,
    new T.MeshStandardMaterial({ roughness: 0.3, metalness: 0.25, side: T.DoubleSide }),
    PIECES,
  );
  litter.castShadow = true;
  const spark = new T.InstancedMesh(new T.BoxGeometry(0.018, 0.018, 0.2), new T.MeshBasicMaterial({ color: new T.Color(9, 4.2, 1.1) }), 60);
  const blank = new T.Matrix4().makeScale(0, 0, 0);
  for (const mesh of [litter, spark]) {
    mesh.frustumCulled = false;
    for (let i = 0; i < mesh.count; i++) mesh.setMatrixAt(i, blank);
    root.add(mesh);
  }
  for (let i = 0; i < PIECES; i++) litter.setColorAt(i, new T.Color(0));
  const pieces = [],
    sparks = [],
    puffs = [];
  let nextPiece = 0,
    nextSpark = 0,
    nextPuff = 0,
    nextMark = 0,
    moving = false;

  // Smoke and dust are soft discs that always face the camera.
  const disc = new T.InstancedBufferGeometry().copy(new T.PlaneGeometry(1, 1));
  const puffAt = new T.InstancedBufferAttribute(new Float32Array(PUFFS * 4), 4),
    puffLook = new T.InstancedBufferAttribute(new Float32Array(PUFFS * 3), 3);
  disc.setAttribute("at", puffAt);
  disc.setAttribute("look", puffLook);
  disc.instanceCount = PUFFS;
  const daylight = { value: 1 };
  const smoke = new T.Mesh(
    disc,
    new T.ShaderMaterial({
      transparent: true,
      depthWrite: false,
      uniforms: { daylight },
      vertexShader: `attribute vec4 at;attribute vec3 look;varying vec2 st;varying vec3 kind;
        void main(){st=uv-.5;kind=look;vec4 p=viewMatrix*vec4(at.xyz,1.);p.xy+=position.xy*at.w;gl_Position=projectionMatrix*p;}`,
      fragmentShader: `varying vec2 st;varying vec3 kind;uniform float daylight;
        float h(vec2 p){return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5);}
        float n(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(h(i),h(i+vec2(1,0)),f.x),mix(h(i+vec2(0,1)),h(i+1.),f.x),f.y);}
        void main(){
          float c=cos(kind.y),s=sin(kind.y);vec2 q=mat2(c,s,-s,c)*st;
          float body=1.-smoothstep(.12,.5,length(st)+.26*(n(q*5.+kind.y)+.5*n(q*11.+kind.y)-.75));
          float tone=mix(.05,.62,kind.z)*(.75+.5*n(q*4.+2.+kind.y))*mix(.12,1.,daylight);
          gl_FragColor=vec4(vec3(tone),body*kind.x);}`,
    }),
  );
  smoke.frustumCulled = false;
  smoke.renderOrder = 5;
  root.add(smoke);

  // Rubber on the road.
  const rubber = new T.BufferGeometry(),
    corners = new Float32Array(MARKS * 12),
    dark = new Float32Array(MARKS * 8);
  rubber.setAttribute("position", new T.BufferAttribute(corners, 3));
  rubber.setAttribute("ink", new T.BufferAttribute(dark, 2));
  rubber.setIndex(Array.from({ length: MARKS }, (_, i) => [0, 1, 2, 2, 1, 3].map((k) => i * 4 + k)).flat());
  const tracks = new T.Mesh(
    rubber,
    new T.ShaderMaterial({
      transparent: true,
      depthWrite: false,
      side: T.DoubleSide,
      polygonOffset: true,
      polygonOffsetFactor: -2,
      polygonOffsetUnits: -6,
      vertexShader:
        "attribute vec2 ink;varying vec2 tone;void main(){tone=ink;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}",
      fragmentShader:
        "varying vec2 tone;void main(){float edge=1.-smoothstep(.6,1.,abs(tone.y));gl_FragColor=vec4(vec3(.006),tone.x*edge);}",
    }),
  );
  tracks.frustumCulled = false;
  root.add(tracks);

  const any = () => Math.random() - 0.5;
  const place = new T.Object3D(),
    tone = new T.Color();
  return {
    // `normal` points from the struck thing to the car.
    burst({ at, normal }, closing, colors) {
      const force = Math.min(1, closing / 18),
        many = Math.round(16 + 92 * force);
      for (let i = 0; i < many; i++) {
        const glass = i % 3 === 0,
          size = glass ? 0.018 + 0.025 * Math.random() : 0.03 + 0.11 * Math.random() ** 3;
        const spread = any() * 5.5 * (0.35 + force),
          out = any() * 6 * force;
        const slot = nextPiece++ % PIECES;
        pieces[slot] = {
          x: at.x + any() * 0.8,
          y: 0.35 + Math.random() * 0.6,
          z: at.z + any() * 0.8,
          vx: -normal.z * spread + normal.x * out,
          vy: 1 + Math.random() * 4 * force,
          vz: normal.x * spread + normal.z * out,
          turn: [any() * 6, any() * 6, any() * 6],
          spin: any() * 22,
          size,
          rest: false,
        };
        litter.setColorAt(slot, tone.setHex(glass ? 0xc9e2e6 : i % 3 === 1 ? 0x101214 : colors[i % colors.length]));
      }
      litter.instanceColor.needsUpdate = true;
      moving = true;
      this.scrape(at, normal, Math.round(8 + 34 * force), 2 + 6 * force);
      for (let i = 0; i < 4 + 7 * force; i++)
        this.puff({ x: at.x + any(), y: 0.5 + Math.random() * 0.5, z: at.z + any() }, 0.6, 0.34 * (0.4 + force), any() * 2, any() * 2);
    },
    scrape(at, normal, many = 5, pace = 4) {
      for (let i = 0; i < many; i++)
        sparks[nextSpark++ % 60] = {
          x: at.x,
          y: 0.3 + Math.random() * 0.4,
          z: at.z,
          vx: normal.x * Math.random() * pace - normal.z * any() * pace * 1.7,
          vy: 0.6 + Math.random() * pace * 0.45,
          vz: normal.z * Math.random() * pace + normal.x * any() * pace * 1.7,
          life: 0.28 + Math.random() * 0.4,
        };
    },
    // `light` 0 is oil smoke, 1 is steam and dust.
    puff(p, light, alpha, vx = 0, vz = 0) {
      puffs[nextPuff++ % PUFFS] = { ...p, light, alpha, vx, vz, age: 0, span: 1.7 + Math.random() * 1.3, turn: Math.random() * 6 };
    },
    // Rubber from one tyre, between two frames.
    skid(from, to, strength) {
      const dx = to.x - from.x,
        dz = to.z - from.z,
        l = Math.hypot(dx, dz);
      if (l < 0.015 || l > 3) return;
      const w = 0.12 / l,
        i = nextMark++ % MARKS;
      corners.set(
        [from.x - dz * w, 0.016, from.z + dx * w, from.x + dz * w, 0.016, from.z - dx * w, to.x - dz * w, 0.016, to.z + dx * w, to.x + dz * w, 0.016, to.z - dx * w],
        i * 12,
      );
      dark.set([strength, -1, strength, 1, strength, -1, strength, 1], i * 8);
      rubber.attributes.position.needsUpdate = rubber.attributes.ink.needsUpdate = true;
    },
    update(dt, day) {
      daylight.value = day;
      if (moving) {
        moving = false;
        for (let i = 0; i < pieces.length; i++) {
          const p = pieces[i];
          if (p.rest) continue;
          moving = true;
          p.vy -= 9.8 * dt;
          p.x += p.vx * dt;
          p.y += p.vy * dt;
          p.z += p.vz * dt;
          if (p.y < 0.03) {
            p.y = 0.03;
            p.vy = Math.abs(p.vy) * 0.28;
            p.vx *= 0.55;
            p.vz *= 0.55;
            p.spin *= 0.5;
            p.rest = Math.hypot(p.vx, p.vz) < 0.25;
            if (p.rest) p.turn = [Math.random() * 0.5, p.turn[1], Math.random() * 0.4];
          }
          p.turn[0] += p.spin * dt;
          p.turn[1] += p.spin * 0.6 * dt;
          place.position.set(p.x, p.y, p.z);
          place.rotation.set(...p.turn);
          place.scale.setScalar(p.size);
          place.updateMatrix();
          litter.setMatrixAt(i, place.matrix);
        }
        litter.instanceMatrix.needsUpdate = true;
      }
      let lit = false;
      for (let i = 0; i < sparks.length; i++) {
        const s = sparks[i];
        if (!s || s.life < -1) continue;
        lit = true;
        s.life -= dt;
        if (s.life <= 0) {
          s.life = -2;
          spark.setMatrixAt(i, blank);
          continue;
        }
        s.vy -= 9.8 * dt;
        s.x += s.vx * dt;
        s.y = Math.max(0.02, s.y + s.vy * dt);
        s.z += s.vz * dt;
        place.position.set(s.x, s.y, s.z);
        place.lookAt(s.x + s.vx, s.y + s.vy, s.z + s.vz);
        place.scale.setScalar(Math.min(1, s.life * 4));
        place.updateMatrix();
        spark.setMatrixAt(i, place.matrix);
      }
      if (lit) spark.instanceMatrix.needsUpdate = true;
      spark.visible = lit;
      let foggy = false;
      for (let i = 0; i < puffs.length; i++) {
        const p = puffs[i];
        p.age += dt;
        const t = p.age / p.span;
        if (t >= 1) {
          puffLook.setX(i, 0);
          continue;
        }
        foggy = true;
        p.x += (p.vx + 0.25) * dt;
        p.y += (0.95 - 0.4 * t) * dt;
        p.z += p.vz * dt;
        puffAt.setXYZW(i, p.x, p.y, p.z, 0.45 + 1.9 * t);
        puffLook.setXYZ(i, p.alpha * Math.min(1, t * 7) * (1 - t) ** 1.3, p.turn + t * 0.7, p.light);
      }
      smoke.visible = foggy;
      puffAt.needsUpdate = puffLook.needsUpdate = true;
    },
    clear() {
      pieces.length = sparks.length = puffs.length = 0;
      nextPiece = nextSpark = nextPuff = nextMark = 0;
      puffLook.array.fill(0);
      for (const mesh of [litter, spark]) {
        for (let i = 0; i < mesh.count; i++) mesh.setMatrixAt(i, blank);
        mesh.instanceMatrix.needsUpdate = true;
      }
      dark.fill(0);
      rubber.attributes.ink.needsUpdate = true;
    },
  };
}
