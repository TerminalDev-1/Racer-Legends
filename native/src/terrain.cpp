#include "terrain.hpp"
#include "navigation.hpp"
#include "world.hpp"
#include "glsl/terrain.hpp"

namespace land {
static double smooth(double t) {
  const double k = util::clamp(t, 0, 1);
  return k * k * (3 - 2 * k);
}
static double hash(double x, double z) {
  const double n = std::sin(x * 127.1 + z * 311.7) * 43758.5453;
  return n - std::floor(n);
}
static double noise(double x, double z) {
  const double i = std::floor(x), j = std::floor(z), u = x - i, v = z - j, a = u * u * (3 - 2 * u), b = v * v * (3 - 2 * v);
  return (hash(i, j) * (1 - a) + hash(i + 1, j) * a) * (1 - b) + (hash(i, j + 1) * (1 - a) + hash(i + 1, j + 1) * a) * b;
}
double clearance(double x, double z) {
  double least = INF;
  for (auto& g : grids) least = std::min(least, std::hypot(std::max({g.west - 11 - x, 0.0, x - g.east - 11}), std::max({g.north - 11 - z, 0.0, z - g.south - 11})));
  least = std::min(least, std::hypot(std::max({estate.west - x, 0.0, x - estate.east}), std::max({estate.north - z, 0.0, z - estate.south})));
  for (auto& edge : links)
    // The bends are gentle, so a handful of points around here will do.
    for (int k = -6; k <= 6; k++) {
      const double at = util::clamp(x + k * 40, edge.start, edge.end);
      least = std::min(least, std::hypot(at - x, edge.at(at) - z) - edge.width);
    }
  // The river and everything beyond it belongs to the waterfront.
  return std::min(least, x - 11);
}
double height(double x, double z) {
  const double free = smooth((clearance(x, z) - CLEAR) / RISE);
  if (!free) return 0;
  const double broad = noise(x / 310 + 4.3, z / 270 + 9.1), folds = noise(x / 118 + 31.7, z / 104 + 2.6);
  return free * (3 + 46 * broad * broad + 13 * folds * folds);
}
}

namespace land {
void terrain(T::Scene& scene) {
  constexpr double west = 11, eastern = 5900, northern = -3300, southern = 3300, cell = 26;
  const int cols = int(util::round((eastern - west) / cell)), rows = int(util::round((southern - northern) / cell));
  // In tiles, so the ones behind the camera cost nothing.
  constexpr int across = 10, down = 10;
  const bool dry = region == Region::pk || region == Region::in;
  auto tiles = T::Group();
  auto material = T::MeshStandardMaterial({.roughness = 0.96, .vertexColors = true});
  material->onBeforeCompile = [](T::Shader& s) {
    s.vertexShader = "varying vec3 land;\n" + T::replaced(s.vertexShader, "#include <begin_vertex>", "#include <begin_vertex>\n land=(modelMatrix*vec4(position,1.)).xyz;");
    s.fragmentShader = glsl::landNoise + T::replaced(s.fragmentShader, "#include <color_fragment>", glsl::landColor);
  };
  const T::Color low(dry ? 0x6d6134 : 0x34441d), high(dry ? 0x85774a : 0x4c552a), field[] = {0x5c6430, 0x3a4c22, 0x75693a, 0x2f421f};
  const int wide = (cols + across - 1) / across, tall = (rows + down - 1) / down;
  for (int tx = 0; tx < across; tx++)
    for (int tz = 0; tz < down; tz++) {
      const int c0 = tx * wide, c1 = std::min(cols, c0 + wide), r0 = tz * tall, r1 = std::min(rows, r0 + tall);
      if (c1 <= c0 || r1 <= r0) continue;
      const int n = c1 - c0 + 1, m = r1 - r0 + 1;
      std::vector<double> pos, nor;
      std::vector<float> col;
      std::vector<unsigned> idx;
      const double ox = west + ((c0 + c1) / 2.0) * cell, oz = northern + ((r0 + r1) / 2.0) * cell;
      for (int j = 0; j < m; j++)
        for (int i = 0; i < n; i++) {
          const double x = west + (c0 + i) * cell, z = northern + (r0 + j) * cell, y = height(x, z);
          util::append(pos, std::array{x - ox, y, z - oz});
          const double sx = (height(x + 4, z) - height(x - 4, z)) / 8, sz = (height(x, z + 4) - height(x, z - 4)) / 8, l = std::sqrt(sx * sx + 1 + sz * sz);
          util::append(nor, std::array{-sx / l, 1 / l, -sz / l});
          // A patchwork of fields on the higher ground.
          const T::Color& plot = field[size_t(std::floor(hash(std::floor((x + z * 0.3) / 140), std::floor((z - x * 0.2) / 110)) * 4))];
          T::Color tone = low;
          tone.lerp(high, std::min(1.0, y / 42));
          if (!dry) tone.lerp(plot, 0.55 * smooth((y - 2) / 8));
          util::append(col, std::array{float(tone.r), float(tone.g), float(tone.b)});
        }
      for (int j = 0; j < m - 1; j++)
        for (int i = 0; i < n - 1; i++) {
          const unsigned a = unsigned(j * n + i), row = unsigned(n);
          const double u = west + (c0 + i) * cell, v = northern + (r0 + j) * cell;
          // Nothing under the streets themselves.
          if (util::some(grids, [&](auto& g) { return u > g.west - 9 && u + cell < g.east + 9 && v > g.north - 9 && v + cell < g.south + 9; })) continue;
          util::append(idx, std::array{a, a + row, a + 1, a + 1, a + row, a + row + 1});
        }
      if (idx.empty()) continue;
      auto g = T::BufferGeometry(pos, idx, {}, nor);
      g->color = std::move(col);
      auto tile = T::Mesh(g, material);
      tile->position.set(ox, -0.09, oz);
      tile->receiveShadow = tile->still = true;
      tiles->add(tile);
    }
  scene.add(tiles);
}
}
