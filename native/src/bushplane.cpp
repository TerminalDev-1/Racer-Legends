#include "bushplane.hpp"
#include "bodywork.hpp"
#include <array>

constexpr double SPAN = 7.6;
using Point = std::array<double, 3>;
// Cross-sections from nose to tail: z, half width, bottom, top.
static const std::array<double, 4> hull[] = {{-4.55, 0.3, 1.42, 1.98}, {-4.35, 0.5, 1.2, 2.16},   {-3.6, 0.6, 1.02, 2.28},  {-2.75, 0.7, 0.92, 2.36},
                                             {-2.3, 0.8, 0.88, 2.5},   {-1.75, 0.84, 0.86, 2.86}, {-0.9, 0.86, 0.86, 2.95}, {1.4, 0.86, 0.88, 2.95},
                                             {2.4, 0.78, 1.05, 2.9},   {3.8, 0.5, 1.52, 2.76},    {5.4, 0.22, 2.02, 2.62},  {6.3, 0.07, 2.3, 2.54}};
static std::array<double, 4> at(double z) {
  size_t i = 1;
  while (i < std::size(hull) - 1 && hull[i][0] < z) i++;
  const auto &a = hull[i - 1], &b = hull[i];
  const double t = util::clamp((z - a[0]) / (b[0] - a[0]), 0, 1);
  std::array<double, 4> v;
  for (size_t k = 0; k < 4; k++) v[k] = a[k] + (b[k] - a[k]) * t;
  return v;
}
// A point on the skin: `a` goes round from the top (0) by the right side.
static T::Vector3 skin(double z, double a, double out = 0) {
  const auto [_, w, low, top] = at(z);
  const double h = (top - low) / 2, p = 2.9, c = std::cos(a), s = std::sin(a);
  const double r = 1 / std::pow(std::pow(std::abs(s), p) + std::pow(std::abs(c), p), 1 / p);
  return {s * r * (w + out), low + h + c * r * (h + out), z};
}
static T::Geometry panel(double z0, double z1, double a0, double a1, double out = 0.012, int n = 8, int m = 6) {
  std::vector<double> points;
  std::vector<unsigned> index;
  for (int i = 0; i <= n; i++)
    for (int j = 0; j <= m; j++) {
      const auto p = skin(z0 + (z1 - z0) * i / n, a0 + (a1 - a0) * j / m, out);
      points.insert(points.end(), {p.x, p.y, p.z});
    }
  const int w = m + 1;
  for (int i = 0; i < n; i++)
    for (int j = 0; j < m; j++)
      for (const int k : {i * w + j, i * w + j + 1, (i + 1) * w + j, i * w + j + 1, (i + 1) * w + j + 1, (i + 1) * w + j}) index.push_back(unsigned(k));
  return T::BufferGeometry(points, index).computeVertexNormals();
}
// A wing or fin: an aerofoil drawn out along x, with a taper.
static T::Geometry foil(double span, double root, double tip, double thick, double sweep = 0) {
  std::vector<double> points;
  std::vector<unsigned> index;
  const int ring = 18;
  for (int i = 0; i <= 10; i++) {
    const double t = i / 10., chord = root + (tip - root) * t, fat = thick * (i == 10 ? 0.35 : 1 - 0.35 * t);
    for (int j = 0; j < ring; j++) {
      const double a = double(j) / ring * PI * 2, x = (1 - std::cos(a)) / 2; // 0 at the leading edge
      const double y = std::sin(a) * fat * (1.15 * std::sqrt(x) - 1.15 * x + 0.04) * (std::sin(a) > 0 ? 1.25 : 0.7);
      points.insert(points.end(), {span * t, y, (x - 0.3) * chord + sweep * t});
    }
  }
  for (int i = 0; i < 10; i++)
    for (int j = 0; j < ring; j++) {
      const int k = (j + 1) % ring;
      for (const int v : {i * ring + j, (i + 1) * ring + j, i * ring + k, i * ring + k, (i + 1) * ring + j, (i + 1) * ring + k}) index.push_back(unsigned(v));
    }
  return T::BufferGeometry(points, index).computeVertexNormals();
}
// A round bar between two points.
static T::Geometry strut(const T::Vector3& a, const T::Vector3& b, double r, double flat = 1) {
  const T::Vector3 way = b - a, middle = (a + b) * 0.5;
  return T::CylinderGeometry(r, r, way.length(), 12)
      .scale(1, 1, flat)
      .applyQuaternion(T::Quaternion().setFromUnitVectors({0, 1, 0}, way.clone().normalize()))
      .translate(middle.x, middle.y, middle.z);
}
Bushplane::Bushplane() {
  const auto mat = [](int color, double roughness = 0.45, double metalness = 0.25) {
    return T::MeshStandardMaterial({.color = color, .metalness = metalness, .roughness = roughness, .side = T::DoubleSide});
  };
  const auto body = mat(0xd8d5ca, 0.42), stripe = mat(0x5d2a24, 0.5), steel = mat(0x8d9498, 0.35, 0.8), dark = mat(0x1b1d1f, 0.7, 0.1), rubber = mat(0x141516, 0.95, 0),
             primer = mat(0x8b8f86, 0.8, 0.1);
  const auto glass = T::MeshPhysicalMaterial({.color = 0x0b1216, .metalness = 0.3, .roughness = 0.08, .clearcoat = 1, .side = T::DoubleSide});
  const auto add = [&](const T::Mat& material, const std::vector<T::Geometry>& parts) {
    const auto m = T::Mesh(merge(parts), material);
    m->castShadow = m->receiveShadow = true;
    root->add(m);
  };
  using List = std::vector<T::Geometry>;
  List parts{panel(-4.55, 6.3, 0, PI * 2, 0, 60, 40), T::SphereGeometry(1, 24, 14, 0, PI * 2, 0, PI / 2).rotateX(-PI / 2).scale(0.3, 0.28, 0.14).translate(0, 1.7, -4.55),
             T::BoxGeometry(1.2, 0.22, 1.75).translate(0, 2.98, -0.28)};
  for (const double s : Each{-1, 1}) parts.push_back(foil(SPAN, 1.72, 1.3, 0.62).scale(s, 1, 1).rotateZ(s * 0.025).translate(s * 0.3, 3.02, -0.45));
  add(body, parts);
  parts.clear();
  for (const double s : Each{-1, 1}) parts.push_back(foil(2.5, 1.15, 0.75, 0.3, 0.16).scale(s, 1, 1).translate(0, 2.5, 5.55));
  parts.push_back(foil(2.1, 1.7, 0.85, 0.3, 0.85).rotateZ(PI / 2).translate(0, 2.5, 5.35));
  add(body, parts);
  // Where the name of an owner should be, somebody has been over it with primer.
  add(primer, {panel(2.5, 3.9, -1.15, -1.85, 0.014), panel(2.5, 3.9, 1.15, 1.85, 0.014)});
  parts.clear();
  for (const double s : Each{-1, 1}) {
    parts.push_back(panel(-4.3, 5.6, s * 1.62, s * 1.8, 0.01, 40, 2));
    parts.push_back(T::BoxGeometry(0.02, 0.5, 0.8).translate(s * 0.075, 4.1, 6.15));
  }
  add(stripe, parts);
  // Windscreen, doors and five windows a side.
  parts = {panel(-2.28, -1.74, -0.98, 0.98, 0.014, 6, 16)};
  for (const double s : Each{-1, 1})
    for (const auto& [a, b] : {std::pair{-1.62, -0.9}, {-0.55, 0.0}, {0.25, 0.8}, {1.05, 1.55}}) parts.push_back(panel(a, b, s * 0.92, s * 1.34, 0.014));
  add(glass, parts);
  parts = {panel(0.95, 0.97, 0.9, 2.35, 0.013, 1, 12), panel(2.2, 2.22, 0.9, 2.35, 0.013, 1, 12)};
  for (const double s : Each{-1, 1})
    for (const double z : Each{-1.68, -0.8}) parts.push_back(panel(z, z + 0.02, s * 0.9, s * 2.3, 0.013, 1, 12));
  add(dark, parts);
  // Struts, gear, exhaust and the air intake under the nose.
  parts = {strut({0, 1.2, -3.2}, {0, 0.4, -3.35}, 0.06), tube(0.075, 0.5, 0.42, 1.2, -3.75, 16, 'z'), tube(0.075, 0.5, -0.42, 1.2, -3.75, 16, 'z')};
  for (const double s : Each{-1, 1}) {
    parts.push_back(strut({s * 0.8, 1.05, -0.35}, {s * 4.1, 3.05, -0.5}, 0.055, 2.2));
    parts.push_back(strut({s * 0.78, 1.05, 0.15}, {s * 4.1, 3.05, 0.2}, 0.04, 2));
    parts.push_back(strut({s * 0.55, 0.95, 0.35}, {s * 1.5, 0.42, 0.35}, 0.07, 1.6));
  }
  add(steel, parts);
  add(dark, {T::BoxGeometry(0.5, 0.16, 0.1).translate(0, 1.2, -4.42), T::BoxGeometry(0.16, 0.5, 0.02).translate(0, 3.05, 6.32)});
  add(rubber, {T::TorusGeometry(0.26, 0.15, 12, 26).rotateY(PI / 2).translate(-1.55, 0.41, 0.35), T::TorusGeometry(0.26, 0.15, 12, 26).rotateY(PI / 2).translate(1.55, 0.41, 0.35),
               T::TorusGeometry(0.2, 0.12, 12, 24).rotateY(PI / 2).translate(0, 0.32, -3.35)});
  add(steel, {tube(0.16, 0.14, -1.55, 0.41, 0.35, 18), tube(0.16, 0.14, 1.55, 0.41, 0.35, 18), tube(0.12, 0.14, 0, 0.32, -3.35, 18)});
  // The propeller: three blades, or a blur.
  prop->position.set(0, 1.7, -4.72);
  prop->add(T::Mesh(T::ConeGeometry(0.2, 0.42, 22).rotateX(-PI / 2).translate(0, 0, -0.16), steel));
  for (int i = 0; i < 3; i++) {
    const auto blade = T::Mesh(T::BoxGeometry(0.15, 1.28, 0.028).translate(0, 0.7, 0), dark);
    blade->face(T::Quaternion().setFromAxisAngle({0, 0, 1}, i * PI * 2 / 3) * T::Quaternion().setFromAxisAngle({0, 1, 0}, 0.45));
    blade->castShadow = true;
    prop->add(blade);
    blades.push_back(blade);
  }
  prop->add(
      T::Mesh(T::CircleGeometry(1.34, 40),
              T::ShaderMaterial(
                  "varying vec2 p;void main(){p=position.xy;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}",
                  "varying vec2 p;uniform float a;void "
                  "main(){float r=length(p)/1.34;gl_FragColor=vec4(vec3(.16,.17,.18)+.25*smoothstep(.93,.95,r),a*(.16+.07*sin(atan(p.y,p.x)*6.))*(1.-smoothstep(.97,1.,r)));}",
                  {{"a", haze}}, {.side = T::DoubleSide, .transparent = true, .depthWrite = false})));
  root->add(prop);
  // Lights: red and green on the tips, white on the tail.
  for (const auto& [x, y, z, color] : {std::tuple{-SPAN - 0.3, 3.22, -0.6, 0xff2a1c}, {SPAN + 0.3, 3.22, -0.6, 0x21ff7c}, {0., 2.6, 6.4, 0xffffff}}) {
    const auto m = T::Mesh(T::SphereGeometry(0.055, 12, 8), T::MeshBasicMaterial({.color = T::Color(color).multiplyScalar(4)}));
    m->position.set(x, y, z);
    root->add(m);
  }
}
void Bushplane::spin(double dt, double rate) {
  prop->rotation.z += dt * (rate > 0.15 ? 31 : rate * 60);
  haze->value = std::min(1., rate * 1.6);
  for (auto& b : blades) b->visible = rate < 0.6;
}
