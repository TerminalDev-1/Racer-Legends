#pragma once
// Copied from greenery.js by tools/glsl.mjs. Change it there.
namespace glsl {
inline constexpr const char* swayVertex = R"~(#include <begin_vertex>
 vec3 root=instanceMatrix[3].xyz;
 leaf=position;
 world=(modelMatrix*instanceMatrix*vec4(position,1.)).xyz;
 float wave=sin(gust*1.3+root.x*.21+root.z*.17)+.45*sin(gust*3.1+root.z*.6+position.x*3.);
 wave=mix(wave,1.6+1.7*sin(gust*8.+root.x*.4+position.z*2.)+.9*sin(gust*13.+root.z+position.x*4.),gale);
 transformed.xz+=wave*@{amount.toFixed(3)}*(.35+length(position.xz))*vec2(1.,.6);)~";
inline constexpr const char* crownColor = R"~(#include <color_fragment>
 float outer=smoothstep(.16,.5,length(leaf*vec3(1.,1.15,1.)));
 // Gaps between the boughs, sunlit tips, and no two trees quite alike.
 float bough=sin(leaf.x*17.+world.x)*sin(leaf.y*19.+1.)*sin(leaf.z*16.+world.z);
 diffuseColor.rgb*=(.34+1.05*outer)*(.66+.62*smoothstep(-.42,.4,leaf.y))*(1.+.3*bough);
 diffuseColor.rgb*=mix(vec3(1.06,1.,.82),vec3(.9,1.02,1.),.5+.5*sin(dot(floor(world.xz/9.),vec2(3.1,5.7))));)~";
inline constexpr const char* crownLight = R"~(outgoingLight+=diffuseColor.rgb*lampGlow(world)*smoothstep(.15,-.65,phase)*.3;
 #include <opaque_fragment>)~";
}
