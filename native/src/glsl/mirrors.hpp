#pragma once
// Copied from mirrors.js by tools/glsl.mjs. Change it there.
namespace glsl {
inline constexpr const char* streetMirror = R"~(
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
 })~";
inline constexpr const char* polishPars = R"~(#include <envmap_physical_pars_fragment>
        @{streetMirror}
        vec3 polished(vec3 toEye,vec3 n,float rough){
          vec3 from=cameraPosition-(vec4(vViewPosition,0.)*viewMatrix).xyz;
          vec3 dir=normalize((vec4(reflect(-toEye,n),0.)*viewMatrix).xyz);
          return streetMirror(from,dir,rough*7.);
        }
        #ifdef USE_ENVMAP
        #define getIBLRadiance(a,b,c) polished(a,b,c)
        #endif)~";
inline constexpr const char* polishMaps = R"~(#include <lights_fragment_maps>
        #ifdef USE_ENVMAP
        radiance*=@{gain.toFixed(2)};
        #ifdef USE_CLEARCOAT
        clearcoatRadiance*=@{coat.toFixed(2)};
        #endif
        #endif)~";
inline constexpr const char* polishFlakes = R"~(#include <normal_fragment_maps>
        vec3 grain=own*420.;
        float fleck=1.-smoothstep(.35,1.1,length(fwidth(grain)));
        if(fleck>0.){vec3 g=floor(grain);normal=normalize(normal+(vec3(shard(g),shard(g+7.),shard(g+19.))-.5)*.42*fleck*(1.-harm));})~";
}
