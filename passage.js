import * as T from "three";
import { pedestrian } from "./pedestrian.js";
import { bushplane } from "./bushplane.js";
import { groundMaterial } from "./flight-materials.js";
import { flightSky } from "./flight-sky.js";
import { makeCar } from "./car.js";

// The flight nobody knows about: off a dirt strip, up through the clouds next
// to a man without a name, and down again where a taxi is waiting. Four shots,
// `frame` returns true once it is over.
const SHOTS = [4.4, 5.6, 9, 7.4];
export const FLIGHT = SHOTS.reduce((a, b) => a + b);
export function passage() {
  const scene = new T.Scene(),
    camera = new T.PerspectiveCamera(50, 1, 0.04, 5000),
    sun = new T.DirectionalLight(0xffc386, 4.1);
  sun.position.set(-0.94, 0.205, -0.16).normalize();
  scene.add(sun, new T.HemisphereLight(0xc4dfff, 0x8890a9, 1.3));
  const mat = (color, roughness = 0.8, metalness = 0) => new T.MeshStandardMaterial({ color, roughness, metalness });
  const cube = new T.BoxGeometry();
  const make = (parent, m, x, y, z, w, h, d, geo = cube) => {
    const o = new T.Mesh(geo, m);
    o.position.set(x, y, z);
    o.scale.set(w, h, d);
    parent.add(o);
    return o;
  };
  // ---- Two coasts and the sea between them ----------------------------------------
  const field = groundMaterial(false);
  make(scene, field, 0, -1.02, 330, 5000, 2, 1200);
  make(scene, field, 0, -1.02, -2800, 5000, 2, 1400);
  const sea = new T.MeshStandardMaterial({ color: 0x0c3242, roughness: 0.24, metalness: 0.1 });
  sea.onBeforeCompile = (s) => {
    s.vertexShader = "varying vec3 spot;\n" + s.vertexShader.replace("#include <begin_vertex>", "#include <begin_vertex>\nspot=(modelMatrix*vec4(position,1.)).xyz;");
    s.fragmentShader =
      "varying vec3 spot;\n" +
      s.fragmentShader.replace(
        "#include <normal_fragment_maps>",
        `
        vec2 q=spot.xz;
        float far=1./(1.+length(vViewPosition)*.006);
        vec2 n=vec2(sin(q.x*.31+q.y*.17)+.7*sin(q.x*.9-q.y*.6)+.5*sin(q.y*2.1+q.x*1.3),cos(q.y*.27-q.x*.12)+.7*cos(q.y*.8+q.x*.5)+.5*cos(q.x*2.3-q.y*1.1));
        normal=normalize(normal+(viewMatrix*vec4(n.x*.06*far,0.,n.y*.06*far,0.)).xyz);`,
      );
  };
  make(scene, sea, 0, -1.6, -1180, 6000, 2, 2000);
  const sand = mat(0xc9b183, 1);
  for (const z of [-262, -2110]) make(scene, sand, 0, -1.04, z, 5000, 2, 34);
  const dirt = mat(0x9a7c55, 1),
    rut = mat(0x7c6242, 1),
    flare = new T.MeshBasicMaterial({ color: new T.Color(4, 2.2, 0.7) });
  for (const z of [0, -2360]) {
    make(scene, dirt, 0, -0.02, z, 16, 0.06, 430);
    for (const x of [-1.6, 1.6]) make(scene, rut, x, 0.012, z, 0.8, 0.02, 430);
    for (let i = -10; i <= 10; i++) for (const s of [-1, 1]) make(scene, flare, s * 8.6, 0.16, z + i * 20, 0.16, 0.3, 0.16);
  }
  // Trees, the tin hangar, and a few houses a long way off.
  let seed = 11;
  const r = () => ((seed = (seed * 16807) % 2147483647) / 2147483647);
  const crown = new T.InstancedMesh(new T.IcosahedronGeometry(1, 1), mat(0x40592e, 1), 900),
    trunk = new T.InstancedMesh(new T.CylinderGeometry(0.14, 0.2, 1, 7), mat(0x55402b, 1), 900),
    at = new T.Object3D(),
    tint = new T.Color();
  for (let i = 0; i < 900; i++) {
    const end = i % 2 ? -2400 : 60,
      side = r() < 0.5 ? -1 : 1,
      x = side * (20 + r() ** 2 * 420),
      z = end + (r() - 0.5) * 520,
      h = 3 + r() * 4;
    at.rotation.set(0, r() * 6, 0);
    at.position.set(x, h * 0.35, z);
    at.scale.set(1, h * 0.8, 1);
    at.updateMatrix();
    trunk.setMatrixAt(i, at.matrix);
    at.position.y = h * 0.92;
    at.scale.set(h * 0.42, h * 0.46, h * 0.42);
    at.updateMatrix();
    crown.setMatrixAt(i, at.matrix);
    crown.setColorAt(i, tint.setHSL(0.24 + r() * 0.06, 0.4, 0.62 + r() * 0.3));
  }
  scene.add(crown, trunk);
  for (const m of [crown, trunk]) m.frustumCulled = false;
  const tin = new T.Mesh(new T.CylinderGeometry(9, 9, 26, 26, 1, false, Math.PI / 2, Math.PI).rotateX(Math.PI / 2).rotateZ(-Math.PI / 2), mat(0x8d979a, 0.5, 0.5));
  tin.material.side = T.DoubleSide;
  tin.position.set(-34, 0, 34);
  scene.add(tin);
  for (let i = 0; i < 70; i++) make(scene, mat([0xd8c7a4, 0xb98f6b, 0xc9c3b6][i % 3], 0.95), (r() - 0.5) * 900, 3, -2560 - r() * 260, 7 + r() * 9, 6 + r() * 12, 7 + r() * 9);
  // ---- The plane ---------------------------------------------------------------------
  const plane = bushplane();
  scene.add(plane.root);
  const shadow = new T.Mesh(
    new T.PlaneGeometry(17, 13),
    new T.ShaderMaterial({
      transparent: true, depthWrite: false, uniforms: { fade: { value: 1 } },
      vertexShader: "varying vec2 p;void main(){p=position.xy;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}",
      fragmentShader: "varying vec2 p;uniform float fade;void main(){float hull=length(p/vec2(1.1,6.));float wing=length(vec2(p.x/8.2,(p.y-.5)/1.3));gl_FragColor=vec4(.01,.012,.016,fade*.6*(1.-smoothstep(.5,1.1,min(hull,wing))));}",
    }),
  );
  shadow.rotation.x = -Math.PI / 2;
  scene.add(shadow);
  // Dust behind the wheels.
  const puffs = Array.from({ length: 26 }, () => {
    const m = new T.Mesh(new T.PlaneGeometry(1, 1), new T.MeshBasicMaterial({ color: 0xcfb58b, transparent: true, depthWrite: false, opacity: 0 }));
    m.material.alphaMap = (() => {
      const c = document.createElement("canvas");
      c.width = c.height = 32;
      const p = c.getContext("2d"),
        g = p.createRadialGradient(16, 16, 0, 16, 16, 16);
      g.addColorStop(0, "#fff");
      g.addColorStop(1, "#000");
      p.fillStyle = g;
      p.fillRect(0, 0, 32, 32);
      return new T.CanvasTexture(c);
    })();
    scene.add(m);
    return m;
  });
  // ---- Inside, next to him --------------------------------------------------------------
  const cabin = new T.Group();
  scene.add(cabin);
  {
    const trim = mat(0x2b2c2d, 0.7),
      panel = mat(0x191b1d, 0.55, 0.2),
      hide = mat(0x4a382a, 0.8),
      white = mat(0xcfccc0, 0.5, 0.2),
      steel = mat(0x7f868a, 0.4, 0.7);
    make(cabin, panel, 0, 1.78, -1.86, 1.62, 0.5, 0.12).rotation.x = -0.18;
    make(cabin, trim, 0, 2.05, -1.94, 1.66, 0.06, 0.34);
    const face = document.createElement("canvas");
    face.width = 1024;
    face.height = 320;
    const p = face.getContext("2d");
    p.fillStyle = "#151719";
    p.fillRect(0, 0, 1024, 320);
    for (let i = 0; i < 12; i++) {
      const x = 90 + (i % 6) * 165 + (i % 6 > 2 ? 22 : 0),
        y = i < 6 ? 88 : 230;
      p.fillStyle = "#050607";
      p.beginPath();
      p.arc(x, y, 58, 0, 7);
      p.fill();
      p.lineWidth = 5;
      p.strokeStyle = "#54595c";
      p.stroke();
      if (i === 1) {
        p.save();
        p.beginPath();
        p.arc(x, y, 52, 0, 7);
        p.clip();
        p.fillStyle = "#2f7fb8";
        p.fillRect(x - 60, y - 60, 120, 62);
        p.fillStyle = "#7a5631";
        p.fillRect(x - 60, y + 2, 120, 60);
        p.fillStyle = "#fff";
        p.fillRect(x - 30, y, 60, 4);
        p.restore();
        continue;
      }
      p.strokeStyle = "#e9e6d6";
      for (let k = 0; k < 24; k++) {
        const a = (k / 24) * Math.PI * 2,
          l = k % 4 ? 46 : 40;
        p.lineWidth = k % 4 ? 2 : 4;
        p.beginPath();
        p.moveTo(x + Math.cos(a) * l, y + Math.sin(a) * l);
        p.lineTo(x + Math.cos(a) * 52, y + Math.sin(a) * 52);
        p.stroke();
      }
      p.strokeStyle = i % 3 ? "#ffb13b" : "#ff5a3b";
      p.lineWidth = 5;
      const a = i * 1.7 + 0.6;
      p.beginPath();
      p.moveTo(x, y);
      p.lineTo(x + Math.cos(a) * 40, y + Math.sin(a) * 40);
      p.stroke();
    }
    const map = new T.CanvasTexture(face);
    map.colorSpace = T.SRGBColorSpace;
    map.anisotropy = 8;
    const dials = new T.Mesh(new T.PlaneGeometry(1.5, 0.47), new T.MeshStandardMaterial({ map, roughness: 0.4, emissive: 0xffffff, emissiveMap: map, emissiveIntensity: 0.35 }));
    dials.position.set(0, 1.79, -1.795);
    dials.rotation.x = -0.18;
    cabin.add(dials);
    // Pillars, roof, sides and the bonnet outside.
    for (const s of [-1, 1]) {
      const post = make(cabin, trim, s * 0.8, 2.45, -1.98, 0.07, 0.96, 0.09);
      post.rotation.x = 0.5;
      make(cabin, white, s * 0.88, 1.5, -0.6, 0.05, 1.1, 2.9);
      make(cabin, trim, s * 0.87, 2.08, -0.6, 0.08, 0.06, 2.9);
      make(cabin, trim, s * 0.86, 2.4, -0.82, 0.06, 0.7, 0.09);
      make(cabin, white, s * 0.8, 2.83, -0.6, 0.14, 0.14, 2.9);
      make(cabin, hide, s * 0.42, 1.28, -0.62, 0.52, 0.12, 0.5);
      make(cabin, hide, s * 0.42, 1.62, -0.36, 0.5, 0.62, 0.1).rotation.x = -0.1;
      // Two sets of controls.
      make(cabin, steel, s * 0.42, 1.72, -1.62, 0.04, 0.04, 0.42);
      const yoke = make(cabin, panel, s * 0.42, 1.74, -1.4, 0.15, 0.15, 0.15, new T.TorusGeometry(1, 0.12, 10, 26, Math.PI * 1.2).rotateZ(Math.PI * 0.9));
      yoke.name = "yoke";
    }
    make(cabin, trim, 0, 2.45, -2.02, 0.045, 0.96, 0.06).rotation.x = 0.5;
    make(cabin, white, 0, 2.9, -0.6, 1.7, 0.06, 2.9);
    make(cabin, steel, 0, 1.62, -1.6, 0.16, 0.2, 0.3);
    for (const [x, c] of [[-0.05, 0xd8d8d8], [0, 0x2050c8], [0.05, 0xc82020]]) make(cabin, mat(c, 0.4), x, 1.77, -1.52, 0.03, 0.05, 0.05);
    const cowl = make(cabin, mat(0xd8d5ca, 0.42, 0.25), 0, 1.72, -3.3, 0.62, 0.6, 1.5, new T.SphereGeometry(1, 30, 18));
    cowl.name = "cowl";
    const blur = make(cabin, new T.MeshBasicMaterial({ color: 0x14171a, transparent: true, opacity: 0.12, depthWrite: false, side: T.DoubleSide }), 0, 1.7, -4.72, 1.34, 1.34, 1, new T.CircleGeometry(1, 40));
    blur.renderOrder = 3;
  }
  const left = -1, // in a plane the pilot always sits on the left
    pilot = pedestrian(cabin, "smuggler", { keen: 0 }),
    him = { steps: 0, progress: 0, remaining: 0, offset: 0, bob: 0, x: left * 0.42, z: -0.62, yaw: 0, pose: "seated", lift: 0.84 };
  const cabLight = new T.PointLight(0xffb570, 1.6, 4, 1.6);
  cabLight.position.set(0.1, 2.3, -1.1);
  cabin.add(cabLight);
  const taxi = makeCar(scene);
  taxi.set("taxi", 0xffffff);
  taxi.car.position.set(5.6, 0, -2443);
  taxi.car.rotation.y = -0.5 + Math.PI;
  const ease = (t) => T.MathUtils.smoothstep(t, 0, 1);
  let render,
    was = 0;
  return {
    paint: (color) => taxi.set("taxi", color),
    get talking() {
      return him.talking;
    },
    set talking(v) {
      him.talking = v;
    },
    // Which of the four it is, and how far in.
    shot(t) {
      let i = 0;
      while (i < SHOTS.length - 1 && t >= SHOTS[i]) t -= SHOTS[i++];
      return [i, t];
    },
    frame(renderer, total) {
      const dt = Math.min(0.1, Math.max(0, total - was));
      was = total;
      const [i, t] = this.shot(total),
        p = plane.root;
      plane.spin(dt, i === 3 ? Math.max(0.25, 1 - t / 7) : 1);
      const inside = i === 2;
      p.visible = !inside;
      cabin.visible = inside;
      taxi.car.visible = i === 3;
      camera.aspect = innerWidth / innerHeight;
      p.rotation.set(0, 0, 0, "YXZ");
      let dust = 0;
      if (i === 0) {
        // Past the camera and off the ground.
        const up = Math.max(0, t - 2.7);
        p.position.set(0, 1.5 * up * up + 0.02 * Math.sin(t * 31) * (up ? 0 : 1), 62 - 7.2 * t * t);
        p.rotation.x = 0.13 * ease(up * 1.6);
        p.rotation.z = 0.012 * Math.sin(t * 9);
        dust = up ? Math.max(0, 1 - up * 2) : 1;
        camera.fov = 44;
        camera.position.set(7.4, 1.35, 8);
        camera.lookAt(p.position.x, p.position.y + 1.9, p.position.z);
      } else if (i === 1) {
        p.position.set(0, 34 + t * 15, -190 - t * 62);
        p.rotation.x = 0.16 + 0.02 * Math.sin(t * 1.3);
        p.rotation.z = 0.1 * Math.sin(t * 0.8);
        camera.fov = 50;
        camera.position.set(13 - t * 1.1, p.position.y + 3.2 + t * 0.4, p.position.z + 15 - t * 2);
        camera.lookAt(0, p.position.y + 1.8, p.position.z - 1);
      } else if (i === 2) {
        const y = 300 + 2 * Math.sin(t * 0.7);
        cabin.position.set(0, y, -980 - t * 58);
        cabin.rotation.set(0.012 * Math.sin(t * 1.1), 0, 0.035 * Math.sin(t * 0.6), "YXZ");
        pilot(him, true, total);
        const turn = ease((t - 2.2) / 1.4) * (1 - ease((t - 6.4) / 1.4));
        camera.fov = 62;
        camera.position.set(0.34, y + 2.42 + 0.004 * Math.sin(t * 43), cabin.position.z + 0.02);
        camera.rotation.set(-0.12 - 0.02 * turn, 0.08 + 0.5 * turn, cabin.rotation.z, "YXZ");
      } else {
        // Over the trees, down, and up to the taxi.
        const down = 3,
          y = t < down ? 17 * (1 - ease(t / down)) ** 1.15 : 0.02 * Math.sin(t * 27) * Math.max(0, 1 - (t - down) / 3);
        const roll = Math.max(0, t - down);
        p.position.set(0, y, -2288 - 36 * Math.min(t, down) - (36 * roll - 4.6 * roll * roll) * (roll < 3.9 ? 1 : 0) - (roll >= 3.9 ? 36 * 3.9 - 4.6 * 3.9 ** 2 : 0) + 88);
        p.rotation.x = t < down ? -0.05 + 0.12 * ease((t - 1.6) / 1.2) : 0.07 * Math.exp(-3 * roll);
        p.rotation.z = t < down ? 0.05 * Math.sin(t * 2.1) : 0;
        dust = roll > 0 && roll < 3.2 ? 1 - roll / 3.4 : 0;
        camera.fov = 40;
        camera.position.set(8.6, 1.5, -2449);
        camera.lookAt(1.6, 1.7 + y * 0.45, Math.max(p.position.z, -2380));
      }
      shadow.visible = !inside && p.position.y < 24 && i !== 1;
      shadow.position.set(1.8 + p.position.y * 2, 0.05, p.position.z);
      shadow.material.uniforms.fade.value = Math.max(0, 1 - p.position.y / 16);
      puffs.forEach((m, k) => {
        const u = (total * 1.4 + k / puffs.length) % 1;
        m.material.opacity = dust * 0.3 * (1 - u);
        m.visible = m.material.opacity > 0.01;
        m.position.set((k % 2 ? 1.5 : -1.5) + ((k % 5) - 2) * 0.5 * u, 0.3 + u * 1.7, p.position.z + 1 + u * 17);
        m.scale.setScalar(1 + u * 4.5);
        m.quaternion.copy(camera.quaternion);
      });
      camera.updateProjectionMatrix();
      camera.updateMatrixWorld();
      render ??= flightSky(renderer, sun);
      render(scene, camera, total);
      return total >= FLIGHT;
    },
  };
}
