// Port of water.js.
#include "water.hpp"
#include "glsl/water.hpp"
#include "river.hpp"
#include "world.hpp"

// Slopes and height of small ripples in one tile that repeats without a seam:
// every wave in it fits a whole number of times.
static T::Tex ripples(int size = 256) {
  double seed = 977;
  auto random = [&] { return (seed = std::fmod(seed * 16807, 2147483647)) / 2147483647; };
  struct Sine {
    double x, z, p;
  };
  std::vector<Sine> sines;
  for (int i = 0; i < 42; i++) {
    const double a = random() * 6.283, r = 2 + std::pow(random(), 1.7) * 26, p = random() * 6.283;
    const Sine s{util::round(std::cos(a) * r), util::round(std::sin(a) * r), p};
    if (s.x || s.z) sines.push_back(s);
  }
  std::vector<uint8_t> data(size_t(size) * size_t(size) * 4);
  for (int j = 0; j < size; j++)
    for (int i = 0; i < size; i++) {
      double h = 0, dx = 0, dz = 0;
      for (auto& s : sines) {
        const double a = 6.283185 * (s.x * i + s.z * j) / size + s.p, w = 1 / std::pow(std::hypot(s.x, s.z), 0.9), c = std::cos(a), lift = std::exp(std::sin(a) - 1);
        h += w * lift;
        dx += w * lift * c * s.x / 6;
        dz += w * lift * c * s.z / 6;
      }
      uint8_t* p = &data[size_t(j * size + i) * 4];
      p[0] = uint8_t(128 + 120 * std::tanh(dx * 0.9)), p[1] = uint8_t(128 + 120 * std::tanh(dz * 0.9)), p[2] = uint8_t(std::min(255., h * 62)), p[3] = 255;
    }
  auto map = T::DataTexture(std::move(data), size, size);
  map->repeatX = map->repeatY = true;
  map->anisotropy = 4;
  return map;
}
static std::string f(double n) { return T::fixed(n, 4); }
Ocean::Ocean(T::Scene& scene) {
  T::Uniforms u{{"clock", clock},         {"light", light},           {"rough", rough}, {"rain", rain}, {"haze", haze}, {"horizon", horizon}, {"direction", direction}, {"sunlight", sunlight}, {"eye", eye},
                {"rippleMap", T::ref(ripples())}, {"mirrorMap", mirrorMap}, {"mirrorProjection", mirrorProjection}, {"beam", beam}};
  for (int i = 0; i < 6; i++) boats[i] = T::ref<T::Vector4>({}), u["boats[" + std::to_string(i) + "]"] = boats[i];
  std::string swell, vertex = glsl::seaVertex, fragment = glsl::seaFragment;
  for (auto& w : waves)
    swell += "{float a=" + f(w.amp) + "*(1.+1.6*rough),q=(" + f(w.x) + "*at.x+" + f(w.z) + "*at.z)*" + f(w.k) + "+clock*" + f(w.speed) + ";\n   at.y+=a*sin(q)*near;float s=a*" + f(w.k) + "*cos(q);swell+=s*vec2(" +
             f(w.x) + "," + f(w.z) + ");}\n  ";
  const auto from = vertex.find("@{waves"), to = vertex.find(".join(", from);
  vertex.replace(from, vertex.find('}', to) + 1 - from, swell);
  vertex = T::fillIn(vertex, {{"f(WATER)", f(WATER)}});
  fragment = T::fillIn(fragment, {{"f(Math.max(WEST, -420) - 14)", f(std::max(WEST, -420.) - 14)}, {"f(EAST + 2)", f(EAST + 2)}, {"f(EAST)", f(EAST)}, {"f(WEST)", f(WEST)},
                                  {R"~(region === "in" ? "vec3(.004,.05,.062),vec3(.02,.14,.13)" : "vec3(.010,.034,.030),vec3(.052,.070,.040)")~",
                                   region == Region::in ? "vec3(.004,.05,.062),vec3(.02,.14,.13)" : "vec3(.010,.034,.030),vec3(.052,.070,.040)"}});
  const int n = 150;
  std::vector<double> pos;
  std::vector<unsigned> idx;
  for (int j = 0; j <= n; j++)
    for (int i = 0; i <= n; i++) util::append(pos, std::array{2. * i / n - 1, 0., 2. * j / n - 1});
  for (unsigned j = 0; j < n; j++)
    for (unsigned i = 0; i < n; i++) {
      const unsigned a = j * (n + 1) + i;
      util::append(idx, std::array{a, a + n + 1, a + 1, a + 1, a + n + 1, a + n + 2});
    }
  sea = T::Mesh(T::BufferGeometry(pos, idx), T::ShaderMaterial(vertex, fragment, u, {.side = T::DoubleSide}));
  sea->frustumCulled = false;
  sea->noReflection = true;
  scene.add(sea);
  bed = T::Mesh(T::PlaneGeometry(1400, 4200).rotateX(-PI / 2), T::MeshLambertMaterial({.color = 0x4a4a33}));
  bed->position.set(-714, BED, -700);
  bed->noReflection = true;
  bed->visible = false;
  scene.add(bed);
}
