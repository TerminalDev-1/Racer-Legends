// Port of bodywork.js.
#include "bodywork.hpp"
#include <functional>

Curve::Curve(const std::vector<std::vector<double>>& rows, size_t column) {
  for (auto& r : rows) x.push_back(r[0]), y.push_back(r[column]);
  for (size_t i = 0; i + 1 < x.size(); i++) d.push_back((y[i + 1] - y[i]) / (x[i + 1] - x[i]));
  for (size_t i = 0; i < x.size(); i++) m.push_back(i == 0 ? d[0] : i == d.size() ? d[i - 1] : d[i - 1] * d[i] <= 0 ? 0 : 2 * d[i - 1] * d[i] / (d[i - 1] + d[i]));
}
double Curve::operator()(double v) const {
  if (v <= x[0]) return y[0];
  size_t i = 0;
  while (i + 1 < d.size() && v > x[i + 1]) i++;
  const double h = x[i + 1] - x[i], t = std::min(1.0, (v - x[i]) / h);
  return (1 + 2 * t) * (1 - t) * (1 - t) * y[i] + t * (1 - t) * (1 - t) * h * m[i] + t * t * (3 - 2 * t) * y[i + 1] + t * t * (t - 1) * h * m[i + 1];
}
using Spot = T::Vector3;
static T::Geometry sheet(int cols, int rows, const std::function<Spot(double, double)>& at, bool flip = false) {
  std::vector<double> pts;
  std::vector<unsigned> idx;
  for (int i = 0; i <= rows; i++)
    for (int j = 0; j <= cols; j++) {
      const Spot p = at(double(i) / rows, double(j) / cols);
      util::append(pts, std::array{p.x, p.y, p.z});
    }
  for (int i = 0; i < rows; i++)
    for (int j = 0; j < cols; j++) {
      const unsigned a = unsigned(i * (cols + 1) + j), b = a + unsigned(cols) + 1;
      if (flip) util::append(idx, std::array{a, b, a + 1, b, b + 1, a + 1});
      else util::append(idx, std::array{a, a + 1, b, b, a + 1, b + 1});
    }
  return T::BufferGeometry(pts, idx).computeVertexNormals();
}
T::Geometry lower(const CarSpec& spec, int detail) {
  const Curve width(spec.rows, 1), shoulder(spec.rows, 2), deck(spec.rows, 3);
  const double z0 = spec.rows.front()[0], z1 = spec.rows.back()[0], floor = spec.floor, radius = spec.radius;
  std::vector<double> stations, zs;
  for (int i = 0; i <= 26 * detail; i++) stations.push_back(z0 + (z1 - z0) * i / (26 * detail));
  for (double a : spec.arches)
    for (int i = 0; i <= 14 * detail; i++) stations.push_back(a - radius * std::cos(i * PI / (14 * detail)));
  std::sort(stations.begin(), stations.end());
  for (size_t i = 0; i < stations.size(); i++)
    if (!i || stations[i] - stations[i - 1] > 0.004) zs.push_back(stations[i]);
  auto bottom = [&](double z) {
    double y = floor;
    for (double a : spec.arches)
      if (const double d = std::abs(z - a); d < radius) y = std::max(y, spec.hub + std::sqrt(radius * radius - d * d));
    return y;
  };
  const int side = 8 * detail, top = 7 * detail, n = side * 2 + top * 2;
  auto at = [&](double row, double col) -> Spot {
    const double z = zs[size_t(util::round(row * double(zs.size() - 1)))], w = width(z), sh = shoulder(z), dk = deck(z), lip = std::min(bottom(z), sh - 0.05);
    const int k = int(util::round(col * n)), s = k <= n / 2 ? 1 : -1, q = k <= n / 2 ? k : n - k;
    if (q <= side) {
      const double y = lip + (sh - lip) * q / side, u = (y - floor) / (sh - floor);
      const double bulge = 1 - 0.085 * std::pow(1 - std::min(1.0, u / 0.62), 2) - 0.055 * std::pow(std::max(0.0, (u - 0.62) / 0.38), 2);
      return {s * w * bulge, y, z};
    }
    const double t = double(q - side) / top, x = 0.945 * w * (0.22 * std::cos(t * PI / 2) + 0.78 * (1 - t));
    return {s * x, sh + (dk - sh) * std::pow(std::sin(t * PI / 2), 0.8), z};
  };
  std::vector<T::Geometry> parts{sheet(n, int(zs.size()) - 1, at)};
  for (int end : {0, 1}) {
    std::vector<Spot> ring;
    for (int j = 0; j <= n; j++) ring.push_back(at(end, double(j) / n));
    parts.push_back(sheet(n, 1, [&](double i, double j) { return i ? ring[size_t(util::round(j * n))] : Spot{0, ring[0].y, ring[0].z}; }, end == 1));
  }
  return T::mergeGeometries(parts);
}
double deckAt(const CarSpec& spec, double x, double z) {
  const double w = Curve(spec.rows, 1)(z), sh = Curve(spec.rows, 2)(z), dk = Curve(spec.rows, 3)(z);
  double lo = 0, hi = 1;
  for (int i = 0; i < 20; i++) {
    const double t = (lo + hi) / 2;
    (0.945 * w * (0.22 * std::cos(t * PI / 2) + 0.78 * (1 - t)) > std::abs(x) ? lo : hi) = t;
  }
  return sh + (dk - sh) * std::pow(std::sin(lo * PI / 2), 0.8);
}
Greenhouse greenhouse(const CarSpec& spec, int detail) {
  const Curve base(spec.cabin, 1), roof(spec.cabin, 2), low(spec.cabin, 3), high(spec.cabin, 4);
  const double z0 = spec.cabin.front()[0], z1 = spec.cabin.back()[0];
  auto surface = [&](double z, double v, double out = 0) -> Spot {
    const double s = v < 0.5 ? 1 : -1, q = 1 - std::abs(v - 0.5) * 2, b = base(z), r = std::max(roof(z), b + 0.002), bend = 0.62;
    double x, y;
    if (q < bend) {
      const double t = q / bend, round = t * t * t * 0.12;
      x = low(z) + (high(z) - low(z)) * (t - round * 0.3);
      y = b + (r - b) * (0.93 * t - round * 0.1);
    } else {
      const double t = (q - bend) / (1 - bend);
      x = (high(z) + 0.036 * (low(z) - high(z)) * 0.3) * (1 - t);
      y = b + (r - b) * (0.918 + 0.082 * std::sin(t * PI / 2));
    }
    return {s * (x + out * (q < bend ? 1 : 0.2)), y + out * (q < bend ? 0.3 : 1), z};
  };
  auto patch = [&](double a, double b, double v0, double v1, int n, int m, double out = 0) {
    return sheet(m * detail, n * detail, [&](double i, double j) { return surface(a + (b - a) * i, v0 + (v1 - v0) * j, out); });
  };
  const double ra = spec.roof[0], rb = spec.roof[1];
  std::vector<T::Geometry> panels{patch(ra, rb, 0.29, 0.71, 8, 10, 0.012)};
  for (bool mirror : {false, true}) {
    auto strip = [&](double from, double to, double a, double b, int n, int m, double out) { return mirror ? patch(from, to, 1 - b, 1 - a, n, m, out) : patch(from, to, a, b, n, m, out); };
    panels.push_back(strip(ra, rb, 0.255, 0.3, 8, 2, 0.013));
    for (auto& p : spec.pillars) panels.push_back(strip(p[0], p[1], 0.004, 0.29, 2, 6, 0.011));
    for (auto [from, to] : {std::pair{z0 + 0.02, ra}, std::pair{rb, z1 - 0.02}})
      panels.push_back(sheet(2, 8 * detail,
                             [&, from = from, to = to](double i, double j) {
                               const double v = 0.262 + 0.05 * j;
                               return surface(from + (to - from) * i, mirror ? 1 - v : v, 0.012);
                             },
                             mirror));
  }
  return {patch(z0, z1, 0, 1, 22, 20), T::mergeGeometries(panels)};
}
T::Geometry boxAt(double w, double h, double d, double x, double y, double z, double rx, double rz) {
  auto g = T::BoxGeometry(w, h, d);
  if (rx) g.rotateX(rx);
  if (rz) g.rotateZ(rz);
  return g.translate(x, y, z);
}
T::Geometry tube(double r, double length, double x, double y, double z, int segments, char axis, double r2) {
  auto g = T::CylinderGeometry(r, r2 ? r2 : r, length, segments);
  if (axis == 'x') g.rotateZ(PI / 2);
  if (axis == 'z') g.rotateX(PI / 2);
  return g.translate(x, y, z);
}
T::Geometry merge(const std::vector<T::Geometry>& list) {
  auto g = T::mergeGeometries(list);
  g->uv.clear(), g->color.clear();
  return g;
}
std::vector<T::Geometry> liners(const CarSpec& spec, double inner) {
  std::vector<T::Geometry> list;
  for (double a : spec.arches)
    for (double s : Each{-1, 1}) list.push_back(tube(spec.radius - 0.004, 0.42, s * inner, spec.hub + 0.02, a, 20));
  return list;
}
Wheel wheel(double r, double width, int spokes) {
  auto tire = T::LatheGeometry({{r * 0.7, -width / 2}, {r * 0.93, -width / 2}, {r, -width * 0.36}, {r, width * 0.36}, {r * 0.93, width / 2}, {r * 0.7, width / 2}}, 28).rotateZ(PI / 2);
  std::vector<T::Geometry> rim{T::TorusGeometry(r * 0.69, r * 0.035, 6, 28).rotateY(PI / 2).translate(width / 2 - 0.006, 0, 0),
                               T::TorusGeometry(r * 0.69, r * 0.035, 6, 28).rotateY(PI / 2).translate(-width / 2 + 0.006, 0, 0), tube(r * 0.14, width * 0.9, 0, 0, 0, 14)};
  for (int i = 0; i < spokes; i++)
    for (double s : Each{-1, 1}) rim.push_back(T::BoxGeometry(0.022, r * 0.6, r * 0.085).translate(s * (width / 2 - 0.028), r * 0.37, 0).rotateX(i * PI * 2 / spokes));
  return {merge({tire}), merge(rim), merge({tube(r * 0.66, width * 0.5, 0, 0, 0, 24)})};
}
