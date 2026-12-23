#pragma once
// Copied from water.js by tools/glsl.mjs. Change it there.
namespace glsl {
inline constexpr const char* seaVertex = R"~(
 varying vec3 p;varying vec2 swell;uniform float clock,rough;uniform vec3 eye;
 void main(){
  // Fine under the camera and coarse at the horizon.
  vec2 far=sign(position.xz)*position.xz*position.xz*1400.;
  vec3 at=vec3(eye.x+far.x,@{f(WATER)},eye.z+far.y);
  float d=length(far),near=1.-smoothstep(60.,190.,d);
  swell=vec2(0.);
  @{waves
    .map(
      (w) => `{float a=${f(w.amp)}*(1.+1.6*rough),q=(${f(w.x)}*at.x+${f(w.z)}*at.z)*${f(w.k)}+clock*${f(w.speed)};
   at.y+=a*sin(q)*near;float s=a*${f(w.k)}*cos(q);swell+=s*vec2(${f(w.x)},${f(w.z)});}`,
    )
    .join("\n  ")}
  p=at;
  gl_Position=projectionMatrix*viewMatrix*vec4(at,1.);
 })~";
inline constexpr const char* seaFragment = R"~(
 varying vec3 p;varying vec2 swell;
 uniform float clock,light,rough,rain,haze;uniform vec3 horizon,direction,sunlight;
 uniform sampler2D rippleMap,mirrorMap;uniform mat4 mirrorProjection;uniform vec4 boats[6],beam;
 float hash(vec2 q){vec3 a=fract(q.xyx*.1031);a+=dot(a,a.yzx+33.33);return fract((a.x+a.y)*a.z);}
 // Rings from raindrops, each cell on its own clock.
 vec2 drops(vec2 q,float t){
  vec2 c=floor(q),u=fract(q)-.5;float h=hash(c),age=fract(t+h);
  vec2 o=u-(vec2(hash(c+7.),hash(c+19.))-.5)*.5;float r=length(o);
  float ring=sin((r-age*.42)*62.)*exp(-abs(r-age*.42)*26.)*(1.-age);
  return ring*o/max(r,.02);
 }
 void main(){
  vec3 ray=p-cameraPosition;float d=length(ray);ray/=d;
  // Three layers of ripples drift across each other, each bigger than the last.
  vec4 a=texture2D(rippleMap,p.xz/5.3+vec2(clock*.021,clock*.034));
  vec4 b=texture2D(rippleMap,mat2(.8,.6,-.6,.8)*p.xz/13.7-vec2(clock*.017,-clock*.011));
  vec4 c=texture2D(rippleMap,mat2(.36,.93,-.93,.36)*p.xz/47.+vec2(clock*.006,clock*.004));
  float calm=exp(-d*.012);
  vec2 slope=swell+((a.xy-.5)*.34*calm+(b.xy-.5)*.3*(.35+.65*calm)+(c.xy-.5)*.2)*(.62+.9*rough+.3*rain);
  if(rain>.02&&d<46.){float k=rain*(1.-smoothstep(20.,46.,d));slope+=(drops(p.xz*1.7,clock*1.3)+drops(p.xz*2.9+5.,clock*1.7))*.5*k;}
  vec3 n=normalize(vec3(-slope.x,1.,-slope.y));
  if(!gl_FrontFacing){
   // From below: a bright window overhead and a green ceiling around it.
   vec3 bent=refract(ray,-n,1.33);
   float window=smoothstep(.2,.75,dot(ray,n))*step(.01,dot(bent,bent));
   vec3 under=mix(vec3(.008,.05,.052),horizon*vec3(.55,.95,.9)+sunlight*.12*pow(a.z*b.z*2.4,3.),window)*light;
   under=mix(vec3(.012,.135,.14)*light,under,exp(-d*d*.0032));
   gl_FragColor=vec4(under,1.);return;
  }
  vec3 r=reflect(ray,n);r.y=abs(r.y);
  float facing=max(dot(-ray,n),0.);
  float f=.02+.98*pow(1.-facing,5.);
  // What the ray meets across the river, looked up in the mirrored street.
  float reach=r.x<0.?p.x-(@{f(Math.max(WEST, -420) - 14)}):(@{f(EAST + 2)})-p.x;
  reach=clamp(reach/max(abs(r.x),.06),4.,320.);
  vec4 q=mirrorProjection*vec4(p+r*reach,1.);
  vec2 uv=q.xy/q.w*.5+.5;
  vec2 inside=smoothstep(vec2(0.),vec2(.05),uv)*smoothstep(vec2(0.),vec2(.05),1.-uv);
  vec3 skyTone=mix(horizon,horizon*vec3(.46,.66,.95),smoothstep(0.,.6,r.y));
  float seen=inside.x*inside.y*step(0.,q.w);
  vec3 picture=.5*texture2D(mirrorMap,uv).rgb+.25*(texture2D(mirrorMap,uv+vec2(.002,.012)).rgb+texture2D(mirrorMap,uv-vec2(.002,.012)).rgb);
  vec3 mirrored=mix(skyTone,min(picture,vec3(6.)),seen);
  // Silt near the banks, deep and dark in the middle.
  float shore=min(@{f(EAST)}-p.x,p.x-(@{f(WEST)}));
  float shallow=exp(-max(shore,0.)*.06);
  vec3 body=mix(@{region === "in" ? "vec3(.004,.05,.062),vec3(.02,.14,.13)" : "vec3(.010,.034,.030),vec3(.052,.070,.040)"},shallow);
  // Light comes through the backs of the waves.
  float thin=clamp((b.z-.35)*1.4+swell.x*2.,0.,1.)*pow(max(dot(ray,direction),0.),2.);
  body+=vec3(.03,.11,.07)*(.35*b.z*b.z+1.6*thin);
  body*=light*(.55+.45*facing);
  vec3 col=mix(body,mirrored,f);
  // The sun breaks into thousands of small pieces that spread out further away.
  vec3 halfway=normalize(direction-ray);
  float nh=max(dot(n,halfway),0.);
  float gloss=mix(1500.,160.,smoothstep(5.,260.,d));
  float sparkle=pow(nh,gloss)*gloss*.012;
  sparkle+=pow(nh,60.)*.12;
  col+=sunlight*sparkle*step(0.,direction.y)*(.4+.6*a.z);
  // Foam: along the walls, on breaking crests, and round anything that floats.
  float lace=smoothstep(.36,.74,a.z*.62+b.z*.5);
  float wall=smoothstep(2.1+.9*sin(p.z*.35+clock*.8)+1.3*(c.z-.4),0.,shore);
  float crest=smoothstep(.10,.26,length(swell))*rough;
  float hull=0.;
  for(int i=0;i<6;i++){
   if(boats[i].w<=0.)continue;
   vec2 o=p.xz-boats[i].xy;vec2 fwd=vec2(-sin(boats[i].z),-cos(boats[i].z));
   vec2 l=vec2(dot(o,vec2(-fwd.y,fwd.x)),dot(o,fwd));
   float e=length(vec2(l.x/1.5,l.y/2.9));
   float speed=boats[i].w-1.;
   hull+=smoothstep(1.3,.95,e)*(.22+.4*speed);
  }
  float foam=clamp(wall*(.35+lace)+crest*lace+hull*(.45+lace),0.,1.)*smoothstep(.1,.5,lace+wall*.3+hull*.4);
  col=mix(col,(vec3(.62,.68,.68)*light+sunlight*.05)*(.75+.25*a.z),foam*.82);
  if(beam.w>0.){
   vec2 o=p.xz-beam.xy,fwd=vec2(-sin(beam.z),-cos(beam.z));
   float along=dot(o,fwd),across=abs(dot(o,vec2(-fwd.y,fwd.x)));
   float pool=smoothstep(2.6,7.,along)*exp(-along*.05)*(1.-smoothstep(.12,.42,across/max(along+3.,1.)));
   col+=vec3(1.,.87,.66)*beam.w*pool*(.03+.16*pow(clamp(a.z*.6+b.z*.5,0.,1.),3.)+.08*lace);
  }
  float veil=1.-exp(-haze*haze*d*d);
  gl_FragColor=vec4(mix(col,horizon,veil),1.);
 })~";
}
