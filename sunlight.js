import * as T from "three";

// Shadows from the sun in three layers: a very sharp one for faces, hands and
// wheels right around the player, one for the street and a wide one for the
// rest of the city. Three's own directional light only has one, so the other
// maps belong to lights that give no light at all, and the shaders fade from
// one map into the next.
export const CLOSE = 11, // half the width of each layer, in metres
  NEAR = 46,
  FAR = 235;
const read = (i, n) => `getShadow(directionalShadowMap[${n}], ${i}[${n}].shadowMapSize, ${i}[${n}].shadowIntensity, ${i}[${n}].shadowBias, ${i}[${n}].shadowRadius, vDirectionalShadowCoord[${n}])`,
  edge = (n) => `max(abs(vDirectionalShadowCoord[${n}].x - .5), abs(vDirectionalShadowCoord[${n}].y - .5)) * 2.`;
const blend = (i) => `
float street = smoothstep(.8, .97, ${edge(0)}), wide = smoothstep(.8, .97, ${edge(1)});
float shade = 1.;
if (street < 1.) shade = ${read(i, 0)};
if (street > 0.) {
  float next = 1.;
  if (wide < 1.) next = ${read(i, 1)};
  if (wide > 0.) next = mix(next, ${read(i, 2)}, wide);
  shade = mix(shade, next, street);
}
`;
function replace(chunk, from, to) {
  const before = T.ShaderChunk[chunk];
  if (!before.includes(from)) throw new Error("Shadow patch does not fit " + chunk);
  T.ShaderChunk[chunk] = before.replace(from, to);
}
const line = T.ShaderChunk.lights_fragment_begin.match(/\n\t\tdirectLight\.color \*= [^\n]*getShadow\( directionalShadowMap[^\n]*/)[0];
replace(
  "lights_fragment_begin",
  line,
  `
		#if NUM_DIR_LIGHT_SHADOWS == 3
			#if UNROLLED_LOOP_INDEX == 0
			if (directLight.visible && receiveShadow) {${blend("directionalLightShadows")} directLight.color *= shade; }
			#else
			directLight.visible = false;
			#endif
		#else ${line}
		#endif`,
);
const mask = T.ShaderChunk.shadowmask_pars_fragment.match(/\n\t\tshadow \*= [^\n]*getShadow\( directionalShadowMap[^\n]*/)[0];
replace(
  "shadowmask_pars_fragment",
  mask,
  `
		#if NUM_DIR_LIGHT_SHADOWS == 3
			#if UNROLLED_LOOP_INDEX == 0
			if (receiveShadow) {${blend("directionalLightShadows")} shadow *= shade; }
			#endif
		#else ${mask}
		#endif`,
);

export function sunlight(scene) {
  const sun = new T.DirectionalLight(0xffdfba, 2.3),
    mid = new T.DirectionalLight(0x000000, 1),
    wide = new T.DirectionalLight(0x000000, 1);
  sun.position.set(-9, 6, -4);
  for (const [light, half, near, far] of [
    [sun, CLOSE, 1, 260],
    [mid, NEAR, 1, 260],
    [wide, FAR, 1, 900],
  ]) {
    light.castShadow = true;
    light.shadow.mapSize.set(2048, 2048);
    Object.assign(light.shadow.camera, { left: -half, right: half, top: half, bottom: -half, near, far });
    light.shadow.camera.updateProjectionMatrix();
    scene.add(light, light.target);
  }
  sun.shadow.normalBias = 0.007;
  sun.shadow.bias = -0.00006;
  sun.shadow.radius = 2.2;
  mid.shadow.normalBias = 0.027;
  mid.shadow.bias = -0.00015;
  mid.shadow.radius = 1.5;
  wide.shadow.normalBias = 0.16;
  wide.shadow.bias = -0.0004;
  wide.shadow.radius = 1.1;
  wide.shadow.autoUpdate = false;
  wide.shadow.needsUpdate = true;
  const grid = new T.Matrix4(),
    inverse = new T.Matrix4(),
    origin = new T.Vector3(),
    upward = new T.Vector3(0, 1, 0),
    toward = new T.Vector3(),
    snapped = new T.Vector3();
  let turn = 0;
  // Move each map in whole texels, so edges hold still while driving.
  function aim(light, half, reach, x, z) {
    const texel = (2 * half) / 2048;
    snapped.set(x, 0, z).applyMatrix4(inverse);
    snapped.x = Math.round(snapped.x / texel) * texel;
    snapped.y = Math.round(snapped.y / texel) * texel;
    light.target.position.copy(snapped.applyMatrix4(grid));
    light.position.copy(toward).multiplyScalar(reach).add(light.target.position);
  }
  // `dir` points at the sun, or at the moon once it has set.
  // `view` is where the camera looks, because the sharpest layer is small.
  function follow(camera, dir, view) {
    toward.copy(dir).multiplyScalar(dir.y < 0 ? -1 : 1);
    toward.y = Math.max(0.15, toward.y);
    toward.normalize();
    grid.lookAt(toward, origin, upward);
    inverse.copy(grid).invert();
    aim(sun, CLOSE, 120, camera.x + (view?.x ?? 0) * 5.5, camera.z + (view?.z ?? 0) * 5.5);
    aim(mid, NEAR, 120, camera.x + (view?.x ?? 0) * 12, camera.z + (view?.z ?? 0) * 12);
    // The wide layer is far away, so a few times a second is plenty.
    if (turn++ % 5) return;
    aim(wide, FAR, 420, camera.x, camera.z);
    wide.shadow.needsUpdate = true;
  }
  return { sun, wide, follow };
}
