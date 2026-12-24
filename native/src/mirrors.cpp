#include "../engine/gl.hpp"
#include "mirrors.hpp"
#include "glsl/mirrors.hpp"

constexpr int FACE = 256;
// A finished picture fades in over the one before while the next is drawn, so
// reflections never jump from one to the other.
static const T::Ref<T::Tex> liveMap = T::ref<T::Tex>({}), pastMap = T::ref<T::Tex>({});
static const T::Ref<T::Vector3> liveAt = T::ref<T::Vector3>({}), pastAt = T::ref<T::Vector3>({});
static const T::Ref<double> liveTurn = T::ref(1.0);
void mirrorUniforms(T::Uniforms& u) { u["liveMap"] = liveMap, u["pastMap"] = pastMap, u["liveAt"] = liveAt, u["pastAt"] = pastAt, u["liveTurn"] = liveTurn; }
T::Mat polish(const T::Mat& material, Polish how) {
  const auto before = material->onBeforeCompile;
  material->onBeforeCompile = [=](T::Shader& s) {
    if (before) before(s);
    mirrorUniforms(s.uniforms);
    T::patch(s.fragmentShader, "#include <envmap_physical_pars_fragment>", T::fillIn(glsl::polishPars, {{"streetMirror", glsl::streetMirror}}));
    T::patch(s.fragmentShader, "#include <lights_fragment_maps>", T::fillIn(glsl::polishMaps, {{"gain.toFixed(2)", T::fixed(how.gain)}, {"coat.toFixed(2)", T::fixed(how.coat)}}));
    // The macro above has to come before the light is gathered.
    if (how.flakes) T::patch(s.fragmentShader, "#include <normal_fragment_maps>", glsl::polishFlakes);
  };
  return material;
}
LiveStreet::LiveStreet() {
  for (auto& e : eyes) {
    e.texture = std::make_shared<T::Texture>();
    e.texture->width = e.texture->height = FACE;
    e.texture->cube = true;
    e.texture->format = T::Texture::half;
    for (int i = 0; i < 6; i++) e.sides[i] = std::make_shared<T::Target>(e.texture, i, 0, true);
  }
  show(0, 0);
}
void LiveStreet::show(int past, int next) {
  live = next;
  pastMap->value = eyes[past].texture;
  pastAt->value = eyes[past].position;
  liveMap->value = eyes[next].texture;
  liveAt->value = eyes[next].position;
  side = 0;
}
void LiveStreet::draw(T::Scene& scene, Eye& eye, int k) {
  static const T::Vector3 ways[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
  T::Camera c;
  c.fov = -90;
  c.near = 0.25;
  c.far = 420;
  c.position = eye.position;
  c.up = k == 2 ? T::Vector3{0, 0, -1} : k == 3 ? T::Vector3{0, 0, 1} : T::Vector3{0, 1, 0};
  c.lookAt(eye.position + ways[k]);
  c.updateProjectionMatrix();
  c.updateMatrixWorld();
  T::renderer.render(scene, c, eye.sides[k].get());
  if (k < 5) return;
  // The blurred copies are only worth making once all sides are in.
  eye.texture->use(5);
  glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
}
void LiveStreet::capture(T::Scene& scene, const T::Vector3& at, int pause) {
  const int next = (live + 1) % 3;
  Eye& eye = eyes[next];
  if (!ready || liveAt->value.distanceTo(at) > 60) {
    // Just arrived here: take all six sides at once.
    ready = !T::renderer.warming;
    eye.position = at;
    for (int i = 0; i < 6; i++) draw(scene, eye, i);
    show(next, next);
    wait = 1;
    return;
  }
  if (++wait >= pause) {
    wait = 0;
    if (!side) eye.position = at;
    draw(scene, eye, side);
    if (++side == 6) show(live, next);
  }
  liveTurn->value = std::min(1.0, (side + double(wait) / pause) / 6);
}
