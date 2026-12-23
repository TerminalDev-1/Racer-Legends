#include "damage.hpp"
#include "mode.hpp"
#include <cstdio>
#include <cstdlib>

constexpr size_t LIMIT = 10;
Dent dentOn(P car, const Touch& touch, double closing) {
  const double c = std::cos(car.yaw), s = std::sin(car.yaw), x = touch.at.x - car.x, z = touch.at.z - car.z;
  return {x * c - z * s, x * s + z * c, touch.normal.x * c - touch.normal.z * s, touch.normal.x * s + touch.normal.z * c, util::clamp((closing - 1.5) / 18, 0.05, 1)};
}
void Damage::load(const std::string& name) {
  key = name;
  dents.clear();
  // The numbers of every dent, one after the other.
  const std::string saved = save::get(key).value_or("");
  const char* at = saved.c_str();
  for (Dent d;;) {
    char* end = nullptr;
    for (double* v : {&d.x, &d.z, &d.nx, &d.nz, &d.power}) {
      *v = std::strtod(at, &end);
      if (end == at || !std::isfinite(*v)) return;
      at = end;
    }
    if (dents.size() < LIMIT) dents.push_back(d);
  }
}
void Damage::save() const {
  if (key.empty()) return; // a car nobody keeps
  std::string text;
  char s[160];
  for (auto& d : dents) std::snprintf(s, sizeof s, "%.5g %.5g %.5g %.5g %.5g\n", d.x, d.z, d.nx, d.nz, d.power), text += s;
  save::set(key, text);
}
Dent Damage::hit(P car, const Touch& touch, double closing) {
  const Dent dent = dentOn(car, touch, 1.5 + (closing - 1.5) * soft);
  Dent result = dent;
  // Hits on the same spot add up instead of filling the list.
  auto same = std::find_if(dents.begin(), dents.end(), [&](const Dent& d) { return std::hypot(d.x - dent.x, d.z - dent.z) < 0.5 && d.nx * dent.nx + d.nz * dent.nz > 0.8; });
  if (same != dents.end()) {
    same->power = std::min(1., std::hypot(same->power, dent.power));
    result = *same;
  } else {
    dents.push_back(dent);
    // The list is full: the smallest dent joins the one next to it, so the car
    // never gets better by being hit again.
    if (dents.size() > LIMIT) {
      const auto least = std::min_element(dents.begin(), dents.end(), [](auto& a, auto& b) { return a.power < b.power; });
      const Dent gone = *least;
      dents.erase(least);
      auto apart = [&](const Dent& d) { return std::hypot(d.x - gone.x, d.z - gone.z); };
      auto next = std::min_element(dents.begin(), dents.end(), [&](auto& a, auto& b) { return apart(a) < apart(b); });
      next->power = std::min(1., std::hypot(next->power, gone.power));
    }
  }
  save();
  return result;
}
// Scratches hardly count, one flattened end does.
double Damage::total() const {
  double left = 1;
  for (auto& d : dents) left *= 1 - 0.8 * std::pow(d.power, 1.6);
  return 1 - left;
}
int Damage::condition() const { return dents.empty() ? 100 : int(util::clamp(util::round((1 - total()) * 100), 1, 99)); }
// The outline of the car in eight parts, and points along each of them.
static const std::map<std::string, std::vector<P>> panels{
    {"noseLeft", {{-0.95, -2.3}, {-0.5, -2.43}}},
    {"noseRight", {{0.95, -2.3}, {0.5, -2.43}}},
    {"leftAhead", {{-1.1, -1.5}, {-1.1, -0.9}, {-1.1, -0.3}}},
    {"rightAhead", {{1.1, -1.5}, {1.1, -0.9}, {1.1, -0.3}}},
    {"leftBehind", {{-1.1, 0.3}, {-1.1, 0.9}, {-1.1, 1.5}}},
    {"rightBehind", {{1.1, 0.3}, {1.1, 0.9}, {1.1, 1.5}}},
    {"tailLeft", {{-0.95, 2.3}, {-0.5, 2.43}}},
    {"tailRight", {{0.95, 2.3}, {0.5, 2.43}}},
};
// How far one dent moves a point, the same way `bend` does it.
static double press(double x, double z, const Dent& d) {
  const double inward = (x - d.x) * d.nx + (z - d.z) * d.nz, along = (z - d.z) * d.nx - (x - d.x) * d.nz;
  const double near = std::max(0., 1 - std::max(0., inward) / (0.45 + 1.05 * d.power)) * std::exp(-std::pow(along / (0.4 + 0.8 * d.power), 2));
  return std::pow(near, 1.25) * d.power;
}
// Measured where the bodywork really bends, so one hit can show on two sides.
std::map<std::string, double> Damage::zones() const {
  std::map<std::string, double> all;
  for (auto& [name, spots] : panels) {
    double& most = all[name];
    for (auto& d : dents)
      for (auto& p : spots) most = std::max(most, press(p.x, p.z, d));
  }
  return all;
}
double Damage::front() const {
  auto all = zones();
  return std::max(all["noseLeft"], all["noseRight"]);
}
double Damage::pace() const { return 1 - 0.44 * std::pow(total(), 4); }
double Damage::pull() const {
  double side = 0;
  for (auto& d : dents)
    if (d.z < 0.4) side -= util::sign(d.x) * std::min(1., std::abs(d.x)) * d.power;
  return util::clamp(side * 0.1, -0.12, 0.12);
}
double Damage::cost() const { return dents.empty() ? 0 : std::max(10., util::round(total() * 120 / 5) * 5); }
void Damage::repair() {
  dents.clear();
  save();
}
static double hash(double x, double y, double z) {
  const double n = std::sin(x * 12.9898 + y * 78.233 + z * 37.719) * 43758.5453;
  return n - std::floor(n);
}
// Smooth enough to buckle panels, uneven enough to look like torn metal.
static double crumple(double x, double y, double z) {
  const double u = x * 6.5, v = y * 6.5, w = z * 6.5, a = u - std::floor(u), b = v - std::floor(v), c = w - std::floor(w);
  auto f = [](double p, double q, double r) { return hash(std::floor(p), std::floor(q), std::floor(r)); };
  auto mix = [](double p, double q, double t) { return p + (q - p) * t * t * (3 - 2 * t); };
  auto layer = [&](double k) { return mix(mix(f(u, v, w + k), f(u + 1, v, w + k), a), mix(f(u, v + 1, w + k), f(u + 1, v + 1, w + k), a), b); };
  return mix(layer(0), layer(1), c);
}
Point3 bend(Point3 p, const std::vector<Dent>& dents) {
  auto [x, y, z] = p;
  for (auto& d : dents) {
    const double dx = p.x - d.x, dz = p.z - d.z;
    const double inward = dx * d.nx + dz * d.nz, // how far behind the struck surface
        along = dx * -d.nz + dz * d.nx, reach = 0.4 + 0.8 * d.power, zone = 0.45 + 1.05 * d.power;
    const double near = std::max(0., 1 - std::max(0., inward) / zone) * std::exp(-std::pow(along / reach, 2)) * std::exp(-std::pow((p.y - 0.62) / 0.75, 2));
    if (near < 0.004) continue;
    const double buckle = crumple(p.x, p.y, p.z) - 0.5, push = (0.05 + 0.5 * d.power) * std::pow(near, 1.25) * (1 + 0.95 * buckle);
    x += d.nx * push - d.nz * push * 0.28 * buckle;
    z += d.nz * push + d.nx * push * 0.28 * buckle;
    // The bonnet folds upwards where it has nowhere else to go.
    if (p.y > 0.5) y += d.power * near * (0.17 * std::sin(inward * 7.5 + along * 1.4) + 0.12 * buckle);
    else y -= d.power * near * 0.05;
  }
  return {x, y, z};
}
