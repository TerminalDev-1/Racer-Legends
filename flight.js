import { airframe, groundMaterial } from "./flight-materials.js";
import { flightSky } from "./flight-sky.js";
import * as T from "three";
import { RoundedBoxGeometry } from "three/addons/geometries/RoundedBoxGeometry.js";
import { pedestrian } from "./pedestrian.js";
import { world } from "./world.js";

const cube = new T.BoxGeometry(),
  sphere = new T.SphereGeometry(1, 32, 18);
function part(parent, geo, color, x, y, z, w, h, d) {
  const mesh = new T.Mesh(geo, new T.MeshStandardMaterial({ color, roughness: 0.42, metalness: 0.14 }));
  mesh.position.set(x, y, z);
  mesh.scale.set(w, h, d);
  parent.add(mesh);
  return mesh;
}
const white = 0xf2f4f7,
  navy = 0x102e53,
  orange = 0xff692d;
export function jet() {
  const plane = new T.Group();
  const tube = new T.CylinderGeometry(2, 2, 22, 40).rotateX(Math.PI / 2);
  part(plane, tube, white, 0, 0, 0, 1, 1, 1);
  part(plane, sphere, white, 0, 0, -11, 2, 2, 4.3);
  part(plane, sphere, white, 0, 0, 11, 2, 2, 6.1);
  part(plane, sphere, 0x142237, 0, 0.8, -13.34, 1.58, 0.42, 1.68);
  const fin = new T.Shape();
  fin.moveTo(0, 0);
  fin.lineTo(-5, 5.5);
  fin.lineTo(-6.8, 5.5);
  fin.lineTo(-6, 0);
  const tail = new T.ExtrudeGeometry(fin, { depth: 0.19, bevelEnabled: false }).rotateY(Math.PI / 2);
  part(plane, tail, navy, -0.095, 1.38, 9, 1, 1, 1);
  part(plane, cube, orange, 0, 6.38, 14.62, 0.208, 0.32, 2.18).rotation.x = 0.1;
  for (const side of [-1, 1]) {
    for (let i = -12; i <= 12; i++)
      part(plane, sphere, navy, side * 1.98, 0.35, i * 0.84, 0.048, 0.185, 0.135);
    part(plane, cube, navy, side * 1.97, -0.29, 0, 0.05, 0.23, 21.9);
    // Matching tail stripes and position lights stand out against backlighting.
    for (let k = 0; k < 3; k++)
      part(
        plane,
        cube,
        k === 2 ? orange : white,
        side * 0.109,
        3.65,
        12.52 + k * 0.62,
        0.028,
        1.62,
        0.28,
      ).rotation.x = 0.62;
    const light = part(plane, sphere, white, side * 16, 0.19, 4.65, 0.115, 0.085, 0.135);
    light.material.emissive.setHex(side === 1 ? 0x12ff96 : 0xff220a).multiplyScalar(4);
    const stabilizer = new T.Shape();
    stabilizer.moveTo(0, 0);
    stabilizer.lineTo(side * 6.5, -3.3);
    stabilizer.lineTo(side * 6.5, -4.4);
    stabilizer.lineTo(0, -3);
    const stabilizerGeometry = new T.ExtrudeGeometry(stabilizer, {
      depth: 0.15,
      bevelEnabled: false,
    }).rotateX(-Math.PI / 2);
    part(plane, stabilizerGeometry, white, 0, 0.52, 11.4, 1, 1, 1).rotation.z = side * 0.1;
    const wing = new T.Shape();
    wing.moveTo(0, 3);
    wing.lineTo(side * 16, -4.6);
    wing.lineTo(side * 16, -6.2);
    wing.lineTo(0, -3.7);
    const foil = new T.ExtrudeGeometry(wing, { depth: 0.22, bevelEnabled: false }).rotateX(-Math.PI / 2);
    const panel = part(plane, foil, white, 0, -0.73, 0, 1, 1, 1);
    panel.rotation.z = side * 0.054;
    panel.userData.wing = true;
    for (const distance of [4, 7, 10, 13]) {
      part(
        plane,
        sphere,
        0xd7deeb,
        side * distance,
        -0.76 + distance * 0.054,
        3.42 + distance * 0.15,
        0.13,
        0.14,
        1.14,
      );
    }
    part(plane, new T.TorusGeometry(1.023, 0.064, 8, 32), 0xb0bcc4, side * 5.8, -1.38, 0.92, 1, 1, 1);
    part(plane, sphere, 0x262735, side * 5.8, -1.38, 0.93, 0.93, 0.93, 0.17);
    part(plane, sphere, 0x666678, side * 5.8, -1.38, 0.94, 0.37, 0.37, 0.55);
    part(plane, cube, orange, side * 16, 0.83, 5.55, 0.13, 1.48, 1.52).rotation.x = 0.32;
    const nacelle = new T.CylinderGeometry(1, 1.1, 3.65, 32).rotateX(Math.PI / 2);
    part(plane, nacelle, navy, side * 5.8, -1.38, -0.9, 1, 1, 1);
    part(plane, sphere, 0x1b1d27, side * 5.8, -1.38, -2.74, 1, 0.99, 0.16);
    part(plane, new T.TorusGeometry(1.04, 0.09, 8, 40), white, side * 5.8, -1.38, -2.73, 1, 1, 1);
    part(plane, cube, navy, side * 5.8, -0.72, -0.4, 0.38, 0.88, 2);
  }
  return plane;
}

export function makeFlight(destination) {
  const scene = new T.Scene(),
    camera = new T.PerspectiveCamera(61, 1, 0.035, 5000);
  const sun = new T.DirectionalLight(0xffc386, 4.1);
  sun.position.set(-0.94, 0.205, -0.16).normalize();
  let render;
  scene.add(sun, new T.HemisphereLight(0xc4dfff, 0x8890a9, 1.45));
  const plane = jet(),
    cabin = new T.Group();
  scene.add(plane, cabin);
  airframe(plane, sun);
  const wing = plane.children.filter((o) => o.userData.wing || Math.abs(o.position.x) > 15);
  for (const mesh of wing) cabin.add(mesh.clone());
  const shadow = new T.Mesh(
    new T.PlaneGeometry(46, 40),
    new T.ShaderMaterial({
      transparent: true,
      depthWrite: false,
      uniforms: { fade: { value: 1 } },
      vertexShader:
        "varying vec2 p; void main(){p=position.xy;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}",
      fragmentShader:
        "varying vec2 p; uniform float fade; void main(){float hull=length(p/vec2(3.2,17.)); float wing=length(vec2(p.x/16.,(p.y+abs(p.x)*.35)/3.)); gl_FragColor=vec4(.006,.012,.02,fade*(1.-smoothstep(.48,1.22,min(hull,wing))));}",
    }),
  );
  shadow.rotation.x = -Math.PI / 2;
  shadow.position.set(2, 0.045, 0);
  scene.add(shadow);
  const wheels = new T.Group();
  plane.add(wheels);
  for (const [x, z] of [
    [0, -10],
    [2, 2],
    [-2, 2],
  ]) {
    part(wheels, cube, navy, x, -2.17, z, 0.12, 0.98, 0.13);
    part(
      wheels,
      new T.CylinderGeometry(0.39, 0.39, 0.5, 20).rotateZ(Math.PI / 2),
      0x13151c,
      x,
      -2.63,
      z,
      1,
      1,
      1,
    );
  }
  const pad = new RoundedBoxGeometry(1, 1, 1, 3, 0.14);
  const box = (...args) => part(cabin, cube, ...args);
  box(0x364050, 0, 0, 0, 4, 0.12, 13);
  box(0xeeeade, 0, 2.25, 0, 4, 0.12, 13);
  box(0xbfcbd2, 0, 1, -6.45, 4, 2.3, 0.12);
  const passengers = [];
  for (const side of [-1, 1]) {
    for (const y of [0.43, 1.84]) box(white, side * 1.82, y, 0, 0.14, 0.91, 13);
    box(navy, side * 1.56, 2, 0, 0.65, 0.45, 13);
    box(0xffe5b9, side * 1.25, 1.8, 0, 0.12, 0.08, 13).material.emissive.setHex(0xffd798);
    for (let i = -6; i <= 6; i++) {
      box(white, side * 1.82, 1.12, i + 0.5, 0.14, 0.6, 0.4);
      for (const col of [0.75, 1.37]) {
        const x = side * col;
        part(cabin, pad, navy, x, 0.84, i + 0.31, 0.57, 1.12, 0.17);
        part(cabin, pad, 0x304e76, x, 0.44, i, 0.57, 0.15, 0.58);
        part(cabin, pad, 0xcee1df, x, 1.28, i + 0.31, 0.46, 0.25, 0.19);
        if (i === -2 && side === -1) continue;
        if (i >= -5 && i <= -3 && col === 0.75)
          passengers.push({ draw: pedestrian(cabin, "passenger" + i, { keen: 0 }), x, z: i });
      }
    }
  }
  const terrain = part(scene, cube, 0x749357, 0, -1.25, -1200, 6000, 2, 6500);
  terrain.material = groundMaterial(false);
  const asphalt = groundMaterial(true);
  for (const z of [0, -2300]) {
    part(scene, cube, 0x505258, 0, -0.07, z, 52, 0.14, 1100).material = asphalt;
    for (let i = -26; i <= 26; i++) {
      for (const s of [-1, 1])
        part(scene, cube, 0xffde88, s * 24, 0.1, z + i * 20, 0.34, 0.15, 0.34).material.emissive.setRGB(
          2,
          1.18,
          0.48,
        );
    }
  }
  // Hangars and terminal glazing along the taxiway break up the skyline.
  for (const end of [0, -2300])
    for (let i = -4; i <= 4; i++) {
      const z = end + 100 * i;
      part(scene, cube, 0x9ca5af, -172, 6, z, 52, 12, 86);
      part(scene, cube, 0x273e50, -145, 7, z, 2, 6, 86);
      part(scene, cube, 0xdcdada, -167, 12, z, 64, 0.9, 91);
      for (let j = -4; j <= 4; j++) part(scene, cube, 0xb5c5cf, -143, 6, z + j * 10, 0.55, 12, 0.38);
    }
  const facade = new T.MeshStandardMaterial();
  facade.onBeforeCompile = (s) => {
    s.vertexShader =
      "varying vec3 wall;\n" +
      s.vertexShader.replace(
        "#include <project_vertex>",
        "wall=(instanceMatrix*vec4(position,1.)).xyz;\n#include <project_vertex>",
      );
    s.fragmentShader =
      "varying vec3 wall;\n" +
      s.fragmentShader.replace(
        "#include <color_fragment>",
        `
      #include <color_fragment>
      vec2 p=fract(vec2(wall.x+wall.z,wall.y)/vec2(3.,3.7));
      if(abs(normalize(cross(dFdx(wall),dFdy(wall))).y)<.2 && p.y>.27 && p.x>.15)
        diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.04,.09,.14),.75);
    `,
      );
  };
  const blocks = new T.InstancedMesh(cube, facade, 4600);
  const obj = new T.Object3D();
  for (let i = 0; i < 4600; i++) {
    const x = ((i % 80) - 40) * 36 + 6 * Math.sin(i * 23),
      z = 500 - Math.floor(i / 80) * 60;
    const h = 5 + Math.sin(i * 231.4) ** 4 * 48;
    obj.position.set(x, Math.abs(x) < 260 ? -5 : h / 2, z);
    obj.scale.set(22, Math.abs(x) < 260 ? 0.01 : h, 37);
    obj.updateMatrix();
    blocks.setMatrixAt(i, obj.matrix);
    blocks.setColorAt(i, new T.Color([0x9fa9af, 0xd8c2aa, 0xad9381, 0x577289][i % 4]));
  }
  scene.add(blocks);
  const smooth = (t) => T.MathUtils.smoothstep(t, 0, 1);
  return (renderer, t, ribbon) => {
    const flying = Math.max(0, t - 4),
      u = Math.min(1, flying / 20);
    const altitude = 3 + 383 * smooth((u - 0.12) / 0.255) * smooth((0.88 - u) / 0.255);
    const z = -2300 * (u - (Math.sin(u * Math.PI * 2) * 0.55) / (Math.PI * 2));
    plane.position.set(0, altitude, z);

    const lift = smooth((altitude - 3) / 20);
    wheels.visible = altitude < 30;
    shadow.position.z = z;
    shadow.material.uniforms.fade.value = 0.65 * (1 - lift);
    plane.rotation.x = 0.15 * lift * Math.sin(Math.PI * 2 * u);
    plane.rotation.z = 0.17 * lift * Math.sin(Math.PI * 4 * u);
    sun.intensity = 4.1 - 2.45 * smooth((altitude - 92) / 52) * smooth((258 - altitude) / 60);
    const seat = t < 4 || (u > 0.425 && u < 0.615);
    plane.visible = !seat;
    cabin.visible = seat;
    camera.aspect = innerWidth / innerHeight;
    camera.updateProjectionMatrix();
    if (seat) {
      cabin.position.set(0, altitude, z);
      for (const p of passengers) p.draw({ ...p, yaw: 0, steps: 0, progress: 0, pose: "seated" }, true, t);
      const sit = smooth((t - 2.1) / 1.6);
      camera.position.set(
        -1.37 * sit - 0.26 * smooth((t - 4) / 0.4),
        altitude + 1.66 - 0.52 * smooth((t - 3.1) / 0.7),
        z + 1.5 - 3.5 * smooth(t / 2.1) - 0.14 * smooth((t - 4) / 0.4),
      );
      camera.rotation.set(
        t < 4 ? -0.1 : -0.105,
        sit * (t < 4 ? 0.36 : 1.89 + 0.055 * Math.sin(t * 1.3)),
        0.035 * Math.sin(t),
        "YXZ",
      );
    } else {
      camera.position.set(31, altitude + 5.5 + 1.8 * Math.cos(u * 9), z + 20 + 7 * Math.cos(6 * u));
      camera.lookAt(0, altitude + 1.1, z - 1);
    }
    const phase =
      t < 4
        ? "Seat 4A"
        : u < 0.35
          ? "Take-off"
          : u < 0.7
            ? "In flight"
            : u < 0.9
              ? "Landing"
              : "Welcome to " + destination.city;
    ribbon.textContent = world.code + "  →  " + destination.code + "     /     " + phase;
    render ??= flightSky(renderer, sun);
    render(scene, camera, t);
    return t > 24.5;
  };
}
