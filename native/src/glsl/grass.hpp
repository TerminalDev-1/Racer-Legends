#pragma once
// Copied from grass.js by tools/glsl.mjs. Change it there.
namespace glsl {
inline constexpr const char* bladeVertex = R"~(#include <begin_vertex>
 vTip=tip;
 vec3 at=(instanceMatrix*vec4(position,1.)).xyz;
 // Shrinks into the ground at the edge, instead of popping up.
 transformed.y*=1.-smoothstep(@{(CELL * (REACH - 3)).toFixed(1)},@{(CELL * (REACH - 0.6)).toFixed(1)},distance(at.xz,eye.xz));
 float wave=sin(gust*1.7+at.x*.35+at.z*.22)+.5*sin(gust*3.9+at.z*.9);
 transformed.xz+=tip.x*wave*vec2(.02,.012)*(1.+5.*gale);)~";
inline constexpr const char* bladeColor = R"~(#include <color_fragment>
 diffuseColor.rgb=mix(@{dry ? "vec3(.12,.1,.04),vec3(.42,.36,.16)" : "vec3(.028,.058,.016),vec3(.15,.23,.055)"},vTip.x)*vTip.y;)~";
}
