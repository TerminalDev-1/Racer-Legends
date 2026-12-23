// Port of sites.js.
#include "sites.hpp"

#include "career.hpp"
#include "network.hpp"
#include "world.hpp"

// Dedicated 120 m blocks. Local +Z faces the approach from the south.
std::string siteAt(double x, double z) {
  struct Site {
    Region region;
    double x, z;
    const char* name;
  };
  const Site sites[] = {
      {Region::uk, 900, 60, "terminal"},
      {Region::uk, 780, 60, "lodge"},
      {Region::uk, 300, 420, "station"},
      {Region::uk, 660, 780, "museum"},
      {Region::uk, 4620 + SHIFT, 60, "market"},
      {Region::uk, 2580 + SHIFT, -1020, "court"},
      {Region::uk, 2820 + SHIFT, -1980, "stadium"},
      {Region::uk, 420, 180, "campus"},
      {Region::uk, 2580 + SHIFT, -1860, "green"},
      {Region::uk, 1020, -540, "wheel"},
      {Region::pk, 300, -300, "minar"},
      {Region::pk, 540, -660, "mosque"},
      {Region::in, 180, -300, "hotel"},
      {Region::in, 420, -540, "clock"},
  };
  if (venueAt(x, z)) return "civic";
  for (auto& s : sites)
    if (s.region == region && s.x == x && s.z == z) return s.name;
  return "";
}
static auto sphere = T::SphereGeometry(0.5, 28, 18);
static auto spire = T::ConeGeometry(0.5, 1, 8);
static auto onion = T::LatheGeometry({{0, 0}, {0.38, 0}, {0.5, 0.29}, {0.47, 0.54}, {0.35, 0.72}, {0.13, 0.9}, {0, 1}}, 32);
static auto taper = T::CylinderGeometry(0.24, 0.5, 1, 24);
static auto recess = [] {
  T::Shape arch;
  arch.moveTo(-0.5, 0);
  arch.lineTo(-0.5, 0.55);
  arch.bezierCurveTo(-0.5, 0.78, -0.15, 0.84, 0, 1);
  arch.bezierCurveTo(0.15, 0.84, 0.5, 0.78, 0.5, 0.55);
  arch.lineTo(0.5, 0);
  arch.closePath();
  return T::ExtrudeGeometry(arch, {.depth = 1, .bevelEnabled = false});
}();
// static auto recess = T::ExtrudeGeometry(arch, {.depth = 1, .bevelEnabled = false});

void buildSite(const std::string& site, const Plot& g, const T::Geometry& round, const Solid4& solid) {
  const double cream = 0xf4ddad, white = 0xf4f1df, red = 0xa14532, glass = 0x213746, gold = 0xefad40, slate = 0x344452;
  const auto cylinder = [&](double c, double x, double y, double z, double d, double h) { return g.box(c, x, y, z, d, h, d, {}, round); };
  auto dome = [&](double x, double y, double z, double d, double c) {
    cylinder(cream, x, y + d * 0.1, z, d * 0.81, d * 0.2);
    g.box(c, x, y + 0.19 * d, z, d, d * 0.86, d, {}, onion);
    cylinder(gold, x, y + d * 1.07, z, 0.27, d * 0.31);
    g.box(gold, x, y + d * 1.2, z, 0.78, 0.78, 0.78, {}, sphere);
  };
  auto opening = [&](double x, double y, double z, double w, double h, double trim = 0xf4ddad) {
    g.box(trim, x, y, z, w, h, 0.27, {}, recess);
    g.box(glass, x, y, z + 0.22, w * 0.81, h * 0.88, 0.17, {}, recess);
  };
  auto garden = [&]() {
    for (double s : Each{-1, 1})
      for (double t : Each{-1, 1}) {
        g.box(0x68874c, 21 * s, 0.14, 22 * t, 33, 0.06, 34);
        g.box(0x3e6232, 21 * s, 0.58, 39 * t, 33, 0.93, 1.25);
        for (double k = 0; k < 4; k++) g.box(0x456a36, s * (9 + 8 * k), 1.55, 39 * t, 2.8, 3.5, 2.8, {}, sphere);
      }
  };
  auto dial = [&](double y, double z, double r) {
    g.box(cream, 0, y, z, 2 * r, 2 * r, 0.35, {}, sphere);
    for (double j = 0; j < 12; j++) {
      const double a = (j * PI) / 6;
      g.box(slate, 0.82 * r * std::sin(a), y + 0.82 * r * std::cos(a), z + 0.17, 0.24, 0.28, 0.13);
    }
    g.box(slate, 0, y + 0.27 * r, z + 0.2, 0.15, 0.62 * r, 0.12);
    g.box(slate, -0.22 * r, y, z + 0.22, 0.49 * r, 0.16, 0.12);
  };
  if (site == "terminal") {
    // Passenger entrance on the west. The east side is the aircraft stand.
    g.box(0x69757d, 0, 0.037, 0, 101, 0.07, 101);
    g.box(0xc5c6bf, -48, 0.055, 0, 6, 0.06, 99);
    for (double side : Each{-1, 1}) {
      for (double k = -42; k <= 45; k += 3) g.box(0x596972, k, 1.1, side * 48, 0.12, 2.2, 0.12);
      for (double y : Each{0.6, 1.4, 2.1}) g.box(0x83969d, 1, y, side * 48, 88, 0.09, 0.09);
      g.box(white, 10, 0.09, side * 27, 59, 0.02, 0.23);
      g.box(0xfab536, 9 + side * 3, 0.09, 0, 0.22, 0.03, 51);
      for (double j = 0; j < 12; j++) g.box(white, 42, 0.09, side * (2 + j * 4), 0.18, 0.02, 2);
      for (double j = 0; j < 6; j++) g.box(0xffad3b, -46 + j * 0.51, 0.1, side * 13, 0.23, 0.02, 2);
      g.box(slate, -28, 2.52, side * 20, 32, 5, 1);
      for (double k = 0; k < 8; k++) g.box(0x326079, -42 + k * 4, 2.7, side * 20.55, 3.6, 3.5, 0.24);
      // Baggage carts.
      for (double j = 0; j < 3; j++) {
        const double x = 2 + j * 3, z = side * 33;
        g.box(0xe8e6dd, x, 0.82, z, 2.7, 1.12, 1.36);
        g.box(0xef932b, x, 0.8, z, 2.71, 0.32, 1.4);
        for (double d : Each{-1, 1}) g.box(slate, x + d, 0.26, z, 0.42, 0.46, 1.45);
      }
    }
    cylinder(white, -26, 14, 33, 5, 28);
    cylinder(slate, -26, 26, 33, 8, 1.4);
    cylinder(0x38637b, -26, 29, 33, 11, 4.6);
    for (double j = 0; j < 12; j++) {
      const double a = (j * PI) / 6;
      cylinder(white, -26 + 5.48 * std::sin(a), 29, 33 + 5.48 * std::cos(a), 0.26, 4.6);
    }
    cylinder(slate, -26, 31.6, 33, 12, 0.84);
    cylinder(white, -26, 32.2, 33, 10, 0.58);
    cylinder(slate, -26, 35, 33, 0.18, 7);
    cylinder(0xff3529, -26, 38.6, 33, 0.5, 0.6);
  } else if (site == "wheel") {
    // The forecourt of the Kingston Eye. The wheel itself turns in eye.js.
    g.box(0xd8d3c8, 0, 0.1, 0, 101, 0.06, 101);
    g.box(0xbfb7a8, -20, 0.12, 0, 44, 0.05, 30);
    for (double s : Each{-1, 1}) {
      g.box(0x4f7a3a, 30, 0.13, s * 34, 36, 0.05, 28);
      for (double k = 0; k < 5; k++) g.box(0x3e6232, 14 + k * 8, 1.4, s * 46, 3, 2.8, 3, {}, sphere);
    }
    g.box(slate, -36, 0.4, 30, 8, 0.8, 8);
    cylinder(white, -36, 1.4, 30, 5, 1.2);
    cylinder(0x8fc0d4, -36, 2.1, 30, 4.4, 0.25);
    if (solid) {
      for (double s : Each{-1, 1}) solid(9, s * 17, 3.4, 3.4);
      solid(-36, -22, 10, 18);
      solid(-36, 30, 8, 8);
    }
  } else if (site == "lodge") {
    solid(0, 0, 66, 38);
    g.box(0x214255, 0, 16, 0, 65, 32, 37);
    for (double i = 0; i <= 9; i++) g.box(white, 0, 3.5 * i + 0.4, 0, 66, 0.52, 38);
    for (double s : Each{-1, 1}) {
      for (double j = -31; j < 32; j += 3) g.box(0xaf8460, j, 17, s * 18.6, 0.28, 29, 0.42);
      for (double j = -17; j < 18; j += 3) g.box(cream, s * 32.7, 17, j, 0.36, 29, 0.32);
      g.box(slate, s * 36, 4.3, 0, 9, 0.48, 23);
      for (double z : Each{-9, 9}) cylinder(gold, s * 39, 2.1, z, 0.34, 4.2);
    }
  } else if (site == "station") {
    solid(0, 23, 70, 20);
    g.box(red, 0, 6, 23, 70, 12, 20);
    for (double x = -30; x <= 30; x += 6) opening(x, 0.2, 33, 5, 8);
    g.box(slate, 0, 12, 23, 73, 1, 22);
    g.box(cream, 0, 13, 29, 10, 9, 10);
    dial(13, 34.15, 3.5);
    for (double x : Each{-24, 0, 24}) {
      solid(x, -12, 18, 44);
      g.box(slate, x, 3, -12, 18, 6, 44);
      g.box(0x688599, x, 6, -12, 18, 10, 44, {}, sphere);
      for (double z = -32; z < 11; z += 4) g.box(white, x, 1, z, 17, 0.27, 0.36);
    }
  } else if (site == "museum") {
    solid(0, -17, 76, 44);
    g.box(slate, 0, 7, -17, 76, 14, 44);
    g.box(0x879caa, 0, 14, -17, 76, 14, 44, {}, sphere);
    for (double j = -34; j <= 34; j += 4) g.box(0x578199, j, 7, 5.2, 3.76, 11, 0.35);
    g.box(gold, 0, 13, 5.4, 76, 0.56, 0.6);
    solid(0, 26, 12, 8);
    g.box(0x66747c, 0, 1, 26, 12, 2, 8);
  } else if (site == "market") {
    for (double x : Each{-26, 0, 26})
      for (double z : Each{-27, -9, 9, 27}) {
        solid(x, z, 17, 9);
        g.box(0x886349, x, 1, z, 17, 2, 9);
        for (double d : Each{-8, 8}) g.box(slate, x + d, 2, z, 0.2, 4, 0.2);
        for (double k = -4; k <= 4; k++) g.box(util::mod(k, 2) ? white : x ? red : 0x267462, x + 2 * k, 4, z, 2, 0.55, 11);
      }
  } else if (site == "minar") {
    garden();
    solid(0, 0, 22, 22);
    for (double j = 0; j < 6; j++) cylinder(util::mod(j, 2) ? white : 0xbcb6a4, 0, 0.32 + j * 0.42, 0, 36 - j * 3, 0.44);
    g.box(white, 0, 29, 0, 10, 54, 10, {}, taper);
    for (double j = 0; j < 12; j++) {
      const double a = (j * PI) / 6;
      // Petal-shaped ribs flare out at the foot of the tower.
      for (double k = 0; k < 12; k++) {
        const double r = 4.6 + 6.1 * std::pow(1 - k / 12, 2);
        g.box(util::mod(j, 2) ? 0xdacbb6 : white, r * std::sin(a), 3.5 + k * 1.68, r * std::cos(a), 1.2, 2.05, 1.55, {}, {}, a);
      }
      g.box(0xc1bbaa, 3.4 * std::sin(a), 35, 3.4 * std::cos(a), 0.55, 29, 0.64, {}, {}, a);
    }
    for (const auto& [y, d] :
         std::vector{std::array<double, 2>{21, 12}, std::array<double, 2>{48, 9}, std::array<double, 2>{53, 8}, std::array<double, 2>{56, 7}, std::array<double, 2>{60, 5}}) {
      cylinder(slate, 0, y, 0, d, 0.55);
      cylinder(white, 0, y + 0.48, 0, d + 0.46, 0.55);
    }
    cylinder(glass, 0, 58, 0, 4, 4);
    dome(0, 60, 0, 4, white);
    cylinder(slate, 0, 67, 0, 0.36, 8);
  } else if (site == "mosque") {
    solid(0, -15, 78, 27);
    solid(0, -3, 16, 6);
    g.box(red, 0, 8, -15, 72, 16, 23);
    for (double y : Each{1, 14, 16}) g.box(cream, 0, y, -15, 73, 0.55, 24);
    for (double i = -5; i <= 5; i++) opening(i * 6, 1, -3.54, 5.2, 11);
    for (double i = -1; i <= 1; i++) dome(i * 21, 16, -15, i ? 14 : 19, white);
    g.box(red, 0, 11, -3, 16, 22, 6);
    opening(0, 0.4, 0.02, 14, 20);
    for (double j = -7; j <= 7; j++) g.box(cream, j, 22.6, -3, 0.43, 1.35, 6);
    for (double x : Each{-37, 37})
      for (double z : Each{-28, 31}) {
        solid(x, z, 5.6, 5.6);
        cylinder(red, x, 18, z, 5.3, 36);
        for (double y : Each{1, 10, 19, 28, 35}) {
          cylinder(cream, x, y, z, 6.3, 0.61);
          cylinder(red, x, y + 0.48, z, 6, 0.24);
        }
        for (double a : Each{-1, 1})
          for (double b : Each{-1, 1}) cylinder(cream, x + a * 1.65, 37, z + b * 1.65, 0.48, 4);
        dome(x, 39, z, 5, white);
      }
    g.box(cream, 0, 0.17, 21, 23, 0.22, 14);
    g.box(0x478b99, 0, 0.3, 21, 21, 0.05, 12);
  } else if (site == "hotel") {
    solid(0, 0, 76, 32);
    g.box(0xb45c46, 0, 13, 0, 74, 26, 29);
    for (double s : Each{-1, 1}) {
      for (double i = -11; i <= 11; i++) {
        for (double j = 0; j < 6; j++) {
          const double x = i * 3.1, y = 1 + 4 * j;
          g.box(cream, x, y + 1.55, s * 14.62, 2.27, 3.35, 0.36);
          g.box(glass, x, y + 1.51, s * 14.84, 1.77, 2.75, 0.21);
          g.box(white, x, y + 1.45, s * 14.98, 0.11, 2.8, 0.1);
        }
      }
      for (double y : Each{4.5, 12.5, 20.5, 25.9}) g.box(cream, 0, y, s * 14.9, 75, 0.7, 1.3);
    }
    for (double x : Each{-32, -15, 0, 15, 32}) {
      const double w = x == 0 ? 14 : 7;
      g.box(cream, x, 14, 0, w, 28, 32);
      for (double j = 0; j < 6; j++) opening(x, j * 4 + 0.5, 16, w * 0.78, 3.95, 0xc08463);
      for (double j = -1; j <= 1; j++) opening(x + j * w * 0.29, 24, 16, w * 0.26, 3.8);
      g.box(red, x, 28, 0, w + 1, 0.64, 33);
      dome(x, 28, 0, x == 0 ? 16 : 7, 0xac3026);
    }
  } else if (site == "clock") {
    garden();
    solid(0, 0, 14, 14);
    g.box(0xb48656, 0, 25, 0, 11, 50, 11);
    for (double side : Each{-1, 1})
      for (double back : Each{-1, 1}) {
        const double x = side * 5.4, z = back * 5.4;
        cylinder(cream, x, 26, z, 1.45, 52);
        g.box(slate, x, 55, z, 2.4, 8, 2.4, {}, spire);
      }
    for (double y : Each{2, 14, 27, 38, 49, 51}) g.box(cream, 0, y, 0, 13, 0.7, 13);
    for (double y : Each{3, 15, 28})
      for (double x : Each{-2.2, 2.2}) opening(x, y, 5.51, 3.7, 9);
    dial(44, 5.62, 4.2);
    cylinder(cream, 0, 55, 0, 9, 8);
    g.box(0x3f6768, 0, 68, 0, 11, 19, 11, {}, spire);
    cylinder(gold, 0, 78, 0, 0.3, 4);
  } else if (site == "stadium") {
    solid(0, -32, 84, 19);
    solid(0, 32, 84, 19);
    for (double s : Each{-1, 1}) solid(34 * s, 0, 16, 48);
    g.box(0x318143, 0, 0.17, 0, 58, 0.2, 55);
    for (double j = -3; j <= 3; j++) g.box(0x398b4a, 0, 0.28, j * 6, 46, 0.02, 3);
    for (double z : Each{-19, -10, 0, 10, 19}) g.box(white, 0, 0.3, z, 42, 0.02, 0.18);
    for (double x : Each{-21, 21}) g.box(white, x, 0.3, 0, 0.18, 0.02, 38);
    for (double s : Each{-1, 1}) {
      for (double j = 0; j < 7; j++) {
        g.box(util::mod(j, 2) ? 0x1e5747 : 0x328569, 0, 1.4 + j * 1.65, s * (24 + 2 * j), 76, 2.75, 2.4);
        g.box(0x2b6251, s * (27 + j * 1.7), 1.4 + j * 1.65, 0, 2, 2.75, 49);
      }
      g.box(glass, 0, 7, s * 39, 79, 14, 3);
      g.box(glass, s * 40, 7, 0, 3, 14, 80);
      for (double j = -38; j <= 38; j += 4) {
        g.box(white, j, 8, s * 41, 0.6, 16, 0.9);
        g.box(white, s * 42, 8, j, 0.9, 16, 0.6);
        g.box(slate, j, 16, s * 33, 0.36, 0.6, 23);
      }
      g.box(white, 0, 15, s * 33, 86, 1.2, 21);
      g.box(white, s * 35, 15, 0, 16, 1.2, 48);
      for (double x : Each{-38, 38}) {
        cylinder(slate, x, 14, s * 39, 0.66, 28);
        g.box(white, x, 28, s * 39, 6, 2, 1);
      }
      for (double x : Each{-2.6, 2.6}) cylinder(white, x, 5, s * 19, 0.21, 10);
      g.box(white, 0, 3, s * 19, 5.3, 0.21, 0.21);
    }
  } else if (site == "green") {
    garden();
    solid(0, 0, 13, 13);
    for (double j = 0; j < 8; j++) {
      const double a = (j * PI) / 4;
      cylinder(white, 6 * std::sin(a), 3, 6 * std::cos(a), 0.35, 6);
    }
    cylinder(cream, 0, 0.6, 0, 14, 1);
    g.box(0x30554c, 0, 8, 0, 16, 5, 16, {}, spire);
    cylinder(gold, 0, 11, 0, 0.24, 3);
  } else if (site == "campus") {
    for (double x : Each{-23, 16}) {
      const double h = x < 0 ? 15 : 24;
      solid(x, 0, 35, 54);
      g.box(glass, x, h / 2, 0, 32, h, 51);
      for (double j = 0; j <= h; j += 3) g.box(cream, x, j, 0, 35, 0.47, 54);
      for (double j = -16; j <= 16; j += 4) g.box(cream, x + j, h / 2, 0, 0.57, h, 54);
    }
    g.box(0x559293, -4, 10, 0, 11, 4, 8);
  } else {
    garden();
    solid(0, 0, 80, 28);
    for (double x : Each{-37, -7, 7, 37}) solid(x, 13, 5, 5);
    g.box(0x9f4936, 0, 7, 0, 80, 14, 25);
    g.box(slate, 0, 14, 0, 80, 1, 26);
    for (double j = -9; j <= 9; j++) {
      const double x = j * 4;
      for (double y : Each{2, 7.5}) {
        g.box(cream, x, y + 2, 12.6, 2.8, 4.4, 0.36);
        g.box(glass, x, y + 2, 12.81, 2.4, 4, 0.14);
        g.box(cream, x, y + 2, 12.94, 0.15, 4, 0.16);
        g.box(cream, x, y + 2, 12.94, 2.4, 0.18, 0.16);
      }
      g.box(red, x, 15, 12, 0.95, 2.5, 1);
      if (util::mod(j, 2) == 0)
        for (double d : Each{-1, 1}) {
          cylinder(red, x + d * 0.68, 17, -3, 1, 6);
          cylinder(cream, x + d * 0.68, 20, -3, 1.28, 0.37);
        }
    }
    g.box(red, 0, 10, 11, 14, 20, 8);
    opening(0, 0.3, 15, 8, 10);
    dial(15, 15.2, 3.2);
    for (double x : Each{-37, -7, 7, 37}) {
      cylinder(red, x, 11, 13, 4.8, 22);
      for (double y : Each{1, 7, 14, 20, 22}) cylinder(cream, x, y, 13, 5.2, 0.4);
      g.box(slate, x, 25, 13, 5.4, 6, 5.4, {}, spire);
      cylinder(gold, x, 28, 13, 0.19, 2.5);
    }
  }
}
