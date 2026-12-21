import * as T from "three";
import { clearance, height } from "./terrain.js";
import { gale } from "./greenery.js";
import { region } from "./world.js";

// Real blades of grass around the camera, in the parks and beside the country
// roads. One patch is drawn many times over, and patches follow the camera in
// whole cells, so no blade ever slides.
const CELL = 5,
  REACH = 8; // cells in each direction
function patch(count) {
  let seed = 41;
  const random = () => (seed = (seed * 16807) % 2147483647) / 2147483647;
  const pos = [],
    nor = [],
    tip = [];
  for (let i = 0; i < count; i++) {
    const x = (random() - 0.5) * CELL,
      z = (random() - 0.5) * CELL,
      a = random() * Math.PI,
      tall = 0.12 + 0.2 * random() ** 2,
      w = 0.011 + random() * 0.012,
      lean = (random() - 0.5) * 0.13,
      bow = (random() - 0.5) * 0.13;
    const c = Math.cos(a) * w,
      s = Math.sin(a) * w,
      tone = 0.75 + random() * 0.5;
    pos.push(x - c, 0, z - s, x + c, 0, z + s, x + lean, tall, z + bow);
    // Mostly the normal of the ground, so a lawn shades as one surface.
    for (let k = 0; k < 3; k++) nor.push(lean, 1, bow);
    tip.push(0, tone, 0, tone, 1, tone);
  }
  const g = new T.BufferGeometry();
  g.setAttribute("position", new T.Float32BufferAttribute(pos, 3));
  g.setAttribute("normal", new T.Float32BufferAttribute(nor, 3));
  g.setAttribute("tip", new T.Float32BufferAttribute(tip, 2));
  return g;
}
// `lawns` are the flat pieces of park: { x, z, w, l, y }, with a
// `pond` in the middle of it if there is one.
export function grass(scene, lawns, clock) {
  const dry = region === "pk" || region === "in";
  const material = new T.MeshLambertMaterial({ color: 0xffffff, side: T.DoubleSide });
  const eye = { value: new T.Vector3() };
  material.onBeforeCompile = (shader) => {
    Object.assign(shader.uniforms, { gust: clock, gale, eye });
    shader.vertexShader =
      "attribute vec2 tip;varying vec2 vTip;uniform float gust,gale;uniform vec3 eye;\n" +
      shader.vertexShader.replace(
        "#include <begin_vertex>",
        `#include <begin_vertex>
 vTip=tip;
 vec3 at=(instanceMatrix*vec4(position,1.)).xyz;
 // Shrinks into the ground at the edge, instead of popping up.
 transformed.y*=1.-smoothstep(${(CELL * (REACH - 3)).toFixed(1)},${(CELL * (REACH - 0.6)).toFixed(1)},distance(at.xz,eye.xz));
 float wave=sin(gust*1.7+at.x*.35+at.z*.22)+.5*sin(gust*3.9+at.z*.9);
 transformed.xz+=tip.x*wave*vec2(.02,.012)*(1.+5.*gale);`,
      );
    shader.fragmentShader =
      "varying vec2 vTip;\n" +
      shader.fragmentShader.replace(
        "#include <color_fragment>",
        `#include <color_fragment>
 diffuseColor.rgb=mix(${dry ? "vec3(.12,.1,.04),vec3(.42,.36,.16)" : "vec3(.028,.058,.016),vec3(.15,.23,.055)"},vTip.x)*vTip.y;`,
      ).replace("#include <normal_fragment_begin>", "#include <normal_fragment_begin>\n normal=normalize(vNormal);");
  };
  const most = (2 * REACH + 1) ** 2,
    mesh = new T.InstancedMesh(patch(480), material, most),
    dummy = new T.Object3D();
  mesh.frustumCulled = false;
  mesh.receiveShadow = true;
  mesh.userData.noReflection = true;
  mesh.count = 0;
  scene.add(mesh);
  // How high the ground is where a patch would go, or nothing if it is no lawn.
  function ground(x, z) {
    const half = CELL / 2;
    for (const p of lawns) if (Math.abs(x - p.x) <= p.w / 2 - half && Math.abs(z - p.z) <= p.l / 2 - half) return p.pond && Math.hypot((x - p.pond.x) / 35, (z - p.pond.z) / 26) < 1 ? null : p.y;
    if (clearance(x, z) > half * 1.5 + 0.6 && !height(x - half, z - half) && !height(x + half, z + half) && !height(x - half, z + half) && !height(x + half, z - half)) return -0.09;
    return null;
  }
  let was = "";
  return (camera, on = true) => {
    mesh.visible = on && camera.y < 30;
    if (!mesh.visible) return;
    eye.value.copy(camera);
    const i = Math.floor(camera.x / CELL),
      j = Math.floor(camera.z / CELL),
      key = i + "," + j;
    if (key === was) return;
    was = key;
    let n = 0;
    for (let a = -REACH; a <= REACH; a++)
      for (let b = -REACH; b <= REACH; b++) {
        if (a * a + b * b > REACH * REACH) continue;
        const x = (i + a + 0.5) * CELL,
          z = (j + b + 0.5) * CELL,
          y = ground(x, z);
        if (y === null) continue;
        dummy.position.set(x, y, z);
        dummy.rotation.y = (Math.abs(i + a + 3 * (j + b)) % 4) * (Math.PI / 2);
        dummy.updateMatrix();
        mesh.setMatrixAt(n++, dummy.matrix);
      }
    mesh.count = n;
    mesh.instanceMatrix.needsUpdate = true;
  };
}
