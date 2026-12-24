#pragma once
// Copied from fleet.js by tools/glsl.mjs. Change it there.
namespace glsl {
inline constexpr const char* discVertex = R"~(attribute vec4 at;attribute vec2 look;varying vec2 st,kind;
          void main(){st=uv-.5;kind=look;vec4 p=modelViewMatrix*vec4(at.xyz,1.);p.xy+=position.xy*at.w;gl_Position=projectionMatrix*p;})~";
inline constexpr const char* discFragment = R"~(varying vec2 st,kind;uniform float light;
          float h(vec2 p){return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5);}
          float n(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(h(i),h(i+vec2(1,0)),f.x),mix(h(i+vec2(0,1)),h(i+1.),f.x),f.y);}
          void main(){@{fragment}})~";
inline constexpr const char* sprayColor = R"~(float e=length(st);vec2 q=st*9.+kind.y*57.;float torn=n(q)*.5+n(q*2.7+3.)*.32+n(q*6.1+7.)*.18;
       float a=smoothstep(.38,.62,torn+.34*(1.-e*2.2)-.12)*(1.-smoothstep(.3,.5,e))*kind.x;
       gl_FragColor=vec4(vec3(.8,.87,.88)*light*(.8+.35*torn),a);)~";
inline constexpr const char* bubbleColor = R"~(float e=length(st);float rim=smoothstep(.5,.42,e)*(.25+.75*smoothstep(.2,.46,e));
       float spot=smoothstep(.16,.0,length(st-vec2(-.16,.17)));gl_FragColor=vec4(vec3(.5,.86,.84)*light*(rim+spot*1.6),(rim*.5+spot)*kind.x);)~";
inline constexpr const char* wakeFragment = R"~(varying vec3 k;varying vec2 w;uniform float light;
          float h(vec2 p){return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5);}
          float n(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(h(i),h(i+vec2(1,0)),f.x),mix(h(i+vec2(0,1)),h(i+1.),f.x),f.y);}
          void main(){
            float e=abs(k.x),churn=n(w*2.3)*.5+n(w*6.1)*.32+n(w*15.)*.18;
            // White water in the middle near the stern, two crests further back.
            float middle=smoothstep(.62,.1,e)*smoothstep(.55,0.,k.y),arms=smoothstep(.16,.0,abs(e-.84))*(1.-k.y);
            float a=(middle*1.15+arms*.75)*smoothstep(.28,.66,churn+.16*(1.-k.y))*k.z;
            gl_FragColor=vec4(vec3(.76,.83,.84)*light,clamp(a,0.,.85));})~";
inline constexpr const char* shaftVertex = R"~(attribute vec4 at;uniform vec3 centre;uniform vec2 lean;varying vec2 st;varying float seed;
        void main(){st=uv;seed=at.w;float down=-position.y;
          vec3 top=vec3(centre.x+at.x,@{WATER.toFixed(2)},centre.z+at.y);
          vec3 p=top+vec3(lean.x,-1.,lean.y)*down*6.8;
          vec3 across=normalize(cross(vec3(lean.x,-1.,lean.y),cameraPosition-p));
          p+=across*position.x*at.z*(1.+.8*down);gl_Position=projectionMatrix*viewMatrix*vec4(p,1.);})~";
inline constexpr const char* shaftFragment = R"~(varying vec2 st;varying float seed;uniform float clock,light;
        void main(){float e=1.-abs(st.x*2.-1.);float flick=(.55+.45*sin(clock*1.3+seed*2.)*sin(clock*.7+seed))*smoothstep(1.,.86,st.y);
          float a=e*e*pow(st.y,1.5)*flick*.2*light;gl_FragColor=vec4(vec3(.32,.95,.82)*a,1.);})~";
inline constexpr const char* siltColor = R"~(float e=length(st);gl_FragColor=vec4(vec3(.42,.62,.5)*light,(1.-smoothstep(.1,.5,e))*kind.x);)~";
}
