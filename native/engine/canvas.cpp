#include "canvas.hpp"
#include "font.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>

static double hue(double p, double q, double t) {
  t -= std::floor(t);
  return t < 1.0 / 6 ? p + (q - p) * 6 * t : t < 0.5 ? q : t < 2.0 / 3 ? p + (q - p) * (2.0 / 3 - t) * 6 : p;
}
Paint::Paint(int hex) { c[0] = (hex >> 16 & 255) / 255.0, c[1] = (hex >> 8 & 255) / 255.0, c[2] = (hex & 255) / 255.0; }
Paint::Paint(const char* css) {
  std::string t = css;
  if (t[0] == '#') {
    const size_t n = t.size() - 1;
    auto digit = [&](size_t i) { return std::strtol(std::string(1, t[i + 1]).c_str(), nullptr, 16); };
    for (size_t k = 0; k < 4; k++)
      if (n < 6)
        c[k] = k < n ? double(digit(k) * 17) / 255 : 1;
      else
        c[k] = 2 * k < n ? double(digit(2 * k) * 16 + digit(2 * k + 1)) / 255 : 1;
    return;
  }
  const size_t open = t.find('(');
  if (open != std::string::npos) {
    double v[4] = {0, 0, 0, 1};
    bool percent[4] = {};
    int n = 0;
    for (const char* p = css + open + 1; *p && *p != ')' && n < 4;) {
      char* e;
      const double x = std::strtod(p, &e);
      if (e == p) {
        p++;
        continue;
      }
      percent[n] = *e == '%';
      v[n++] = x;
      p = e;
    }
    c[3] = percent[3] ? v[3] / 100 : v[3];
    if (t[0] == 'h') {
      const double h = v[0] / 360, s = v[1] / 100, l = v[2] / 100, q = l < 0.5 ? l * (1 + s) : l + s - l * s, p = 2 * l - q;
      c[0] = hue(p, q, h + 1.0 / 3), c[1] = hue(p, q, h), c[2] = hue(p, q, h - 1.0 / 3);
    } else
      for (int k = 0; k < 3; k++) c[k] = percent[k] ? v[k] / 100 : v[k] / 255;
    return;
  }
  static const std::map<std::string, int> names = {{"white", 0xffffff}, {"black", 0},         {"red", 0xff0000},  {"gold", 0xffd700},  {"silver", 0xc0c0c0},
                                                   {"gray", 0x808080},  {"yellow", 0xffff00}, {"blue", 0x0000ff}, {"green", 0x008000}, {"orange", 0xffa500}};
  if (t == "transparent")
    c[3] = 0;
  else if (auto it = names.find(t); it != names.end())
    *this = Paint(it->second);
  else
    std::fprintf(stderr, "unknown colour %s\n", css);
}
void Paint::addColorStop(double at, const std::string& css) {
  const Paint p(css);
  stops.push_back({at, {p.c[0], p.c[1], p.c[2], p.c[3]}});
}
std::string hsl(double h, double s, double l, double a) {
  char t[80];
  std::snprintf(t, sizeof t, "hsla(%g %g%% %g%% / %g)", h, s, l, a);
  return t;
}
std::vector<unsigned> codepoints(const std::string& t) {
  std::vector<unsigned> out;
  for (size_t i = 0; i < t.size();) {
    const unsigned char b = (unsigned char)t[i];
    const int n = b < 0x80 ? 1 : b < 0xe0 ? 2 : b < 0xf0 ? 3 : 4;
    unsigned c = n == 1 ? b : b & (0xffu >> (n + 1));
    for (int k = 1; k < n && i + size_t(k) < t.size(); k++) c = c << 6 | ((unsigned char)t[i + size_t(k)] & 63u);
    out.push_back(c);
    i += size_t(n);
  }
  return out;
}

Canvas::Canvas(int w, int h) : width(w), height(h), pixels(size_t(w) * size_t(h) * 4), cover(size_t(w + 2) * size_t(h) + 2) {}
void Canvas::save() { stack.push_back(s); }
void Canvas::restore() {
  if (stack.empty()) return;
  s = stack.back();
  stack.pop_back();
}
void Canvas::translate(double x, double y) {
  const Dot d = to(x, y);
  s.m[4] = d.x, s.m[5] = d.y;
}
void Canvas::rotate(double a) {
  const double c = std::cos(a), n = std::sin(a), m0 = s.m[0], m1 = s.m[1], m2 = s.m[2], m3 = s.m[3];
  s.m[0] = m0 * c + m2 * n, s.m[1] = m1 * c + m3 * n, s.m[2] = m2 * c - m0 * n, s.m[3] = m3 * c - m1 * n;
}
void Canvas::scale(double x, double y) { s.m[0] *= x, s.m[1] *= x, s.m[2] *= y, s.m[3] *= y; }
void Canvas::setTransform(double a, double b, double c, double d, double e, double f) {
  const double m[6] = {a, b, c, d, e, f};
  std::copy(m, m + 6, s.m);
}
void Canvas::beginPath() { path.clear(); }
void Canvas::moveTo(double x, double y) { path.push_back({{to(x, y)}}); }
void Canvas::lineTo(double x, double y) {
  if (path.empty()) return moveTo(x, y);
  if (path.back().closed) path.push_back({{path.back().dots[0]}});
  path.back().dots.push_back(to(x, y));
}
void Canvas::quadraticCurveTo(double cx, double cy, double x, double y) {
  if (path.empty()) moveTo(cx, cy);
  const Dot a = path.back().dots.back(), b = to(cx, cy), c = to(x, y);
  const int n = std::max(2, std::min(40, int(std::sqrt(std::hypot(a.x - 2 * b.x + c.x, a.y - 2 * b.y + c.y)) * 1.2) + 1));
  for (int i = 1; i <= n; i++) {
    const double t = double(i) / n, u = 1 - t;
    path.back().dots.push_back({u * u * a.x + 2 * u * t * b.x + t * t * c.x, u * u * a.y + 2 * u * t * b.y + t * t * c.y});
  }
}
void Canvas::bezierCurveTo(double ax, double ay, double bx, double by, double x, double y) {
  if (path.empty()) moveTo(ax, ay);
  const Dot p = path.back().dots.back(), a = to(ax, ay), b = to(bx, by), c = to(x, y);
  const int n = std::max(3, std::min(60, int(std::sqrt(std::hypot(p.x - a.x, p.y - a.y) + std::hypot(a.x - b.x, a.y - b.y) + std::hypot(b.x - c.x, b.y - c.y)) * 1.5)));
  for (int i = 1; i <= n; i++) {
    const double t = double(i) / n, u = 1 - t, k0 = u * u * u, k1 = 3 * u * u * t, k2 = 3 * u * t * t, k3 = t * t * t;
    path.back().dots.push_back({k0 * p.x + k1 * a.x + k2 * b.x + k3 * c.x, k0 * p.y + k1 * a.y + k2 * b.y + k3 * c.y});
  }
}
void Canvas::arc(double x, double y, double r, double from, double end, bool back) { ellipse(x, y, r, r, 0, from, end, back); }
void Canvas::ellipse(double x, double y, double rx, double ry, double turn, double from, double end, bool back) {
  double sweep = end - from;
  if (!back)
    sweep = sweep >= 2 * PI ? 2 * PI : std::fmod(std::fmod(sweep, 2 * PI) + 2 * PI, 2 * PI);
  else
    sweep = sweep <= -2 * PI ? -2 * PI : -std::fmod(std::fmod(-sweep, 2 * PI) + 2 * PI, 2 * PI);
  const double size = std::max(rx, ry) * std::sqrt(std::abs(s.m[0] * s.m[3] - s.m[1] * s.m[2]));
  const int n = std::max(3, int(std::abs(sweep) * std::sqrt(size + 1) * 1.6));
  for (int i = 0; i <= n; i++) {
    const double a = from + sweep * i / n, u = std::cos(a) * rx, v = std::sin(a) * ry, px = x + u * std::cos(turn) - v * std::sin(turn),
                 py = y + u * std::sin(turn) + v * std::cos(turn);
    if (i == 0 && (path.empty() || path.back().closed))
      moveTo(px, py);
    else
      lineTo(px, py);
  }
}
void Canvas::arcTo(double x1, double y1, double x2, double y2, double r) {
  if (path.empty()) return moveTo(x1, y1);
  // Back out of pixels, to find the corner in the caller's units.
  const Dot p = path.back().dots.back();
  const double det = s.m[0] * s.m[3] - s.m[1] * s.m[2], dx = p.x - s.m[4], dy = p.y - s.m[5], x0 = (s.m[3] * dx - s.m[2] * dy) / det, y0 = (s.m[0] * dy - s.m[1] * dx) / det;
  double ax = x0 - x1, ay = y0 - y1, bx = x2 - x1, by = y2 - y1;
  const double la = std::hypot(ax, ay), lb = std::hypot(bx, by);
  if (la < 1e-6 || lb < 1e-6 || r <= 0) return lineTo(x1, y1);
  ax /= la, ay /= la, bx /= lb, by /= lb;
  const double half = std::acos(util::clamp(ax * bx + ay * by, -1, 1)) / 2;
  if (half < 1e-4 || half > PI / 2 - 1e-4) return lineTo(x1, y1);
  const double run = r / std::tan(half), far = r / std::sin(half), mx = ax + bx, my = ay + by, l = std::hypot(mx, my), cx = x1 + mx / l * far, cy = y1 + my / l * far;
  const double from = std::atan2(y1 + ay * run - cy, x1 + ax * run - cx), end = std::atan2(y1 + by * run - cy, x1 + bx * run - cx);
  arc(cx, cy, r, from, end, util::wrap(end - from) < 0);
}
void Canvas::rect(double x, double y, double w, double h) {
  moveTo(x, y), lineTo(x + w, y), lineTo(x + w, y + h), lineTo(x, y + h);
  closePath();
}
void Canvas::roundRect(double x, double y, double w, double h, double r) {
  r = std::max(0.0, std::min({r, w / 2, h / 2}));
  moveTo(x + r, y);
  lineTo(x + w - r, y), arc(x + w - r, y + r, r, -PI / 2, 0);
  lineTo(x + w, y + h - r), arc(x + w - r, y + h - r, r, 0, PI / 2);
  lineTo(x + r, y + h), arc(x + r, y + h - r, r, PI / 2, PI);
  lineTo(x, y + r), arc(x + r, y + r, r, PI, 1.5 * PI);
  closePath();
}
void Canvas::closePath() {
  if (!path.empty()) path.back().closed = true;
}

// Coverage from signed areas: every edge adds to the pixels it crosses, and a
// running sum along the row turns that into how much of each pixel is inside.
void Canvas::edge(Dot a, Dot b) {
  if (a.y == b.y) return;
  double sign = 1;
  if (a.y > b.y) std::swap(a, b), sign = -1;
  if (b.y <= top || a.y >= bottom) return;
  const double slope = (b.x - a.x) / (b.y - a.y);
  double x = a.x;
  if (a.y < top) x += (top - a.y) * slope;
  const double end = std::min(double(bottom), b.y);
  const size_t stride = size_t(width) + 2;
  for (int row = std::max(top, int(std::floor(a.y))); row < bottom && row < end; row++) {
    const double y0 = std::max(double(row), a.y), y1 = std::min(row + 1.0, end), dy = y1 - y0;
    if (dy <= 0) continue;
    const double next = x + slope * dy, area = sign * dy;
    double lo = std::min(x, next), hi = std::max(x, next);
    x = next;
    lo = util::clamp(lo, 0, width), hi = util::clamp(hi, 0, width);
    float* line = &cover[size_t(row) * stride];
    const int first = int(lo), last = int(std::ceil(hi));
    if (last <= first + 1) {
      const double mid = (lo + hi) / 2 - first;
      line[first] += float(area * (1 - mid));
      line[first + 1] += float(area * mid);
    } else {
      const double per = 1 / (hi - lo), into = first + 1 - lo, a0 = 0.5 * per * into * into, out = hi - last + 1, am = 0.5 * per * out * out;
      line[first] += float(area * a0);
      if (last == first + 2)
        line[first + 1] += float(area * (1 - a0 - am));
      else {
        const double a1 = per * (into + 0.5);
        line[first + 1] += float(area * (a1 - a0));
        for (int i = first + 2; i < last - 1; i++) line[i] += float(area * per);
        line[last - 1] += float(area * (1 - (a1 + (last - first - 3) * per) - am));
      }
      line[last] += float(area * am);
    }
  }
}
void Canvas::begin(const std::vector<Line>& lines) {
  double x0 = INF, y0 = INF, x1 = -INF, y1 = -INF;
  for (auto& l : lines)
    for (auto& d : l.dots) x0 = std::min(x0, d.x), x1 = std::max(x1, d.x), y0 = std::min(y0, d.y), y1 = std::max(y1, d.y);
  if (!(x0 <= x1)) x0 = x1 = y0 = y1 = 0;
  left = int(util::clamp(std::floor(x0), 0, width)), right = int(util::clamp(std::ceil(x1) + 1, 0, width));
  top = int(util::clamp(std::floor(y0), 0, height)), bottom = int(util::clamp(std::ceil(y1), 0, height));
  for (int y = top; y < bottom; y++) std::fill_n(&cover[size_t(y) * size_t(width + 2)], width + 2, 0.f);
  for (auto& l : lines)
    for (size_t i = 0; i < l.dots.size(); i++) edge(l.dots[i], l.dots[(i + 1) % l.dots.size()]);
}
void Canvas::paint(const Paint& p) {
  const double det = s.m[0] * s.m[3] - s.m[1] * s.m[2];
  const bool flat = p.kind == Paint::flat;
  const bool solid = flat && p.c[3] >= 1 && s.alpha >= 1 && !s.erase && !s.lighter;
  uint8_t plain[4];
  for (int i = 0; i < 4; i++) plain[i] = uint8_t(util::clamp(p.c[i], 0, 1) * 255 + 0.5);
  for (int y = top; y < bottom; y++) {
    float sum = 0;
    float* line = &cover[size_t(y) * size_t(width + 2)];
    uint8_t* out = &pixels[(size_t(y) * size_t(width) + size_t(left)) * 4];
    for (int x = 0; x < left; x++) sum += line[x];
    for (int x = left; x < right; x++, out += 4) {
      sum += line[x];
      double a = std::min(1.f, std::abs(sum));
      if (a < 0.002) continue;
      if (s.clip) a *= (*s.clip)[size_t(y) * size_t(width) + size_t(x)] / 255.0;
      if (solid && a > 0.998) { // most pixels: nothing underneath shows
        std::copy_n(plain, 4, out);
        continue;
      }
      double c[4] = {p.c[0], p.c[1], p.c[2], p.c[3]};
      if (!flat && !p.stops.empty() && det) {
        const double dx = x + 0.5 - s.m[4], dy = y + 0.5 - s.m[5], u = (s.m[3] * dx - s.m[2] * dy) / det, v = (s.m[0] * dy - s.m[1] * dx) / det;
        double t;
        if (p.kind == Paint::linear) {
          const double gx = p.x1 - p.x0, gy = p.y1 - p.y0;
          t = ((u - p.x0) * gx + (v - p.y0) * gy) / std::max(1e-9, gx * gx + gy * gy);
        } else
          t = (std::hypot(u - p.x1, v - p.y1) - p.r0) / std::max(1e-9, p.r1 - p.r0);
        size_t k = 0;
        while (k < p.stops.size() && p.stops[k].at < t) k++;
        if (k == 0)
          std::copy_n(p.stops[0].c, 4, c);
        else if (k == p.stops.size())
          std::copy_n(p.stops[k - 1].c, 4, c);
        else {
          const auto &e = p.stops[k - 1], &f = p.stops[k];
          const double w = (t - e.at) / std::max(1e-9, f.at - e.at), alpha = e.c[3] + (f.c[3] - e.c[3]) * w;
          for (int i = 0; i < 3; i++) c[i] = alpha > 0 ? (e.c[i] * e.c[3] * (1 - w) + f.c[i] * f.c[3] * w) / alpha : 0;
          c[3] = alpha;
        }
      }
      a *= c[3] * s.alpha;
      if (a <= 0) continue;
      const double under = out[3] / 255.0;
      if (s.erase) {
        out[3] = uint8_t(under * (1 - a) * 255 + 0.5);
        continue;
      }
      if (s.lighter) {
        const double all = std::min(1.0, under + a);
        for (int i = 0; i < 3; i++) out[i] = uint8_t(std::min(1.0, (out[i] / 255.0 * under + c[i] * a) / all) * 255 + 0.5);
        out[3] = uint8_t(all * 255 + 0.5);
        continue;
      }
      const double all = a + under * (1 - a);
      for (int i = 0; i < 3; i++) out[i] = uint8_t(util::clamp((c[i] * a + out[i] / 255.0 * under * (1 - a)) / all, 0, 1) * 255 + 0.5);
      out[3] = uint8_t(all * 255 + 0.5);
    }
  }
}
void Canvas::flood(const std::vector<Line>& lines, const Paint& p) {
  if (s.shadow.c[3] > 0 && (s.shadowBlur > 0 || s.shadowX || s.shadowY)) {
    // The shape once more on a sheet of its own, blurred three times, which is
    // as good as a real Gaussian.
    std::vector<Line> moved = lines;
    for (auto& l : moved)
      for (auto& d : l.dots) d.x += s.shadowX, d.y += s.shadowY;
    begin(moved);
    const int pad = int(std::ceil(s.shadowBlur * 1.5)) + 1, x0 = std::max(0, left - pad), x1 = std::min(width, right + pad), y0 = std::max(0, top - pad),
              y1 = std::min(height, bottom + pad), w = x1 - x0, h = y1 - y0;
    if (w > 0 && h > 0) {
      std::vector<float> a(size_t(w) * size_t(h)), b(a.size());
      for (int y = top; y < bottom; y++) {
        float sum = 0;
        for (int x = 0; x < right; x++) {
          sum += cover[size_t(y) * size_t(width + 2) + size_t(x)];
          if (x >= x0) a[size_t(y - y0) * size_t(w) + size_t(x - x0)] = std::min(1.f, std::abs(sum));
        }
      }
      const int r = std::max(0, int(s.shadowBlur * 0.47));
      auto blur = [&](const std::vector<float>& from, std::vector<float>& into, int n, int m, size_t step, size_t jump) {
        for (int j = 0; j < m; j++) {
          float sum = 0;
          auto at = [&](int i) { return i < 0 || i >= n ? 0.f : from[size_t(j) * jump + size_t(i) * step]; };
          for (int i = -r; i <= r; i++) sum += at(i);
          for (int i = 0; i < n; i++) into[size_t(j) * jump + size_t(i) * step] = sum / float(2 * r + 1), sum += at(i + r + 1) - at(i - r);
        }
      };
      for (int k = 0; k < 3 && r; k++) blur(a, b, w, h, 1, size_t(w)), blur(b, a, h, w, size_t(w), 1);
      for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++) {
          double k = a[size_t(y - y0) * size_t(w) + size_t(x - x0)] * s.shadow.c[3] * s.alpha * p.c[3];
          if (s.clip) k *= (*s.clip)[size_t(y) * size_t(width) + size_t(x)] / 255.0;
          if (k < 0.002) continue;
          uint8_t* out = &pixels[(size_t(y) * size_t(width) + size_t(x)) * 4];
          const double under = out[3] / 255.0, all = k + under * (1 - k);
          for (int i = 0; i < 3; i++) out[i] = uint8_t((s.shadow.c[i] * k + out[i] / 255.0 * under * (1 - k)) / all * 255 + 0.5);
          out[3] = uint8_t(all * 255 + 0.5);
        }
    }
  }
  begin(lines);
  paint(p);
}
// Strokes become shapes: a quad for every piece and a disc or a mitre at every
// bend, all turning the same way, so where they overlap nothing cancels out.
std::vector<Canvas::Line> Canvas::outline(const std::vector<Line>& lines) const {
  std::vector<Line> out;
  const double r = s.lineWidth / 2 * std::sqrt(std::abs(s.m[0] * s.m[3] - s.m[1] * s.m[2]));
  auto add = [&](std::vector<Dot> d) {
    double area = 0;
    for (size_t i = 0; i < d.size(); i++) area += d[i].x * d[(i + 1) % d.size()].y - d[(i + 1) % d.size()].x * d[i].y;
    if (area < 0) std::reverse(d.begin(), d.end());
    out.push_back({std::move(d), true});
  };
  auto disc = [&](Dot c) {
    const int n = std::max(8, int(std::sqrt(r) * 8));
    std::vector<Dot> d;
    for (int i = 0; i < n; i++) d.push_back({c.x + r * std::cos(2 * PI * i / n), c.y + r * std::sin(2 * PI * i / n)});
    add(d);
  };
  auto draw = [&](const std::vector<Dot>& raw, bool closed) {
    std::vector<Dot> d;
    for (auto& p : raw)
      if (d.empty() || std::hypot(p.x - d.back().x, p.y - d.back().y) > 1e-4) d.push_back(p);
    if (closed && d.size() > 2 && std::hypot(d[0].x - d.back().x, d[0].y - d.back().y) < 1e-4) d.pop_back();
    if (d.size() < 2) {
      if (s.roundCap && !d.empty()) disc(d[0]);
      return;
    }
    const size_t n = d.size(), pieces = closed ? n : n - 1;
    for (size_t i = 0; i < pieces; i++) {
      const Dot a = d[i], b = d[(i + 1) % n];
      const double l = std::hypot(b.x - a.x, b.y - a.y), nx = -(b.y - a.y) / l * r, ny = (b.x - a.x) / l * r;
      add({{a.x + nx, a.y + ny}, {b.x + nx, b.y + ny}, {b.x - nx, b.y - ny}, {a.x - nx, a.y - ny}});
      if (i + 1 == pieces && !closed) continue;
      const Dot c = d[(i + 2) % n];
      const double m = std::hypot(c.x - b.x, c.y - b.y), mx = -(c.y - b.y) / m * r, my = (c.x - b.x) / m * r, turn = nx * my - ny * mx, along = nx * mx + ny * my;
      if (s.roundJoin) {
        if (r > 0.6) disc(b);
        continue;
      }
      const double side = turn > 0 ? -1 : 1, k = r * r / (r * r + along);
      std::vector<Dot> tip{b, {b.x + nx * side, b.y + ny * side}};
      if (std::isfinite(k) && k < 50) tip.push_back({b.x + (nx + mx) * side * k, b.y + (ny + my) * side * k});
      tip.push_back({b.x + mx * side, b.y + my * side});
      add(tip);
    }
    if (s.roundCap && !closed) disc(d[0]), disc(d.back());
  };
  for (auto& l : lines) {
    if (s.dash.empty()) {
      draw(l.dots, l.closed);
      continue;
    }
    const double unit = std::sqrt(std::abs(s.m[0] * s.m[3] - s.m[1] * s.m[2]));
    std::vector<Dot> d = l.dots, part{d[0]};
    if (l.closed) d.push_back(d[0]);
    size_t k = 0;
    double left_ = s.dash[0] * unit;
    for (size_t i = 0; i + 1 < d.size(); i++) {
      Dot a = d[i];
      const Dot b = d[i + 1];
      for (double run = std::hypot(b.x - a.x, b.y - a.y); run > 0;) {
        const double go = std::min(run, left_), t = go / run;
        a = {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t};
        part.push_back(a);
        run -= go, left_ -= go;
        if (left_ > 1e-9) break;
        if (k % 2 == 0) draw(part, false);
        part = {a};
        left_ = std::max(0.01, s.dash[++k % s.dash.size()] * unit);
      }
    }
    if (k % 2 == 0) draw(part, false);
  }
  return out;
}
void Canvas::fill() { flood(path, s.fill); }
void Canvas::stroke() { flood(outline(path), s.stroke); }
void Canvas::clip() {
  begin(path);
  auto mask = std::make_shared<std::vector<uint8_t>>(size_t(width) * size_t(height));
  for (int y = top; y < bottom; y++) {
    float sum = 0;
    for (int x = 0; x < right; x++) {
      sum += cover[size_t(y) * size_t(width + 2) + size_t(x)];
      const size_t i = size_t(y) * size_t(width) + size_t(x);
      (*mask)[i] = uint8_t(std::min(1.f, std::abs(sum)) * (s.clip ? (*s.clip)[i] : 255) + 0.5f);
    }
  }
  s.clip = mask;
}
void Canvas::fillRect(double x, double y, double w, double h) { flood({{{to(x, y), to(x + w, y), to(x + w, y + h), to(x, y + h)}, true}}, s.fill); }
void Canvas::strokeRect(double x, double y, double w, double h) { flood(outline({{{to(x, y), to(x + w, y), to(x + w, y + h), to(x, y + h)}, true}}), s.stroke); }
void Canvas::clearRect(double x, double y, double w, double h) {
  if (x <= 0 && y <= 0 && w >= width && h >= height) return void(std::fill(pixels.begin(), pixels.end(), uint8_t(0)));
  State before = s;
  s = State();
  std::copy(before.m, before.m + 6, s.m);
  s.erase = true;
  fillRect(x, y, w, h);
  s = before;
}
struct FontWish {
  double size = 10;
  int weight = 400;
  bool italic = false;
  std::string family = "Arial";
};
static FontWish wish(const std::string& css) {
  FontWish f;
  size_t i = 0;
  while (i < css.size()) {
    size_t e = css.find(' ', i);
    if (e == std::string::npos) e = css.size();
    const std::string w = css.substr(i, e - i);
    i = e + 1;
    if (w == "bold")
      f.weight = 700;
    else if (w == "italic")
      f.italic = true;
    else if (w.find("px") != std::string::npos) {
      f.size = std::atof(w.c_str());
      f.family = i < css.size() ? css.substr(i) : "Arial";
      f.family = f.family.substr(0, f.family.find(','));
      break;
    } else if (std::atoi(w.c_str()))
      f.weight = std::atoi(w.c_str());
  }
  return f;
}
double Canvas::measureText(const std::string& text) {
  const FontWish f = wish(s.font);
  Glyphs& own = fontFor(f.family, f.weight, f.italic);
  double x = 0;
  int before = 0;
  for (unsigned c : codepoints(text)) {
    Glyphs& g = fontWith(own, c);
    const int id = g.find(c);
    if (&g == &own && before) x += g.kern(before, id) * f.size / g.unit;
    x += g.glyph(id).advance * f.size / g.unit + s.letterSpacing;
    before = &g == &own ? id : 0;
  }
  return x;
}
std::vector<Canvas::Line> Canvas::letters(const std::string& text, double x, double y, double most, std::vector<std::pair<Paint, std::vector<Line>>>* bright) {
  const FontWish f = wish(s.font);
  Glyphs& own = fontFor(f.family, f.weight, f.italic);
  // Barlow has no italics here, so its letters lean over the way a browser does it.
  const double slant = f.italic && f.family.find("Barlow") != std::string::npos ? 0.25 : 0;
  const double wide = measureText(text), squeeze = most > 0 && wide > most ? most / wide : 1;
  if (s.align == "center")
    x -= wide * squeeze / 2;
  else if (s.align == "right" || s.align == "end")
    x -= wide * squeeze;
  if (s.baseline == "middle")
    y += (own.ascent + own.descent) / own.unit * f.size / 2;
  else if (s.baseline == "top" || s.baseline == "hanging")
    y += own.ascent / own.unit * f.size;
  else if (s.baseline == "bottom")
    y += own.descent / own.unit * f.size;
  const std::vector<Line> held = std::move(path);
  path.clear();
  double pen = 0;
  int before = 0;
  for (unsigned c : codepoints(text)) {
    Glyphs& g = fontWith(own, c);
    const int id = g.find(c);
    const double k = f.size / g.unit;
    if (&g == &own && before) pen += g.kern(before, id) * k;
    const auto& glyph = g.glyph(id);
    auto px = [&](double u, double v) { return x + (pen + (u + v * slant) * k) * squeeze; };
    auto py = [&](double v) { return y - v * k; };
    auto trace = [&](const Glyphs::Glyph& one) {
      for (auto& shape : one.shapes) {
        moveTo(px(shape.x, shape.y), py(shape.y));
        for (auto& q : shape.curves)
          if (q.line)
            lineTo(px(q.x, q.y), py(q.y));
          else
            quadraticCurveTo(px(q.cx, q.cy), py(q.cy), px(q.x, q.y), py(q.y));
        closePath();
      }
    };
    const double step = glyph.advance; // the next line may move the glyph
    const auto parts = bright ? g.layers(id) : std::vector<Glyphs::Layer>{};
    if (parts.empty()) trace(glyph);
    for (auto& part : parts) {
      std::vector<Line> sofar = std::move(path);
      path.clear();
      trace(g.glyph(part.glyph));
      bright->push_back({part.ink ? s.fill : rgba(part.rgba[0], part.rgba[1], part.rgba[2], part.rgba[3]), std::move(path)});
      path = std::move(sofar);
    }
    pen += step * k + s.letterSpacing;
    before = &g == &own ? id : 0;
  }
  std::vector<Line> out = std::move(path);
  path = held;
  return out;
}
void Canvas::fillText(const std::string& text, double x, double y, double most) {
  std::vector<std::pair<Paint, std::vector<Line>>> bright;
  flood(letters(text, x, y, most, &bright), s.fill);
  for (auto& [paint, lines] : bright) flood(lines, paint);
}
void Canvas::strokeText(const std::string& text, double x, double y, double most) { flood(outline(letters(text, x, y, most)), s.stroke); }
void Canvas::drawImage(const Canvas& from, double x, double y, double w, double h) {
  const Dot a = to(x, y), b = to(x + w, y), c = to(x, y + h);
  begin({{{a, b, to(x + w, y + h), c}, true}});
  const double ux = (b.x - a.x) / from.width, uy = (b.y - a.y) / from.width, vx = (c.x - a.x) / from.height, vy = (c.y - a.y) / from.height, det = ux * vy - uy * vx;
  if (!det) return;
  for (int py = top; py < bottom; py++) {
    float sum = 0;
    for (int px = 0; px < right; px++) {
      sum += cover[size_t(py) * size_t(width + 2) + size_t(px)];
      double k = std::min(1.f, std::abs(sum)) * s.alpha;
      if (px < left || k < 0.002) continue;
      if (s.clip) k *= (*s.clip)[size_t(py) * size_t(width) + size_t(px)] / 255.0;
      const double dx = px + 0.5 - a.x, dy = py + 0.5 - a.y, u = util::clamp((dx * vy - dy * vx) / det - 0.5, 0, from.width - 1),
                   v = util::clamp((dy * ux - dx * uy) / det - 0.5, 0, from.height - 1);
      const int iu = int(u), iv = int(v), ju = std::min(iu + 1, from.width - 1), jv = std::min(iv + 1, from.height - 1);
      double t[4] = {};
      for (auto [i, j, f] :
           {std::tuple{iu, iv, (1 - u + iu) * (1 - v + iv)}, {ju, iv, (u - iu) * (1 - v + iv)}, {iu, jv, (1 - u + iu) * (v - iv)}, {ju, jv, (u - iu) * (v - iv)}}) {
        const uint8_t* p = &from.pixels[(size_t(j) * size_t(from.width) + size_t(i)) * 4];
        const double al = p[3] / 255.0 * f;
        for (int n = 0; n < 3; n++) t[n] += p[n] / 255.0 * al;
        t[3] += al;
      }
      const double al = t[3] * k;
      if (al <= 0) continue;
      uint8_t* out = &pixels[(size_t(py) * size_t(width) + size_t(px)) * 4];
      const double under = out[3] / 255.0, all = al + under * (1 - al);
      for (int n = 0; n < 3; n++) out[n] = uint8_t(util::clamp((t[n] * k + out[n] / 255.0 * under * (1 - al)) / all, 0, 1) * 255 + 0.5);
      out[3] = uint8_t(all * 255 + 0.5);
    }
  }
}
Paint Canvas::createLinearGradient(double x0, double y0, double x1, double y1) {
  Paint p;
  p.kind = Paint::linear;
  p.x0 = x0, p.y0 = y0, p.x1 = x1, p.y1 = y1;
  return p;
}
Paint Canvas::createRadialGradient(double x0, double y0, double r0, double x1, double y1, double r1) {
  Paint p;
  p.kind = Paint::radial;
  p.x0 = x0, p.y0 = y0, p.r0 = r0, p.x1 = x1, p.y1 = y1, p.r1 = r1;
  return p;
}
