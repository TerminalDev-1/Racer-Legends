#include "greenery.hpp"
#include "facade.hpp"
#include "glsl/greenery.hpp"

const T::Ref<double> gale = T::ref(0.0);
// Leaves share one sway so a gust moves down the street.
static T::Mat sway(const T::Mat& mat, const T::Ref<double>& clock, double amount, const T::Ref<double>& phase) {
  mat->onBeforeCompile = [=](T::Shader& s) {
    s.uniforms["gust"] = clock;
    s.uniforms["gale"] = gale;
    if (phase) s.uniforms["phase"] = phase;
    T::patch(s.vertexShader, "#include <begin_vertex>", T::fillIn(glsl::swayVertex, {{"amount.toFixed(3)", T::fixed(amount, 3)}}));
    s.vertexShader = "uniform float gust,gale;varying vec3 world;varying vec3 leaf;\n" + s.vertexShader;
    if (!phase) return;
    // The heart of the crown stays dark, the outer leaves catch the light,
    // and street lamps light the underside after dark.
    T::patch(s.fragmentShader, "#include <color_fragment>", glsl::crownColor);
    T::patch(s.fragmentShader, "#include <opaque_fragment>", glsl::crownLight);
    s.fragmentShader = "varying vec3 world;varying vec3 leaf;uniform float phase;" + lampLight() + s.fragmentShader;
  };
  return mat;
}
Plant crown(const Random& random, const T::Ref<double>& clock, const T::Ref<double>& phase) {
  using T::Vector3;
  // A spray of small leaves on twigs, denser towards the stem.
  Canvas ctx(512, 512);
  ctx.strokeStyle = "#4b4230";
  for (int i = 0; i < 11; i++) {
    const double a = random() * 6.283;
    ctx.lineWidth = 2 + random() * 2.5;
    ctx.beginPath();
    ctx.moveTo(256, 256);
    ctx.quadraticCurveTo(256 + 90 * std::cos(a + 0.4), 256 + 90 * std::sin(a + 0.4), 256 + 200 * std::cos(a), 256 + 200 * std::sin(a));
    ctx.stroke();
  }
  for (int i = 0; i < 1150; i++) {
    const double a = random() * 6.283, r = std::pow(random(), 0.62) * (188 + 46 * std::sin(a * 5 + 1)), x = 256 + r * std::cos(a), y = 256 + r * std::sin(a);
    const double light = 17 + (i / 1150.0) * 20 + random() * 10, size = 8 + random() * 6, h = 76 + random() * 28, sat = 32 + random() * 16;
    ctx.fillStyle = hsl(h, sat, light);
    ctx.save();
    ctx.translate(x, y);
    ctx.rotate(a + (random() - 0.5) * 2.2);
    ctx.beginPath();
    ctx.moveTo(-size, 0);
    ctx.quadraticCurveTo(-size * 0.1, -size * 0.75, size, 0);
    ctx.quadraticCurveTo(-size * 0.1, size * 0.75, -size, 0);
    ctx.fill();
    ctx.restore();
  }
  // Clumps of foliage on separate boughs, rather than one round ball.
  static const double boughs[][4] = {{0, 0.25, 0.02, 0.24},     {0.17, 0.15, 0.13, 0.21},  {-0.16, 0.18, -0.12, 0.22}, {0.28, 0.0, -0.04, 0.2},    {-0.27, 0.01, 0.1, 0.21},
                                     {0.06, 0.02, -0.28, 0.2}, {-0.04, 0.0, 0.29, 0.2},   {0.18, -0.16, -0.18, 0.16}, {-0.2, -0.17, -0.13, 0.17}, {0.1, -0.18, 0.19, 0.17}};
  std::vector<double> pos, nor, uv;
  std::vector<unsigned> idx;
  for (auto& [bx, by, bz, size] : boughs)
    for (int i = 0; i < 9; i++) {
      const double y = 1 - (2 * (i + 0.5)) / 9, a = i * 2.39996 + bx * 20, r = std::sqrt(1 - y * y);
      const Vector3 n{r * std::cos(a), y, r * std::sin(a)};
      const Vector3 p = Vector3{bx, by, bz}.addScaledVector(n, size * (0.5 + random() * 0.34));
      const double lx = random() - 0.5, ly = random() * 0.6, lz = random() - 0.5;
      const Vector3 look = (n + Vector3{lx, ly, lz}).normalize();
      const T::Quaternion q = T::Quaternion().setFromUnitVectors({0, 0, 1}, look);
      const double w = size * (1.2 + random() * 0.45);
      const unsigned base = unsigned(pos.size() / 3);
      for (auto [cx, cy] : {std::pair{-0.5, -0.5}, {0.5, -0.5}, {0.5, 0.5}, {-0.5, 0.5}}) {
        const Vector3 v = Vector3{cx * w, cy * w, 0}.applyQuaternion(q).add(p);
        pos.insert(pos.end(), {v.x, v.y, v.z});
        // Round normals shade the whole crown as one soft volume.
        const Vector3 m = (n * 0.7 + v.clone().normalize()).normalize();
        nor.insert(nor.end(), {m.x, m.y, m.z});
        uv.insert(uv.end(), {cx + 0.5, cy + 0.5});
      }
      idx.insert(idx.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
    }
  // Trunk in metres across and one unit tall, forking into the crown.
  auto limb = [](Vector3 a, Vector3 to, double r0, double r1) {
    Vector3 d = to - a;
    const double l = d.length();
    return T::CylinderGeometry(r1, r0, l, 7, 1, true).translate(0, l / 2, 0).applyQuaternion(T::Quaternion().setFromUnitVectors({0, 1, 0}, d.normalize())).translate(a.x, a.y, a.z);
  };
  Plant p;
  p.trunk = T::mergeGeometries({limb({0, 0, 0}, {0.02, 0.14, 0}, 0.23, 0.145), limb({0.02, 0.12, 0}, {0.05, 0.95, 0.03}, 0.145, 0.105), limb({0.05, 0.9, 0.03}, {0.5, 1.45, 0.2}, 0.08, 0.03),
                                limb({0.05, 0.86, 0.03}, {-0.55, 1.4, 0.15}, 0.075, 0.03), limb({0.05, 0.92, 0.03}, {0.05, 1.5, -0.5}, 0.07, 0.025)});
  p.geometry = T::BufferGeometry(pos, idx, uv, nor);
  p.material = sway(T::MeshLambertMaterial({.map = T::CanvasTexture(ctx, true, 4), .alphaTest = 0.42, .side = T::DoubleSide}), clock, 0.011, phase);
  return p;
}
Plant palm(const Random& random, const T::Ref<double>& clock) {
  Canvas ctx(512, 128);
  ctx.s.roundCap = true;
  for (int i = 0; i < 62; i++)
    for (int s : {-1, 1}) {
      const double x = 14 + i * 7.9, reach = 59 * std::sin(std::min(1.0, (x + 40) / 210) * 1.57) * (1 - std::pow(x / 540, 3));
      const double h = 78 + random() * 22, sat = 40 + random() * 14, l = 24 + random() * 20;
      ctx.strokeStyle = hsl(h, sat, l);
      ctx.lineWidth = 5.4;
      ctx.beginPath();
      ctx.moveTo(x, 64);
      ctx.quadraticCurveTo(x + 14, 64 + s * reach * 0.5, x + 34, 64 + s * reach);
      ctx.stroke();
    }
  ctx.strokeStyle = "#8a8b4b";
  ctx.lineWidth = 7;
  ctx.beginPath();
  ctx.moveTo(0, 64);
  ctx.lineTo(500, 64);
  ctx.stroke();
  std::vector<double> pos, nor, uv;
  std::vector<unsigned> idx;
  // Arched fronds in three tiers, drooping further with age.
  for (int f = 0; f < 19; f++) {
    const double a = f * 2.39996, tier = f / 19.0, rise = 0.95 - tier * 1.15, length = 0.86 + random() * 0.2, dx = std::cos(a), dz = std::sin(a);
    const unsigned base = unsigned(pos.size() / 3);
    for (unsigned i = 0; i <= 6; i++) {
      const double t = i / 6.0, out = length * t * (1 - 0.17 * t), y = rise * t * 0.55 - t * t * (0.5 + tier * 0.35);
      for (int s : {-1, 0, 1}) {
        const double w = s * 0.165;
        pos.insert(pos.end(), {dx * out - dz * w, y - std::abs(s) * 0.055, dz * out + dx * w});
        nor.insert(nor.end(), {dx * 0.35 - dz * s * 0.35, 0.86, dz * 0.35 + dx * s * 0.35});
        uv.insert(uv.end(), {t, 0.5 + s * 0.5});
      }
      if (i)
        for (unsigned k : {0u, 1u}) {
          const unsigned b = base + i * 3 + k;
          idx.insert(idx.end(), {b - 3, b, b - 2, b - 2, b, b + 1});
        }
    }
  }
  Plant p;
  p.geometry = T::BufferGeometry(pos, idx, uv, nor);
  // Unit-height trunk with ring scars and a gentle lean.
  p.trunk = T::CylinderGeometry(0.13, 0.2, 1, 9, 12, true).translate(0, 0.5, 0);
  for (int i = 0; i < p.trunk.count(); i++) {
    const T::Vector3 v = p.trunk.at(i);
    const double ring = 1 + 0.09 * std::fmod(util::round(v.y * 12), 2) + 0.35 * std::max(0.0, 0.08 - v.y) * 8;
    p.trunk.setAt(i, v.x * ring + 0.55 * v.y * v.y, v.y, v.z * ring);
  }
  p.trunk.computeVertexNormals();
  p.material = sway(T::MeshLambertMaterial({.map = T::CanvasTexture(ctx, true, 4), .alphaTest = 0.4, .side = T::DoubleSide}), clock, 0.02, {});
  return p;
}
