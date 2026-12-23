#include "facade.hpp"
#include "glsl/facade.hpp"
#include "glsl/mirrors.hpp"
#include "mirrors.hpp"
#include "navigation.hpp"
#include "world.hpp"

std::string lampLight() {
  std::string town;
  for (auto& g : grids) {
    using T::fixed;
    if (!town.empty()) town += "+";
    town += "step(" + fixed(g.west - 12) + ",p.x)*step(p.x," + fixed(g.east + 12) + ")*step(" + fixed(g.north - 12) + ",p.y)*step(p.y," + fixed(g.south + 12) + ")";
  }
  std::string s = glsl::lampLight;
  const size_t at = s.find("@{"), end = s.find(");}", at);
  return s.substr(0, at) + town + s.substr(end);
}
// Every wall is divided into whole bays. A view ray is followed through each
// opening: past the reveal, onto the frame and glass, then into a room.
T::Mat facade(const T::Ref<double>& phase, const T::Ref<T::Vector3>& sunDir, const T::Ref<double>& clock) {
  T::Mat mat = T::MeshStandardMaterial({.roughness = 0.82});
  mat->onBeforeCompile = [=](T::Shader& s) {
    s.uniforms["phase"] = phase;
    s.uniforms["sunDir"] = sunDir;
    s.uniforms["clock"] = clock;
    mirrorUniforms(s.uniforms);
    T::patch(s.vertexShader, "#include <project_vertex>", glsl::facadeVertex);
    s.vertexShader = "varying vec3 world,wallAt;flat varying vec3 wallSize;flat varying vec2 wallSeed;\n" + s.vertexShader;
    T::patch(s.fragmentShader, "#include <opaque_fragment>", T::fillIn(glsl::facadeFragment, {{"region === \"in\" ? \".15\" : \"1.\"", region == Region::in ? ".15" : "1."}}));
    s.fragmentShader = T::fillIn(glsl::facadeFragmentHead, {{"noise", glsl::noise}, {"lampLight", lampLight()}, {"streetMirror", glsl::streetMirror}}) + s.fragmentShader;
  };
  return mat;
}
// Paving, kerbstones, lawns, slates and everything else in plain colours.
T::Mat masonry(const T::Ref<double>& phase, const T::Ref<T::Vector3>& sunDir) {
  T::Mat stone = T::MeshLambertMaterial();
  stone->onBeforeCompile = [=](T::Shader& s) {
    s.uniforms["phase"] = phase;
    s.uniforms["sunDir"] = sunDir;
    T::patch(s.vertexShader, "#include <project_vertex>", glsl::masonryVertex);
    s.vertexShader = "varying vec3 world;\n" + s.vertexShader;
    T::patch(s.fragmentShader, "#include <color_fragment>", glsl::masonryColor);
    T::patch(s.fragmentShader, "#include <opaque_fragment>", glsl::masonryLight);
    s.fragmentShader = T::fillIn(glsl::masonryHead, {{"noise", glsl::noise}, {"lampLight", lampLight()}}) + s.fragmentShader;
  };
  return stone;
}
// A hipped roof over a unit square, with its ridge running along z.
T::Geometry hip() {
  const std::vector<double> a{-0.5, 0, -0.5}, b{0.5, 0, -0.5}, c{0.5, 0, 0.5}, d{-0.5, 0, 0.5}, n{0, 1, -0.2}, s{0, 1, 0.2};
  std::vector<double> p;
  for (auto* v : {&b, &a, &n, &d, &c, &s, &a, &d, &s, &a, &s, &n, &c, &b, &n, &c, &n, &s}) p.insert(p.end(), v->begin(), v->end());
  return T::BufferGeometry(p, {}, std::vector<double>(36));
}
