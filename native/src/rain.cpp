// Port of rain.js. The drops live in a box that wraps around the camera, so the
// graphics card moves them all by itself.
#include "rain.hpp"
#include "glsl/rain.hpp"

constexpr int DROPS = 9000, SPLASHES = 1500;
static T::Geometry quads(int count) {
  auto g = T::BufferGeometry({-1, 0, 0, 1, 0, 0, -1, 1, 0, 1, 1, 0}, {0, 1, 2, 2, 1, 3});
  T::GeometryData::Attribute seeds{"seed", 4, {}, true, 0};
  for (int i = 0; i < count * 4; i++) seeds.data.push_back(float(util::random()));
  g->extra.push_back(seeds);
  return g;
}
Rainfall::Rainfall(T::Scene& scene) {
  const T::Uniforms uniforms{{"time", time}, {"amount", amount}, {"wind", wind}, {"light", light}, {"hole", hole}, {"eye", eye}};
  const T::Material::Look look{.side = T::DoubleSide, .transparent = true, .depthWrite = false};
  falling = T::InstancedMesh(quads(DROPS), T::ShaderMaterial(T::fillIn(glsl::dropVertex, {{"BOX.map((v) => v.toFixed(1)).join()", "34.0,17.0,34.0"}}), glsl::dropFragment, uniforms, look), DROPS);
  hitting = T::InstancedMesh(quads(SPLASHES), T::ShaderMaterial(glsl::splashVertex, glsl::splashFragment, uniforms, look), SPLASHES);
  for (auto& m : {falling, hitting}) {
    m->frustumCulled = m->visible = false;
    m->renderOrder = 600;
    m->noReflection = true;
    scene.add(m);
  }
}
void Rainfall::update(double t, const Climate& c, const T::Color& tone, double gale) {
  time->value = std::fmod(t, 1000);
  amount->value = c.rain * (0.55 + 0.45 * c.storm);
  wind->value.set(1.2 + 6.5 * gale, 0.5 + 2.6 * gale);
  const double more = 0.03 + c.flash * 0.9;
  light->value.setRGB(tone.r * 1.5 + more, tone.g * 1.5 + more, tone.b * 1.5 + more);
  falling->visible = hitting->visible = c.rain > 0.015;
}
void Rainfall::follow(const T::Vector3& camera, bool inside) {
  eye->value = camera;
  hole->value = inside ? 2.6 : 0.5;
}
