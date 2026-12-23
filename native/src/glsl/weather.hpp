#pragma once
// Copied from weather.js by tools/glsl.mjs. Change it there.
namespace glsl {
inline constexpr const char* skyShader = R"~(
uniform float time,day,warm,cover,mist,disc,storm,flash;
uniform vec3 sunDir;
uniform sampler2D noiseMap,cloudsBefore,cloudsAfter;
uniform vec2 slipBefore,slipAfter;
uniform float turn;
varying vec3 v;
float n(vec2 p){return texture2D(noiseMap,p/256.).r;}
float field(vec2 p){
 mat2 m=mat2(1.62,1.23,-1.23,1.62);
 float f=.5*n(p);p=m*p+11.;
 f+=.25*n(p);p=m*p+31.;
 f+=.14*n(p);p=m*p+8.;
 f+=.075*n(p)+.035*n(m*p);
 return f;
}
@{panorama}
vec4 clouds(sampler2D map,vec3 ray,vec2 slip){
 vec3 at=ray*(@{deck.toFixed(1)}/max(ray.y,.03));
 at.xz+=slip;
 return texture2D(map,unwrap(normalize(at)));
}
void main(){
 vec3 ray=normalize(v);float h=max(ray.y,0.);
 float sun=max(0.,dot(ray,sunDir));
 vec3 horizon=mix(vec3(.133,.17,.255),vec3(.77,.865,.96),day);
 vec3 zenith=mix(vec3(.046,.076,.149),vec3(.085,.3,.565),day);
 // The glow along the horizon fades with the last of the day.
 horizon=mix(horizon,vec3(1.,.62,.39)*mix(.42,1.,smoothstep(0.,.6,day))*(1.-.25*cover*(1.-day)),warm);
 vec3 c=mix(horizon,zenith,pow(smoothstep(0.,.88,h),.43));
 // Afterglow low in the sky where the sun went down or is about to rise.
 float toward=.5+.5*dot(normalize(ray.xz+1e-5),normalize(sunDir.xz));
 c+=vec3(1.,.4,.13)*warm*.5*toward*toward*toward*toward*exp(-h*6.)*(1.-.75*cover);
 // Air glows around the sun: white and tight at noon, wide and amber when low.
 vec3 ember=mix(vec3(1.,.93,.78),vec3(1.,.56,.24),warm);
 c+=ember*(pow(sun,6.)*(.05+.2*warm)+pow(sun,40.)*(.1+.2*warm))*day;
 vec2 uv=ray.xz/(h+.085)*2.1+vec2(time*.036,time*.009);
 vec2 skyUV=vec2(atan(ray.x,ray.z),asin(clamp(ray.y,-1.,1.)))*145.;
 float starSize=length(fract(skyUV)-.5);
 float stars=step(.988,n(floor(skyUV)+.5))*(1.-smoothstep(.01,.15,day))*
   smoothstep(.055,.31,h)*(1.-smoothstep(.04,.24,starSize));
 c+=vec3(stars*.67);
 c+=vec3(.7,.82,1.)*smoothstep(.99972,.99983,-dot(ray,sunDir));
 // The painted clouds, slid along with the wind since they were painted.
 vec4 heap=mix(clouds(cloudsBefore,ray,slipBefore),clouds(cloudsAfter,ray,slipAfter),turn);
 // A thunderstorm closes the sky: cloud behind any gap, no blue and no sun.
 heap+=vec4(.04+.1*n(ray.xz/max(ray.y,.06)*9.),.42,0.,-heap.a)*vec4(heap.aa*storm,0.,storm);
 float alpha=1.-heap.a,cirrus=heap.b;
 float az=atan(ray.z,ray.x);
 // Low wooded hills and far rooftops along the horizon.
 float ridge=.004+.034*field(vec2(az*7.,15.))+.006*n(vec2(az*150.,2.));
 float ridge2=.02+.04*field(vec2(az*4.,62.))+.003*n(vec2(az*110.,4.));
 c=mix(c,horizon*vec3(.79,.84,.93),.68*(1.-smoothstep(ridge2-.003,ridge2,h)));
 c=mix(c,horizon*vec3(.65,.72,.81),.82*(1.-smoothstep(ridge-.002,ridge,h)));
 c=mix(c,horizon*.85,mist*.83+cover*.1);
 // Linear radiance for the exposure and bloom pass.
 vec3 radiance=pow(max(c,vec3(0.)),vec3(2.2))*(1.12+.37*day);
 float up=smoothstep(-.13,-.04,sunDir.y);
 vec3 sunlit=mix(vec3(1.,.965,.92)*1.2,vec3(2.2,.84,.3),warm)*day*up+vec3(.05,.068,.11)*(1.-day);
 vec3 skylit=mix(vec3(.011,.016,.03),mix(vec3(.37,.52,.82),vec3(.4,.46,.56),cover),day);
 // Rain clouds keep most of the sun for themselves.
 sunlit*=1.-.62*smoothstep(.72,.95,cover);
 skylit=mix(skylit,vec3(.27,.19,.33),warm*day)*(1.-.35*cover);
 // A low, bruised sky. Lightning lights the cloud up from the inside.
 sunlit*=mix(vec3(1.),vec3(.36,.38,.42),storm);skylit*=mix(vec3(1.),vec3(.46,.52,.6),storm);
 radiance*=mix(vec3(1.),vec3(.5,.55,.62),storm);
 skylit+=vec3(.75,.85,1.25)*flash*(.35+1.1*field(vec2(atan(ray.z,ray.x)*3.,h*4.+time*.02)));
 float clear=1.-mist*.9;
 radiance=mix(radiance,radiance+sunlit*.5+skylit*.35,cirrus*.5*clear*(1.-.6*cover));
 // Distant cloud sinks into the air in front of it.
 vec3 veil=radiance;
 float haze=exp(-max(h-.015,0.)*8.5)*(.92-.2*cover);
 vec3 lit=heap.r*sunlit+heap.g*skylit;
 radiance=mix(radiance,radiance*heap.a+mix(lit,veil*alpha,haze),clear*smoothstep(.0,.03,h));
 // The disc itself, darker towards its limb, with a corona that thin cloud
 // spreads and thick cloud puts out.
 float away=acos(clamp(dot(ray,sunDir),-1.,1.));
 float edge=clamp(away/(.021+.009*warm),0.,1.);
 float face=(1.-smoothstep(.93,1.,edge))*(.45+.55*sqrt(1.-edge*edge));
 float corona=2.2*exp(-away*30.)+.42*exp(-away*9.);
 float through=heap.a*heap.a*(1.-.96*mist)*smoothstep(-.05,.02,sunDir.y)*disc;
 radiance+=mix(vec3(1.,.95,.84),vec3(1.,.5,.17),warm)*(face*mix(30.,13.,warm)+corona*(1.-.35*cirrus))*through;
 gl_FragColor=vec4(radiance,1.);
})~";
}
