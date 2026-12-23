// Prints the same questions as golden.mjs, answered by the port. With a file as
// second argument it compares the two and reports every difference.
#include "../src/collisions.hpp"
#include "../src/navigation.hpp"
#include "../src/terrain.hpp"
#include "../src/world.hpp"
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>

static std::vector<std::string> out;
static std::string word(double v) {
  char s[40];
  std::snprintf(s, sizeof s, "%.12g", v == 0 ? 0 : v);
  return s;
}
static std::string word(const std::string& v) {
  std::string s = v.empty() ? "-" : v;
  std::replace(s.begin(), s.end(), ' ', '_');
  return s;
}
template <class... A> static void put(const char* name, A... a) {
  std::string line = name;
  ((line += " " + word(a)), ...);
  out.push_back(line);
}
static unsigned seed = 12345;
static double dice() { return (seed = seed * 1103515245u + 12345u) / 4294967296.0; }
static double from(double a, double b) { return a + (b - a) * dice(); }
static double yes(bool b) { return b; }

int main(int argc, char** argv) {
  Region r = Region::uk;
  for (int i = 0; i < 4; i++)
    if (argc > 1 && std::string(argv[1]) == worlds[i].key) r = Region(i);
  startWorld(r);
  for (auto& p : places) put("place", p.name, p.at.x, p.at.z);
  for (auto& q : quarter) put("quarter", q.kind, q.x, q.z, q.stops ? q.stop.x : 0, quarterAt(q.x, q.z));
  put("circuit", circuit.length, circuit.step, double(circuit.nodes.size()));
  for (double s = -50; s < 1900; s += 37.3) {
    const P p = circuit.at(s);
    put("track", p.x, p.z, p.yaw, circuit.bend(s));
  }
  for (auto& e : links)
    for (double x = e.start - 30; x < e.end + 60; x += 91.7) put("link", e.name, x, e.at(x));
  for (auto& o : riverObstacles) put("pier", o.x, o.z, o.w, o.l);
  for (int i = 0; i < 4000; i++) {
    const double x = from(-1000, 5600), z = from(-2450, SOUTH + 600), yaw = from(-4, 4);
    const int k = i % 3;
    const double px = k == 0 ? snap(x) + from(-12, 12) : x, pz = k == 1 ? snap(z) + from(-12, 12) : z;
    const Zone at = zone({px, pz, yaw});
    const Hood* hood = hoodBlock(px, pz);
    put("spot", px, pz, at.name, at.limit, yes(road(px, pz)), yes(inside(px, pz, 1)), yes(stopSigned(snap(px), snap(pz))), yes(parkAt(snap(px) + 60, snap(pz) + 60)), std::string(hood ? hood->name : ""));
    const auto slip = slipAt(px, pz);
    put("river", yes(afloat(px, pz)), slip ? slip->along : -99, surface(px, pz, i * 0.1, dice()).y);
    if (i % 8 == 0) put("land", land::clearance(px, pz), land::height(px, pz));
  }
  for (int i = 0; i < 400; i++) {
    const double x = from(-260, 20), z = from(-1300, 700), yaw = from(-4, 4), v = from(0, 40);
    const auto l = launch({x, z, yaw}, v, i % 5 == 0);
    put("launch", l ? l->hit.x : 0, l ? l->hit.z : 0, l ? l->toward : 0, l ? l->normal.x : 0);
  }
  for (int i = 0; i < 260; i++) {
    const P at = places[size_t(dice() * double(places.size()))].at;
    const std::string to = places[size_t(dice() * double(places.size()))].name;
    const double yaw = from(-3, 3), sx = at.x + from(-3, 3), sz = at.z + from(-3, 3);
    Route nav = route({sx, sz, yaw}, to);
    const P mid = nav.at(nav.length / 2);
    put("route", to, nav.length, double(nav.nodes.size()), double(nav.path.size()), double(nav.bends.size()), mid.x, mid.z);
    P car{sx, sz, yaw};
    double speed = 0;
    for (int k = 0; k < 900; k++) speed = autopilot(car, nav, speed, 1.0 / 30);
    put("drive", car.x, car.z, car.yaw, speed, nav.s);
  }
  for (int i = 0; i < 1200; i++) {
    Body a, o;
    a.yaw = from(-3, 3);
    o.x = from(-8, 8);
    o.z = from(-8, 8);
    o.yaw = from(-3, 3);
    o.speed = from(0, 20);
    P to;
    to.x = from(-9, 9);
    to.z = from(-9, 9);
    to.yaw = i % 2 ? a.yaw : a.yaw + from(-1, 1);
    const P ap{a.x, a.z, a.yaw}, op{o.x, o.z, o.yaw};
    put("gap", clearance(a, o));
    const auto hit = sweep(ap, to, {&o});
    const Touch t = contact(a, o);
    put("sweep", hit ? hit->fraction : -1);
    const Rebound b = rebound(ap, &op, velocity(a.yaw, 14), velocity(o.yaw, o.speed), t);
    Motion m = b.a;
    const P next = slide(ap, m, 0.1);
    const auto acc = accident(50, ap, &o, false, &t.normal);
    put("hit", t.normal.x, t.normal.z, t.at.x, t.at.z, b.closing, b.a.vx, b.a.spin, b.b.vz, next.x, next.yaw, m.vx, acc ? acc->shake : -1);
  }
  if (argc < 3) {
    for (auto& l : out) std::puts(l.c_str());
    return 0;
  }
  std::ifstream file(argv[2]);
  std::string want;
  size_t n = 0, wrong = 0, numbers = 0;
  for (; std::getline(file, want); n++) {
    if (!want.empty() && want.back() == '\r') want.pop_back();
    bool good = n < out.size();
    if (good) {
      std::istringstream a(want), b(out[n]);
      std::string u, v;
      while (good && a >> u) {
        if (!(b >> v)) good = false;
        else if (u != v) {
          char *eu, *ev;
          const double x = std::strtod(u.c_str(), &eu), y = std::strtod(v.c_str(), &ev);
          good = !*eu && !*ev && std::abs(x - y) <= 1e-7 * std::max(1.0, std::abs(x));
        }
        numbers++;
      }
      if (b >> v) good = false;
    }
    if (!good && ++wrong <= 12) std::printf("line %zu\n  js  %s\n  c++ %s\n", n + 1, want.c_str(), n < out.size() ? out[n].c_str() : "(nothing)");
  }
  if (n != out.size()) wrong++;
  std::printf("%s: %zu answers, %zu values, %zu wrong\n", worlds[int(r)].key, n, numbers, wrong);
  return wrong ? 1 : 0;
}
