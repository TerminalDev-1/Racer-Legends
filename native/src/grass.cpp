// Port of grass.js. One patch of 480 blades is repeated on a grid that follows
// the camera, wherever the ground is flat and nothing else covers it.
#include "grass.hpp"
#include "glsl/grass.hpp"
#include "greenery.hpp"
#include "terminal-floor.hpp"
#include "terrain.hpp"
#include "world.hpp"

constexpr double CELL = 5;
constexpr int REACH = 8; // cells in each direction
static T::Geometry patch(int count) {
  double seed = 41;
  auto random = [&] { return (seed = std::fmod(seed * 16807, 2147483647)) / 2147483647; };
  std::vector<double> pos, nor;
  T::GeometryData::Attribute tip{"tip", 2, {}, false, 0};
  for (int i = 0; i < count; i++) {
    const double x = (random() - 0.5) * CELL, z = (random() - 0.5) * CELL, a = random() * PI, tall = 0.12 + 0.2 * std::pow(random(), 2), w = 0.011 + random() * 0.012,
                 lean = (random() - 0.5) * 0.13, bow = (random() - 0.5) * 0.13;
    const double c = std::cos(a) * w, s = std::sin(a) * w;
    const float tone = float(0.75 + random() * 0.5);
    util::append(pos, std::array{x - c, 0., z - s, x + c, 0., z + s, x + lean, tall, z + bow});
    for (int k = 0; k < 3; k++) util::append(nor, std::array{lean, 1., bow});
    util::append(tip.data, std::array{0.f, tone, 0.f, tone, 1.f, tone});
  }
  auto g = T::BufferGeometry(pos, {}, {}, nor);
  g->extra.push_back(tip);
  return g;
}
std::function<void(const T::Vector3&, bool)> grass(T::Scene& scene, const std::vector<Lawn>& lawns, const T::Ref<double>& clock) {
  const bool dry = region == Region::pk || region == Region::in;
  auto material = T::MeshLambertMaterial({.side = T::DoubleSide});
  const auto eye = T::ref<T::Vector3>({});
  material->onBeforeCompile = [=](T::Shader& s) {
    s.uniforms["gust"] = clock;
    s.uniforms["gale"] = gale;
    s.uniforms["eye"] = eye;
    T::patch(s.vertexShader, "#include <begin_vertex>",
             T::fillIn(glsl::bladeVertex,
                       {{"(CELL * (REACH - 3)).toFixed(1)", T::fixed(CELL * (REACH - 3), 1)}, {"(CELL * (REACH - 0.6)).toFixed(1)", T::fixed(CELL * (REACH - 0.6), 1)}}));
    s.vertexShader = "attribute vec2 tip;varying vec2 vTip;uniform float gust,gale;uniform vec3 eye;\n" + s.vertexShader;
    T::patch(s.fragmentShader, "#include <color_fragment>",
             T::fillIn(glsl::bladeColor, {{R"~(dry ? "vec3(.12,.1,.04),vec3(.42,.36,.16)" : "vec3(.028,.058,.016),vec3(.15,.23,.055)")~",
                                           dry ? "vec3(.12,.1,.04),vec3(.42,.36,.16)" : "vec3(.028,.058,.016),vec3(.15,.23,.055)"}}));
    T::patch(s.fragmentShader, "#include <normal_fragment_begin>", "#include <normal_fragment_begin>\n normal=normalize(vNormal);");
    s.fragmentShader = "varying vec2 vTip;\n" + s.fragmentShader;
  };
  auto mesh = T::InstancedMesh(patch(480), material, (2 * REACH + 1) * (2 * REACH + 1));
  mesh->frustumCulled = false;
  mesh->receiveShadow = mesh->noReflection = true;
  mesh->count = 0;
  scene.add(mesh);
  // The height of the lawn there, or nothing.
  auto ground = [lawns](double x, double z) {
    constexpr double half = CELL / 2;
    for (auto& p : lawns)
      if (std::abs(x - p.x) <= p.w / 2 - half && std::abs(z - p.z) <= p.l / 2 - half) return p.pond && std::hypot((x - p.pond->x) / 35, (z - p.pond->z) / 26) < 1 ? UNSET : p.y;
    // Nor does it grow through the floor of the airport.
    if (x > entrance - 16 && x < entrance + 44 && std::abs(z - aisle) < 28) return UNSET;
    using land::height;
    const bool open =
        land::clearance(x, z) > half * 1.5 + 0.6 && !height(x - half, z - half) && !height(x + half, z + half) && !height(x - half, z + half) && !height(x + half, z - half);
    return open ? -0.09 : UNSET;
  };
  double wasI = UNSET, wasJ = UNSET;
  return [=](const T::Vector3& camera, bool on) mutable {
    mesh->visible = on && camera.y < 30;
    if (!mesh->visible) return;
    eye->value = camera;
    const double i = std::floor(camera.x / CELL), j = std::floor(camera.z / CELL);
    if (i == wasI && j == wasJ) return;
    wasI = i, wasJ = j;
    int n = 0;
    for (int a = -REACH; a <= REACH; a++)
      for (int b = -REACH; b <= REACH; b++) {
        if (a * a + b * b > REACH * REACH) continue;
        const double x = (i + a + 0.5) * CELL, z = (j + b + 0.5) * CELL, y = ground(x, z);
        if (std::isnan(y)) continue;
        const double turn = std::fmod(std::abs(i + a + 3 * (j + b)), 4) * PI / 2;
        mesh->setMatrixAt(n++, T::Matrix4().compose({x, y, z}, T::Quaternion().setFromEuler({0, turn, 0}), {1, 1, 1}));
      }
    mesh->count = n;
  };
}
