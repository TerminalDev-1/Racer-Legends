// Port of quarter.js.

#include "quarter.hpp"
#include "bodywork.hpp"
#include "eye.hpp"
#include "models.hpp"
#include "river.hpp"
#include "world.hpp"
#include <functional>

// Everything that stands in the South Quarter: the docks, the scrapyard, the
// bus station, the funfair and the rest. districts.js says where.
static const double GATE = 7;
static T::Geometry slab(double w, double h, double l, double x, double y, double z) { return T::BoxGeometry(w, h, l).translate(x, y, z); }

// A shipping container, 12.2 m long, with ribs down its sides and a door end.
static T::Geometry makeContainer() {
  const double L = 12.2, H = 2.59, W = 2.44;
  std::vector<T::Geometry> parts = {slab(L - 0.1, H - 0.1, W - 0.12, 0, H / 2, 0)};
  for (double i = 0; i < 40; i++) parts.push_back(slab(0.15, H - 0.34, W - 0.02, -L / 2 + 0.35 + (i * (L - 0.7)) / 39, H / 2, 0));
  for (double s : Each{-1, 1}) {
    for (double t : Each{-1, 1}) {
      parts.push_back(slab(0.16, H, 0.16, (s * (L - 0.16)) / 2, H / 2, (t * (W - 0.16)) / 2)),
          parts.push_back(slab(L, 0.16, 0.12, 0, H / 2 + t * (H / 2 - 0.08), s * (W / 2 - 0.06)));
      parts.push_back(slab(0.07, H - 0.3, 0.05, L / 2 + 0.03, H / 2, s * (0.28 + 0.5 * (t > 0))));
    }
    parts.push_back(slab(0.14, 0.16, W, (s * (L - 0.14)) / 2, 0.08, 0)), parts.push_back(slab(0.14, 0.16, W, (s * (L - 0.14)) / 2, H - 0.08, 0));
  }
  return T::mergeGeometries(parts);
}
static const std::vector<int> paints{0xa83a26, 0x1f5a86, 0x2f7050, 0xc9762a, 0x5c6870, 0xb9b2a2, 0x7a2f3c, 0x23404f};

// A car that has been through the crusher.
static T::Geometry makeCube() {
  auto g = T::BoxGeometry(1, 1, 1, 9, 5, 7);

  const auto n = [&](double a, double b, double c) { return std::sin(a * 17 + b * 31 + c * 23) * 0.5 + std::sin(a * 41 - b * 13 + c * 37) * 0.5; };
  for (int i = 0; i < g.count(); i++) {
    const auto [x, y, z] = g.at(i);
    g.setAt(i, x * (1 + 0.07 * n(y, z, 1)), y * (1 + 0.05 * n(z, x, 2)), z * (1 + 0.07 * n(x, y, 3)));
  }
  g.computeVertexNormals();
  return g;
}

struct Street {
  const CarSpec* spec;
  T::Geometry body, glass;
};
struct Moving {
  P at;
  std::function<void(double)> tick;
};

// `solid(x, z, w, l)` takes a footprint that nobody can walk through.
SouthQuarter southQuarter(T::Scene& scene, const Grouper& group, const T::Geometry& round, const T::Ref<double>& phase, const Solid4& solid) {
  const T::Mat stone = stock.stone, walls = stock.walls, bulb = stock.bulb;
  const auto unit = stock.cube, ball = T::SphereGeometry(0.5, 14, 10), tyre = T::TorusGeometry(0.29, 0.115, 8, 18).rotateX(PI / 2), soft = T::RoundedBoxGeometry(1, 1, 1, 3, 0.07);
  const auto container = makeContainer(), cube = makeCube();
  std::map<std::string, Street> shapes;
  for (auto& [kind, spec] : streetShapes) {
    const Greenhouse cabin = greenhouse(spec);
    shapes[kind] = {&spec, merge({lower(spec), cabin.panels}), merge({cabin.glass})};
  }
  const auto wheelGeo = T::CylinderGeometry(0.33, 0.33, 0.22, 18).rotateZ(PI / 2), capGeo = T::CylinderGeometry(0.2, 0.2, 0.235, 14).rotateZ(PI / 2);
  SouthQuarter out;
  auto steel = T::MeshStandardMaterial({.color = 0xffffff, .metalness = 0.25, .roughness = 0.55});
  auto paint = T::MeshPhysicalMaterial({.color = 0xffffff, .metalness = 0.3, .roughness = 0.38, .clearcoat = 0.8, .clearcoatRoughness = 0.12, .side = T::DoubleSide});
  auto rust = T::MeshStandardMaterial({.color = 0xffffff, .metalness = 0.3, .roughness = 0.85, .side = T::DoubleSide});
  auto glass = T::MeshStandardMaterial({.color = 0x10181e, .metalness = 0.2, .roughness = 0.08, .side = T::DoubleSide});
  auto cloth = T::MeshStandardMaterial({.color = 0xffffff, .roughness = 0.92, .side = T::DoubleSide});
  const auto mesh = [&] {
    // Chain-link, drawn once and repeated for every panel of fence.

    Canvas g(int(256), int(256));
    g.strokeStyle = "#fff";
    g.lineWidth = 3.4;
    for (double i = -256; i < 512; i += 32) {
      g.beginPath();
      g.moveTo(i, 0);
      g.lineTo(i + 256, 256);
      g.moveTo(i + 256, 0);
      g.lineTo(i, 256);
      g.stroke();
    }
    auto map = T::CanvasTexture(g);
    map->anisotropy = 8;
    return T::MeshStandardMaterial({.color = 0x9aa4a8, .map = map, .metalness = 0.5, .roughness = 0.5, .side = T::DoubleSide, .transparent = true, .depthWrite = false});
  }();
  auto panel = T::PlaneGeometry(4, 2.1);
  auto moving = std::make_shared<std::vector<Moving>>();

  // ---- Shared pieces -------------------------------------------------------
  // The pavement around a yard with its gates cut out, the ground inside and a
  // fence or wall that stops where the gates are.
  auto enclose = [&](const Yard& y, const Plot& g, int ground, bool fence = true, int wall = 0) {
    const auto cuts = [&](char side) {
      std::vector<double> list;
      for (auto& gate : y.gates)
        if (gate.side == side) list.push_back(gate.at);
      std::sort(list.begin(), list.end());
      return list;
    };
    g.box(ground, 0, -0.045, 0, 2 * HALF + 2, 0.15, 2 * HALF + 2);
    for (char side : {'e', 'w', 'n', 's'}) {
      const double out = side == 'e' || side == 's' ? 1 : -1;
      const bool across = side == 'e' || side == 'w';
      std::vector<std::array<double, 2>> spans;
      double from = -51;
      for (double at : cuts(side)) {
        spans.push_back({from, at - GATE});
        from = at + GATE;
      }
      spans.push_back({from, 51});
      const auto put = [&](double color, double off, double h, double w, double a, double b, double up = 0) {
        if (b - a < 0.1) return;
        const double mid = (a + b) / 2;
        if (across)
          g.box(color, out * off, up + h / 2, mid, w, h, b - a);
        else
          g.box(color, mid, up + h / 2, out * off, b - a, h, w);
      };
      const auto post = [&](double color, double v, double h, double w, double up = UNSET) {
        const double mid = std::isnan(up) ? h / 2 : up;
        across ? g.box(color, out * (HALF + 0.8), mid, v, w, h, w) : g.box(color, v, mid, out * (HALF + 0.8), w, h, w);
      };
      for (const auto& span : spans) {
        const double a = span[0], b = span[1];
        put(0x958d83, 49, 0.11, 4, a, b);
        put(0xded6c7, 50.8, 0.14, 0.35, a, b);
        const double lo = util::most(a, -HALF - 0.8), hi = util::least(b, HALF + 0.8);
        if (wall) {
          put(wall, HALF + 0.8, 1.05, 0.45, lo, hi);
          put(0xd6d0c2, HALF + 0.8, 0.1, 0.6, lo, hi, 1.05);
        }
        if (!fence) continue;
        const double n = util::most(1, util::round((hi - lo) / 4)), step = (hi - lo) / n;
        for (double i = 0; i <= n; i++) {
          const double v = lo + i * step;
          post(0x7d878b, v, 2.3, 0.09);
          if (i == n) continue;
          if (across)
            g.box(0xffffff, out * (HALF + 0.8), 1.15, v + step / 2, step / 4, 1, 1, mesh, panel, PI / 2);
          else
            g.box(0xffffff, v + step / 2, 1.15, out * (HALF + 0.8), step / 4, 1, 1, mesh, panel);
        }
        put(0x7d878b, HALF + 0.8, 0.07, 0.07, lo, hi, 2.2);
      }
      // Striped posts either side of a gate, and a painted threshold.
      for (double at : cuts(side)) {
        for (double s : Each{-1, 1}) {
          post(0xf2b92c, at + s * (GATE + 0.35), 2.7, 0.5);
          for (double h : Each{0.7, 1.5, 2.3}) post(0x1b1e20, at + s * (GATE + 0.35), 0.3, 0.52, h);
        }
        if (across)
          g.box(0x6d6c69, out * 50, -0.03, at, 6.4, 0.12, 2 * GATE);
        else
          g.box(0x6d6c69, at, -0.03, out * 50, 2 * GATE, 0.12, 6.4);
      }
    }
    for (const auto& [u, v, w, l, h] : y.solid) solid(y.x + u, y.z + v, w, l);
  };
  const auto line = [&](const Plot& g, double u, double v, double w, double l, double color = 0xe9e6da) { return g.box(color, u, 0.032, v, w, 0.012, l); };
  // Street cars standing still, whole or without their wheels.
  auto car = [&](const Plot& g, const std::string& kind, double u, double v, double yaw, double color, double y = 0, bool wheels = true, T::Mat finish = {}) {
    if (!finish) finish = paint;
    const auto& [form, body, panes] = shapes.at(kind);
    const CarSpec& spec = *form;
    g.box(color, u, y, v, 1, 1, 1, finish, body, yaw);
    if (finish == paint) g.box(0xffffff, u, y, v, 1, 1, 1, glass, panes, yaw);
    if (!wheels) return;
    const double c = std::cos(yaw), s = std::sin(yaw);
    for (double a : spec.arches)
      for (double side : Each{-1, 1}) {
        const double x = side * (spec.w - 0.13), px = u + c * x + s * a, pz = v - s * x + c * a;
        g.box(0x111315, px, y + 0.33, pz, 1, 1, 1, steel, wheelGeo, yaw);
        g.box(0xaab0b5, px, y + 0.33, pz, 1, 1, 1, steel, capGeo, yaw);
      }
  };
  const auto yard = [&](const std::string& kind) {
    const Yard& y = *util::find(yards, [&](const auto& q) { return q.kind == kind; });
    return std::pair<const Yard&, Plot>{y, group(y.x, y.z, "", y.gates)};
  };

  // ---- The docks -----------------------------------------------------------
  auto docks = [&](const std::string& kind) {
    const auto [y, g] = yard(kind);
    enclose(y, g, 0x7d7b75);
    double n = kind == "docks" ? 0 : 5;
    for (const auto& [u, v, w, l, high] : y.solid) {
      if (!high) continue;
      const bool along = w >= l;
      const double slots = util::most(1, util::round((along ? w : l) / 12.7));
      for (double k = 0; k < slots; k++)
        for (double row : Each{-1, 1})
          for (double h = 0; h < util::most(1, high - (util::mod(k + row + n, 3) == 0 ? 1 : 0)); h++) {
            const double off = (k - (slots - 1) / 2) * 12.6;
            n = util::mod(n * 7 + 3, 61);
            const int color = paints[size_t(util::mod(n, double(paints.size())))];
            g.box(color, u + (along ? off : row * 1.26), 0.03 + h * 2.6, v + (along ? row * 1.26 : off), 1, 1, 1, steel, container, along ? 0 : PI / 2);
          }
    }
    // Bays painted on the ground and tall masts of light.
    for (double i = -2; i <= 2; i++) line(g, 6 + i * 7, 8, 0.16, 26, 0xf2c94a);
    for (const auto& [u, v] : std::vector{std::array<double, 2>{-38.5, 45}, std::array<double, 2>{44.6, 19}}) {
      g.box(0x7f898d, u, 10, v, 0.42, 20, 0.42, stone, round);
      g.box(0x59636a, u, 20, v, 3.4, 0.3, 0.9);
      for (double d : Each{-1.2, 0, 1.2}) g.box(0xfff1cf, u + d, 19.8, v, 0.8, 0.16, 0.7, bulb);
    }
    if (kind == "docks2") {
      // The bonded warehouse, with loading doors and a sign down its side.
      g.box(0x8a4a35, -26, 5.2, 34, 38, 10.4, 18);
      for (double i = 0; i < 9; i++) g.box(0x74402f, -43 + i * 4.25, 5.2, 24.9, 0.5, 10.4, 0.3);
      g.box(0x3a4248, -26, 10.6, 34, 39, 0.5, 19);
      for (double i = 0; i < 4; i++) {
        const double u = -40 + i * 9.4;
        g.box(0x2f4a5c, u, 2.2, 24.92, 5.6, 4.4, 0.24);
        for (double k = 0; k < 5; k++) g.box(0x3d5c70, u, 0.6 + k * 0.86, 24.78, 5.5, 0.08, 0.1);
        g.box(0xf2b92c, u, 4.55, 24.85, 6, 0.24, 0.4);
        g.box(0xffe2a8, u, 5.6, 24.6, 1, 0.16, 0.5, bulb);
      }
      board(scene, util::upper(names->docks), y.x - 26, 8, y.z + 24.7, 26, 2.2, PI, "#13303f");
    } else {
      // A reach stacker with its long arm out.
      const double u = 36, v = 32;
      g.box(0xe58a1c, u, 1.5, v, 6.4, 1.5, 2.6, steel, soft);
      g.box(0x1f262b, u + 1.6, 2.9, v, 1.8, 1.6, 1.7, glass, soft);
      g.box(0xe58a1c, u - 1.6, 3.6, v, 6.8, 0.6, 0.7);
      for (double a : Each{-2.2, 2.2})
        for (double b : Each{-1.2, 1.2}) g.box(0x14171a, u + a, 0.75, v + b, 2.2, 2.2, 2.2, steel, wheelGeo, PI / 2);
    }
    g.finish();
  };
  auto quayside = [&]() {
    const auto g = group(0, berth.z, "tall");
    // Two gantry cranes that straddle the riverside road.
    for (double dz : Each{-36, 40}) {
      const double blue = 0x2a6fa8, H = 27;
      for (double x : Each{-13.4, 14.6}) {
        for (double s : Each{-1, 1}) {
          g.box(blue, x, H / 2, dz + s * 7.5, 1.1, H, 1.1);
          g.box(0x20262b, x, 0.5, dz + s * 7.5, 1.5, 1, 2.6);
          solid(x, berth.z + dz + s * 7.5, 1.4, 2.4);
        }
        g.box(blue, x, 9, dz, 0.9, 0.9, 15);
        g.box(blue, x, H, dz, 1.3, 1.5, 16.4);
      }
      for (double s : Each{-1, 1}) {
        g.box(blue, 0.6, H, dz + s * 7.5, 28, 1.3, 1);
        g.box(blue, 0.6, 14, dz + s * 7.5, 28, 0.7, 0.7);
        g.box(0xe8ecee, -14, H + 1.6, dz + s * 1.7, 66, 1.5, 0.7);
      }
      for (double i = 0; i < 12; i++) g.box(0xe8ecee, -45 + i * 5.7, H + 1.6, dz, 0.4, 0.5, 3.4);
      g.box(blue, 0, H + 8, dz, 1, 15, 1);
      g.box(0xff4427, 0, H + 15.8, dz, 0.5, 0.5, 0.5, bulb);
      // Stays from the mast to both ends of the boom.
      for (double far : Each{-44, 17}) {
        const double len = std::hypot(far, 13);
        auto stay = T::Mesh(T::CylinderGeometry(0.12, 0.12, len, 6), steel);
        stay->position.set(far / 2, H + 8.8, dz);
        stay->rotation.z = std::atan2(-far, -13) + PI;
        g.root->add(stay);
      }
      g.box(0xb8372b, -40, H - 0.4, dz, 3.4, 2.4, 3.2);
      g.box(0x1d2a33, -40, H - 1, dz - 1.7, 2.6, 1.2, 0.2, glass);
      for (double a : Each{-1, 1})
        for (double b : Each{-1, 1}) g.box(0x16191c, -35 + a, H - 5, dz + b, 0.07, 11, 0.07);
      g.box(0xf2b92c, -35, H - 10.6, dz, 2.6, 0.4, 9);
      g.box(paints[size_t(dz > 0 ? 3 : 1)], -35, H - 13.4, dz, 1, 1, 1, steel, container, PI / 2);
    }
    // The ship: a hull with a proper bow, boxes on deck and a white bridge aft.
    const double w = berth.w, l = berth.l, x = berth.x;
    T::Shape plan;
    const double h = w / 2;
    plan.moveTo(-h, -l / 2 + 3);
    plan.quadraticCurveTo(-h, -l / 2, -h + 3, -l / 2);
    plan.lineTo(h - 3, -l / 2);
    plan.quadraticCurveTo(h, -l / 2, h, -l / 2 + 3);
    plan.lineTo(h, l / 2 - 26);
    plan.quadraticCurveTo(h * 0.86, l / 2 - 8, 0, l / 2);
    plan.quadraticCurveTo(-h * 0.86, l / 2 - 8, -h, l / 2 - 26);
    plan.closePath();
    const auto hull = [&](double color, double from, double to, double grow = 1) {
      const auto geo = T::ExtrudeGeometry(plan, {.depth = to - from, .bevelEnabled = false, .curveSegments = 14}).rotateX(-PI / 2).scale(grow, 1, grow);
      auto m = T::Mesh(geo, T::MeshStandardMaterial({.color = color, .metalness = 0.2, .roughness = 0.6}));
      m->position.set(x, from, 0);
      m->castShadow = m->receiveShadow = true;
      g.root->add(m);
    };
    // Extruding turns the plan round, so the bow points north, upstream.
    hull(0x7c2720, WATER - 1.6, WATER + 0.5, 0.985);
    hull(0x16283a, WATER + 0.5, 4.4);
    hull(0xdfe3e2, 4.4, 4.75, 1.004);
    hull(0x5f6e63, 4.75, 4.8, 0.985);
    double n = 11;
    for (double bay = 0; bay < 5; bay++)
      for (double k = -3; k <= 3; k++)
        for (double up = 0; up < 2 + (util::mod(bay * 3 + k * k, 3)); up++) {
          n = util::mod(n * 7 + 3, 59);
          g.box(paints[size_t(util::mod(n, double(paints.size())))], x + k * 2.52, 4.9 + up * 2.6, -25 + bay * 13.2, 1, 1, 1, steel, container, PI / 2);
        }
    const double aft = l / 2 - 17;
    g.box(0xeef0ee, x, 11, aft, 17, 13, 10);
    for (double f = 0; f < 4; f++) {
      g.box(0xd3d8d8, x, 6 + f * 3, aft, 18, 0.24, 11);
      for (double k = -3; k <= 3; k++)
        for (double s : Each{-1, 1}) g.box(0x16232c, x + k * 2.2, 7.6 + f * 3, aft + s * 5.05, 1.2, 1.1, 0.1, glass);
      for (double k = -1; k <= 1; k++)
        for (double s : Each{-1, 1}) g.box(0x16232c, x + s * 8.55, 7.6 + f * 3, aft + k * 3, 0.1, 1.1, 1.2, glass);
    }
    g.box(0xeef0ee, x, 19, aft, 23, 3, 6);
    g.box(0x14202a, x, 19.3, aft, 23.2, 1.2, 6.2, glass);
    g.box(0xc23a2b, x, 13, aft + 9, 4, 16, 4, steel, soft);
    g.box(0x15181a, x, 20.4, aft + 9, 4.1, 1.4, 4.1, steel, soft);
    g.box(0xd9dddc, x, 24, aft, 0.3, 8, 0.3);
    g.box(0xff4427, x, 28, aft, 0.4, 0.4, 0.4, bulb);
    board(g.root, names->ship, x + h + 0.06, 1.6, 12, 26, 2.6, PI / 2, "#16283a");
    g.finish();
  };

  // ---- The scrapyard -------------------------------------------------------
  auto scrap = [&]() {
    const auto [y, g] = yard("scrap");
    enclose(y, g, 0x6a6156);
    // Oil and puddles on the packed earth.
    for (double i = 0; i < 16; i++)
      g.box(util::mod(i, 3) ? 0x635a50 : 0x5a5248, -34 + (util::mod(i * 37, 71)), 0.031, -20 + (util::mod(i * 53, 40)), 3 + (util::mod(i, 4)), 0.008, 2 + (util::mod(i, 3)), stone, round);
    const Words kinds{"sedan", "hatch", "suv"};
    double n = 3;
    // Rows of wrecks up to three deep, not quite square on each other.
    for (const auto& [cu, cv, w, l, high] : {y.solid[0], y.solid[2]}) {
      const double nx = std::floor(w / 5), nz = std::floor(l / 2.2);
      for (double a = 0; a < nx; a++)
        for (double b = 0; b < nz; b++) {
          const double deep = 1 + (util::mod(a * 2 + b * 5, 3));
          for (double up = 0; up < deep; up++) {
            n = util::mod(n * 5 + 7, 97);
            const auto color = util::one({0x7a4a30, 0x6b7378, 0x8a5a3a, 0x59656a, 0x8d8577, 0x5e3b2c, 0x4c5a4a, 0xa08a62}, util::mod(n, 8));
            car(g, std::data(kinds)[size_t(util::mod(n, 3))], cu + (a - (nx - 1) / 2) * 4.9, cv + (b - (nz - 1) / 2) * 2.15, PI / 2 + ((util::mod(n, 7))-3) * 0.035, color,
                up * 1.22 - 0.16, false, rust);
          }
        }
    }
    // Baled cars, straight from the crusher.
    const auto [bu, bv, bw, bl, bh] = y.solid[1];
    for (double a = 0; a < 10; a++)
      for (double b = 0; b < 6; b++)
        for (double up = 0; up < 2 + (util::mod(a * b + a, 3)); up++) {
          n = util::mod(n * 5 + 7, 97);
          g.box(util::one({0x8c3b2a, 0x4e6472, 0x9a9c98, 0x7a6a4c, 0x5a6b4e, 0x3d454b}, util::mod(n, 6)), bu - bw / 2 + 1.2 + a * 2.38, 0.7 + up * 1.32, bv - bl / 2 + 1 + b * 1.98,
                2.2, 1.3, 1.85, rust, cube, (util::mod(n, 5)) * 0.03);
        }
    // The crusher: a yellow press with a car half way in.
    const double cu = y.solid[4].u, cv = y.solid[4].v;
    g.box(0xd99a1f, cu, 1, cv, 12, 2, 7.6);
    for (double s : Each{-1, 1})
      for (double t : Each{-1, 1}) g.box(0xd99a1f, cu + s * 5.4, 4, cv + t * 3.3, 0.9, 6, 0.9);
    g.box(0xd99a1f, cu, 6.9, cv, 12, 1, 7.6);
    g.box(0x4a4f52, cu, 4.6, cv, 9.4, 1.4, 5.8);
    for (double s : Each{-1, 1}) g.box(0xc7cdd0, cu + s * 2.6, 5.8, cv, 0.8, 1.6, 0.8, steel, round);
    for (double i = 0; i < 8; i++)
      for (double s : Each{-1, 1}) g.box(util::mod(i, 2) ? 0x16191b : 0xf2c01f, cu - 5.2 + i * 1.5, 1.7, cv + s * 3.84, 1.5, 0.4, 0.06);
    car(g, "hatch", cu, cv, 0.05, 0x3f6d8c, 1.75, false);
    // An office in a cabin with the lights on, and a mountain of tyres.
    const auto [ou, ov, ow, ol, oh] = y.solid[3];
    const double cw = ow - 8;
    g.box(0x5b7f73, ou - 3, 2.2, ov, cw, 4.2, ol - 4, steel, soft);
    g.box(0x2d3a3c, ou - 3, 4.4, ov, cw + 0.8, 0.24, ol - 3.2);
    for (double d : Each{-3.2, 3.2}) g.box(0xffdca0, ou - 3 + d, 2.7, ov - (ol - 4) / 2 - 0.02, 1.8, 1.2, 0.12, bulb);
    g.box(0x2a3133, ou - 3, 1.5, ov - (ol - 4) / 2 - 0.02, 1.1, 2.6, 0.14);
    for (double i = 0; i < 66; i++) {
      const double layer = std::floor(i / 22), a = i * 2.4, r = (2.9 - layer * 0.8) * std::sqrt(((util::mod(i, 22)) + 0.5) / 22);
      g.box(0x17191b, ou + 6 + r * std::cos(a), 0.16 + layer * 0.42 + (util::mod(i, 4)) * 0.1, ov + r * std::sin(a), 1.15, 1.15, 1.15, rust, tyre, a);
    }
    g.finish();
    // The magnet crane swings all day with a car on its hook.
    const auto tall = group(y.x + y.solid[5].u, y.z + y.solid[5].v, "tall");
    tall.box(0x3b4348, 0, 0.6, 0, 6.6, 1.2, 6.6);
    tall.box(0xd99a1f, 0, 6, 0, 1.6, 11, 1.6);
    tall.finish();
    auto arm = T::Group();
    arm->position.set(0, 11.6, 0);
    auto yellow = T::MeshStandardMaterial({.color = 0xd99a1f, .metalness = 0.2, .roughness = 0.55});
    auto dark = T::MeshStandardMaterial({.color = 0x23282b, .roughness = 0.6});
    const auto add = [&](const T::Geometry& geo, const T::Mat& m, double px, double py, double pz) {
      auto o = T::Mesh(geo, m);
      o->position.set(px, py, pz);
      o->castShadow = true;
      arm->add(o);
      return o;
    };
    add(T::BoxGeometry(3, 2.6, 3.4), yellow, 0, 0.6, 0);
    add(T::BoxGeometry(1.8, 1.7, 1.5), glass, 1.2, 0.8, -1.4);
    add(T::BoxGeometry(4, 1.8, 2.6), dark, -3, 0.4, 0);
    for (double s : Each{-1, 1}) add(T::BoxGeometry(22, 0.36, 0.36), yellow, 11, 1.6, s * 0.6);
    for (double i = 0; i < 9; i++) add(T::BoxGeometry(0.24, 0.24, 1.4), yellow, 2 + i * 2.4, 1.6, 0);
    add(T::CylinderGeometry(0.07, 0.07, 5, 6), dark, 21, -0.9, 0);
    add(T::CylinderGeometry(1.5, 1.5, 0.5, 20), dark, 21, -3.6, 0);
    const auto lifted = add(shapes.at("sedan").body, T::MeshStandardMaterial({.color = 0x6f3427, .roughness = 0.8, .side = T::DoubleSide}), 21, -5.25, 0);
    tall.root->add(arm);
    moving->push_back({.at = {y.x, y.z}, .tick = [=](double t) {
                         arm->rotation.y = 0.75 + std::sin(t * 0.11) * 0.8;
                         lifted->rotation.y = std::sin(t * 0.5) * 0.3;
                       }});
    board(scene, util::upper(names->scrap), y.x + HALF + 1.2, 4.4, y.z + 17, 17, 2.1, PI / 2, "#8a2f1d", "#ffe9b8");
    board(scene, "WE BUY ANY WRECK   •   CASH", y.x + HALF + 1.2, 2.7, y.z + 17, 17, 1.1, PI / 2, "#1d1f20", "#f2c01f");
    for (double v : Each{9, 25}) scene.add(T::Mesh(T::BoxGeometry(0.2, 5.6, 0.2).translate(y.x + HALF + 1, 2.8, y.z + v), dark));
  };

  // ---- The bus station -----------------------------------------------------
  const int liveries[2] = {int(util::one({0xc4141b, 0xc7272d, 0xc51f1f, 0x1f5fae}, int(region))), int(util::one({0xf2efe6, 0xf1e9d2, 0xf5d76a, 0xf0f3f5}, int(region)))};
  auto bus = [&](const Plot& g, double u, double v, double yaw, bool decker) {
    const double c = std::cos(yaw), s = std::sin(yaw), H = decker ? 4.35 : 3.05;
    const auto put = [&](double color, double x, double y, double z, double w, double h, double l, const T::Mat& m = {}, const T::Geometry& geo = {}) {
      return g.box(color, u + c * x + s * z, y, v - s * x + c * z, w, h, l, m ? m : steel, geo, yaw);
    };
    put(liveries[size_t(0)], 0, 0.35 + (H - 0.35) / 2, 0, 2.55, H - 0.35, 11.2, paint, soft);
    put(liveries[size_t(1)], 0, decker ? 2.42 : 1.12, 0, 2.58, 0.22, 10.8);
    for (const auto& [y, h] : decker ? std::vector<std::pair<double, double>>{{1.75, 1}, {3.35, 0.95}} : std::vector<std::pair<double, double>>{{1.95, 1.15}}) {
      put(0xffffff, 0, y, 0.1, 2.6, h, 10.3, glass);
      for (double k = -3; k <= 3; k++) put(liveries[size_t(0)], 0, y, k * 1.5, 2.63, h, 0.1);
      put(0xffffff, 0, y, 0, 2.2, h + 0.15, 11.26, glass);
    }
    put(0x111416, 0, decker ? 2.42 : 2.78, -5.62, 1.9, 0.34, 0.06);
    put(0xffb347, 0, decker ? 2.42 : 2.78, -5.66, 1.5, 0.2, 0.04, bulb);
    for (double x : Each{-0.95, 0.95}) {
      put(0xfff3d6, x, 0.75, -5.6, 0.32, 0.22, 0.08, bulb);
      put(0x8f1414, x, 0.95, 5.6, 0.26, 0.4, 0.08);
    }
    for (double z : Each{-3.6, 3.3})
      for (double x : Each{-1.12, 1.12}) {
        put(0x101214, x, 0.5, z, 1.5, 1.5, 1.5, steel, wheelGeo);
        put(0xa8aeb2, x, 0.5, z, 1.5, 1.5, 1.5, steel, capGeo);
      }
  };
  auto buses = [&]() {
    const auto [y, g] = yard("bus");
    const bool decker = region == Region::uk || region == Region::in;
    char tint[8];
    std::snprintf(tint, 8, "#%06x", world->paint);
    enclose(y, g, 0x66686a, false, 0x8b8379);
    // The hall: glass front, a long roof and the name over the doors.
    g.box(world->stone, 0, 5.2, -38, 78, 10.3, 11, walls);
    g.box(0xe7e2d6, 0, 10.6, -36, 81, 0.8, 17);
    g.box(0x2b343a, 0, 4.8, -30, 80, 0.5, 4);
    for (double i = -9; i <= 9; i++) g.box(0xdfe3e4, i * 4.4, 2.3, -28.4, 0.2, 4.6, 0.2, steel, round);
    for (double i = -8; i <= 8; i += 2) g.box(0xffe9c4, i * 4.4, 4.5, -30, 2.4, 0.08, 0.4, bulb);
    board(scene, util::upper(names->bus), y.x, 7.4, y.z - 32.3, 42, 2.6, 0, tint);
    for (const auto& [k, v] : std::vector{std::array<double, 2>{0, 20}, std::array<double, 2>{1, 36}, std::array<double, 2>{2, -14}}) {
      g.box(0xb9b2a4, 0, 0.1, v, 60, 0.2, 5);
      for (double s : Each{-1, 1}) g.box(0xf2d24a, 0, 0.21, v + s * 2.3, 60, 0.02, 0.25);
      for (double i = -4; i <= 4; i++) {
        g.box(0xcfd5d8, i * 7, 1.9, v, 0.2, 3.6, 0.2, steel, round);
        if (util::mod(i, 2) || i == 4) continue;
        g.box(0x7a5433, i * 7 + 3.5, 0.62, v, 4, 0.1, 0.6);
        for (double d : Each{-1.6, 1.6}) g.box(0x30383c, i * 7 + 3.5 + d, 0.4, v, 0.1, 0.42, 0.5);
        g.box(0x24506b, i * 7 + 6, 1.35, v, 0.12, 2, 1.3);
        g.box(0xffe9c4, i * 7 + 6, 1.5, v, 0.16, 1.4, 1.05, bulb);
      }
      g.box(0xe9ecec, 0, 3.8, v, 62, 0.22, 5.6, steel, soft);
      g.box(world->paint, 0, 3.72, v, 62.2, 0.26, 5.2);
      for (double i = -3; i <= 3; i++) g.box(0xffe9c4, i * 8.6, 3.55, v, 3, 0.06, 0.3, bulb);
      for (double s : Each{-1, 1}) board(scene, std::string("   ") + "ABC"[size_t(k)] + "   ", y.x + s * 31.2, 4.6, y.z + v, 3, 1.5, (s * PI) / 2, tint);
    }
    for (size_t i = 0; i + 4 < y.solid.size(); i++) bus(g, y.solid[i + 4].u, y.solid[i + 4].v, i == 3 ? PI / 2 : -PI / 2, decker && i != 1);
    // The taxi rank, by the gate.
    for (double v : Each{9, 15, 21}) line(g, -39, v, 8, 0.14, 0xf2c94a);
    board(scene, "TAXI", y.x - 45, 2.6, y.z + 10, 3, 1.2, -PI / 2, "#141414", "#ffc21a");
    g.finish();
  };

  auto engine = [&](const Plot& g, double u, double v, double yaw) {
    const double c = std::cos(yaw), s = std::sin(yaw);
    const auto put = [&](double color, double x, double y, double z, double w, double h, double l, const T::Mat& m = {}, const T::Geometry& geo = {}) {
      return g.box(color, u + c * x + s * z, y, v - s * x + c * z, w, h, l, m ? m : steel, geo, yaw);
    };
    put(0xb8151a, 0, 1.75, -2.9, 2.5, 2.5, 2.3, paint, soft);
    put(0xffffff, 0, 2.2, -3.1, 2.54, 0.95, 1.95, glass);
    put(0xb8151a, 0, 1.7, 1.2, 2.5, 2.3, 5.8, paint, soft);
    for (double z : Each{-0.6, 1.2, 3}) put(0xb9bfc3, 0, 1.75, z, 2.54, 1.5, 1.6);
    put(0xe5dc2c, 0, 0.8, 0, 2.56, 0.24, 8.1);
    for (double x : Each{-0.45, 0.45}) put(0xc9ced2, x, 3.1, 0.9, 0.09, 0.14, 7);
    for (double k = 0; k < 14; k++) put(0xc9ced2, 0, 3.1, -2.3 + k * 0.5, 0.9, 0.06, 0.06);
    put(0x3166ff, 0, 3.08, -3.1, 2, 0.2, 0.4, bulb);
    for (double z : Each{-2.7, 2.4})
      for (double x : Each{-1.1, 1.1}) {
        put(0x101214, x, 0.52, z, 1.55, 1.55, 1.55, steel, wheelGeo);
        put(0xc9ced2, x, 0.52, z, 1.55, 1.55, 1.55, steel, capGeo);
      }
  };

  // ---- The police, the fire brigade and the hospital -------------------------
  auto services = [&]() {
    for (const std::string kind : {"police", "fire", "hospital"}) {
      const auto [y, g] = yard(kind);
      const double bu = y.solid[0].u, bw = y.solid[0].w, bl = y.solid[0].l;
      const double o = y.gates[0].side == 'e' ? 1 : -1, // the way the front faces
          front = bu + (o * bw) / 2;
      enclose(y, g, 0x6b6d6e, false, kind == "fire" ? 0x7d3327 : 0x8e8980);
      const auto face = [&](const std::string& text, double w, double h, double up, const std::string& color, const std::string& ink = "white", double v = 0, double out = 0.34) {
        return board(scene, text, y.x + front + o * out, up, y.z + v, w, h, (o * PI) / 2, color, ink);
      };
      if (kind == "police") {
        g.box(0xb7ab98, bu, 10.4, 0, bw, 20.7, bl, walls);
        g.box(0xb7ab98, bu - o * 6, 25.9, 10, bw - 18, 10.4, bl - 34, walls);
        for (double h : Each{3.6, 20.8}) g.box(0xddd5c4, bu, h, 0, bw + 1, 0.5, bl + 1);
        g.box(0x4a5055, bu - o * 6, 31.4, 10, bw - 16, 0.6, bl - 32);
        // A canopy with a blue lamp on each side of the doors.
        g.box(0x1a3a72, front + o * 2, 4.4, 0, 5, 0.5, 14);
        g.box(0xffffff, front + o * 0.1, 1.95, 0, 0.3, 3.8, 9, glass);
        for (double v : Each{-3, 0, 3}) g.box(0xc9cfd2, front + o * 0.28, 1.95, v, 0.1, 3.8, 0.14, steel);
        for (double s : Each{-1, 1}) {
          g.box(0xe1e5e6, front + o * 4, 2.1, s * 6.4, 0.3, 4.2, 0.3, steel, round);
          g.box(0x20262b, front + o * 0.5, 3.2, s * 5.6, 0.9, 0.08, 0.1);
          g.box(0x3f7dff, front + o * 1, 3.2, s * 5.6, 0.6, 0.8, 0.6, bulb);
        }
        face(util::upper(names->police), 34, 2.4, 6.6, "#12356e");
        g.box(0xcfd4d6, bu, 38, 14, 0.35, 14, 0.35, steel, round);
        for (double h : Each{36, 40, 43}) g.box(0xcfd4d6, bu, h, 14, 0.12, 0.12, 4);
        g.box(0xff4427, bu, 45.2, 14, 0.4, 0.4, 0.4, bulb);
        // Bays, and the cars that are not out on patrol.
        for (double i = 0; i < 9; i++) line(g, -36, -42 + i * 3.4, 5.4, 0.14);
        for (size_t i = 0; i + 2 < y.solid.size(); i++) {
          const double u = y.solid[i + 2].u, v = y.solid[i + 2].v;
          const bool suv = i % 2 == 1;
          const double w = suv ? 0.985 : 0.945;
          car(g, suv ? "suv" : "sedan", u, v, PI / 2, 0xeef1f3);
          for (double s : Each{-1, 1})
            for (double k = 0; k < 5; k++)
              g.box(util::mod(k + (s > 0), 2) ? 0x1f4fb0 : region == Region::us ? 0xeef1f3 : 0xe9e02c, u - 1.7 + k * 0.85, suv ? 0.86 : 0.72, v + s * w, 0.85, 0.22, 0.03);
          g.box(0x20262b, u - 0.1, suv ? 1.76 : 1.47, v, 0.3, 0.06, 1.1);
          for (double s : Each{-1, 1}) g.box(s < 0 && region == Region::us ? 0xff2d2d : 0x3166ff, u - 0.1, suv ? 1.83 : 1.54, v + s * 0.3, 0.28, 0.11, 0.48, bulb);
        }
      } else if (kind == "fire") {
        g.box(0xa23f2c, bu, 5.2, 0, bw, 10.35, bl, walls);
        g.box(0xe2dac8, bu, 10.6, 0, bw + 1, 0.6, bl + 1);
        g.box(0x9c3b29, bu - 8, 13, -24, 9, 26, 9);
        for (double h : Each{8, 14, 20, 25.8}) g.box(0xe2dac8, bu - 8, h, -24, 9.6, 0.4, 9.6);
        for (double h : Each{17, 23})
          for (double s : Each{-1, 1}) g.box(0x16232b, bu - 8 + s * 4.52, h, -24, 0.12, 3, 3.4);
        for (double i = 0; i < 4; i++) {
          const double v = -11 + i * 11;
          g.box(0xe9e2d2, front + 0.1, 3, v, 0.5, 6, 8.2);
          g.box(0xb3211a, front + 0.22, 2.7, v, 0.5, 5.4, 7);
          for (double k = 0; k < 5; k++) g.box(0x8f1712, front + 0.5, 0.6 + k * 1.05, v, 0.06, 0.08, 6.9);
          g.box(0xffe3a6, front + 0.5, 3.2, v, 0.05, 0.6, 5.6, bulb);
        }
        face(util::upper(names->fire), 36, 1.9, 7.8, "#7b1710", "#ffe9c0", 5, 0.5);
        for (size_t i = 1; i < y.solid.size(); i++) engine(g, y.solid[i].u, y.solid[i].v, -PI / 2);
        for (double v : Each{-18, -30, -42}) line(g, 28, v, 14, 0.16, 0xf2c94a);
      } else {
        g.box(0xd9d5ca, bu, 8.6, 0, bw, 17.25, bl, walls);
        g.box(0xe8e5dc, bu - 4, 24.2, -12, bw - 22, 13.8, bl - 34, walls);
        for (double h : Each{3.5, 17.4}) g.box(0x3f8a8c, bu, h, 0, bw + 0.8, 0.5, bl + 0.8);
        // The ambulance canopy, and a helipad on the roof.
        g.box(0xf2f3f1, front + 6, 4.6, 0, 13, 0.7, 26, steel, soft);
        g.box(0xc62828, front + 12.6, 4.6, 0, 0.12, 0.72, 25);
        for (double s : Each{-1, 1}) {
          g.box(0xdfe3e4, front + 11, 2.2, s * 11.5, 0.4, 4.4, 0.4, steel, round);
          g.box(0xfff3d6, front + 6, 4.2, s * 6, 7, 0.08, 0.5, bulb);
        }
        g.box(0xffffff, front + 0.12, 1.9, 0, 0.3, 3.6, 9, glass);
        for (double v : Each{-3, 0, 3}) g.box(0xdfe3e4, front + 0.3, 1.9, v, 0.1, 3.6, 0.14, steel);
        face(util::upper(names->hospital), 34, 2.4, 7, "#0b5a63");
        face(region == Region::us ? "EMERGENCY" : "A & E", 12, 1.6, 5.75, "#c62828", "white", 0, 13);
        const std::vector<double> pad{bu - 4, -12};
        g.box(0x5b6266, pad[0], 31.6, pad[1], 24, 0.8, 24, stone, round);
        g.box(0xf0c12e, pad[0], 32.03, pad[1], 20, 0.05, 20, stone, round);
        g.box(0x5b6266, pad[0], 32.06, pad[1], 18.6, 0.05, 18.6, stone, round);
        for (double s : Each{-1, 1}) g.box(0xf4f4f0, pad[0] + s * 3, 32.1, pad[1], 1.2, 0.05, 8);
        g.box(0xf4f4f0, pad[0], 32.1, pad[1], 5, 0.05, 1.2);
        for (size_t i = 1; i < y.solid.size(); i++) {
          const double u = y.solid[i].u, v = y.solid[i].v;
          car(g, "van", u, v, 0, 0xf2f3ee);
          g.box(0xc62828, u, 1.02, v, 1.965, 0.14, 4);
          g.box(0x20262b, u, 2.03, v - 0.7, 1.3, 0.06, 0.3);
          g.box(0x3166ff, u, 2.1, v - 0.7, 1.24, 0.12, 0.24, bulb);
        }
      }
      g.finish();
    }
  };
  // ---- The night market ------------------------------------------------------
  auto market = [&]() {
    const double x = blockOf("market").x, z = blockOf("market").z;
    const auto g = group(x, z, "", {{'e', 0}});
    g.box(0x8f7f6c, 0, 0.06, 0, 97, 0.13, 97);
    for (double i = -5; i <= 5; i++) g.box(0x7f705f, i * 9, 0.126, 0, 0.1, 0.02, 96);
    const std::vector<std::pair<int, int>> awnings{{0xc4342b, 0xf5ecd8}, {0x1f7a6b, 0xf5ecd8}, {0xe0912a, 0xf7efdc}, {0x34558f, 0xf5ecd8}, {0x8c2f5d, 0xf7e3c0}};
    const std::vector<double> goods{0xd94f2a, 0xe8b53a, 0x5a8f3c, 0xc23b3b, 0xf0e2c0, 0x7b4a8c, 0xd98c4a};
    double n = 5;
    for (double row = 0; row < 5; row++) {
      const double v = -36 + row * 18;
      for (double i = 0; i < 9; i++) {
        const double u = -40 + i * 10;
        if (row == 2 && std::abs(u) < 8) continue; // the square in the middle
        if (row == 2 && u > 30) continue;          // and the way in
        n = util::mod(n * 5 + 11, 101);
        const auto [a, b] = awnings[size_t(util::mod(n, 5))];
        const double s = util::mod(row, 2) ? 1 : -1;
        solid(x + u, z + v, 5.4, 3.6);
        g.box(0x6b4a31, u, 0.62, v + s * 0.9, 5, 0.98, 1.5);
        g.box(0x8a6242, u, 1.14, v + s * 0.9, 5.2, 0.08, 1.7);
        g.box(0x4d3524, u, 1.4, v - s * 1.5, 5, 2.6, 0.12);
        for (double p : Each{-2.6, 2.6})
          for (double q : Each{-1.6, 1.7}) g.box(0x5b4030, u + p, 1.4, v + q, 0.1, 2.8, 0.1);
        // The awning, in stripes, stepping down towards the customer.
        for (double k = 0; k < 8; k++) {
          const double at = u - 2.45 + k * 0.7, tone = util::mod(k, 2) ? a : b;
          g.box(tone, at, 2.95, v - s * 0.6, 0.7, 0.07, 2.5, cloth);
          g.box(tone, at, 2.72, v + s * 1.5, 0.7, 0.07, 1.9, cloth);
          g.box(tone, at, 2.56, v + s * 2.45, 0.7, 0.34, 0.05, cloth);
        }
        // Heaps of fruit, bolts of cloth, or pots on the boil.
        const double kind = util::mod(n, 3);
        for (double k = 0; k < 5; k++) {
          const double at = u - 2 + k;
          const auto tone = goods[size_t(util::mod(n + k, 7))];
          if (kind == 0)
            for (double q = 0; q < 6; q++)
              g.box(tone, at + ((util::mod(q, 3))-1) * 0.24, 1.3 + (q > 2 ? 0.17 : 0), v + s * (0.7 + (util::mod(q, 2)) * 0.3), 0.26, 0.26, 0.26, cloth, ball);
          else if (kind == 1)
            for (double q = 0; q < 3; q++) g.box(goods[size_t(util::mod(n + k + q, 7))], at, 1.27 + q * 0.17, v + s * 0.9, 0.85, 0.16, 1.1 - q * 0.1, cloth, soft);
          else {
            g.box(0x9aa1a5, at, 1.36, v + s * 0.9, 0.66, 0.4, 0.66, steel, round);
            g.box(tone, at, 1.56, v + s * 0.9, 0.58, 0.04, 0.58, cloth, round);
          }
          g.box(goods[size_t(util::mod(n + k * 3, 7))], at, 1.9, v - s * 1.35, 0.7, 0.6, 0.18, cloth, soft);
        }
        for (double d : Each{0, 2}) g.box(0xffcf87, u + d, 2.5, v + s * 0.4, 0.3, 0.34, 0.3, bulb, ball);
      }
      // Strings of bulbs and paper lanterns over the aisles.
      if (row < 4)
        for (double i = 0; i < 29; i++) {
          const double u = -42 + i * 3, sag = std::pow(((util::mod(i, 7))-3) / 3, 2) * 0.8;
          if (util::mod(i, 7) == 3)
            g.box(util::one({0xff7a45, 0xffc04d, 0xff5a6e}, util::mod(i + row, 3)), u, 4 + sag - 0.1, v + 9, 0.8, 0.95, 0.8, bulb, ball);
          else
            g.box(0xffe0a0, u, 4 + sag, v + 9, 0.16, 0.16, 0.16, bulb, ball);
          if (util::mod(i, 7) == 0) g.box(0x3c4246, u, 2.5, v + 9, 0.12, 5, 0.12, steel, round);
        }
    }
    // A gate on the avenue with the name in lights.
    for (double s : Each{-1, 1}) {
      g.box(0x7b2f25, 46.5, 3.4, s * 6.2, 1, 6.8, 1);
      g.box(0xe0b25a, 46.5, 6.9, s * 6.2, 1.4, 0.3, 1.4);
      solid(x + 46.5, z + s * 6.2, 1.1, 1.1);
    }
    g.box(0x7b2f25, 46.5, 6.2, 0, 0.8, 2, 13.4);
    for (double i = 0; i < 17; i++)
      for (double h : Each{5.1, 7.3}) g.box(0xffd27a, 47, h, -6.4 + i * 0.8, 0.18, 0.18, 0.18, bulb, ball);
    for (double s : Each{-1, 1}) board(scene, util::upper(names->market), x + 46.5 + s * 0.42, 6.2, z, 11.6, 1.6, (s * PI) / 2, "#5c1d17", "#ffdf9a");
    g.finish();
  };

  // The strength tester: a pad to punch, a tower of lights and a bell. The
  // player stands north of it and faces south.
  auto strongman = [&](double x, double z) {
    const auto g = group(x, z);
    solid(x, z + 0.7, 2.6, 2.4);
    g.box(0x8a1f32, 0, 0.22, 0.7, 2.6, 0.24, 2.4);
    g.box(0xf3c13a, 0, 0.35, 0.7, 2.7, 0.06, 2.5);
    g.box(0x1f2f52, 0, 3.6, 1.1, 1.5, 6.6, 0.5, steel, soft);
    g.box(0xf3c13a, 0, 7.05, 1.1, 1.8, 0.2, 0.72);
    for (double s : Each{-1, 1}) {
      g.box(0xf3c13a, s * 0.79, 3.6, 0.9, 0.1, 6.7, 0.16);
      for (double k = 0; k < 13; k++) g.box(util::one({0xffe2a0, 0xff9db5}, util::mod(k, 2)), s * 0.79, 0.7 + k * 0.52, 0.78, 0.13, 0.13, 0.13, bulb, ball);
    }
    g.box(0x3a4149, 0, 1.32, 0.55, 0.18, 0.18, 0.7, steel, soft);
    g.box(0xd9a13a, 0, 7.55, 1.1, 0.74, 0.66, 0.74, steel, ball);
    g.box(0xd9a13a, 0, 7.3, 1.1, 0.95, 0.1, 0.95, steel, round);
    g.finish();
    board(scene, "STRONGMAN", x, 2.42, z + 0.82, 1.34, 0.34, PI, "#a51d3a", "#fff1c9");
    auto pad = T::Mesh(T::CylinderGeometry(0.3, 0.33, 0.3, 24).rotateX(PI / 2), T::MeshStandardMaterial({.color = 0xc8202e, .roughness = 0.45}));
    pad->position.set(0, 1.36, 0.12);
    pad->castShadow = true;
    g.root->add(pad);
    std::vector<T::Object3D> lamps;
    for (int k = 0; k < 20; k++) {
      auto m = T::Mesh(T::BoxGeometry(0.92, 0.15, 0.06), T::MeshBasicMaterial());
      m->position.set(0, 2.78 + k * 0.21, 0.83);
      g.root->add(m);
      lamps.push_back(m);
    }
    const auto tones = util::map(std::vector<double>{0x35c46a, 0xffc62e, 0xff7a1f, 0xff2d3d}, [](double c) { return T::Color(int(c)); });
    out.tester = {.at = {x, z - 0.95, PI}, .set = [=](double level, double hit) {
                    util::each(lamps, [&](const auto& m, double k) {
                      m->material()->color = T::Color(tones[size_t(k > 18 ? 3 : k > 16 ? 2 : k > 13 ? 1 : 0)]).multiplyScalar(level * 20 > k ? 1.9 : 0.13);
                    });
                    pad->position.z = 0.12 + hit * 0.22;
                  }};
    out.tester.set(0, 0);
  };
  auto carousel = [&](double x, double z) {
    const auto g = group(x, z, "tall");
    g.box(0x7d5a3a, 0, 0.3, 0, 15, 0.5, 15, stone, round);
    g.box(0xf3c13a, 0, 0.56, 0, 15.2, 0.1, 15.2, stone, round);
    g.finish();
    auto spin = T::Group();
    g.root->add(spin);
    const auto mats = util::map(std::vector<double>{0xe2433b, 0xf7efdd, 0xe0ac3a, 0x2f9fb0},
                              [](double color) { return T::MeshStandardMaterial({.color = int(color), .roughness = 0.6, .side = T::DoubleSide}); });
    const auto add = [&](const T::Geometry& geo, const T::Mat& m, double px, double py, double pz, double ry = 0) {
      auto o = T::Mesh(geo, m);
      o->position.set(px, py, pz);
      o->rotation.y = ry;
      o->castShadow = true;
      spin->add(o);
      return o;
    };
    add(T::CylinderGeometry(1.4, 1.6, 5, 12), mats[size_t(1)], 0, 3, 0);
    for (double k = 0; k < 12; k++) add(T::CylinderGeometry(0, 8, 3, 3, 1, true, (k / 12) * PI * 2, PI / 6), mats[size_t(util::mod(k, 2))], 0, 6.9, 0);
    add(T::CylinderGeometry(7.9, 7.9, 0.9, 24, 1, true), mats[size_t(2)], 0, 5.2, 0);
    add(T::SphereGeometry(0.5, 14, 10), mats[size_t(2)], 0, 8.5, 0);
    auto lamp = T::MeshBasicMaterial({.color = 0xffdf9a});
    auto dot = T::SphereGeometry(0.13, 8, 6);
    for (double k = 0; k < 24; k++) add(dot, lamp, 7.95 * std::cos(k * 0.2618), 5, 7.95 * std::sin(k * 0.2618));
    // Horses: a barrel, a neck, a head, four legs and a tail on a brass pole.
    std::vector<T::Geometry> parts{T::CapsuleGeometry(0.32, 0.9, 4, 10).rotateX(PI / 2), T::CapsuleGeometry(0.17, 0.55, 4, 8).rotateX(-0.6).translate(0, 0.5, -0.66),
                                   T::CapsuleGeometry(0.14, 0.32, 4, 8).rotateX(1.1).translate(0, 0.84, -1),
                                   T::CapsuleGeometry(0.09, 0.45, 3, 6).rotateX(0.5).translate(0, 0.02, 0.92)};
    for (const auto& [a, b, tilt] : {std::array{-0.18, -0.5, 0.5}, std::array{0.18, -0.5, -0.3}, std::array{-0.18, 0.5, -0.5}, std::array{0.18, 0.5, 0.35}})
      parts.push_back(T::CapsuleGeometry(0.075, 0.62, 3, 6).rotateX(tilt).translate(a, -0.5, b));
    const auto horse = T::mergeGeometries(parts);
    auto pole = T::CylinderGeometry(0.045, 0.045, 4.4, 8);
    const auto saddle = T::CylinderGeometry(0.345, 0.345, 0.45, 12).rotateX(PI / 2);
    const auto coats =
        util::map(std::vector<double>{0xf4efe4, 0x4a3226, 0xc9b28a, 0x2b2b2e}, [](double color) { return T::MeshStandardMaterial({.color = int(color), .roughness = 0.45}); });
    std::vector<std::tuple<T::Object3D, T::Object3D, double>> herd;
    for (double k = 0; k < 16; k++) {
      const double a = (k / 16) * PI * 2, r = util::mod(k, 2) ? 6.2 : 4, px = r * std::cos(a), pz = r * std::sin(a);
      add(pole, mats[size_t(2)], px, 2.8, pz);
      herd.push_back({add(horse, coats[size_t(util::mod(k, 4))], px, 1.8, pz, PI - a), add(saddle, mats[size_t(util::one({0, 3, 2}, util::mod(k, 3)))], px, 1.84, pz, PI - a), k});
    }
    moving->push_back({.at = {x, z}, .tick = [=](double t) {
                         spin->rotation.y = t * 0.42;
                         for (const auto& [h, s, k] : herd) {
                           h->position.y = 1.75 + 0.3 * std::sin(t * 2 + k * 1.7);
                           s->position.y = h->position.y + 0.04;
                         }
                         lamp->color.setRGB(1, 0.87, 0.6).multiplyScalar(1.2 + util::most(0, -phase->value) * 2.6);
                       }});
  };

  // ---- The funfair -------------------------------------------------------------
  auto fair = [&]() {
    const double x = blockOf("fair").x, z = blockOf("fair").z;
    const P wheelAt{x + 24, z - 20};
    const auto g = group(x, z, "", {{'w', 0}});
    g.box(0xa79a86, 0, 0.06, 0, 97, 0.13, 97);
    g.box(0x5f8c45, 36, 0.1, 30, 22, 0.12, 32);
    const std::vector<double> colours{0xe2433b, 0xf3c13a, 0x2f9fb0, 0xf28fb0, 0x6bb35a};
    // Booths along the way in, each with a striped roof and prizes.
    for (double v : Each{-13, 13})
      for (double i = 0; i < 4; i++) {
        const double u = -38 + i * 9.4;
        const auto tone = colours[size_t(util::mod(i + (v > 0 ? 2 : 0), 5))];
        const double s = util::sign(v);
        solid(x + u, z + v, 6.4, 4.4);
        g.box(tone, u, 0.6, v - s * 1.8, 6.2, 1.1, 0.2);
        g.box(0xf6efdf, u, 1.2, v - s * 1.8, 6.4, 0.1, 0.6);
        g.box(0x7d3b45, u, 1.7, v + s * 2, 6.2, 3.3, 0.2);
        for (double p : Each{-3.05, 3.05}) g.box(0x7d3b45, u + p, 1.7, v + s * 0.2, 0.15, 3.3, 3.8);
        for (double k = 0; k < 10; k++) {
          g.box(util::mod(k, 2) ? tone : 0xf8f3e6, u - 2.93 + k * 0.65, 3.5, v, 0.65, 0.12, 4.8, cloth);
          g.box(util::mod(k, 2) ? tone : 0xf8f3e6, u - 2.93 + k * 0.65, 3.28, v - s * 2.4, 0.65, 0.42, 0.06, cloth);
        }
        for (double k = 0; k < 12; k++)
          g.box(colours[size_t(util::mod(k + i, 5))], u - 2.5 + (util::mod(k, 6)), 1.7 + std::floor(k / 6) * 0.8, v + s * 1.7, 0.55, 0.6, 0.5, cloth, ball);
        for (double k = 0; k < 9; k++) g.box(0xffe2a0, u - 2.8 + k * 0.7, 3.62, v - s * 2.42, 0.13, 0.13, 0.13, bulb, ball);
      }
    // The big top.
    const double tu = -22, tv = 33;
    solid(x + tu, z + tv, 21, 21);
    const std::vector<std::pair<T::Geometry, double>> canvas{{T::CylinderGeometry(9.6, 10.6, 4.4, 20, 1, true), 2.2}, {T::ConeGeometry(11.2, 7.4, 20, 1, true), 8}};
    for (const auto& [geo, y] : canvas) {
      const auto striped = geo.toNonIndexed();
      const auto& uv = striped->uv;
      const T::Color red(0xd23a35), cream(0xf7efdd);
      for (size_t i = 0; i < uv.size() / 2; i++) {
        const size_t j = i / 3 * 3;
        const double mid = (uv[j * 2] + uv[j * 2 + 2] + uv[j * 2 + 4]) / 3;
        const T::Color& tone = util::mod(std::floor(mid * 20), 2) ? red : cream;
        for (double c : {tone.r, tone.g, tone.b}) striped->color.push_back(float(c));
      }
      auto m = T::Mesh(striped, T::MeshStandardMaterial({.roughness = 0.9, .side = T::DoubleSide, .vertexColors = true}));
      m->position.set(tu, y, tv);
      m->castShadow = m->receiveShadow = true;
      g.root->add(m);
    }
    g.box(0xf3c13a, tu, 11.9, tv, 0.7, 0.7, 0.7, steel, ball);
    for (double k = 0; k < 20; k++) g.box(0xffd98a, tu + 11 * std::cos(k * 0.314), 4.5, tv + 11 * std::sin(k * 0.314), 0.26, 0.26, 0.26, bulb, ball);
    // The way in, off the avenue.
    for (double s : Each{-1, 1}) {
      g.box(0x2f9fb0, -46.4, 3.6, s * 6.4, 1.6, 7.2, 1.6);
      g.box(0xf3c13a, -46.4, 7.6, s * 6.4, 1.1, 1.3, 1.1, steel, ball);
      solid(x - 46.4, z + s * 6.4, 1.7, 1.7);
      board(scene, util::upper(names->fair), x - 46.4 + s * 0.52, 6.4, z, 11.6, 1.9, (s * PI) / 2, "#a51d3a", "#fff1c9");
    }
    g.box(0xe2433b, -46.4, 6.4, 0, 1, 2.4, 13);
    for (double i = 0; i < 18; i++)
      for (double h : Each{5.1, 7.7}) g.box(util::one({0xffe2a0, 0xff9db5, 0x9de8ff}, util::mod(i, 3)), -47, h, -6.6 + i * 0.78, 0.22, 0.22, 0.22, bulb, ball);
    for (double u : Each{-6, 8})
      for (double v : Each{-4, 4}) {
        g.box(0x3c4246, u, 2.6, v, 0.14, 5.2, 0.14, steel, round);
        for (double k = 0; k < 4; k++) g.box(util::one({0xffe2a0, 0xff9db5, 0x9de8ff, 0xffd27a}, k), u, 5 - k * 0.42, v, 0.3, 0.3, 0.3, bulb, ball);
      }
    solid(wheelAt.x + 4, wheelAt.z, 14, 26);
    solid(x + 12, z + 32, 15, 15);
    g.finish();
    strongman(x + 1, z + 12);
    carousel(x + 12, z + 32);
    return kingstonEye(scene, wheelAt.x, wheelAt.z, phase, 0.62, 3, false);
  };
  // ---- The roller coaster -----------------------------------------------------
  auto coaster = [&]() {
    const double x = blockOf("coaster").x, z = blockOf("coaster").z;
    const auto ground = group(x, z, "", {{'e', 14}});
    const auto g = group(x, z, "tall");
    ground.box(0x6f9150, 0, 0.06, 0, 97, 0.13, 97);
    ground.box(0xa79a86, 38, 0.09, 6, 20, 0.12, 80);
    ground.finish();
    T::CatmullRomCurve3 rail{{{30, 3, 24},   {30, 3, 4},   {30, 6, -14},  {27, 17, -30}, {14, 27, -39}, {-4, 28, -39}, {-20, 18, -36}, {-35, 5, -28},
                              {-39, 5, -10}, {-34, 15, 6}, {-22, 17, 12}, {-10, 11, 4},  {-6, 4, -12},  {4, 5, -22},   {14, 12, -16},  {13, 14, 0},
                              {2, 9, 12},    {-12, 5, 24}, {-26, 9, 28},  {-37, 13, 33}, {-32, 12, 41}, {-14, 6, 40},  {6, 3, 40},     {24, 3, 38}},
                             true,
                             1200};
    const int N = 420;
    const T::Vector3 up{0, 1, 0};
    struct Frame {
      T::Vector3 p, d, n, side;
    };
    std::vector<Frame> frames;
    for (double i = 0; i <= N; i++) {
      const auto p = rail.getPointAt(util::mod(i / N, 1));
      const auto d = rail.getTangentAt(util::mod(i / N, 1));
      const auto e = rail.getTangentAt(util::mod((i + 5) / N, 1));
      const double turn = d.x * e.z - d.z * e.x; // lean into the bend
      const auto side = T::Vector3().crossVectors(d, up).normalize();
      const auto level = util::smoothstep(util::least(i, N - i), 16, 44); // flat in the station
      const auto n = up.clone().addScaledVector(side, level * util::most(-0.95, util::least(0.95, turn * 4.2))).normalize();
      frames.push_back({.p = p, .d = d, .n = n, .side = T::Vector3().crossVectors(d, n).normalize()});
    }
    const auto beside = [&](double offset, double drop) {
      T::CatmullRomCurve3 c{std::vector<T::Vector3>(), true};
      for (int i = 0; i < N; i++) c.points.push_back(T::Vector3(frames[size_t(i)].p).addScaledVector(frames[size_t(i)].side, offset).addScaledVector(frames[size_t(i)].n, drop));
      return c;
    };
    auto red = T::MeshStandardMaterial({.color = 0xd23a35, .metalness = 0.3, .roughness = 0.45});
    auto white = T::MeshStandardMaterial({.color = 0xf1efe8, .roughness = 0.55});
    for (const auto& [o, d, r] : std::vector{std::array<double, 3>{-0.6, 0, 0.11}, std::array<double, 3>{0.6, 0, 0.11}, std::array<double, 3>{0, -0.5, 0.2}}) {
      auto t = T::Mesh(T::TubeGeometry(beside(o, d), 620, r, 6, true), red);
      t->castShadow = true;
      g.root->add(t);
    }
    auto ties = T::InstancedMesh(T::BoxGeometry(1.3, 0.12, 0.16), white, N / 2);
    T::Matrix4 frame;
    for (double i = 0; i < N; i += 2) {
      const auto f = frames[size_t(i)];
      ties->setMatrixAt(int(i / 2), frame.makeBasis(f.side, f.n, f.d.clone().negate()).setPosition(f.p.clone().addScaledVector(f.n, -0.16)));
    }
    ties->frustumCulled = false;
    g.root->add(ties);
    // Legs wherever nothing else passes underneath.
    for (double i = 0; i < N; i += 10) {
      const T::Vector3 p = frames[size_t(i)].p;
      if (p.y < 3.4) continue;
      bool clear = true;
      util::each(frames, [&](const Frame& f, double j) {
        clear = clear && (util::least(std::abs(i - j), N - std::abs(i - j)) < 12 || f.p.y > p.y || std::hypot(f.p.x - p.x, f.p.z - p.z) > 1.9);
      });
      if (!clear) continue;
      g.box(0xf1efe8, p.x, (p.y - 0.6) / 2, p.z, 0.42, p.y - 0.6, 0.42, steel, round);
      g.box(0x8b8f8c, p.x, 0.3, p.z, 1.4, 0.6, 1.4);
      solid(x + p.x, z + p.z, 1.4, 1.4);
    }
    // The station, with a striped roof.
    solid(x + 32.6, z + 14, 9, 24);
    g.box(0x8a6242, 34, 1.3, 14, 5, 2.6, 24);
    g.box(0xe9e2d2, 34, 2.64, 14, 5.2, 0.1, 24.2);
    for (double i = 0; i < 12; i++) g.box(util::mod(i, 2) ? 0x2f9fb0 : 0xf7efdd, 32, 6.4, 3 + i * 2, 11, 0.22, 2, cloth);
    for (double u : Each{27, 36.6})
      for (double v : Each{3, 14, 25}) g.box(0xf1efe8, u, 3.2, v, 0.3, 6.4, 0.3, steel, round);
    for (double i = 0; i < 24; i++) g.box(0xffdf9a, 37.6, 6.2, 2.5 + i, 0.2, 0.2, 0.2, bulb, ball);
    g.box(0x1a5f78, 37.4, 8, 14, 0.3, 3.2, 20.4);
    board(scene, util::upper(names->coaster), x + 37.6, 8, z + 14, 20, 3, PI / 2, "#1a5f78", "#ffe08a");
    solid(x + 40, z - 24, 4, 4);
    g.box(0xe2433b, 40, 1.5, -24, 3.6, 3, 3.6, steel, soft);
    g.box(0xffe2a0, 41.85, 1.9, -24, 0.06, 1, 1.8, bulb);
    g.finish();
    // The train: it crawls up the lift hill and gravity does the rest.
    const auto shell =
        T::mergeGeometries({T::RoundedBoxGeometry(1.5, 0.62, 2.1, 3, 0.18).translate(0, 0.42, 0), slab(1.3, 0.62, 0.18, 0, 0.98, 0.62), slab(1.3, 0.62, 0.18, 0, 0.98, -0.24)});
    std::vector<T::Geometry> people;
    for (double a : Each{-0.32, 0.32})
      for (double b : Each{0.3, -0.56})
        people.push_back(T::SphereGeometry(0.17, 10, 8).translate(a, 1.42, b)), people.push_back(T::CapsuleGeometry(0.19, 0.32, 3, 8).translate(a, 0.98, b));
    const auto riders = T::mergeGeometries(people);
    const auto cars = util::map(std::vector<double>{0, 1, 2, 3, 4}, [&](double i) {
      auto c = T::Group();
      c->turned = true;
      auto body = T::Mesh(shell, T::MeshStandardMaterial({.color = i ? 0xf3c13a : 0xd23a35, .metalness = 0.2, .roughness = 0.35}));
      body->castShadow = true;
      c->add(body);
      c->add(T::Mesh(riders, T::MeshStandardMaterial({.color = int(util::one({0x7b5540, 0x33567a, 0x9b3f4d, 0x55713f, 0xc9a27a}, i)), .roughness = 0.8})));
      g.root->add(c);
      return c;
    });
    const auto length = rail.getLength();
    double top = 0;
    for (auto& f : frames) top = std::max(top, f.p.y + 1.4);
  struct Run {
    double s = 0, wait = 6, last = UNSET;
  };
  auto run = std::make_shared<Run>();
  const auto show = [=] {
    util::each(cars, [&](const T::Object3D& c, double i) {
      const double t = util::mod((util::mod((run->s - i * 2.35) / length, 1)) + 1, 1), k = util::least(N - 1, std::floor(t * N));
      const auto f = frames[size_t(k)];
      const auto q = frames[size_t(k + 1)];
      const double m = t * N - k;
      auto p = f.p.clone().lerp(q.p, m);
      auto d = f.d.clone().lerp(q.d, m).normalize();
      auto n = f.n.clone().lerp(q.n, m);
      const auto side = T::Vector3().crossVectors(d, n).normalize();
      n.crossVectors(side, d);
      c->quaternion = T::Matrix4().makeBasis(side, n, d.negate()).turn();
      c->position = p.addScaledVector(n, 0.1);
    });
  };
  show();
  const T::Vector3 home{x, 0, z};
  out.train.done = std::make_shared<bool>(false);
  out.train.board = [=, done = out.train.done] {
    run->s = 0;
    run->wait = 2.2;
    *done = false;
    show();
  };
  out.train.ride = [=](T::Camera& cam) {
    const auto turn = cars[0]->quaternion;
    const T::Vector3 head = T::Vector3{0, 1, 0}.applyQuaternion(turn), nose = T::Vector3{0, 0, -1}.applyQuaternion(turn);
    T::Vector3 seat = cars[0]->position + home + head * 1.62 + nose * 0.5;
    cam.position = seat;
    cam.up = head;
    cam.lookAt(seat + nose * 6 + head * -0.8);
    cam.up = {0, 1, 0};
  };
  moving->push_back({.at = {x, z}, .tick = [=, finished = out.train.done](double t) {
                       const double dt = util::clamp(t - util::orElse(run->last, t), 0, 0.1);
                       run->last = t;
                       if (run->wait > 0) {
                         run->wait -= dt;
                         return;
                       }
                       // On the chain up to the first summit; after that height is speed.
                       const double done = run->s / length, y = frames[size_t(std::min(double(N), std::floor(done * N)))].p.y;
                       run->s += dt * (done < 0.235 ? 4.2 : done > 0.93 ? 5 : std::max(5.0, std::sqrt(2 * 9.81 * std::max(0.0, top - y)) * (1 - 0.25 * done)));
                       if (run->s >= length) {
                         run->s = 0;
                         run->wait = 9;
                         *finished = true;
                       }
                       show();
                     }});
};

docks("docks");
docks("docks2");
quayside();
scrap();
buses();
services();
market();
const auto eye = fair();
coaster();
out.update = [=](const T::Vector3& camera, double seconds) {
  eye(seconds);
  for (const auto& m : *moving)
    if (std::hypot(m.at.x - camera.x, m.at.z - camera.z) < 620) m.tick(seconds);
};
return out;
}
