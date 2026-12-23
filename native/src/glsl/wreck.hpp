#pragma once
// Copied from wreck.js by tools/glsl.mjs. Change it there.
namespace glsl {
inline constexpr const char* crumple = R"~(
  float shard(vec3 p){return fract(sin(dot(p,vec3(12.9898,78.233,37.719)))*43758.5453);}
  float crumple(vec3 p){
    vec3 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);
    return mix(mix(mix(shard(i),shard(i+vec3(1,0,0)),f.x),mix(shard(i+vec3(0,1,0)),shard(i+vec3(1,1,0)),f.x),f.y),
      mix(mix(shard(i+vec3(0,0,1)),shard(i+vec3(1,0,1)),f.x),mix(shard(i+vec3(0,1,1)),shard(i+vec3(1,1,1)),f.x),f.y),f.z);
  })~";
inline constexpr const char* bendHere = R"~(
  own=position;
  harm=0.;
  if(dent.z>.001){
    vec2 push=vec2(sin(dent.w),cos(dent.w)),from=position.xz-dent.xy;
    float inward=dot(from,push),along=dot(from,vec2(-push.y,push.x));
    float reach=.4+.8*dent.z,zone=.45+1.05*dent.z;
    harm=max(0.,1.-max(0.,inward)/zone)*exp(-pow(along/reach,2.))*exp(-pow((position.y-.62)/.75,2.));
    float buckle=crumple(position*6.5)-.5,by=(.05+.5*dent.z)*pow(harm,1.25)*(1.+.95*buckle);
    transformed.xz+=push*by+vec2(-push.y,push.x)*by*.28*buckle;
    transformed.y+=dent.z*harm*(position.y>.5?.17*sin(inward*7.5+along*1.4)+.12*buckle:-.05);
    harm*=.3+.7*dent.z;
  })~";
inline constexpr const char* tornGlass = R"~(float web=min(abs(crumple(own*9.)-.5),abs(crumple(own*17.+3.)-.5));
                 torn=smoothstep(.05,.0,web)*smoothstep(.04,.2,harm)+.35*smoothstep(.2,.7,harm)*crumple(own*60.);
                 diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.62,.68,.7),clamp(torn,0.,.9));)~";
inline constexpr const char* tornMetal = R"~(float coarse=crumple(own*vec3(11.,24.,11.)),fine=crumple(own*vec3(60.,130.,60.));
                 float scrape=smoothstep(.6,.8,crumple(own*vec3(14.,230.,14.))+.2*harm)*smoothstep(.45,.7,coarse+.3*harm)*smoothstep(.05,.3,harm);
                 torn=smoothstep(.5,.78,.8*min(harm,1.)+.7*(coarse-.5)+.2*(fine-.5));
                 diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.4,.39,.38),scrape*.75);
                 diffuseColor.rgb=mix(diffuseColor.rgb,mix(vec3(.045,.043,.042),vec3(.3,.29,.28),fine),torn);
                 diffuseColor.rgb*=1.-.45*smoothstep(.25,.9,harm)*coarse;)~";
inline constexpr const char* creases = R"~(#include <normal_fragment_begin>
          if(harm>.015){
            vec3 fold=normalize(cross(dFdx(vViewPosition),dFdy(vViewPosition)));
            vec3 dimple=vec3(crumple(own*15.),crumple(own*15.+7.),crumple(own*15.+19.))-.5;
            normal=normalize(mix(normal,fold,smoothstep(.02,.3,harm)*.85)+dimple*.55*harm);
          })~";
inline constexpr const char* puffVertex = R"~(attribute vec4 at;attribute vec3 look;varying vec2 st;varying vec3 kind;
        void main(){st=uv-.5;kind=look;vec4 p=viewMatrix*vec4(at.xyz,1.);p.xy+=position.xy*at.w;gl_Position=projectionMatrix*p;})~";
inline constexpr const char* puffFragment = R"~(varying vec2 st;varying vec3 kind;uniform float daylight;
        float h(vec2 p){return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5);}
        float n(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(h(i),h(i+vec2(1,0)),f.x),mix(h(i+vec2(0,1)),h(i+1.),f.x),f.y);}
        void main(){
          float c=cos(kind.y),s=sin(kind.y);vec2 q=mat2(c,s,-s,c)*st;
          float body=1.-smoothstep(.12,.5,length(st)+.26*(n(q*5.+kind.y)+.5*n(q*11.+kind.y)-.75));
          float tone=mix(.05,.62,kind.z)*(.75+.5*n(q*4.+2.+kind.y))*mix(.12,1.,daylight);
          gl_FragColor=vec4(vec3(tone),body*kind.x);})~";
}
