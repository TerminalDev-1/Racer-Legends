#include "plot.hpp"
#include "world.hpp"

Stock stock;
static double seed = 1;
void seedCity(double s) { seed = s; }
double cityRandom() { return (seed = std::fmod(seed * 16807, 2147483647)) / 2147483647; }
static const auto random = cityRandom;

Plot Grouper::operator()(double x, double z, const std::string& name, const std::vector<Gate>& gates) const {
  Plot p;
  p.root = T::Group();
  p.root->name = name;
  p.root->position.set(x, 0, z);
  p.root->still = true;
  p.bulb = stock.bulb;
  p.work->gates = gates;
  scene->add(p.root);
  stock.chunks.push_back(p.root);
  return p;
}
void Plot::box(double color, double u, double y, double v, double w, double h, double l, const T::Mat& given, const T::Geometry& shape, double rotation) const {
  Work& k = *work;
  if (k.clearing)
    for (auto& [side, at] : k.gates) {
      const double out = side == 'e' ? u : side == 'w' ? -u : side == 's' ? v : -v;
      if (out > 47 && std::abs((side == 'e' || side == 'w' ? v : u) - at) < 7.4) return;
    }
  const T::Mat& m = given ? given : stock.stone;
  const T::Geometry& geo = shape ? shape : stock.cube;
  auto same = [&](const Work::Batch& b) { return b.m == m && b.geo.data == geo.data; };
  if (k.last >= k.batches.size() || !same(k.batches[k.last])) {
    k.last = 0;
    while (k.last < k.batches.size() && !same(k.batches[k.last])) k.last++;
    if (k.last == k.batches.size()) k.batches.push_back({m, geo, {}});
  }
  const double c = std::cos(rotation), s = std::sin(rotation);
  const T::Color tone{int(color)};
  auto& items = k.batches[k.last].items;
  for (double f : {c * w, 0., s * l, u, 0., h, 0., y, -s * w, 0., c * l, v, tone.r, tone.g, tone.b}) items.push_back(float(f));
}
void Plot::tree(double u, double v, double ground) const {
  const double height = 3.3 + random() * 2.1;
  box(0x6b5a49, u, ground, v, 1, height, 1, {}, stock.trunk, random() * 6.28);
  if (!ground) {
    box(0x393d39, u, 0.125, v, 1.64, 0.035, 1.64);
    box(0x443a2b, u, 0.147, v, 1.29, 0.03, 1.29);
  }
  const double spread = 5.7 + random() * 1.9, color = util::one({0xffffff, 0xe6f0cf, 0xfff0d2, 0xd5e6c6}, std::floor(random() * 4)), tall = spread * (0.92 + random() * 0.2),
               turn = random() * 6.28;
  box(color, u, ground + height + spread * 0.33, v, spread, tall, spread, stock.leaves, stock.crown, turn);
}
void Plot::bush(double u, double v, double size, double ground) const {
  const double color = util::one({0xd9e6bd, 0xc7d8a8, 0xe9efcf}, std::floor(random() * 3)), turn = random() * 6.28;
  box(color, u, ground + size * 0.36, v, size, size * 0.95, size, stock.leaves, stock.crown, turn);
}
void Plot::palmTree(double u, double v) const {
  const double height = 7.4 + random() * 3.4, turn = random() * 6.28, lean = 0.55;
  box(0x393d39, u, 0.125, v, 1.5, 0.035, 1.5);
  box(0x443a2b, u, 0.147, v, 1.2, 0.03, 1.2);
  box(0x9a8468, u, 0, v, 1, height, 1, {}, stock.palmTrunk, turn);
  const double size = 3.5 + random() * 0.8, color = random() > 0.5 ? 0xffffff : 0xeaf2d2, round = random() * 6.28;
  box(color, u + lean * std::cos(turn), height - 0.05, v - lean * std::sin(turn), size, size, size, stock.fronds, stock.frond, round);
}
void Plot::furniture(double side, double k) const {
  const double u = side * 49.1;
  const T::Geometry& round = stock.round;
  // Not where the alleys come out, fifteen metres along: a van has to fit through.
  if (k == 0) {
    box(0x2c3a35, u, 0.52, 20.5, 0.5, 0.84, 0.5, {}, round);
    box(0x11181a, u, 0.97, 20.5, 0.56, 0.08, 0.56, {}, round);
    if (region == Region::uk) {
      box(0xb81520, u, 0.78, -20.5, 0.64, 1.34, 0.64, {}, round);
      box(0xb81520, u, 1.49, -20.5, 0.75, 0.12, 0.75, {}, round);
      box(0x171e25, u, 0.23, -20.5, 0.67, 0.29, 0.67, {}, round);
      box(0x151821, u + side * 0.32, 1.21, -20.5, 0.04, 0.09, 0.36);
      box(0xffefdb, u + side * 0.32, 0.93, -20.5, 0.04, 0.26, 0.21);
      return;
    }
    box(0xb3261c, u + side * 0.5, 0.4, -20.5, 0.24, 0.6, 0.24, {}, round);
    box(0xb3261c, u + side * 0.5, 0.74, -20.5, 0.17, 0.12, 0.17, {}, round);
    box(0xd8d2c2, u + side * 0.5, 0.5, -20.5, 0.42, 0.1, 0.11);
    return;
  }
  for (double v : {k - 5.6, k - 3.4}) {
    box(0xa9a297, side * 47.6, 0.36, v, 0.86, 0.5, 1.7);
    box(0x3a2c20, side * 47.6, 0.62, v, 0.74, 0.03, 1.58);
    for (double j : {-0.5, 0., 0.5}) box(0xf4ffe0, side * 47.6, 0.9, v + j, 1.0, 0.95, 1.0, stock.leaves, stock.crown, random() * 6);
  }
}
void Plot::lamp(double u, double v, double side) const {
  box(0x354049, u, 3.6, v, 0.135, 7.2, 0.135);
  box(0x384454, u + side * 1.25, 7.22, v, 2.65, 0.13, 0.24);
  box(0xffefc5, u + side * 2.25, 7.12, v, 1, 0.09, 0.33, bulb);
}
void Plot::house(double u, double v, double h) const { box(world->stone, u, h / 2, v, 30, h, 35, stock.walls); }
void Plot::finish() const {
  for (auto& b : work->batches) {
    auto mesh = T::InstancedMesh(b.geo, b.m, int(b.items.size() / 15));
    mesh->instances = std::move(b.items);
    mesh->castShadow = mesh->receiveShadow = b.m != bulb;
    mesh->detail = b.m != stock.walls;
    mesh->small = b.m == stock.leaves || b.m == stock.fronds;
    mesh->still = true;
    root->add(mesh);
  }
  work->batches.clear();
}
