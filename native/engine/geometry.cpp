#include "geometry.hpp"

namespace T {
using std::vector;
static Geometry fresh() { return {std::make_shared<GeometryData>()}; }
static void push(vector<float>& v, double a, double b, double c) { v.insert(v.end(), {float(a), float(b), float(c)}); }
static void push(vector<float>& v, double a, double b) { v.insert(v.end(), {float(a), float(b)}); }

Geometry BufferGeometry(vector<double> position, vector<unsigned> index, vector<double> uv, vector<double> normal) {
  Geometry g = fresh();
  g->position.assign(position.begin(), position.end());
  g->uv.assign(uv.begin(), uv.end());
  g->normal.assign(normal.begin(), normal.end());
  g->index = std::move(index);
  if (g->normal.empty()) g.computeVertexNormals();
  return g;
}
void Geometry::setAt(int i, double x, double y, double z) const {
  float* p = &data->position[size_t(i) * 3];
  p[0] = float(x), p[1] = float(y), p[2] = float(z);
  data->dirty = true;
  data->measured = false;
}
Geometry Geometry::clone() const {
  Geometry g = fresh();
  g->position = data->position;
  g->normal = data->normal;
  g->uv = data->uv;
  g->color = data->color;
  g->extra = data->extra;
  for (auto& a : g->extra) a.buffer = 0;
  g->index = data->index;
  g->groups = data->groups;
  return g;
}
Geometry Geometry::apply(const Matrix4& m) const {
  auto& p = data->position;
  for (size_t i = 0; i < p.size(); i += 3) {
    const Vector3 v = Vector3{p[i], p[i + 1], p[i + 2]}.applyMatrix4(m);
    p[i] = float(v.x), p[i + 1] = float(v.y), p[i + 2] = float(v.z);
  }
  // Normals go through the inverse transpose.
  Matrix4 inv = m;
  inv.invert();
  auto& n = data->normal;
  for (size_t i = 0; i < n.size(); i += 3) {
    const double x = n[i], y = n[i + 1], z = n[i + 2];
    const Vector3 v = Vector3{inv.e[0] * x + inv.e[1] * y + inv.e[2] * z, inv.e[4] * x + inv.e[5] * y + inv.e[6] * z, inv.e[8] * x + inv.e[9] * y + inv.e[10] * z}.normalize();
    n[i] = float(v.x), n[i + 1] = float(v.y), n[i + 2] = float(v.z);
  }
  data->dirty = true;
  data->measured = false;
  return *this;
}
Geometry Geometry::translate(double x, double y, double z) const { return apply(Matrix4().compose({x, y, z}, {}, {1, 1, 1})); }
Geometry Geometry::scale(double x, double y, double z) const { return apply(Matrix4().compose({}, {}, {x, y, z})); }
Geometry Geometry::applyQuaternion(const Quaternion& q) const { return apply(Matrix4().compose({}, q, {1, 1, 1})); }
Geometry Geometry::rotateX(double a) const { return applyQuaternion(Quaternion().setFromAxisAngle({1, 0, 0}, a)); }
Geometry Geometry::rotateY(double a) const { return applyQuaternion(Quaternion().setFromAxisAngle({0, 1, 0}, a)); }
Geometry Geometry::rotateZ(double a) const { return applyQuaternion(Quaternion().setFromAxisAngle({0, 0, 1}, a)); }
Geometry Geometry::computeVertexNormals() const {
  auto& d = *data;
  vector<Vector3> sum(data->position.size() / 3);
  const size_t n = d.index.empty() ? sum.size() : d.index.size();
  for (size_t i = 0; i + 2 < n; i += 3) {
    size_t t[3];
    for (size_t k = 0; k < 3; k++) t[k] = d.index.empty() ? i + k : d.index[i + k];
    const Vector3 a = at(int(t[0])), b = at(int(t[1])), c = at(int(t[2])), f = (c - b).cross(a - b);
    for (size_t k : t) sum[k].add(f);
  }
  d.normal.clear();
  for (auto& v : sum) v.normalize(), push(d.normal, v.x, v.y, v.z);
  d.dirty = true;
  return *this;
}
Geometry Geometry::toNonIndexed() const {
  if (data->index.empty()) return clone();
  Geometry g = fresh();
  for (unsigned i : data->index) {
    auto take = [&](const vector<float>& from, vector<float>& to, size_t n) {
      if (!from.empty()) to.insert(to.end(), from.begin() + std::ptrdiff_t(i * n), from.begin() + std::ptrdiff_t(i * n + n));
    };
    take(data->position, g->position, 3);
    take(data->normal, g->normal, 3);
    take(data->uv, g->uv, 2);
    take(data->color, g->color, 3);
  }
  g->groups = data->groups;
  return g;
}
const Sphere& Geometry::bounds() const {
  auto& d = *data;
  if (d.measured) return d.sphere;
  Vector3 lo{INF, INF, INF}, hi{-INF, -INF, -INF};
  for (int i = 0; i < count(); i++) {
    const Vector3 v = at(i);
    lo.set(std::min(lo.x, v.x), std::min(lo.y, v.y), std::min(lo.z, v.z));
    hi.set(std::max(hi.x, v.x), std::max(hi.y, v.y), std::max(hi.z, v.z));
  }
  d.sphere.center = (lo + hi) * 0.5;
  d.sphere.radius = 0;
  for (int i = 0; i < count(); i++) d.sphere.radius = std::max(d.sphere.radius, at(i).distanceTo(d.sphere.center));
  d.measured = true;
  return d.sphere;
}

Geometry BoxGeometry(double w, double h, double d, int sw, int sh, int sd) {
  Geometry g = fresh();
  // Which axis runs across, up and out for each side: +x -x +y -y +z -z.
  static const int sides[6][6] = {{2, 1, 0, -1, -1, 1}, {2, 1, 0, 1, -1, -1}, {0, 2, 1, 1, 1, 1}, {0, 2, 1, 1, -1, -1}, {0, 1, 2, 1, -1, 1}, {0, 1, 2, -1, -1, -1}};
  const double size[3] = {w, h, d};
  const int parts[3] = {sw, sh, sd};
  for (int k = 0; k < 6; k++) {
    const int* s = sides[k];
    const int nx = parts[s[0]], ny = parts[s[1]];
    const unsigned base = unsigned(g.count()), from = unsigned(g->index.size()), row = unsigned(nx) + 1;
    for (int iy = 0; iy <= ny; iy++)
      for (int ix = 0; ix <= nx; ix++) {
        double p[3], n[3] = {0, 0, 0};
        p[s[0]] = (double(ix) / nx - 0.5) * size[s[0]] * s[3];
        p[s[1]] = (double(iy) / ny - 0.5) * size[s[1]] * s[4];
        p[s[2]] = size[s[2]] / 2 * s[5];
        n[s[2]] = s[5];
        push(g->position, p[0], p[1], p[2]);
        push(g->normal, n[0], n[1], n[2]);
        push(g->uv, double(ix) / nx, 1 - double(iy) / ny);
      }
    for (unsigned iy = 0; iy < unsigned(ny); iy++)
      for (unsigned ix = 0; ix < unsigned(nx); ix++) {
        const unsigned a = base + ix + row * iy, b = a + row, c = b + 1, e = a + 1;
        g->index.insert(g->index.end(), {a, b, e, b, c, e});
      }
    g->groups.push_back({int(from), int(g->index.size() - from), k});
  }
  return g;
}
// A box whose edges are pulled onto a small ball at every corner.
Geometry RoundedBoxGeometry(double w, double h, double d, int segments, double radius) {
  const int parts = segments * 2 + 1;
  radius = std::min({w / 2, h / 2, d / 2, radius});
  Geometry g = BoxGeometry(1, 1, 1, parts, parts, parts).toNonIndexed();
  const Vector3 box{w / 2 - radius, h / 2 - radius, d / 2 - radius};
  const double half = 0.5 / parts;
  auto sign = [](double v) { return v > 0 ? 1.0 : v < 0 ? -1.0 : 0.0; };
  for (int i = 0; i < g.count(); i++) {
    const Vector3 p = g.at(i);
    // Points are nudged off the middle, so each belongs to one corner.
    const Vector3 n = Vector3{p.x - sign(p.x) * half, p.y - sign(p.y) * half, p.z - sign(p.z) * half}.normalize();
    g.setAt(i, box.x * sign(p.x) + n.x * radius, box.y * sign(p.y) + n.y * radius, box.z * sign(p.z) + n.z * radius);
    const size_t k = size_t(i) * 3;
    g->normal[k] = float(n.x), g->normal[k + 1] = float(n.y), g->normal[k + 2] = float(n.z);
  }
  return g;
}
Geometry PlaneGeometry(double w, double h, int sw, int sh) {
  Geometry g = fresh();
  for (int j = 0; j <= sh; j++)
    for (int i = 0; i <= sw; i++) {
      push(g->position, i * w / sw - w / 2, h / 2 - j * h / sh, 0);
      push(g->normal, 0, 0, 1);
      push(g->uv, double(i) / sw, 1 - double(j) / sh);
    }
  for (int j = 0; j < sh; j++)
    for (int i = 0; i < sw; i++) {
      const unsigned a = unsigned(i + (sw + 1) * j), b = a + unsigned(sw) + 1;
      g->index.insert(g->index.end(), {a, b, a + 1, b, b + 1, a + 1});
    }
  return g;
}
Geometry CylinderGeometry(double top, double bottom, double height, int radial, int rows, bool open, double start, double sweep) {
  Geometry g = fresh();
  const double slope = (bottom - top) / height;
  for (int y = 0; y <= rows; y++) {
    const double v = double(y) / rows, r = v * (bottom - top) + top;
    for (int x = 0; x <= radial; x++) {
      const double u = double(x) / radial, a = u * sweep + start, s = std::sin(a), c = std::cos(a);
      push(g->position, r * s, -v * height + height / 2, r * c);
      const Vector3 n = Vector3{s, slope, c}.normalize();
      push(g->normal, n.x, n.y, n.z);
      push(g->uv, u, 1 - v);
    }
  }
  for (int x = 0; x < radial; x++)
    for (int y = 0; y < rows; y++) {
      const unsigned a = unsigned(y * (radial + 1) + x), b = a + unsigned(radial) + 1;
      if (top > 0 || y) g->index.insert(g->index.end(), {a, b, a + 1});
      if (bottom > 0 || y != rows - 1) g->index.insert(g->index.end(), {b, b + 1, a + 1});
    }
  g->groups.push_back({0, int(g->index.size()), 0});
  auto cap = [&](bool up) {
    const double r = up ? top : bottom, sign = up ? 1 : -1;
    const unsigned center = unsigned(g.count());
    const int from = int(g->index.size());
    for (int x = 0; x < radial; x++) push(g->position, 0, height / 2 * sign, 0), push(g->normal, 0, sign, 0), push(g->uv, 0.5, 0.5);
    const unsigned rim = unsigned(g.count());
    for (int x = 0; x <= radial; x++) {
      const double a = double(x) / radial * sweep + start, c = std::cos(a), s = std::sin(a);
      push(g->position, r * s, height / 2 * sign, r * c);
      push(g->normal, 0, sign, 0);
      push(g->uv, c * 0.5 + 0.5, s * 0.5 * sign + 0.5);
    }
    for (unsigned x = 0; x < unsigned(radial); x++)
      if (up)
        g->index.insert(g->index.end(), {rim + x, rim + x + 1, center + x});
      else
        g->index.insert(g->index.end(), {rim + x + 1, rim + x, center + x});
    g->groups.push_back({from, int(g->index.size()) - from, up ? 1 : 2});
  };
  if (!open) {
    if (top > 0) cap(true);
    if (bottom > 0) cap(false);
  }
  return g;
}
Geometry ConeGeometry(double r, double height, int radial, int rows, bool open) { return CylinderGeometry(0, r, height, radial, rows, open); }
Geometry SphereGeometry(double r, int w, int h, double phi, double phiSweep, double theta, double thetaSweep) {
  Geometry g = fresh();
  const double end = std::min(theta + thetaSweep, PI);
  for (int j = 0; j <= h; j++) {
    const double v = double(j) / h, off = j == 0 && theta == 0 ? 0.5 / w : j == h && end == PI ? -0.5 / w : 0;
    for (int i = 0; i <= w; i++) {
      const double u = double(i) / w, a = phi + u * phiSweep, b = theta + v * thetaSweep;
      const Vector3 p{-r * std::cos(a) * std::sin(b), r * std::cos(b), r * std::sin(a) * std::sin(b)}, n = p.clone().normalize();
      push(g->position, p.x, p.y, p.z);
      push(g->normal, n.x, n.y, n.z);
      push(g->uv, u + off, 1 - v);
    }
  }
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++) {
      const unsigned b = unsigned(j * (w + 1) + i), a = b + 1, c = b + unsigned(w) + 1, d = c + 1;
      if (j || theta > 0) g->index.insert(g->index.end(), {a, b, d});
      if (j != h - 1 || end < PI) g->index.insert(g->index.end(), {b, c, d});
    }
  return g;
}
Geometry CapsuleGeometry(double r, double height, int cap, int radial) {
  Geometry g = fresh();
  const double half = height / 2, arc = PI / 2 * r, total = 2 * arc + height;
  const int rows = cap * 2 + 1;
  for (int j = 0; j <= rows; j++) {
    double y, ring, n, len;
    if (j <= cap) {
      const double a = double(j) / cap * PI / 2;
      y = -half - r * std::cos(a), ring = r * std::sin(a), n = -std::cos(a), len = double(j) / cap * arc;
    } else {
      const double a = double(j - cap - 1) / cap * PI / 2;
      y = half + r * std::sin(a), ring = r * std::cos(a), n = std::sin(a), len = arc + height + double(j - cap - 1) / cap * arc;
    }
    for (int i = 0; i <= radial; i++) {
      const double u = double(i) / radial, t = u * 2 * PI, s = std::sin(t), c = std::cos(t);
      push(g->position, -ring * c, y, ring * s);
      push(g->normal, -ring / r * c, n, ring / r * s);
      push(g->uv, u, len / total);
    }
    if (j)
      for (int i = 0; i < radial; i++) {
        const unsigned a = unsigned((j - 1) * (radial + 1) + i), b = a + unsigned(radial) + 1;
        g->index.insert(g->index.end(), {a, a + 1, b, a + 1, b + 1, b});
      }
  }
  return g;
}
Geometry TorusGeometry(double r, double tube, int radial, int tubular, double arc) {
  Geometry g = fresh();
  for (int j = 0; j <= radial; j++)
    for (int i = 0; i <= tubular; i++) {
      const double u = double(i) / tubular * arc, v = double(j) / radial * 2 * PI;
      const Vector3 p{(r + tube * std::cos(v)) * std::cos(u), (r + tube * std::cos(v)) * std::sin(u), tube * std::sin(v)},
          n = (p - Vector3{r * std::cos(u), r * std::sin(u), 0}).normalize();
      push(g->position, p.x, p.y, p.z);
      push(g->normal, n.x, n.y, n.z);
      push(g->uv, double(i) / tubular, double(j) / radial);
    }
  for (int j = 1; j <= radial; j++)
    for (int i = 1; i <= tubular; i++) {
      const unsigned w = unsigned(tubular) + 1, a = w * unsigned(j) + unsigned(i) - 1, b = w * unsigned(j - 1) + unsigned(i) - 1;
      g->index.insert(g->index.end(), {a, b, a + 1, b, b + 1, a + 1});
    }
  return g;
}
Geometry OctahedronGeometry(double r) {
  Geometry g = fresh();
  for (int i = 0; i < 8; i++) {
    const double x = i & 1 ? -1 : 1, y = i & 2 ? -1 : 1, z = i & 4 ? -1 : 1, n = 1 / std::sqrt(3.);
    const bool back = x * y * z < 0;
    const Vector3 corners[3] = {{x * r, 0, 0}, {0, back ? 0 : y * r, back ? z * r : 0}, {0, back ? y * r : 0, back ? 0 : z * r}};
    for (auto& c : corners) {
      for (const double v : {c.x, c.y, c.z}) g->position.push_back(float(v));
      for (const double v : {x * n, y * n, z * n}) g->normal.push_back(float(v));
      g->uv.push_back(0), g->uv.push_back(0);
    }
  }
  return g;
}
Geometry CircleGeometry(double r, int segments, double start, double sweep) {
  Geometry g = fresh();
  push(g->position, 0, 0, 0), push(g->normal, 0, 0, 1), push(g->uv, 0.5, 0.5);
  for (int i = 0; i <= segments; i++) {
    const double a = start + double(i) / segments * sweep, c = std::cos(a), s = std::sin(a);
    push(g->position, r * c, r * s, 0), push(g->normal, 0, 0, 1), push(g->uv, (c + 1) / 2, (s + 1) / 2);
    if (i) g->index.insert(g->index.end(), {unsigned(i), unsigned(i) + 1, 0});
  }
  return g;
}
Geometry RingGeometry(double inner, double outer, int segments, int rows, double start, double sweep) {
  Geometry g = fresh();
  for (int j = 0; j <= rows; j++)
    for (int i = 0; i <= segments; i++) {
      const double r = inner + j * (outer - inner) / rows, a = start + double(i) / segments * sweep, x = r * std::cos(a), y = r * std::sin(a);
      push(g->position, x, y, 0), push(g->normal, 0, 0, 1), push(g->uv, (x / outer + 1) / 2, (y / outer + 1) / 2);
    }
  for (int j = 0; j < rows; j++)
    for (int i = 0; i < segments; i++) {
      const unsigned a = unsigned(j * (segments + 1) + i), b = a + unsigned(segments) + 1;
      g->index.insert(g->index.end(), {a, b, a + 1, b, b + 1, a + 1});
    }
  return g;
}
Geometry LatheGeometry(const vector<Vector2>& points, int segments) {
  Geometry g = fresh();
  const size_t n = points.size();
  vector<Vector2> normals;
  Vector2 before;
  for (size_t j = 0; j < n; j++) {
    if (j == n - 1) {
      normals.push_back(before);
      continue;
    }
    const double dx = points[j + 1].x - points[j].x, dy = points[j + 1].y - points[j].y;
    Vector2 own{dy, -dx}, out = own;
    if (j) out = {own.x + before.x, own.y + before.y};
    if (j) {
      const double l = out.length();
      out = {out.x / l, out.y / l};
    }
    normals.push_back(out);
    before = own;
  }
  for (int i = 0; i <= segments; i++) {
    const double a = double(i) / segments * 2 * PI, s = std::sin(a), c = std::cos(a);
    for (size_t j = 0; j < n; j++) {
      push(g->position, points[j].x * s, points[j].y, points[j].x * c);
      push(g->uv, double(i) / segments, double(j) / double(n - 1));
      push(g->normal, normals[j].x * s, normals[j].y, normals[j].x * c);
    }
  }
  for (unsigned i = 0; i < unsigned(segments); i++)
    for (unsigned j = 0; j + 1 < n; j++) {
      const unsigned a = j + i * unsigned(n), b = a + unsigned(n);
      g->index.insert(g->index.end(), {a, b, a + 1, b + 1, a + 1, b});
    }
  return g;
}

// Ear cutting, with every hole first joined to the outline by a bridge.
static double cross(const Vector2& a, const Vector2& b, const Vector2& c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); }
static double areaOf(const vector<Vector2>& p, const vector<unsigned>& ring) {
  double a = 0;
  for (size_t i = 0; i < ring.size(); i++) {
    const Vector2 &u = p[ring[i]], &v = p[ring[(i + 1) % ring.size()]];
    a += u.x * v.y - v.x * u.y;
  }
  return a / 2;
}
vector<unsigned> triangulate(const vector<Vector2>& p, const vector<int>& holes) {
  vector<vector<unsigned>> rings;
  for (size_t i = 0, h = 0; i < p.size(); i++) {
    if (!i || (h < holes.size() && int(i) == holes[h])) {
      if (i) h++;
      rings.emplace_back();
    }
    rings.back().push_back(unsigned(i));
  }
  for (size_t r = 0; r < rings.size(); r++)
    if ((areaOf(p, rings[r]) > 0) != (r == 0)) std::reverse(rings[r].begin(), rings[r].end());
  vector<unsigned> ring = rings[0];
  auto right = [&](const vector<unsigned>& a) {
    double x = -INF;
    for (unsigned i : a) x = std::max(x, p[i].x);
    return x;
  };
  std::sort(rings.begin() + 1, rings.end(), [&](auto& a, auto& b) { return right(a) > right(b); });
  for (size_t r = 1; r < rings.size(); r++) {
    auto& hole = rings[r];
    size_t m = 0;
    for (size_t i = 0; i < hole.size(); i++)
      if (p[hole[i]].x > p[hole[m]].x) m = i;
    // The nearest corner of the outline that can be seen from the hole.
    const Vector2 from = p[hole[m]];
    size_t best = 0;
    double least = INF;
    for (size_t i = 0; i < ring.size(); i++) {
      const Vector2 to = p[ring[i]];
      const double d = from.distanceTo(to);
      if (d >= least) continue;
      bool clear = true;
      for (size_t k = 0; k < ring.size() && clear; k++) {
        const Vector2 &a = p[ring[k]], &b = p[ring[(k + 1) % ring.size()]];
        clear = !(cross(from, to, a) * cross(from, to, b) < 0 && cross(a, b, from) * cross(a, b, to) < 0);
      }
      if (clear) best = i, least = d;
    }
    vector<unsigned> joined(ring.begin(), ring.begin() + std::ptrdiff_t(best) + 1);
    for (size_t i = 0; i <= hole.size(); i++) joined.push_back(hole[(m + i) % hole.size()]);
    joined.insert(joined.end(), ring.begin() + std::ptrdiff_t(best), ring.end());
    ring = joined;
  }
  vector<unsigned> out;
  while (ring.size() > 2) {
    bool cut = false;
    const size_t n = ring.size();
    for (size_t i = 0; i < n && !cut; i++) {
      const unsigned a = ring[(i + n - 1) % n], b = ring[i], c = ring[(i + 1) % n];
      if (cross(p[a], p[b], p[c]) <= 1e-14) continue;
      bool ear = true;
      for (unsigned k : ring)
        if (k != a && k != b && k != c && cross(p[a], p[b], p[k]) >= 0 && cross(p[b], p[c], p[k]) >= 0 && cross(p[c], p[a], p[k]) >= 0 && p[k].distanceTo(p[a]) > 1e-9 &&
            p[k].distanceTo(p[b]) > 1e-9 && p[k].distanceTo(p[c]) > 1e-9) {
          ear = false;
          break;
        }
      if (!ear) continue;
      out.insert(out.end(), {a, b, c});
      ring.erase(ring.begin() + std::ptrdiff_t(i));
      cut = true;
    }
    // Points on one line leave nothing to cut: drop one and carry on.
    if (!cut) ring.erase(ring.begin());
  }
  return out;
}
static void flatten(const vector<Vector2>& outline, const vector<vector<Vector2>>& holes, vector<Vector2>& all, vector<int>& starts) {
  all = outline;
  for (auto& h : holes) starts.push_back(int(all.size())), all.insert(all.end(), h.begin(), h.end());
}
Geometry ShapeGeometry(const vector<Vector2>& outline, const vector<vector<Vector2>>& holes) {
  Geometry g = fresh();
  vector<Vector2> all;
  vector<int> starts;
  flatten(outline, holes, all, starts);
  for (auto& v : all) push(g->position, v.x, v.y, 0), push(g->normal, 0, 0, 1), push(g->uv, v.x, v.y);
  g->index = triangulate(all, starts);
  return g;
}
Geometry ExtrudeGeometry(const vector<Vector2>& outline, double depth, const vector<vector<Vector2>>& holes) {
  Geometry g = fresh();
  vector<Vector2> all;
  vector<int> starts;
  flatten(outline, holes, all, starts);
  const auto faces = triangulate(all, starts);
  auto corner = [&](const Vector2& v, double z) { push(g->position, v.x, v.y, z), push(g->uv, v.x, v.y); };
  for (size_t i = 0; i < faces.size(); i += 3) {
    for (int k : {2, 1, 0}) corner(all[faces[i + size_t(k)]], 0);
    for (int k : {0, 1, 2}) corner(all[faces[i + size_t(k)]], depth);
  }
  g->groups.push_back({0, g.count(), 0});
  const int lids = g.count();
  auto wall = [&](vector<Vector2> ring, bool hole) {
    double area = 0;
    for (size_t i = 0; i < ring.size(); i++) area += ring[i].x * ring[(i + 1) % ring.size()].y - ring[(i + 1) % ring.size()].x * ring[i].y;
    if ((area > 0) == hole) std::reverse(ring.begin(), ring.end());
    for (size_t i = 0; i < ring.size(); i++) {
      const Vector2 &a = ring[i], &b = ring[(i + 1) % ring.size()];
      corner(a, 0), corner(b, 0), corner(a, depth), corner(b, 0), corner(b, depth), corner(a, depth);
    }
  };
  wall(outline, false);
  for (auto& h : holes) wall(h, true);
  g->groups.push_back({lids, g.count() - lids, 1});
  return g.computeVertexNormals();
}
void Shape::lineTo(double x, double y) {
  if (points.empty() || points.back().x != x || points.back().y != y) points.push_back({x, y});
}
void Shape::quadraticCurveTo(double cx, double cy, double x, double y) {
  const Vector2 a = points.back();
  for (int i = 1; i <= divisions; i++) {
    const double t = double(i) / divisions, k = 1 - t;
    lineTo(k * k * a.x + 2 * k * t * cx + t * t * x, k * k * a.y + 2 * k * t * cy + t * t * y);
  }
}
void Shape::bezierCurveTo(double ax, double ay, double bx, double by, double x, double y) {
  const Vector2 a = points.back();
  for (int i = 1; i <= divisions; i++) {
    const double t = double(i) / divisions, k = 1 - t;
    lineTo(k * k * k * a.x + 3 * k * k * t * ax + 3 * k * t * t * bx + t * t * t * x, k * k * k * a.y + 3 * k * k * t * ay + 3 * k * t * t * by + t * t * t * y);
  }
}
void Shape::absellipse(double x, double y, double rx, double ry, double from, double to, bool clockwise) {
  double sweep = to - from;
  const bool same = std::abs(sweep) < 1e-12;
  while (sweep < 0) sweep += 2 * PI;
  while (sweep > 2 * PI) sweep -= 2 * PI;
  if (sweep < 1e-12) sweep = same ? 0 : 2 * PI;
  if (clockwise && !same) sweep = sweep == 2 * PI ? -2 * PI : sweep - 2 * PI;
  for (int i = 0; i <= divisions * 2; i++) {
    const double a = from + sweep * i / (divisions * 2);
    lineTo(x + rx * std::cos(a), y + ry * std::sin(a));
  }
}
static vector<Vector2> tidy(vector<Vector2> p) {
  while (p.size() > 1 && p.front().distanceTo(p.back()) < 1e-9) p.pop_back();
  return p;
}
static vector<vector<Vector2>> holesOf(const Shape& shape) {
  vector<vector<Vector2>> holes;
  for (auto& h : shape.holes) holes.push_back(tidy(h.points));
  return holes;
}
Geometry ShapeGeometry(const Shape& shape) { return ShapeGeometry(tidy(shape.points), holesOf(shape)); }
Geometry ExtrudeGeometry(const Shape& shape, const Extrusion& how) {
  const auto outline = tidy(shape.points);
  const auto holes = holesOf(shape);
  if (!how.bevelEnabled) return ExtrudeGeometry(outline, how.depth, holes);
  // Rings of the outline, each a bit wider, from the back lid to the front one.
  vector<vector<Vector2>> rings{outline};
  rings.insert(rings.end(), holes.begin(), holes.end());
  for (size_t r = 0; r < rings.size(); r++) {
    double area = 0;
    for (size_t i = 0; i < rings[r].size(); i++) {
      const Vector2 &a = rings[r][i], &b = rings[r][(i + 1) % rings[r].size()];
      area += a.x * b.y - b.x * a.y;
    }
    if ((area > 0) != (r == 0)) std::reverse(rings[r].begin(), rings[r].end());
  }
  auto grown = [&](const vector<Vector2>& ring, double by) {
    vector<Vector2> out;
    const size_t n = ring.size();
    for (size_t i = 0; i < n; i++) {
      const Vector2 &a = ring[(i + n - 1) % n], &b = ring[i], &c = ring[(i + 1) % n];
      Vector2 u{b.y - a.y, a.x - b.x}, v{c.y - b.y, b.x - c.x};
      const double lu = u.length(), lv = v.length();
      u.x /= lu, u.y /= lu, v.x /= lv, v.y /= lv;
      const double k = by / std::max(0.35, 1 + u.x * v.x + u.y * v.y);
      out.push_back({b.x + (u.x + v.x) * k, b.y + (u.y + v.y) * k});
    }
    return out;
  };
  Geometry g = fresh();
  auto corner = [&](const Vector2& v, double z) { push(g->position, v.x, v.y, z), push(g->uv, v.x, v.y); };
  vector<std::pair<double, double>> steps; // height and how far out
  for (int i = 0; i < how.bevelSegments; i++) {
    const double t = double(i) / how.bevelSegments;
    steps.push_back({-how.bevelThickness * std::cos(t * PI / 2), how.bevelSize * std::sin(t * PI / 2)});
  }
  steps.push_back({0, how.bevelSize});
  const size_t half = steps.size();
  for (size_t i = half; i-- > 0;) steps.push_back({how.depth - steps[i].first, steps[i].second});
  vector<Vector2> all;
  vector<int> starts;
  flatten(rings[0], {rings.begin() + 1, rings.end()}, all, starts);
  const auto faces = triangulate(all, starts);
  for (size_t i = 0; i < faces.size(); i += 3) {
    for (size_t k : {2, 1, 0}) corner(all[faces[i + k]], steps.front().first);
    for (size_t k : {0, 1, 2}) corner(all[faces[i + k]], steps.back().first);
  }
  const int lids = g.count();
  g->groups.push_back({0, lids, 0});
  for (auto& ring : rings)
    for (size_t s = 0; s + 1 < steps.size(); s++) {
      const auto low = grown(ring, steps[s].second), high = grown(ring, steps[s + 1].second);
      const double z0 = steps[s].first, z1 = steps[s + 1].first;
      for (size_t i = 0; i < ring.size(); i++) {
        const size_t j = (i + 1) % ring.size();
        corner(low[i], z0), corner(low[j], z0), corner(high[i], z1), corner(low[j], z0), corner(high[j], z1), corner(high[i], z1);
      }
    }
  g->groups.push_back({lids, g.count() - lids, 1});
  return g.computeVertexNormals();
}
// A centripetal curve, which never loops back on itself.
Vector3 CatmullRomCurve3::getPoint(double t) const {
  const int n = int(points.size());
  const double p = (n - (closed ? 0 : 1)) * t;
  int k = int(std::floor(p));
  double w = p - k;
  if (closed)
    k += k > 0 ? 0 : (std::abs(k) / n + 1) * n;
  else if (w == 0 && k == n - 1)
    k = n - 2, w = 1;
  auto at = [&](int i) { return points[size_t(((i % n) + n) % n)]; };
  const Vector3 b = at(k), c = at(k + 1), a = closed || k > 0 ? at(k - 1) : points[0] * 2 - points[1],
                d = closed || k + 2 < n ? at(k + 2) : points[size_t(n) - 1] * 2 - points[size_t(n) - 2];
  double d0 = std::pow(a.distanceTo(b), 0.5), d1 = std::pow(b.distanceTo(c), 0.5), d2 = std::pow(c.distanceTo(d), 0.5);
  if (d1 < 1e-4) d1 = 1;
  if (d0 < 1e-4) d0 = d1;
  if (d2 < 1e-4) d2 = d1;
  auto along = [&](double x0, double x1, double x2, double x3) {
    const double t1 = ((x1 - x0) / d0 - (x2 - x0) / (d0 + d1) + (x2 - x1) / d1) * d1, t2 = ((x2 - x1) / d1 - (x3 - x1) / (d1 + d2) + (x3 - x2) / d2) * d1;
    return x1 + t1 * w + (-3 * x1 + 3 * x2 - 2 * t1 - t2) * w * w + (2 * x1 - 2 * x2 + t1 + t2) * w * w * w;
  };
  return {along(a.x, b.x, c.x, d.x), along(a.y, b.y, c.y, d.y), along(a.z, b.z, c.z, d.z)};
}
const vector<double>& CatmullRomCurve3::lengths() const {
  if (!known.empty()) return known;
  known.push_back(0);
  Vector3 was = getPoint(0);
  for (int i = 1; i <= divisions; i++) {
    const Vector3 p = getPoint(double(i) / divisions);
    known.push_back(known.back() + p.distanceTo(was));
    was = p;
  }
  return known;
}
double CatmullRomCurve3::spread(double u) const {
  auto& l = lengths();
  const double want = u * l.back();
  const size_t i = size_t(std::max<std::ptrdiff_t>(0, std::upper_bound(l.begin(), l.end(), want) - l.begin() - 1));
  if (i + 1 >= l.size()) return 1;
  return (double(i) + (want - l[i]) / (l[i + 1] - l[i])) / double(l.size() - 1);
}
Vector3 CatmullRomCurve3::getPointAt(double u) const { return getPoint(spread(u)); }
Vector3 CatmullRomCurve3::getTangentAt(double u) const {
  const double t = spread(u);
  return (getPoint(std::min(1.0, t + 1e-4)) - getPoint(std::max(0.0, t - 1e-4))).normalize();
}
Geometry TubeGeometry(const CatmullRomCurve3& path, int tubular, double radius, int radial, bool closed) {
  Geometry g = fresh();
  // The frame is carried along the curve, so the tube never twists.
  vector<Vector3> along, across;
  for (int i = 0; i <= tubular; i++) along.push_back(path.getTangentAt(double(i) / tubular));
  const Vector3 first = along[0], t{std::abs(first.x), std::abs(first.y), std::abs(first.z)};
  double least = INF;
  Vector3 out;
  if (t.x <= least) least = t.x, out = {1, 0, 0};
  if (t.y <= least) least = t.y, out = {0, 1, 0};
  if (t.z <= least) out = {0, 0, 1};
  across.push_back(first.cross(first.cross(out).normalize()));
  for (size_t i = 1; i < along.size(); i++) {
    Vector3 n = across.back(), axis = along[i - 1].cross(along[i]);
    if (axis.length() > 1e-9) n.applyQuaternion(Quaternion().setFromAxisAngle(axis.normalize(), std::acos(util::clamp(along[i - 1].dot(along[i]), -1, 1))));
    across.push_back(n);
  }
  if (closed) {
    double turn = std::acos(util::clamp(across.front().dot(across.back()), -1, 1)) / tubular;
    if (first.dot(across.front().cross(across.back())) > 0) turn = -turn;
    for (size_t i = 0; i < across.size(); i++) across[i].applyQuaternion(Quaternion().setFromAxisAngle(along[i], double(i) * turn));
  }
  for (size_t i = 0; i < along.size(); i++) {
    const size_t k = closed && i + 1 == along.size() ? 0 : i;
    const Vector3 p = path.getPointAt(double(k) / tubular), up = along[k].cross(across[k]);
    for (int j = 0; j <= radial; j++) {
      const double v = double(j) / radial * PI * 2;
      const Vector3 n = (across[k] * -std::cos(v) + up * std::sin(v)).normalize();
      push(g->normal, n.x, n.y, n.z);
      push(g->position, p.x + radius * n.x, p.y + radius * n.y, p.z + radius * n.z);
      push(g->uv, double(i) / tubular, double(j) / radial);
    }
  }
  const unsigned row = unsigned(radial) + 1;
  for (unsigned j = 1; j <= unsigned(tubular); j++)
    for (unsigned i = 1; i <= unsigned(radial); i++) {
      const unsigned a = row * (j - 1) + i - 1, b = row * j + i - 1, c = row * j + i, d = row * (j - 1) + i;
      g->index.insert(g->index.end(), {a, b, d, b, c, d});
    }
  return g;
}
Geometry mergeGeometries(const vector<Geometry>& list) {
  Geometry g = fresh();
  bool uv = true, color = true, indexed = false;
  for (auto& o : list) uv &= !o->uv.empty(), color &= !o->color.empty(), indexed |= !o->index.empty();
  for (auto& o : list) {
    const unsigned base = unsigned(g.count());
    g->position.insert(g->position.end(), o->position.begin(), o->position.end());
    g->normal.insert(g->normal.end(), o->normal.begin(), o->normal.end());
    if (uv) g->uv.insert(g->uv.end(), o->uv.begin(), o->uv.end());
    if (color) g->color.insert(g->color.end(), o->color.begin(), o->color.end());
    if (!indexed) continue;
    if (o->index.empty())
      for (unsigned i = 0; i < unsigned(o.count()); i++) g->index.push_back(base + i);
    else
      for (unsigned i : o->index) g->index.push_back(base + i);
  }
  return g;
}
}
