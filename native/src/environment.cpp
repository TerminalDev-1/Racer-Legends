#include "../engine/gl.hpp"
#include "environment.hpp"

constexpr int SIDE = 128;
// Which way every pixel of a side of the cube looks, as OpenGL has it.
static const char* const gather = R"~(
 varying vec2 st;uniform samplerCube source;uniform float side,rough;
 const float PI=3.14159265;
 vec3 wayOf(vec2 p){
  if(side<.5)return vec3(1.,-p.y,-p.x);
  if(side<1.5)return vec3(-1.,-p.y,p.x);
  if(side<2.5)return vec3(p.x,1.,p.y);
  if(side<3.5)return vec3(p.x,-1.,-p.y);
  if(side<4.5)return vec3(p.x,-p.y,1.);
  return vec3(-p.x,-p.y,-1.);
 }
 float bits(uint n){
  n=(n<<16u)|(n>>16u);n=((n&0x55555555u)<<1u)|((n&0xAAAAAAAAu)>>1u);n=((n&0x33333333u)<<2u)|((n&0xCCCCCCCCu)>>2u);
  n=((n&0x0F0F0F0Fu)<<4u)|((n&0xF0F0F0F0u)>>4u);n=((n&0x00FF00FFu)<<8u)|((n&0xFF00FF00u)>>8u);
  return float(n)*2.3283064365386963e-10;
 }
 void main(){
  vec3 n=normalize(wayOf(st*2.-1.)),up=abs(n.y)<.99?vec3(0.,1.,0.):vec3(1.,0.,0.),t=normalize(cross(up,n)),b=cross(n,t);
  if(rough==0.){gl_FragColor=vec4(textureLod(source,n,0.).rgb,1.);return;}
  vec3 sum=vec3(0.);float weight=0.;
  const uint COUNT=96u;
  for(uint i=0u;i<COUNT;i++){
   float u=(float(i)+.5)/float(COUNT),a=6.2831853*bits(i);
   vec3 l;float chance,w;
   if(rough>1.){
    // Everything a matt surface sees, weighted by its angle.
    float c=sqrt(1.-u),s=sqrt(u);
    l=t*(cos(a)*s)+b*(sin(a)*s)+n*c;chance=c/PI;w=1.;
   }else{
    float k=rough*rough,c=sqrt((1.-u)/(1.+(k*k-1.)*u)),s=sqrt(1.-c*c);
    vec3 h=t*(cos(a)*s)+b*(sin(a)*s)+n*c;
    l=2.*c*h-n;w=dot(n,l);
    float d=c*c*(k*k-1.)+1.;chance=k*k/(PI*d*d)*.25;
   }
   if(w<=0.)continue;
   // Read from a blurred copy as wide as the sample, so nothing sparkles.
   float level=.5*log2(6.*128.*128./(4.*PI)/(float(COUNT)*max(chance,1e-4)))+.5;
   sum+=min(textureLod(source,l,level).rgb,vec3(40.))*w;weight+=w;
  }
  gl_FragColor=vec4(sum/weight,1.);
 })~";

static T::Tex cube() {
  auto t = std::make_shared<T::Texture>();
  t->width = t->height = SIDE;
  t->cube = true;
  t->format = T::Texture::half;
  return t;
}
Skylight::Skylight(T::Scene& s, const Atmosphere& sky) : scene(s), u(sky.uniforms), raw(cube()) {
  blurred[0] = cube(), blurred[1] = cube();
  auto dome = T::Mesh(T::SphereGeometry(900, 32, 16), sky.dome->material());
  dome->frustumCulled = false;
  dome->renderOrder = 500;
  ground = T::MeshBasicMaterial({.fog = false});
  walls = T::MeshBasicMaterial({.side = T::DoubleSide, .fog = false});
  auto floor = T::Mesh(T::CircleGeometry(300, 24), ground);
  floor->rotation.x = -PI / 2;
  floor->position.y = -4;
  stage.add(dome);
  stage.add(floor);
  // Broken skyline, open to the north, south and the sea.
  for (int i = 0; i < 18; i++) {
    const double a = i / 18.0 * PI * 2;
    if (std::abs(std::sin(a)) > 0.86) continue;
    const double h = 24 + i * 37 % 23;
    auto tower = T::Mesh(T::PlaneGeometry(26, h), walls);
    tower->position.set(std::cos(a) * 90, h / 2 - 5, std::sin(a) * 90);
    tower->lookAt(0, h / 2 - 5, 0);
    stage.add(tower);
  }
  stage.root->updateMatrixWorld();
  for (int i = 0; i < 6; i++) {
    faces[i] = std::make_shared<T::Target>(raw, i, 0, true);
    for (int k = 0; k < 2; k++)
      for (int level = 0; level < 6; level++) levels[k][level][i] = std::make_shared<T::Target>(blurred[k], i, level);
  }
  blur = T::ShaderMaterial("varying vec2 st;void main(){st=position.xy*.5+.5;gl_Position=vec4(position.xy,0.,1.);}", gather, {{"source", source}, {"side", side}, {"rough", rough}}, {.depthWrite = false, .depthTest = false, .fog = false});
  source->value = raw;
}
void Skylight::update(double seconds) {
  const double now[4] = {u.day->value, u.warm->value, u.cover->value, u.mist->value};
  double change = 0;
  for (int i = 0; i < 4; i++) change += std::abs(now[i] - last[i]);
  if (change < 0.05 || (seconds - at < 1.2 && change < 0.5)) return;
  std::copy(now, now + 4, last);
  at = seconds;
  const double day = now[0], warm = now[1], cover = now[2];
  // After dark, lit shops and street lamps take over from the sky.
  const double lamps = std::max(0.0, 1 - day * 1.6);
  ground->color = T::Color(0.13, 0.125, 0.12).multiplyScalar(0.08 + day * (1.05 - cover * 0.5)).add(T::Color(0.05, 0.04, 0.03).multiplyScalar(lamps));
  walls->color = T::Color(0.2 + warm * 0.12, 0.19, 0.18).multiplyScalar(0.1 + day * (1 - cover * 0.4)).add(T::Color(0.34, 0.24, 0.13).multiplyScalar(lamps));
  // The directional light already stands for the disc.
  u.disc->value = 0.1;
  static const T::Vector3 ways[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
  for (int i = 0; i < 6; i++) {
    T::Camera c;
    c.fov = 90;
    c.near = 1;
    c.far = 1000;
    c.up = i == 2 ? T::Vector3{0, 0, 1} : i == 3 ? T::Vector3{0, 0, -1} : T::Vector3{0, -1, 0};
    c.lookAt(ways[i]);
    c.updateProjectionMatrix();
    c.updateMatrixWorld();
    T::renderer.render(stage, c, faces[i].get());
  }
  u.disc->value = 1;
  raw->use(5);
  glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
  take ^= 1;
  // The last level holds what a matt surface gathers from all sides.
  for (int level = 0; level < 6; level++)
    for (int i = 0; i < 6; i++) {
      side->value = i;
      rough->value = level == 5 ? 2 : level / 4.0;
      T::renderer.pass(blur, levels[take][level][i].get());
    }
  scene.environment = blurred[take];
}
