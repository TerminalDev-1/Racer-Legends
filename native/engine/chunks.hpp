#pragma once
// The lighting of every surface. The markers have the names three.js gives
// them, because the materials of the game put their own code in those places.
namespace chunks {
inline constexpr const char* frame = R"(
layout(std140) uniform Frame{
 mat4 projectionMatrix,viewMatrix;
 mat4 shadowMatrix[3];
 vec4 shadowLook[3]; // normal bias, bias, radius
 vec4 eyeAt;         // w: how many lamps
 vec4 sunColor,sunView,skyColor,groundColor,fogTint; // fogTint.w: density
 vec4 lampAt[12],lampColor[12],lampWay[12]; // at.w: reach, color.w: decay, way.w: cone
 vec4 lampEdge[12];
 vec4 envLook;
};
#define cameraPosition eyeAt.xyz
)";
inline constexpr const char* vertexHead = R"(
#define varying out
#define attribute in
in vec3 position,normal,color;in vec2 uv;
in vec4 turnX,turnY,turnZ;in vec3 instanceColor;
mat4 instanceMatrix;
uniform mat4 modelMatrix;
uniform vec4 mapTransform;
#define modelViewMatrix (viewMatrix*modelMatrix)
#ifdef USE_SKINNING
in vec4 skinIndex,skinWeight;
uniform vec4 bones[36];
mat4 boneAt(float b){int i=int(b)*3;return transpose(mat4(bones[i],bones[i+1],bones[i+2],vec4(0.,0.,0.,1.)));}
// Each corner follows up to four joints.
mat4 carried(){
 mat4 m=boneAt(skinIndex.x)*skinWeight.x;
 if(skinWeight.y>0.)m+=boneAt(skinIndex.y)*skinWeight.y;
 if(skinWeight.z>0.)m+=boneAt(skinIndex.z)*skinWeight.z;
 if(skinWeight.w>0.)m+=boneAt(skinIndex.w)*skinWeight.w;
 return m;
}
#endif
)";
inline constexpr const char* fragmentHead = R"(
#define varying in
#define texture2D texture
out vec4 pc_fragColor;
#define gl_FragColor pc_fragColor
#define RECIPROCAL_PI .31830988618
#define saturate(a) clamp(a,0.,1.)
)";
inline constexpr const char* vertex = R"(
varying vec3 vNormal,vViewPosition;varying vec2 vMapUv;varying vec3 vColor;
#ifdef RECEIVES
varying vec4 vShadowCoord[3];
#endif
void main(){
 #ifdef USE_INSTANCING
 instanceMatrix=transpose(mat4(turnX,turnY,turnZ,vec4(0.,0.,0.,1.)));
 #endif
 vColor=vec3(1.);
 #ifdef USE_COLOR
 vColor=color;
 #endif
 #ifdef USE_INSTANCING
 vColor*=instanceColor;
 #endif
 vMapUv=uv*mapTransform.xy+mapTransform.zw;
 #include <uv_vertex>
 vec3 objectNormal=normal;
 #include <beginnormal_vertex>
 #ifdef USE_SKINNING
 mat4 carry=carried();
 objectNormal=mat3(carry)*objectNormal;
 #endif
 vec3 worldNormal=objectNormal;
 #ifdef USE_INSTANCING
 mat3 im=mat3(instanceMatrix);
 worldNormal/=vec3(dot(im[0],im[0]),dot(im[1],im[1]),dot(im[2],im[2]));
 worldNormal=im*worldNormal;
 #endif
 mat3 mm=mat3(modelMatrix);
 worldNormal/=vec3(dot(mm[0],mm[0]),dot(mm[1],mm[1]),dot(mm[2],mm[2]));
 worldNormal=mm*worldNormal;
 vNormal=normalize(mat3(viewMatrix)*worldNormal);
 vec3 transformed=position;
 #include <begin_vertex>
 #ifdef USE_SKINNING
 transformed=(carry*vec4(transformed,1.)).xyz;
 #endif
 vec4 mvPosition=vec4(transformed,1.);
 #include <project_vertex>
 #ifdef USE_INSTANCING
 mvPosition=instanceMatrix*mvPosition;
 #endif
 vec4 worldPosition=modelMatrix*mvPosition;
 mvPosition=viewMatrix*worldPosition;
 gl_Position=projectionMatrix*mvPosition;
 vViewPosition=-mvPosition.xyz;
 #ifdef RECEIVES
 vec3 outward=normalize(worldNormal);
 for(int i=0;i<3;i++)vShadowCoord[i]=shadowMatrix[i]*vec4(worldPosition.xyz+outward*shadowLook[i].x,1.);
 #endif
}
)";
inline constexpr const char* depthVertex = R"(
varying vec2 vMapUv;
void main(){
 #ifdef USE_INSTANCING
 instanceMatrix=transpose(mat4(turnX,turnY,turnZ,vec4(0.,0.,0.,1.)));
 #endif
 vMapUv=uv*mapTransform.xy+mapTransform.zw;
 vec3 transformed=position;
 #include <begin_vertex>
 #ifdef USE_SKINNING
 transformed=(carried()*vec4(transformed,1.)).xyz;
 #endif
 vec4 at=vec4(transformed,1.);
 #ifdef USE_INSTANCING
 at=instanceMatrix*at;
 #endif
 gl_Position=projectionMatrix*viewMatrix*modelMatrix*at;
}
)";
inline constexpr const char* depthFragment = R"(
varying vec2 vMapUv;
#ifdef USE_ALPHATEST
uniform sampler2D map;uniform float alphaTest;
#endif
void main(){
 #ifdef USE_ALPHATEST
 if(texture(map,vMapUv).a<alphaTest)discard;
 #endif
}
)";
inline constexpr const char* fragment = R"(
varying vec3 vNormal,vViewPosition;varying vec2 vMapUv;varying vec3 vColor;
uniform vec3 diffuse,emissive;uniform float opacity,roughness,metalness,clearcoat,clearcoatRoughness,alphaTest;
#ifdef USE_MAP
uniform sampler2D map;
#endif
struct ReflectedLight{vec3 directDiffuse,directSpecular,indirectDiffuse,indirectSpecular;};
struct PhysicalMaterial{vec3 diffuseColor,specularColor;float roughness,clearcoat,clearcoatRoughness;};
uniform float receives;
#include <shadowmap_pars_fragment>
#ifdef RECEIVES
varying vec4 vShadowCoord[3];
uniform sampler2DShadow shadowMap0,shadowMap1,shadowMap2;
float tap(sampler2DShadow m,vec4 at,vec4 look){
 at.z+=look.y;
 // Five spots in a spiral that is turned a little differently for every pixel.
 float turn=fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))))*6.2831853,sum=0.;
 for(int i=0;i<5;i++){
  float r=sqrt((float(i)+.5)/5.),a=float(i)*2.39996323+turn;
  sum+=texture(m,vec3(at.xy+vec2(cos(a),sin(a))*r*look.z/2048.,at.z));
 }
 return sum*.2;
}
float reach(int i){vec2 d=abs(vShadowCoord[i].xy-.5);return max(d.x,d.y)*2.;}
float sunShade(){
 if(envLook.y>0.)return vShadowCoord[0].w<=0.?1.:mix(1.,tap(shadowMap0,vec4(vShadowCoord[0].xyz/vShadowCoord[0].w,1.),shadowLook[0]),receives);
 float street=smoothstep(.8,.97,reach(0)),wide=smoothstep(.8,.97,reach(1)),shade=1.;
 if(street<1.)shade=tap(shadowMap0,vShadowCoord[0],shadowLook[0]);
 if(street>0.){
  float next=1.;
  if(wide<1.)next=tap(shadowMap1,vShadowCoord[1],shadowLook[1]);
  if(wide>0.&&reach(2)<1.&&vShadowCoord[2].z<1.)next=mix(next,tap(shadowMap2,vShadowCoord[2],shadowLook[2]),wide);
  shade=mix(shade,next,street);
 }
 return mix(1.,shade,receives);
}
#else
float sunShade(){return 1.;}
#endif
float pc_shade=1.;
float getShadowMask(){return pc_shade;}
#ifndef BASIC
uniform samplerCube envMap;
vec3 getIBLIrradiance(vec3 n){return textureLod(envMap,(vec4(n,0.)*viewMatrix).xyz,5.).rgb*3.14159265*envLook.x;}
#endif
#ifdef STANDARD
#define USE_ENVMAP
vec3 F_Schlick(vec3 f0,float dotVH){float f=exp2((-5.55473*dotVH-6.98316)*dotVH);return f0*(1.-f)+f;}
vec3 BRDF_GGX(vec3 l,vec3 v,vec3 n,vec3 f0,float rough){
 float alpha=rough*rough,a2=alpha*alpha;
 vec3 h=normalize(l+v);
 float nl=saturate(dot(n,l)),nv=saturate(dot(n,v)),nh=saturate(dot(n,h)),vh=saturate(dot(v,h));
 float vis=.5/max(nl*sqrt(a2+(1.-a2)*nv*nv)+nv*sqrt(a2+(1.-a2)*nl*nl),1e-6);
 float d=nh*nh*(a2-1.)+1.;
 return F_Schlick(f0,vh)*(vis*RECIPROCAL_PI*a2/(d*d));
}
// How much of the surroundings a rough surface sends back (after B. Karis).
vec2 mirrorShare(vec3 n,vec3 v,float rough){
 float nv=saturate(dot(n,v));
 vec4 r=rough*vec4(-1.,-.0275,-.572,.022)+vec4(1.,.0425,1.04,-.04);
 float a=min(r.x*r.x,exp2(-9.28*nv))*r.x+r.y;
 return vec2(-1.04,1.04)*a+r.zw;
}
vec3 getIBLRadiance(vec3 v,vec3 n,float rough){
 vec3 r=normalize(mix(reflect(-v,n),n,rough*rough));
 return textureLod(envMap,(vec4(r,0.)*viewMatrix).xyz,rough*4.).rgb*envLook.x;
}
#endif
#include <envmap_physical_pars_fragment>
void main(){
 vec4 diffuseColor=vec4(diffuse,opacity);
 #ifdef USE_MAP
 diffuseColor*=texture(map,vMapUv);
 #endif
 #include <map_fragment>
 diffuseColor.rgb*=vColor;
 #include <color_fragment>
 #ifdef USE_ALPHATEST
 if(diffuseColor.a<alphaTest)discard;
 #endif
 #include <alphatest_fragment>
 float roughnessFactor=roughness,metalnessFactor=metalness;
 vec3 totalEmissiveRadiance=emissive;
 #include <emissivemap_fragment>
 #include <roughnessmap_fragment>
 #include <metalnessmap_fragment>
 #ifdef BASIC
 vec3 normal=normalize(vNormal);
 vec3 outgoingLight=diffuseColor.rgb;
 #else
 #ifdef FLAT_SHADED
 vec3 normal=normalize(cross(dFdx(vViewPosition),dFdy(vViewPosition)));
 #else
 vec3 normal=normalize(vNormal);
 #ifdef DOUBLE_SIDED
 if(!gl_FrontFacing)normal=-normal;
 #endif
 #endif
 #include <normal_fragment_begin>
 vec3 coatNormal=normal;
 #include <normal_fragment_maps>
 PhysicalMaterial material;
 material.diffuseColor=diffuseColor.rgb;
 #include <lights_physical_fragment_begin>
 #ifdef STANDARD
 vec3 dxy=max(abs(dFdx(normalize(vNormal))),abs(dFdy(normalize(vNormal))));
 float pc_grain=max(max(dxy.x,dxy.y),dxy.z);
 material.diffuseColor*=1.-metalnessFactor;
 material.specularColor=mix(vec3(.04),diffuseColor.rgb,metalnessFactor);
 material.roughness=min(max(roughnessFactor,.0525)+pc_grain,1.);
 material.clearcoat=clearcoat;
 material.clearcoatRoughness=min(max(clearcoatRoughness,.0525)+pc_grain,1.);
 #endif
 #include <lights_physical_fragment>
 ReflectedLight reflectedLight=ReflectedLight(vec3(0.),vec3(0.),vec3(0.),vec3(0.));
 vec3 toEye=normalize(vViewPosition),coatDirect=vec3(0.),coatSpecular=vec3(0.);
 vec3 lambert=material.diffuseColor*RECIPROCAL_PI;
 pc_shade=sunShade();
 for(int i=-1;i<int(eyeAt.w);i++){
  vec3 way,light;
  if(i<0){way=sunView.xyz;light=sunColor.rgb*(envLook.y>0.?1.:pc_shade);}
  else{
   vec3 at=(viewMatrix*vec4(lampAt[i].xyz,1.)).xyz+vViewPosition;
   float far=length(at);way=at/far;
   float fall=1./max(pow(far,lampColor[i].w),.01);
   if(lampAt[i].w>0.){float k=far/lampAt[i].w;k=saturate(1.-k*k*k*k);fall*=k*k;}
   if(lampWay[i].w>0.)fall*=smoothstep(lampWay[i].w,lampEdge[i].x,dot(way,-(viewMatrix*vec4(lampWay[i].xyz,0.)).xyz));
   light=lampColor[i].rgb*fall;
   if(i+1==int(envLook.y))light*=pc_shade;
  }
  vec3 irradiance=saturate(dot(normal,way))*light;
  reflectedLight.directDiffuse+=irradiance*lambert;
  #ifdef STANDARD
  reflectedLight.directSpecular+=irradiance*BRDF_GGX(way,toEye,normal,material.specularColor,material.roughness);
  #ifdef USE_CLEARCOAT
  coatDirect+=saturate(dot(coatNormal,way))*light*BRDF_GGX(way,toEye,coatNormal,vec3(.04),material.clearcoatRoughness);
  #endif
  #endif
  #include <lights_direct>
 }
 vec3 around=mix(groundColor.rgb,skyColor.rgb,.5+.5*normalize((vec4(normal,0.)*viewMatrix).xyz).y);
 #include <lights_fragment_begin>
 reflectedLight.indirectDiffuse+=around*lambert;
 #ifndef STANDARD
 reflectedLight.indirectDiffuse+=getIBLIrradiance(normal)*lambert;
 #endif
 #ifdef STANDARD
 vec3 radiance=vec3(0.),clearcoatRadiance=vec3(0.);
 radiance+=getIBLRadiance(toEye,normal,material.roughness);
 #ifdef USE_CLEARCOAT
 clearcoatRadiance+=getIBLRadiance(toEye,coatNormal,material.clearcoatRoughness);
 #endif
 #include <lights_fragment_maps>
 vec2 share=mirrorShare(normal,toEye,material.roughness);
 vec3 once=material.specularColor*share.x+share.y,average=material.specularColor+(1.-material.specularColor)*.047619;
 // Light that bounces between the grains more than once is not lost.
 float lost=1.-share.x-share.y;
 vec3 again=once*average/(1.-lost*average)*lost,seen=getIBLIrradiance(normal)*RECIPROCAL_PI;
 reflectedLight.indirectSpecular+=radiance*once+again*seen;
 reflectedLight.indirectDiffuse+=material.diffuseColor*(1.-once-again)*seen;
 #ifdef USE_CLEARCOAT
 vec2 gloss=mirrorShare(coatNormal,toEye,material.clearcoatRoughness);
 coatSpecular+=clearcoatRadiance*(.04*gloss.x+gloss.y);
 #endif
 #endif
 #include <lights_fragment_end>
 vec3 outgoingLight=reflectedLight.directDiffuse+reflectedLight.indirectDiffuse+reflectedLight.directSpecular+reflectedLight.indirectSpecular+totalEmissiveRadiance;
 #ifdef USE_CLEARCOAT
 float coat=saturate(dot(coatNormal,toEye));
 outgoingLight=outgoingLight*(1.-material.clearcoat*F_Schlick(vec3(.04),coat).x)+(coatDirect+coatSpecular)*material.clearcoat;
 #endif
 #endif
 #include <opaque_fragment>
 gl_FragColor=vec4(outgoingLight,diffuseColor.a);
 #include <tonemapping_fragment>
 #ifdef USE_FOG
 float depth=vViewPosition.z,veil=1.-exp(-fogTint.w*fogTint.w*depth*depth);
 gl_FragColor.rgb=mix(gl_FragColor.rgb,fogTint.rgb,veil);
 #endif
}
)";
inline constexpr const char* spriteVertex = R"(
varying vec2 vMapUv;varying float deep;
void main(){
 vMapUv=uv;
 vec4 mv=viewMatrix*modelMatrix*vec4(0.,0.,0.,1.);
 mv.xy+=position.xy*vec2(length(modelMatrix[0].xyz),length(modelMatrix[1].xyz));
 deep=-mv.z;
 gl_Position=projectionMatrix*mv;
}
)";
inline constexpr const char* spriteFragment = R"(
varying vec2 vMapUv;varying float deep;
uniform vec3 diffuse;uniform float opacity;uniform sampler2D map;
void main(){
 gl_FragColor=vec4(diffuse,opacity)*texture(map,vMapUv);
 #ifdef USE_FOG
 gl_FragColor.rgb=mix(gl_FragColor.rgb,fogTint.rgb,1.-exp(-fogTint.w*fogTint.w*deep*deep));
 #endif
}
)";
}
