import * as T from "three";

// What the street around you looks like from all sides, drawn one side per
// frame. Car paint, car glass and every window reflect it, so they show the
// real buildings, trees, traffic and sky opposite.
const SIZE = 256;
// A finished picture fades in over the one before while the next is drawn, so
// reflections never jump from one to the other.
const liveMap = { value: null },
  liveAt = { value: new T.Vector3() },
  pastMap = { value: null },
  pastAt = { value: new T.Vector3() },
  liveTurn = { value: 1 };
export const mirrorUniforms = { liveMap, liveAt, pastMap, pastAt, liveTurn };

// Streets lie every 120 m with fronts about 17 m from their middle. A
// reflected ray is followed to the front opposite, and the capture is asked
// what stands there. Without that step reflections would not move with you.
export const streetMirror = `
 uniform samplerCube liveMap,pastMap;uniform vec3 liveAt,pastAt;uniform float liveTurn;
 // Further along, or in another street, borrow the stretch that was captured.
 vec3 captureEye(vec3 at,vec3 from,vec2 middle,bool south){
  vec2 seen=at.xz-floor(at.xz/120.+.5)*120.;
  if(south){
   at.x=middle.x+(abs(seen.x)<17.?seen.x:0.);
   float run=from.z-at.z;at.z+=run-clamp(run,-18.,18.);
  }else{
   at.z=middle.y+(abs(seen.y)<17.?seen.y:0.);
   float run=from.x-at.x;at.x+=run-clamp(run,-18.,18.);
  }
  return at;
 }
 vec3 streetMirror(vec3 from,vec3 dir,float lod){
  vec2 middle=floor(from.xz/120.+.5)*120.,off=from.xz-middle;
  bool south=abs(off.x)<abs(off.y);
  float side=south?dir.x:dir.z,place=south?off.x:off.y;
  float t=(17.2-place*sign(side))/max(abs(side),.02);
  if(dir.y<0.)t=min(t,from.y/-dir.y);
  vec3 hit=from+dir*clamp(t,.5,150.);
  vec3 past=textureLod(pastMap,hit-captureEye(pastAt,from,middle,south),lod).rgb,
   live=textureLod(liveMap,hit-captureEye(liveAt,from,middle,south),lod).rgb;
  return min(mix(past,live,liveTurn),vec3(9.));
 }`;

// Gives a car material the live reflection in place of the blurred sky light.
// `gain` lifts the weak mirror of real glass and lacquer to what a camera in
// bright daylight picks up, and `flakes` adds the glitter of metallic paint.
export function polish(material, { gain = 1, coat = 1, flakes = false } = {}) {
  const before = material.onBeforeCompile?.bind(material),
    key = material.customProgramCacheKey?.bind(material);
  material.onBeforeCompile = (shader, renderer) => {
    before?.(shader, renderer);
    Object.assign(shader.uniforms, mirrorUniforms);
    shader.fragmentShader = shader.fragmentShader
      .replace(
        "#include <envmap_physical_pars_fragment>",
        `#include <envmap_physical_pars_fragment>
        ${streetMirror}
        vec3 polished(vec3 toEye,vec3 n,float rough){
          vec3 from=cameraPosition-(vec4(vViewPosition,0.)*viewMatrix).xyz;
          vec3 dir=normalize((vec4(reflect(-toEye,n),0.)*viewMatrix).xyz);
          return streetMirror(from,dir,rough*7.);
        }
        #ifdef USE_ENVMAP
        #define getIBLRadiance(a,b,c) polished(a,b,c)
        #endif`,
      )
      .replace(
        "#include <lights_fragment_maps>",
        `#include <lights_fragment_maps>
        #ifdef USE_ENVMAP
        radiance*=${gain.toFixed(2)};
        #ifdef USE_CLEARCOAT
        clearcoatRadiance*=${coat.toFixed(2)};
        #endif
        #endif`,
      );
    if (flakes)
      shader.fragmentShader = shader.fragmentShader.replace(
        "#include <normal_fragment_maps>",
        `#include <normal_fragment_maps>
        vec3 grain=own*420.;
        float fleck=1.-smoothstep(.35,1.1,length(fwidth(grain)));
        if(fleck>0.){vec3 g=floor(grain);normal=normalize(normal+(vec3(shard(g),shard(g+7.),shard(g+19.))-.5)*.42*fleck*(1.-harm));}`,
      );
  };
  material.customProgramCacheKey = () => [key?.(), "polish", gain, coat, flakes].join();
  material.needsUpdate = true;
  return material;
}

export function liveStreet(renderer, scene) {
  const type = renderer.extensions.has("EXT_color_buffer_float") ? T.HalfFloatType : T.UnsignedByteType;
  // Two captures are on show while the third is being drawn.
  const cubes = [0, 1, 2].map(
    () => new T.WebGLCubeRenderTarget(SIZE, { type, generateMipmaps: true, minFilter: T.LinearMipmapLinearFilter }),
  );
  const eyes = cubes.map((cube) => new T.CubeCamera(0.25, 420, cube));
  let live = 0,
    side = 0,
    ready = false;
  function show(past, next) {
    live = next;
    pastMap.value = cubes[past].texture;
    pastAt.value.copy(eyes[past].position);
    liveMap.value = cubes[next].texture;
    liveAt.value.copy(eyes[next].position);
    side = 0;
  }
  show(0, 0);
  // Call this every frame. One side is drawn every `pause` frames.
  let wait = 0;
  return (at, pause) => {
    const next = (live + 1) % 3,
      eye = eyes[next];
    if (!ready || liveAt.value.distanceTo(at) > 60) {
      // Just arrived here: take all six sides at once.
      ready = true;
      eye.position.copy(at);
      eye.updateMatrixWorld();
      eye.update(renderer, scene);
      show(next, next);
      wait = 1;
      return;
    }
    if (++wait >= pause) {
      wait = 0;
      if (!side) {
        eye.position.copy(at);
        eye.updateMatrixWorld();
      }
      // The blurred copies are only worth making once all sides are in.
      const { texture } = cubes[next];
      texture.generateMipmaps = side === 5;
      renderer.setRenderTarget(cubes[next], side);
      renderer.clear();
      renderer.render(scene, eye.children[side]);
      texture.generateMipmaps = true;
      if (++side === 6) show(live, next);
    }
    liveTurn.value = Math.min(1, (side + wait / pause) / 6);
  };
}
