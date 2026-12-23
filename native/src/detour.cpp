#include "detour.hpp"

static P frame(const Body& car, P p) {
  const double c = std::cos(car.yaw), s = std::sin(car.yaw), dx = p.x - car.x, dz = p.z - car.z;
  return {dx * c - dz * s, dx * s + dz * c};
}
double gap(const Body& car, P p) {
  const P q = frame(car, p);
  const double a = std::abs(q.x) - car.halfWidth, b = std::abs(q.z) - car.halfLength;
  return std::max(a, b) < 0 ? std::max(a, b) : std::hypot(std::max(0., a), std::max(0., b));
}
static bool crosses(const Body& car, P a, P b, double room) {
  const P p = frame(car, a), q = frame(car, b);
  double from = 0, to = 1;
  for (const auto& [u, v, r] : {std::tuple{p.x, q.x, car.halfWidth + room}, {p.z, q.z, car.halfLength + room}}) {
    const double d = v - u;
    if (std::abs(d) < 1e-9) {
      if (std::abs(u) >= r) return false;
      continue;
    }
    const double t = (-r - u) / d, k = (r - u) / d;
    from = std::max(from, std::min(t, k));
    to = std::min(to, std::max(t, k));
  }
  return to - from > 1e-6;
}
std::vector<P> detour(P from, P to, const std::vector<const Body*>& cars, const Ground& walkable, double room) {
  const auto near = util::filter(cars, [&](auto* c) { return std::hypot(c->x - from.x, c->z - from.z) < 45; });
  // Somebody already standing closer than that may step away from the car.
  std::vector<double> margins;
  for (auto* c : near) margins.push_back(std::max(-0.6, std::min({room, gap(*c, from) - 0.02, gap(*c, to) - 0.02})));
  const auto open = [&](P a, P b) {
    for (size_t i = 0; i < near.size(); i++)
      if (crosses(*near[i], a, b, margins[i])) return false;
    const int n = int(std::ceil(std::hypot(b.x - a.x, b.z - a.z) / 0.8));
    for (int i = 1; i < n; i++)
      if (!walkable(a.x + (b.x - a.x) * i / n, a.z + (b.z - a.z) * i / n)) return false;
    return true;
  };
  if (open(from, to)) return {to};
  std::vector<P> points{from, to};
  for (auto* car : near) {
    const double c = std::cos(car->yaw), s = std::sin(car->yaw);
    for (const double a : {-1., 1.})
      for (const double b : {-1., 1.}) {
        const double r = a * (car->halfWidth + room + 0.1), k = b * (car->halfLength + room + 0.1);
        const P p{car->x + r * c + k * s, car->z - r * s + k * c};
        if (walkable(p.x, p.z) && !util::some(near, [&](auto* o) { return gap(*o, p) < room; })) points.push_back(p);
      }
  }
  // The shortest way over the corners. There are never more than a few dozen.
  std::vector<double> cost(points.size(), INF);
  std::vector<size_t> back(points.size());
  std::vector<char> done(points.size());
  cost[0] = 0;
  for (;;) {
    size_t i = points.size();
    for (size_t k = 0; k < points.size(); k++)
      if (!done[k] && cost[k] < INF && (i == points.size() || cost[k] < cost[i])) i = k;
    if (i == points.size()) return {to};
    if (i == 1) break;
    done[i] = 1;
    for (size_t k = 1; k < points.size(); k++) {
      if (done[k]) continue;
      const double d = cost[i] + std::hypot(points[k].x - points[i].x, points[k].z - points[i].z);
      if (d < cost[k] && open(points[i], points[k])) cost[k] = d, back[k] = i;
    }
  }
  std::vector<P> path;
  for (size_t i = 1; i; i = back[i]) path.insert(path.begin(), points[i]);
  return path;
}
