import * as T from "three";

// Shadows from the sun in two layers: a sharp one around the player and a wide
// one for the rest of the street. Three's own directional light only has one,
// so the second map belongs to a light that gives no light at all, and the
// shaders fade from the first map into it.
export const NEAR = 40, // half the width of the sharp layer, in metres
  FAR = 235;
const blend = (i) => `
float edge = max(abs(vDirectionalShadowCoord[0].x - .5), abs(vDirectionalShadowCoord[0].y - .5)) * 2.;
float wide = smoothstep(.78, .96, edge);
float shade = 1.;
if (wide < 1.) shade = getShadow(directionalShadowMap[0], ${i}[0].shadowMapSize, ${i}[0].shadowIntensity, ${i}[0].shadowBias, ${i}[0].shadowRadius, vDirectionalShadowCoord[0]);
if (wide > 0.) shade = mix(shade, getShadow(directionalShadowMap[1], ${i}[1].shadowMapSize, ${i}[1].shadowIntensity, ${i}[1].shadowBias, ${i}[1].shadowRadius, vDirectionalShadowCoord[1]), wide);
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
		#if NUM_DIR_LIGHT_SHADOWS == 2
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
		#if NUM_DIR_LIGHT_SHADOWS == 2
			#if UNROLLED_LOOP_INDEX == 0
			if (receiveShadow) {${blend("directionalLightShadows")} shadow *= shade; }
			#endif
		#else ${mask}
		#endif`,
);

export function sunlight(scene) {
  const sun = new T.DirectionalLight(0xffdfba, 2.3),
    wide = new T.DirectionalLight(0x000000, 1);
  sun.position.set(-9, 6, -4);
  for (const [light, half, near, far] of [
    [sun, NEAR, 1, 260],
    [wide, FAR, 1, 900],
  ]) {
    light.castShadow = true;
    light.shadow.mapSize.set(2048, 2048);
    Object.assign(light.shadow.camera, { left: -half, right: half, top: half, bottom: -half, near, far });
    light.shadow.camera.updateProjectionMatrix();
    scene.add(light, light.target);
  }
  sun.shadow.normalBias = 0.024;
  sun.shadow.bias = -0.00014;
  sun.shadow.radius = 1.6;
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
  function follow(camera, dir) {
    toward.copy(dir).multiplyScalar(dir.y < 0 ? -1 : 1);
    toward.y = Math.max(0.15, toward.y);
    toward.normalize();
    grid.lookAt(toward, origin, upward);
    inverse.copy(grid).invert();
    aim(sun, NEAR, 120, camera.x, camera.z);
    // The wide layer is far away, so a few times a second is plenty.
    if (turn++ % 5) return;
    aim(wide, FAR, 420, camera.x, camera.z);
    wide.shadow.needsUpdate = true;
  }
  return { sun, wide, follow };
}
