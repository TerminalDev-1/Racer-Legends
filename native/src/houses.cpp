// Port of houses.js.
#include "houses.hpp"

#include "navigation.hpp"
#include "world.hpp"

static double hash(double a, double b) {
  const double n = std::sin(a * 127.1 + b * 311.7) * 43758.5453;
  return n - std::floor(n);
}
// Plot sizes, in metres. `depth` runs back from the avenue, `width` along it.
struct Kind {
  double depth, width, height, centre;
  std::vector<double> slots;
  double garage;
};
static const Kind family{12, 13, 6.4, 29, {-33, 0, 33}, 5}, large{16, 19, 7.6, 27, {-27, 27}, 7};
std::vector<House> houses;
std::string STARTER;
void startHouses() {
  houses.clear();
  STARTER.clear();
  for (const auto& hood : hoods) {
    const Kind& kind = hood.big ? large : family;
    for (double x = hood.west + 60; x < hood.east; x += 120)
      for (double z = hood.north + 60; z < hood.south; z += 120)
        for (double side : Each{-1, 1})
          for (double v : kind.slots) {
            House h;
            const double avenue = x + side * 60, along = util::round((z + v + 2400) / 33), r = hash(x + v, z + side * 7);
            // Odd numbers on the west side of the street, even on the east.
            const int number = int(2 * along - (side == 1 ? 1 : 0));
            const double front = side * (kind.centre + kind.depth / 2), door = v + (side > 0 ? -1 : 1) * kind.width * 0.22;
            h.street = zone({avenue, z + v, 0}).name;
            for (const char* c = hood.name; *c; c++) h.id += *c == ' ' ? '-' : *c >= 'A' && *c <= 'Z' ? char(*c + 32) : *c;
            h.id += "-" + std::to_string(houses.size());
            h.hood = hood.name;
            h.big = hood.big;
            h.address = std::to_string(number) + " " + h.street;
            h.price = hood.big ? 2800 + util::round(r * 16) * 200 : 800 + util::round(r * 16) * 50;
            h.bedrooms = int(hood.big ? 4 + std::floor(r * 3) : 2 + std::floor(r * 2.2));
            h.forSale = hash(z - v, x + side) < 0.42;
            h.x = x, h.z = z, h.v = v, h.side = side;
            h.door = {avenue, x + front + side * 1.05, z + door, side, HOME, h.id};
            h.colour = hood.big ? util::one({0xe9e2d2, 0xcfc4ae, 0xb9b3a8, 0xdcd6c8}, std::floor(r * 4))
                                : util::one({0xa8573d, 0x9a4b36, 0xd8cdb4, 0xc4b59a, 0x8c8f8f, 0xb46a4a}, std::floor(r * 6));
            houses.push_back(h);
          }
  }
  // Everybody starts out in a little house on Eden Street, five minutes from
  // the High Street, where Bayview Apartments used to be the first stop.
  for (auto& h : houses)
    if (STARTER.empty() && h.hood == "Elmwood" && h.door.avenue == 960 && h.v == -33 && h.z == 300) {
      STARTER = h.id;
      h.forSale = false;
      h.price = 0;
      h.starter = true;
    }
}
const House* houseById(const std::string& id) {
  for (auto& h : houses)
    if (h.id == id) return &h;
  return nullptr;
}
std::vector<const House*> housesForSale() {
  std::vector<const House*> list;
  for (auto& h : houses)
    if (h.forSale) list.push_back(&h);
  std::stable_sort(list.begin(), list.end(), [](auto a, auto b) { return a->price < b->price; });
  return list;
}

// One shared "for sale" board for every plot that has one.
static T::Mat signFace() {
  static T::Mat saleSign;
  if (saleSign) return saleSign;
  Canvas p(256, 160);
  p.fillStyle = "#f4f1ea";
  p.fillRect(0, 0, 256, 160);
  p.fillStyle = "#c8202b";
  p.fillRect(0, 0, 256, 54);
  p.fillStyle = "#ffffff";
  p.font = "900 40px Arial";
  p.textAlign = "center";
  p.fillText("FOR SALE", 128, 42);
  p.fillStyle = "#1e2a36";
  p.font = "700 28px Arial";
  p.fillText("Kingston Homes", 128, 98);
  p.font = "22px Arial";
  p.fillText("Buy on your phone", 128, 134);
  auto map = T::CanvasTexture(p);

  return (saleSign = T::MeshBasicMaterial({.map = map}));
}

// Draws the plots of one neighbourhood block with the city's batched boxes.
// `stone` is the plain material, `roof` the hip roof and `bulb` lit glass.
std::vector<Door> buildHouses(T::Scene& scene, double x, double z, const Plot& plot, const T::Mat& stone, const T::Geometry& roof, const T::Mat& bulb, const T::Geometry& round,
                              const Solid4& solid) {
  const auto here = util::filter(houses, [&](const auto& h) { return h.x == x && h.z == z; });
  const auto face = signFace();
  // Back gardens meet in the middle: fences between them, a shed or two.
  plot.box(0x4d6630, 0, 0.12, 0, 46, 0.04, 100);
  for (const auto& h : here) {
    const auto kind = h.big ? large : family;
    const double s = h.side;
    const auto v = h.v;
    const double u = s * kind.centre, front = s * (kind.centre + kind.depth / 2);
    const auto depth = kind.depth;
    const auto width = kind.width;
    const auto height = kind.height;
    const auto garage = kind.garage;
    const double door = h.door.z - z,
                 // The garage stands beside the house, on the side away from the door.
        drive = v - util::sign(door - v) * (width / 2 + garage / 2 + 0.4);
    // Front lawn, the path to the door and the driveway.
    plot.box(h.big ? 0x557232 : 0x5a7434, s * 40.6, 0.135, v, 11.2, 0.05, h.big ? 52 : 31.5);
    // Each surface sits a few centimetres above the one below it, never one
    // or two, or they flicker into each other from down the street.
    plot.box(0xc8bca8, (front + s * 46.4) / 2, 0.18, door, 46.4 - std::abs(front), 0.04, 1.5);
    plot.box(0x6f6c68, s * 40.4, 0.17, drive, 12, 0.04, garage - 0.6);
    plot.box(0x86827c, s * 48.7, 0.15, drive, 4.6, 0.03, garage - 0.6);
    // Low hedge along the pavement, with gaps for the path and the drive.
    const double gaps[] = {std::min(door, drive), std::max(door, drive)};
    const double half = h.big ? 26 : 15.75;
    const std::vector<double> edges{v - half,
                                    gaps[size_t(0)] - (gaps[size_t(0)] == drive ? garage / 2 : 1.2),
                                    gaps[size_t(0)] + (gaps[size_t(0)] == drive ? garage / 2 : 1.2),
                                    gaps[size_t(1)] - (gaps[size_t(1)] == drive ? garage / 2 : 1.2),
                                    gaps[size_t(1)] + (gaps[size_t(1)] == drive ? garage / 2 : 1.2),
                                    v + half};
    for (double k = 0; k < double(edges.size()); k += 2) {
      const auto a = edges[size_t(k)];
      const auto b = edges[size_t(k + 1)];
      if (b - a < 0.6) continue;
      plot.box(0x3f6235, s * 46.4, 0.48, (a + b) / 2, 0.8, 0.95, b - a, stone, {});
      solid(s * 46.4, (a + b) / 2, 0.8, b - a);
    }
    // The house: two floors under a hipped roof, a chimney and a porch.
    plot.box(h.colour, u, height / 2, v, depth, height, width, stone);
    solid(u, v, depth, width);
    plot.box(0xf1ece2, u, height + 0.05, v, depth + 0.6, 0.22, width + 0.6);
    plot.box(h.big ? 0x4e5257 : 0x5b4a3e, u, height + 0.15, v, depth + 1.1, h.big ? 4 : 3.4, width + 1.1, stone, roof);
    plot.box(0x7e4a36, u - s * depth * 0.2, height + 2.1, v + width * 0.32, 1.1, 3.4, 1.1);
    plot.box(0x3f3a36, u - s * depth * 0.2, height + 3.85, v + width * 0.32, 1.3, 0.16, 1.3);
    // Windows on both floors, with white frames and warm light behind them.
    const double faceX = front + s * 0.04;
    for (double y : Each{1.5, height * 0.5 + 1.6})
      for (double o : h.big ? std::vector<double>{-0.36, -0.14, 0.14, 0.36} : std::vector<double>{-0.3, 0.3}) {
        const double at = v + o * width;
        if (y < 2 && std::abs(at - door) < 1.6) continue;
        plot.box(0xf3f0e8, faceX, y, at, 0.08, 1.55, 1.75);
        plot.box(0x5d4f3c, faceX + s * 0.03, y, at, 0.06, 1.3, 1.5, bulb);
        plot.box(0xf3f0e8, faceX + s * 0.07, y, at, 0.04, 0.07, 1.5);
        plot.box(0xf3f0e8, faceX + s * 0.07, y, at, 0.04, 1.3, 0.07);
        plot.box(0xe8e3d8, faceX + s * 0.18, y - 0.82, at, 0.3, 0.1, 1.9);
      }
    // Side windows, so the gables are not blank.
    for (double t : Each{-1, 1})
      for (double y : Each{1.5, height * 0.5 + 1.6}) {
        plot.box(0xf3f0e8, u, y, v + t * (width / 2 + 0.04), 1.75, 1.45, 0.08);
        plot.box(0x5d4f3c, u, y, v + t * (width / 2 + 0.07), 1.5, 1.2, 0.06, bulb);
      }
    // Front door, a step, a canopy and the light beside it.
    plot.box(util::one({0x1f3b5a, 0x7a1f26, 0x234a35, 0x2b2b2e}, std::floor(hash(h.v, h.z) * 4)), front + s * 0.07, 1.1, door, 0.12, 2.2, 1.12);
    plot.box(0xd9a441, front + s * 0.16, 1.05, door + (s > 0 ? 0.36 : -0.36), 0.06, 0.06, 0.06);
    plot.box(0xd6d0c4, front + s * 0.5, 0.1, door, 1, 0.2, 2);
    plot.box(0x3a4249, front + s * 0.75, 2.55, door, 1.5, 0.14, 2.4);
    plot.box(0xffe2a8, front + s * 0.12, 2.0, door + 1.0, 0.1, 0.25, 0.14, bulb);
    if (h.big) {
      // A portico on two columns, and gate piers at the drive.
      for (double t : Each{-1, 1}) plot.box(0xf2eee6, front + s * 1.35, 1.45, door + t * 1.15, 0.36, 2.9, 0.36, stone, round);
      plot.box(0xf2eee6, front + s * 1.35, 3.0, door, 1.4, 0.3, 3.0);
      for (double t : Each{-1, 1}) {
        plot.box(0xd8d0c0, s * 46.4, 0.8, drive + t * (garage / 2 + 0.4), 0.8, 1.6, 0.8);
        plot.box(0xe9e2d4, s * 46.4, 1.65, drive + t * (garage / 2 + 0.4), 0.95, 0.12, 0.95);
      }
    }
    // The garage beside it, with a pale up-and-over door.
    const double gy = h.big ? 1.9 : 1.6, gd = h.big ? 9 : 7, gu = u + s * (depth / 2 - 0.6 - gd / 2);
    plot.box(h.colour, gu, gy, drive, gd, gy * 2, garage);
    solid(gu, drive, gd, garage);
    plot.box(h.big ? 0x4e5257 : 0x5b4a3e, gu, gy * 2 + 0.12, drive, gd + 0.4, 0.25, garage + 0.4);
    plot.box(0xe7e4dc, gu + s * (gd / 2 + 0.02), gy * 0.85, drive, 0.08, gy * 1.65, garage - 1.1);
    for (double k = 1; k < 4; k++) plot.box(0xcfcac0, gu + s * (gd / 2 + 0.07), k * gy * 0.42, drive, 0.04, 0.05, garage - 1.1);
    // Something growing out front, and a tree out back.
    plot.bush(s * 38.5, v + (door > v ? -1 : 1) * width * 0.3, 1.6 + hash(v, z) * 0.8);
    plot.bush(s * 39.5, door + (door > v ? 2.2 : -2.2), 1.2);
    plot.tree(s * 13, v + width * 0.2);
    if (h.big) plot.tree(s * 6, v - width * 0.3);
    // Fences between the back gardens.
    const double end = h.big ? 26.5 : 16.25;
    plot.box(0x7a5c3f, s * 11.5, 0.85, v + end, 23, 1.7, 0.1);
    // A for-sale board on the lawn.
    if (h.forSale) {
      plot.box(0xf4f1ea, s * 44.8, 1.1, v + (door > v ? -1 : 1) * width * 0.38, 0.12, 2.2, 0.12);
      auto sign = T::Mesh(T::PlaneGeometry(1.25, 0.78), face);
      sign->position.set(x + s * 44.88, 1.85, z + v + (door > v ? -1 : 1) * width * 0.38);
      sign->rotation.y = (s * PI) / 2;
      sign->detail = true;
      scene.add(sign);
    }
  }
  return util::map(here, [&](const auto& h) { return h.door; });
}
const Door* homeDoor(const std::vector<Door>& doors, P from, const std::string& home) {
  const std::string id = home.empty() ? STARTER : home;
  if (region == Region::uk)
    for (auto& d : doors)
      if (!d.house.empty() && d.house == id) return &d;
  const Door* best = nullptr;
  for (auto& d : doors)
    if (d.style == HOME && d.house.empty() && (!best || distance({d.x, d.z}, from) < distance({best->x, best->z}, from))) best = &d;
  return best;
}
