#pragma once
// Copied from terrain.js by tools/glsl.mjs. Change it there.
namespace glsl {
inline constexpr const char* landNoise = R"~(varying vec3 land;
       float lh(vec2 p){return fract(sin(dot(p,vec2(43.31,17.77)))*4673.17);}
       float ln(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);
         return mix(mix(lh(i),lh(i+vec2(1.,0.)),f.x),mix(lh(i+vec2(0.,1.)),lh(i+vec2(1.,1.)),f.x),f.y);}
      )~";
inline constexpr const char* landColor = R"~(#include <color_fragment>
         float far=length(land-cameraPosition);
         // Mown stripes, tufts and blades, each fading out with distance.
         float tufts=ln(land.xz*1.7)*.6+ln(land.xz*5.3)*.4;
         float blades=ln(land.xz*vec2(23.,19.));
         diffuseColor.rgb*=mix(1.,.72+.5*tufts,1.-smoothstep(60.,260.,far));
         diffuseColor.rgb*=mix(1.,.8+.42*blades,1.-smoothstep(8.,42.,far));
         diffuseColor.rgb=mix(diffuseColor.rgb,diffuseColor.rgb*vec3(1.22,1.08,.72),smoothstep(.55,.85,ln(land.xz*.035)));)~";
}
