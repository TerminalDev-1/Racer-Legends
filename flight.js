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
  part(plane, sphere, navy, 0, 0.59, -13.6, 1.61, 0.52, 1.58);
  part(plane, cube, navy, 0, 2.55, 13.5, 0.33, 6.6, 3.6).rotation.x = 0.49;
  part(plane, cube, orange, 0, 5, 14.65, 0.36, 0.56, 3.65).rotation.x = 0.49;
  for (const side of [-1, 1]) {
    for (let i = -12; i <= 12; i++) part(plane, sphere, navy, side * 1.98, 0.35, i * 0.84, 0.048, 0.24, 0.16);
    part(plane, cube, navy, side * 1.97, -0.29, 0, 0.05, 0.23, 21.9);
    part(plane, cube, white, side * 3.4, 1, 13.7, 7, 0.19, 2.2).rotation.y = -side * 0.31;
    const wing = new T.Shape();
    wing.moveTo(0, 3);
    wing.lineTo(side * 16, -4.6);
    wing.lineTo(side * 16, -6.2);
    wing.lineTo(0, -3.7);
    const foil = new T.ExtrudeGeometry(wing, { depth: 0.22, bevelEnabled: false }).rotateX(-Math.PI / 2);
    part(plane, foil, white, 0, -0.73, 0, 1, 1, 1).rotation.z = side * 0.054;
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
  const sun = new T.DirectionalLight(0xffdfb5, 3.1);
  sun.position.set(-260, 230, -100);
  scene.background = new T.Color(0x97c9f4);
  scene.fog = new T.FogExp2(0xf9ecdd, 0.0014);
  const dome = new T.Mesh(
    new T.SphereGeometry(3800, 48, 32),
    new T.ShaderMaterial({
      side: T.BackSide,
      depthWrite: false,
      vertexShader:
        "varying vec3 ray;void main(){ray=position; gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}",
      fragmentShader: `varying vec3 ray;
      void main(){
        vec3 d=normalize(ray);
        vec3 sky=mix(vec3(.95,.83,.69),vec3(.065,.32,.82),smoothstep(0.,.54,d.y));
        sky+=vec3(1.,.74,.45)*pow(max(0.,dot(d,normalize(vec3(-1.,.34,-.32)))),52.);
        gl_FragColor=vec4(sky,1.);
        #include <tonemapping_fragment>
        #include <colorspace_fragment>
      }`,
    }),
  );
  scene.add(dome);
  scene.add(sun, new T.HemisphereLight(0xe5f2ff, 0xaca494, 2));
  const plane = jet(),
    cabin = new T.Group();
  scene.add(plane, cabin);
  const wing = plane.children.filter(
    (o) => o.geometry.type === "ExtrudeGeometry" || Math.abs(o.position.x) > 15,
  );
  for (const mesh of wing) cabin.add(mesh.clone());
  const shadow = part(scene, sphere, 0x171825, 0, 0.06, 0, 5, 0.027, 15);
  shadow.material.transparent = true;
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
          passengers.push({ draw: pedestrian(cabin, "passenger" + i), x, z: i });
      }
    }
  }
  const terrain = part(scene, cube, 0x749357, 0, -1.25, -1200, 6000, 2, 6500);
  terrain.material.roughness = 1;
  for (const z of [0, -2300]) {
    part(scene, cube, 0x505258, 0, -0.07, z, 52, 0.14, 1100);
    for (let i = -26; i <= 26; i++) {
      part(scene, cube, white, 0, 0.01, z + i * 20, 1, 0.03, 10);
      for (const s of [-1, 1]) part(scene, cube, 0xffde88, s * 24, 0.1, z + i * 20, 0.55, 0.18, 0.55);
    }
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
    const x = ((i % 80) - 40) * 36,
      z = 500 - Math.floor(i / 80) * 60;
    const h = 4 + Math.sin(i * 231.4) ** 4 * 60;
    obj.position.set(x, Math.abs(x) < 120 ? -5 : h / 2, z);
    obj.scale.set(22, Math.abs(x) < 120 ? 0.01 : h, 37);
    obj.updateMatrix();
    blocks.setMatrixAt(i, obj.matrix);
    blocks.setColorAt(i, new T.Color([0x9fa9af, 0xd8c2aa, 0xad9381, 0x577289][i % 4]));
  }
  scene.add(blocks);
  const clouds = new T.InstancedMesh(
    new T.SphereGeometry(1, 14, 8),
    new T.MeshLambertMaterial({ color: 0xfcfaff }),
    250,
  );
  for (let i = 0; i < 250; i++) {
    obj.position.set(Math.cos(i * 83) * 720, 150 + Math.sin(i * 4) * 22, -i * 11);
    obj.scale.set(98, 28, 76);
    obj.updateMatrix();
    clouds.setMatrixAt(i, obj.matrix);
  }
  scene.add(clouds);
  const smooth = (t) => T.MathUtils.smoothstep(t, 0, 1);
  return (renderer, t, ribbon) => {
    const flying = Math.max(0, t - 4),
      u = Math.min(1, flying / 20);
    const altitude = 3 + 305 * smooth((u - 0.12) / 0.32) * smooth((0.88 - u) / 0.32);
    const z = -2300 * (u - (Math.sin(u * Math.PI * 2) * 0.55) / (Math.PI * 2));
    plane.position.set(0, altitude, z);
    dome.position.copy(plane.position);
    const lift = smooth((altitude - 3) / 20);
    wheels.visible = altitude < 30;
    shadow.position.z = z;
    shadow.material.opacity = 0.48 * (1 - lift);
    plane.rotation.x = 0.15 * lift * Math.sin(Math.PI * 2 * u);
    plane.rotation.z = 0.17 * lift * Math.sin(Math.PI * 4 * u);
    const seat = t < 4 || (u > 0.4 && u < 0.62);
    plane.visible = !seat;
    cabin.visible = seat;
    camera.aspect = innerWidth / innerHeight;
    camera.updateProjectionMatrix();
    if (seat) {
      cabin.position.set(0, altitude, z);
      for (const p of passengers) p.draw({ ...p, yaw: 0, steps: 0, progress: 0, pose: "seated" }, true, t);
      const sit = smooth((t - 2.1) / 1.6);
      camera.position.set(
        -1.37 * sit,
        altitude + 1.66 - 0.52 * smooth((t - 3.1) / 0.7),
        z + 1.5 - 3.5 * smooth(t / 2.1),
      );
      camera.rotation.set(t < 4 ? -0.1 : -0.26, sit * (t < 4 ? 0.36 : 1.69), 0, "YXZ");
    } else {
      camera.position.set(-31, altitude + 9, z + 29);
      camera.lookAt(0, altitude, z - 1);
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
    renderer.render(scene, camera);
    return t > 24.5;
  };
}
