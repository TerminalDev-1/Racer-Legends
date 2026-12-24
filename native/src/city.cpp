// Port of city.js.
#include "city.hpp"
#include "billboard.hpp"
#include "countryside.hpp"
#include "eye.hpp"
#include "facade.hpp"
#include "greenery.hpp"
#include "landmarks.hpp"
#include "mode.hpp"
#include "navigation.hpp"
#include "network.hpp"
#include "sites.hpp"
#include "terminal-floor.hpp"
#include "world.hpp"

static void pond(const Plot& plot, const T::Geometry& round);
static std::string hex(int color) {
  char text[8];
  std::snprintf(text, 8, "#%06x", unsigned(color) & 0xffffffu);
  return text;
}
City city(T::Scene& scene, const T::Mat& pavement, const T::Ref<double>& phase, const T::Ref<T::Vector3>& sunDir, const T::Ref<double>& clock) {
  seedCity(util::one({37, 89, 54, 173}, int(region)));
  const auto random = cityRandom;
  auto street = T::Mesh(T::PlaneGeometry(east + 20, south - north + 20), pavement);
  street->rotation.x = -PI / 2;
  street->position.set(east / 2, 0, (south + north) / 2);
  if (pavement->map) pavement->map->repeat.set((east + 20) / 16, (south - north + 20) / 16);
  street->receiveShadow = true;
  scene.add(street);
  const auto walls = stock.walls = facade(phase, sunDir, clock);
  const auto stone = stock.stone = masonry(phase, sunDir);
  const auto roof = stock.roof = hip();
  const auto bulb = stock.bulb = T::MeshBasicMaterial();
  stock.cube = T::BoxGeometry();
  const Plant canopy = crown(random, clock, phase), palms = palm(random, clock);
  stock.trunk = canopy.trunk, stock.crown = canopy.geometry, stock.leaves = canopy.material;
  stock.palmTrunk = palms.trunk, stock.frond = palms.geometry, stock.fronds = palms.material;
  const auto round = stock.round = T::CylinderGeometry(0.5, 0.5, 1, 14);
  stock.chunks.clear();
  const Grouper group{&scene};
  City town;
  auto& shops = town.shops;
  std::vector<Door> homes;
  std::vector<Lawn> lawns;
  auto& obstacles = town.buildings;
  auto dummy = T::Object3D(T::Group());
  const std::vector<int> palette{0xa89985, 0x7b868f, 0xaaa698, 0x465667, 0xb48368, 0x687b85};
  // Child surfaces share the wet road shader and hide with the reflection plane.
  for (size_t n = 1; n < grids.size(); n++) {
    const auto& g = grids[n];
    const double w = g.east - g.west + 20, h = g.south - g.north + 20;
    auto geo = T::PlaneGeometry(w, h);
    for (size_t i = 0; i < geo->uv.size(); i += 2) geo->uv[i] *= float(w / (east + 20)), geo->uv[i + 1] *= float(h / (south - north + 20));
    auto surface = T::Mesh(geo, pavement);
    surface->position.set((g.east + g.west) / 2 - street->position.x, street->position.z - (g.south + g.north) / 2, 0);
    surface->receiveShadow = true;
    street->add(surface);
  }
  countryside(scene, group, random, street);
  if (region == Region::uk) {
    // Terminal 1 is on Terminal Way, east along the street you start beside.
    // Each sign stands on the near kerb of the traffic it faces: `yaw` 0 is
    // read by drivers heading north, -π/2 heading east, π heading south.
    for (const auto& [x, z, label, yaw] :
         std::vector<std::tuple<double, double, std::string, double>>{std::tuple{double(111), double(34), std::string("✈  Airport   →"), double(0)},
                                                                      std::tuple{double(790), double(-9.5), std::string("✈  Terminal 1   ↘"), double(-PI / 2)},
                                                                      std::tuple{double(849.5), double(-110), std::string("✈  Terminal 1   ↑"), double(PI)},
                                                                      std::tuple{double(830.5), double(190), std::string("✈  Terminal 1   ↑"), double(0)}}) {
      const auto g = group(x, z);
      g.box(0x465963, 0, 2.6, 0, .16, 5.2, .16);
      board(scene, label, x + std::sin(yaw) * .12, 5.95, z + std::cos(yaw) * .12, 7.8, 1.45, yaw, "#16478a");
      g.finish();
    }
  }
  const auto updateTower = skyline(scene, group, round, phase);
  if (region != Region::in && region != Region::pk) {
    board(scene, std::string(world->city) + "    •    " + world->country, 120 + laneSign * 5.5, 5.7, 12, 9, 1.25, 0, "#163f39");
    const auto welcome = group(120, 12);
    welcome.box(0x374141, laneSign * 10, 2.85, 0, .18, 5.7, .18);
    welcome.box(0x374141, laneSign * 5.5, 5.7, -.18, 9, .18, .18);
    welcome.finish();
  } else {
    board(scene, std::string(world->city) + "    •    " + world->country, 109, 3.4, 19, 5, .84, .28, "#163f39");
    const auto welcome = group(109, 19);
    for (double dx : Each{-1.6, 1.6}) welcome.box(0x374141, dx, 1.7, -dx * .29, .09, 3.4, .09);
    welcome.finish();
  }
  const auto quay = waterfront(scene, group, random, street, stone, round);
  for (const auto& [west, east, north, south] : grids) {
    for (double z = north + 60; z < south; z += block) {
      for (double x = west + 60; x < east; x += block) {
        const std::string kind = quarterAt(x, z);
        const Yard* yard = util::find(yards, [&](auto& y) { return y.x == x && y.z == z; });
        if (kind.empty()) yard = nullptr;
        using Gates = std::vector<Gate>;
        const Plot a6 = group(x, z, "",
                              yard                ? yard->gates
                              : kind == "market"  ? Gates{{'e', 0}}
                              : kind == "fair"    ? Gates{{'w', 0}}
                              : kind == "coaster" ? Gates{{'e', 14}}
                                                  : Gates{});
        const auto& root = a6.root;
        bool& clearing = a6.work->clearing;
        clearing = !!yard || kind == "market" || kind == "fair" || kind == "coaster";
        const bool hood = region == Region::uk && hoodBlock(x, z);
        const bool workshop = x == 180 && z == -60;
        const auto park = parkAt(x, z);
        const std::string site = kind.size() ? kind : siteAt(x, z);
        if (site == "terminal") {
          buildSite(site, a6, round, {});
          for (double side : Each{-1, 1})
            for (double k = 0; k < 4; k++) a6.lamp(-49, side * (22 + k * 8), -1);
          a6.finish();
          continue;
        }
        if (site == "lodge") board(scene, "RUNWAY   /   HOTEL", x + 33.2, 27, z, 22, 3.6, PI / 2, "#10445b");
        if (site == "station") board(scene, "SOUTH   STATION", x, 9.8, z + 33.4, 23, 2.1, 0, "#0f4253");
        if (site == "museum") board(scene, "KINGSTON   •   AVIATION MUSEUM", x, 11, z + 5.8, 33, 2.9, 0, "#123857");
        if (!yard) {
          clearing = false;
          a6.box(0x958d83, 0, 0.01, 0, 102, 0.2, 102);
          clearing = kind.size() && kind != "stadium";
        }
        for (double side : Each{-1, 1}) {
          for (double k = -40; k <= 40; k += 40) {
            // Keep the central promenade clear in front of landmark buildings.
            const double post = site.size() && k == 0 ? 18 : k;
            a6.box(0x354049, post, 3.6, side * 50, 0.135, 7.2, 0.135);
            a6.box(0x384454, post, 7.22, side * 51.25, 0.24, 0.13, 2.65);
            a6.box(0xffefbf, post, 7.12, side * 52.25, 0.33, 0.09, 1, bulb);
            if (!workshop || side == 1 || k != 0) {
              // Cast-iron lamp bases and slatted benches along the boulevard.
              a6.box(0x303639, side * 50, 0.39, k == 0 ? 5 : k, 0.31, 0.62, 0.31);
              if (k == 0 && !hood) {
                for (double j = 0; j < 4; j++) a6.box(0x83543a, side * (47.1 + 0.14 * j), 0.57, -6, 0.124, 0.07, 2.3);
                for (double j = 0; j < 3; j++) a6.box(0x906044, side * 47.05, 0.75 + 0.13 * j, -6, 0.06, 0.1, 2.3);
                for (double z0 : Each{-6.9, -5.1}) {
                  a6.box(0x252c30, side * 47.32, 0.33, z0, 0.51, 0.43, 0.08);
                  a6.box(0x252c30, side * 47.02, 0.74, z0, 0.07, 0.72, 0.08);
                }
              }
              a6.lamp(side * 50, k == 0 ? 5 : k, side);
              // Palms line the two avenues nearest the sea.
              if (region == Region::in || (region == Region::pk && x + side * 60 <= 120)) {
                a6.palmTree(side * 48, k + 7);
                a6.palmTree(side * 48, k - 13);
              } else {
                a6.tree(side * 48, k + 7);
                if (k) a6.tree(side * 48, k - 13);
              }
              if (!hood) a6.furniture(side, k);
            }
            if (site.empty() || k) a6.tree(k + 4, side * 48);
          }
          if (yard) continue;
          clearing = false;
          a6.box(0xded6c7, side * 50.8, 0.12, 0, 0.35, 0.04, 102);
          a6.box(0xded6c7, 0, 0.12, side * 50.8, 102, 0.04, 0.35);
          clearing = kind.size() && kind != "stadium";
        }
        if (site.size()) {
          if (site != "civic" && (kind.empty() || kind == "stadium"))
            buildSite(site, a6, round, [&](double u, double v, double w, double l) { return obstacles.push_back({.x = x + u, .z = z + v, .w = w / 2 + .3, .l = l / 2 + .3}); });
        } else if (hood) {
          util::append(homes, buildHouses(scene, x, z, a6, stone, roof, bulb, round,
                                          [&](double u, double v, double w, double l) { obstacles.push_back({x + u, z + v, w / 2 + 0.3, l / 2 + 0.3}); }));
        } else if (park) {
          const bool lake = util::some(lakes, [&](const auto& l) { return l.x == x && l.z == z; });
          for (double u : Each{-23, 23})
            for (double v : Each{-23, 23}) {
              a6.box(0x3d4f26, u, 0.12, v, 43, 0.05, 43);
              lawns.push_back({.x = x + u, .z = z + v, .w = 43, .l = 43, .y = 0.145, .pond = lake ? std::optional<P>(P{x, z}) : std::nullopt});
            }
          if (lake) {
            pond(a6, round);
            for (double v : Each{-11, 0, 11}) obstacles.push_back({.x = x, .z = z + v, .w = v ? 48. : 60., .l = 17});
          }
          for (double j = 0; j < 48; j++) {
            const double u = random() * 84 - 42, v = random() * 84 - 42;
            if (!lake || std::hypot(u / 36, v / 27) > 1.06) a6.tree(u, v);
          }
        } else {
          const bool historic = region == Region::uk   ? (x < 300 || (z > 0 && x < 720)) && !(x < -600 && z < -900 && util::mod(x + z, 240) == 0)
                                : region == Region::pk ? x < 420
                                                       : std::hypot(x - 600, z - 120) < 112;
          // Kingston has a second cluster of towers on the east side, at Eden Walk.
          const double density = util::most(std::exp(-std::hypot(x - 360, z + 360) / 210), region == Region::uk ? 0.8 * std::exp(-std::hypot(x - 1080, z + 180) / 190) : 0);
          for (double i = -1; i <= 1; i++)
            for (double j = -1; j <= 1; j++) {
              if (i == 0 && j == 0) continue;
              if (region == Region::uk && x == 60 && z == -60 && i == 1 && j == 1) {
                obstacles.push_back({.x = 90, .z = -30, .w = 6, .l = 6});
                continue;
              }
              if (workshop && i == -1 && j == 0) {
                garage(scene, a6, bulb);
                obstacles.push_back({.x = 151, .z = -60, .w = 13, .l = 14.5});
                continue;
              }
              double u = i * 30, v = j * 30, w = 22 + random() * 7, l = 23 + random() * 6;
              double h = historic ? 3.45 * (3 + std::floor(random() * 2)) : 3.45 * std::floor(2 + std::pow(random(), 2) * (8 + density * 32));
              double color =
                  historic ? util::one({world->stone, 0xad7252, 0x944936, 0xd5b594}, std::floor(random() * 4)) : palette[size_t(std::floor(random() * double(palette.size())))];
              if (region == Region::us) h *= 2.6;
              if (region == Region::in) {
                h *= 1.45;
                color = random() < .5 ? world->stone : 0xe8e1d3;
              }
              // The player's own building: twelve pale floors with balconies.
              const int lived = i ? shopStyle(x + i * 60, z + v, i) : 0;
              const bool residence = lived == HOME || lived == FLATS;
              const double floors = lived == HOME ? 12 : 7;
              if (residence) {
                h = 3.45 * floors;
                color = lived == HOME ? 0xd9cdb8 : util::one({0xa8684c, 0xc7b79a, 0x8d9aa2}, util::mod(std::abs((x + z) / 60 + j), 3));
              }
              a6.box(color, u, h / 2, v, w, h, l, walls);
              obstacles.push_back({.x = x + u, .z = z + v, .w = w / 2 + 0.38, .l = l / 2 + 0.38});
              a6.box(0x51565e, u, h + 0.16, v, w + 0.5, 0.32, l + 0.5);
              if (x == 180 && z == -60 && i == -1 && j == 1)
                roastBoard(root, u, h + 0.32, v + l / 2 - 4.5);
              else if (anthropic && i == -1 && j == 1 && roastExtra(x, z) > 0)
                roastBoard(root, u, h + 0.32, v + l / 2 - 4.5, roastExtra(x, z), 0);
              if (region == Region::in && !residence) {
                // Projecting sunshades and stepped pastel parapets along the sea.
                const auto accent = util::one({0x28787b, 0xc16c46, 0x6278a4, 0xb18844}, util::mod(std::abs((x + z) / 120 + i + j), 4));
                for (double floor = 1; floor <= util::least(9, h / 3.45); floor += 2) {
                  const double y = floor * 3.45;
                  a6.box(0xffefd2, u, y, v, w + 1.4, .26, l + 1.4);
                  a6.box(accent, u, y - .19, v, w + 1.1, .14, l + 1.1);
                }
                if (i)
                  for (double a : Each{-1, 0, 1}) a6.box(accent, u + i * (w / 2 + .26), h * .5 + 2.6, v + a * 1.2, .45, h - 2, .52);
                a6.box(0x37393c, u + 5, h + 1.6, v - 5, 3.2, 3.2, 3.2, stone, round);
              }
              if (historic && region == Region::pk) {
                // Lahori brick terraces with shaded timber bays and pierced parapets.
                const double wood = 0x49322a;
                for (double a = -10; a <= 10; a += 2) a6.box(world->stone, u + a, h + .96, v, 1.2, 1.6, l);
                for (double y = 3.45; y < h; y += 3.45) {
                  a6.box(0xe8be83, u, y, v, w + .9, .3, l + .9);
                  if (i)
                    for (double a : Each{-7, 7}) {
                      const double front = u + i * (w / 2 + .54);
                      a6.box(wood, front, y + 1.3, v + a, 1.4, 2.4, 4.6);
                      for (double k = -1; k <= 1; k++) a6.box(0x47726d, front + i * .72, y + 1.4, v + a + k * 1.4, .1, 1.6, 1.1);
                      a6.box(0x743a2a, front, y + 2.6, v + a, 2.1, .3, 5.2);
                    }
                }
              } else if (historic) {
                if (region == Region::uk) {
                  for (double side : Each{-1, 1}) {
                    a6.box(0x804734, u + side * 8, h + 2, v, 1.6, 5.6, 1.7);
                    a6.box(0x543a2e, u + side * 8, h + 4.9, v, 1.85, .23, 2);
                  }
                  for (double y = 6.9; y <= h; y += 3.45) a6.box(0xf2dfbb, u, y, v, w + .52, .24, l + .52);
                }
                if (region != Region::pk)
                  a6.box(0x4a4d55, u, h + 0.3, v, w + 0.9, 4.1, l + 0.9, stone, roof);
                else
                  for (double tier = 0; tier < 6; tier++) a6.box(0x8d483a, u, h + 0.55 + tier * 0.45, v, w - tier * 1.7, 0.48, l - tier * 2);
              } else {
                a6.box(0x737c81, u, h + 1, v, w * 0.4, 2, l * 0.36);
                // Parapet, plant and ducting keep skylines from ending flat.
                for (double s : Each{-1, 1}) {
                  a6.box(0x6d7276, u + s * (w / 2 + 0.1), h + 0.62, v, 0.3, 0.95, l + 0.5);
                  a6.box(0x6d7276, u, h + 0.62, v + s * (l / 2 + 0.1), w + 0.5, 0.95, 0.3);
                }
                const double units = 2 + std::floor(random() * 3);
                for (double q = 0; q < units; q++) {
                  const double a = u + (random() - 0.5) * w * 0.74, b = v + (random() - 0.5) * l * 0.74;
                  a6.box(0xaeb4b7, a, h + 0.95, b, 1.9, 1.2, 1.5);
                  a6.box(0x3b4145, a, h + 1.57, b, 1.2, 0.1, 1.2, stone, round);
                }
                if (h < 32 && random() < 0.4) {
                  const double a = u + w * 0.3, b = v - l * 0.28;
                  a6.box(0x7b573c, a, h + 4, b, 2.6, 3, 2.6, stone, round);
                  a6.box(0x4f4137, a, h + 5.65, b, 2.8, 0.3, 2.8, stone, round);
                  for (const auto& [p, q] :
                       std::vector{std::array<double, 2>{-0.8, -0.8}, std::array<double, 2>{0.8, -0.8}, std::array<double, 2>{-0.8, 0.8}, std::array<double, 2>{0.8, 0.8}})
                    a6.box(0x2f3437, a + p, h + 1.4, b + q, 0.12, 2.6, 0.12);
                }
              }
              a6.box(0x313e49, u, 3.56, v, w + 1.8, 0.32, l + 1.8);
              a6.box(0xffd69b, u, 3.38, v, w + 1.45, 0.06, l + 1.45, bulb);
              if (i != 0) {
                const double avenue = x + i * 60;
                const auto style = shopStyle(avenue, z + v, i);
                // Recessed glass doors, aluminum jambs and projecting canopies.
                const double front = u + i * (w / 2 + 0.13);
                a6.box(0x142b38, front, 1.43, v, 0.22, 2.72, 2.96);
                for (double sign : Each{-1, 1}) {
                  a6.box(0x8b939a, front + i * 0.13, 1.41, v + sign * 1.45, 0.12, 2.66, 0.08);
                  a6.box(0xbec6c6, front + i * 0.18, 1.3, v + sign * 0.15, 0.08, 0.76, 0.045);
                  a6.box(0x3b4b55, front + i * 0.15, 1.42, v + sign * 0.034, 0.08, 2.7, 0.04);
                }
                a6.box(0x263039, front + i * 1.03, 2.99, v, 2.18, 0.18, 4.9);
                a6.box(0xffc986, front + i * 2.08, 2.9, v, 0.05, 0.046, 4.8, bulb);
                shops.push_back({.avenue = avenue, .x = x + u + i * (w / 2 + 1.01), .z = z + v, .side = i, .style = style});
                a6.box(0x202830, u + i * (w / 2 + 0.92), 3.6, v, 0.16, 1.03, 8.6);
                if (isChain(style)) {
                  // A painted band across the whole front, lit windows with the
                  // stock in them, posters and a sign that sticks out.
                  const Business& chain = businesses[size_t(style)];
                  const double color = chain.color, tone = chain.band.size() ? double(std::stoi(chain.band.substr(1), nullptr, 16)) : color, face = u + i * (w / 2 + 0.94);
                  a6.box(tone, face, 3.62, v, 0.14, 1.28, l + 1.7);
                  a6.box(0xe9ecef, face + i * 0.05, 2.95, v, 0.12, 0.07, l + 1.7);
                  a6.box(color, face + i * 0.75, 4.75, v + l * 0.42, 1.5, 1.2, 0.16);
                  a6.box(0xf2f4f5, face + i * 0.75, 4.75, v + l * 0.42, 1.28, 0.98, 0.18);
                  a6.box(color, face + i * 0.75, 4.75, v + l * 0.42, 1.05, 0.5, 0.2);
                  // Something on the pavement to walk past.
                  a6.box(color, front + i * 3.1, 0.62, v + 3.6, 0.07, 1, 0.66);
                  a6.box(0xf4f1ea, front + i * 3.1, 0.66, v + 3.6, 0.08, 0.72, 0.54);
                }
                if (style == JEWELER) {
                  // Brass around the door, and two lit windows full of gold.
                  for (double sign : Each{-1, 1}) {
                    a6.box(0xd2a64c, front + i * 0.16, 1.45, v + sign * 1.62, 0.16, 2.9, 0.2);
                    a6.box(0x0d1420, front, 1.5, v + sign * 3.1, 0.24, 1.9, 2.2);
                    a6.box(0xffdf9a, front + i * 0.14, 0.78, v + sign * 3.1, 0.05, 0.07, 2, bulb);
                    for (double q = -2; q <= 2; q++) {
                      // Necks of velvet with a chain of gold, between ring stands.
                      const double at = v + sign * 3.1 + q * 0.4, out = front + i * 0.2;
                      if (util::mod(q, 2) == 0) {
                        a6.box(0xe9dfca, out, 1.06, at, 0.1, 0.4, 0.2, stone, round);
                        a6.box(0xe9dfca, out, 1.32, at, 0.07, 0.16, 0.09, stone, round);
                        a6.box(0xf2c14e, out + i * 0.03, 1.2, at, 0.1, 0.035, 0.2, stone, round);
                        a6.box(0x9fe8ff, out + i * 0.06, 1.1, at, 0.05, 0.07, 0.05, bulb);
                      } else {
                        a6.box(0xe9dfca, out, 0.93, at, 0.09, 0.2, 0.09, stone, round);
                        a6.box(0xf2c14e, out, 1.06, at, 0.1, 0.06, 0.1, stone, round);
                      }
                    }
                  }
                  a6.box(0xd2a64c, front + i * 0.16, 2.86, v, 0.16, 0.14, 3.5);
                }
                if (residence) {
                  // A wider canopy over a warm lobby, planters, and balconies.
                  for (double sign : Each{-1, 1}) {
                    a6.box(0x6b5330, front + i * 0.12, 1.5, v + sign * 0.74, 0.02, 2.3, 1.2, bulb);
                    a6.box(0x2d4a3a, front + i * 0.135, 0.95, v + sign * 0.95, 0.02, 1.1, 0.22);
                  }
                  a6.box(0x17464a, front + i * 1.6, 3.12, v, 3.3, 0.16, 6.4);
                  // A pale ceiling with six small lamps let into it.
                  a6.box(0xd8cdb6, front + i * 1.6, 3.02, v, 3, 0.03, 6);
                  for (double out : Each{0.8, 2.4})
                    for (double along : Each{-2, 0, 2}) a6.box(0xffd79a, front + i * out, 3, v + along, 0.2, 0.03, 0.2, bulb);
                  for (double sign : Each{-1, 1}) {
                    a6.box(0xc9a25a, front + i * 3.05, 1.52, v + sign * 2.95, 0.1, 3.04, 0.1);
                    a6.box(0x3a4145, front + i * 0.75, 0.42, v + sign * 2.35, 0.8, 0.62, 0.8);
                    a6.box(0x55793f, front + i * 0.75, 1.02, v + sign * 2.35, 0.8, 0.72, 0.8, stone, round);
                    a6.box(0xffe3b0, front + i * 0.14, 1.6, v + sign * 2.2, 0.06, 1.9, 0.5, bulb);
                  }
                  for (double floor = 2; floor < floors; floor++)
                    for (double q : Each{-1, 0, 1}) {
                      const double bay = v + q * l * 0.3, deck = floor * 3.45 + 0.08;
                      a6.box(0xeae4d8, front + i * 0.75, deck, bay, 1.5, 0.16, l * 0.24);
                      a6.box(0x8fb0b8, front + i * 1.46, deck + 0.55, bay, 0.05, 0.86, l * 0.24);
                      a6.box(0x4b4f52, front + i * 1.46, deck + 1.01, bay, 0.08, 0.06, l * 0.24);
                      if (util::mod(floor + q, 3) == 0) a6.box(0x55793f, front + i * 1.05, deck + 0.42, bay + l * 0.08, 0.5, 0.65, 0.5, stone, round);
                    }
                }
                // Vary the depth and profile of the street-facing elevations.
                if (!historic && !residence && util::mod(style, 3) == 0) {
                  for (double floor = 2; floor * 3.45 < h; floor += 2) a6.box(0x737b80, u + i * (w / 2 + 0.32), floor * 3.45, v, 0.72, 0.18, l - 0.4);
                } else if (!historic && !residence && util::mod(style, 3) == 1) {
                  for (double q = -2; q <= 2; q++) a6.box(0x58616b, u + i * (w / 2 + 0.18), h * 0.5 + 1.9, v + q * l * 0.18, 0.4, h - 3.6, 0.18);
                }
                for (double s : Each{-1, 1}) a6.box(historic ? 0xb9a98c : 0x596066, u + i * (w / 2 + 0.02), 1.7, v + s * (l / 2 - 0.25), 0.3, 3.4, 0.56);
              }
              if (j != 0) {
                for (double s : Each{-1, 1}) a6.box(historic ? 0xb9a98c : 0x596066, u + s * (w / 2 - 0.25), 1.7, v + j * (l / 2 + 0.02), 0.56, 3.4, 0.3);
              }
              if (h > 15 && j != 0) {
                const double count = util::least(9, std::floor(h / 6.9));
                for (double tier = 1; tier < count; tier++) {
                  const double fy = tier * 6.9;
                  const double bz = v + j * (l / 2 + 0.57);
                  a6.box(0x9a9fa1, u, fy, bz, w * 0.68, 0.21, 1.23);
                  a6.box(0x354957, u, fy + 0.59, bz + j * 0.54, w * 0.68, 0.87, 0.055);
                  a6.box(0xb4b9be, u, fy + 1.04, bz + j * 0.54, w * 0.7, 0.064, 0.075);
                }
              }
              if (h > 38) {
                a6.box(0x465366, u, h + 5, v, 0.18, 10, 0.18);
                a6.box(0xff4427, u, h + 10, v, 0.36, 0.4, 0.36, bulb);
              }
            }
        }
        a6.finish();
      }
    }
  }
  Civic halls = civic(scene, group, round);
  town.screen = halls.screen;
  util::append(obstacles, halls.solid);
  const Solid4 solid = [&](double x, double z, double w, double l) { obstacles.push_back({x, z, w / 2 + 0.3, l / 2 + 0.3}); };
  town.quarter = southQuarter(scene, group, round, phase, solid);
  town.track = speedwayScene(scene, group, round, clock, phase, solid);
  // One instanced draw for fascia lettering across all the shops.
  const int rows = int(businesses.size()) + 2;
  Canvas pen(1024, 128 * rows);
  std::vector<std::string> names{"STATION  COFFEE", "N O R T H   B A N K", "CEDAR  HOTEL", "FRESH  MARKET",   "A T L A S",
                                 "BAY  PHARMACY",   "PORT   GOODS",        "K I N O",      "CROWN  JEWELERS", "BAYVIEW  APARTMENTS"};
  std::vector<std::string> colors{"#193c37", "#192a41", "#44312b", "#763027", "#282b32", "#14534e", "#243a55", "#633632", "#0e1524", "#17464a"};
  // Homes sit in the tenth row, between the jeweler and the chains.
  const auto rowOf = [&](int style) { return style == FLATS ? rows - 1 : style == HOME ? 9 : isChain(style) ? style + 1 : style; };
  std::string wide;
  for (char c : util::upper(flats)) wide += c == ' ' ? std::string("   ") : std::string(1, c);
  names.resize(size_t(rows - 1)), names.push_back(wide);
  colors.resize(size_t(rows)), colors.back() = "#2a3640";
  util::each(names, [&](const auto& name, double i) {
    if (name.empty()) return;
    pen.fillStyle = colors[size_t(i)];
    pen.fillRect(0, i * 128, 1024, 128);
    pen.font = util::mod(i, 2) ? "600 66px Arial" : "bold 70px Georgia";
    pen.fillStyle = util::mod(i, 3) ? "#f7f0df" : "#ffd697";
    pen.textAlign = "center";
    pen.fillText(name, 512, i * 128 + 88, 925);
  });
  util::each(businesses, [&](const Business& b, double index) {
    const int style = int(index);
    if (!isChain(style)) return;
    const double y = rowOf(style) * 128;
    pen.fillStyle = b.band.size() ? b.band : hex(int(b.color));
    pen.fillRect(0, y, 1024, 128);
    pen.save();
    pen.beginPath();
    pen.rect(0, y, 1024, 128);
    pen.clip();
    // Their panels are wider than the rest, so the type is drawn narrower.
    pen.translate(512, y + 101);
    pen.scale(0.94, 1.12);
    pen.font = b.font;
    pen.fillStyle = b.ink;
    pen.fillText(b.sign, 0, 0, 1040);
    pen.restore();
  });
  auto map = T::CanvasTexture(pen);

  map->anisotropy = 8;
  auto panels = T::PlaneGeometry(8.56, 1);
  std::vector<float> lines;
  for (auto& shop : shops) lines.push_back(float(rows - 1 - rowOf(shop.style)));
  panels->extra.push_back({"row", 1, lines, true});
  auto lettering = T::MeshBasicMaterial({.map = map});
  lettering->onBeforeCompile = [=](T::Shader& shader) {
    shader.vertexShader =
        "attribute float row;\n" + T::replaced(shader.vertexShader, "#include <uv_vertex>", "#include <uv_vertex>\n vMapUv.y=(row+.035+.93*vMapUv.y)/" + T::fixed(rows, 1) + ";");
  };
  auto fronts = T::InstancedMesh(panels, lettering, int(shops.size()));
  util::each(shops, [&](const Door& shop, double k) {
    const auto [x, z, side] = std::tuple{shop.x, shop.z, shop.side};
    const int style = shop.style;
    const auto chain = isChain(style);
    dummy->position.set(x + (chain ? side * 0.02 : 0), chain ? 3.64 : 3.6, z);
    dummy->rotation.y = (side * PI) / 2;
    dummy->scale.set(chain ? 1.42 : 1, chain ? 1.14 : 1, 1);
    dummy->updateMatrix();
    fronts->setMatrixAt(int(k), dummy->matrix);
  });
  scene.add(fronts);
  // These have signs of their own.
  util::append(shops, halls.doors), util::append(shops, homes);
  std::function<void(double)> eye;
  if (region == Region::uk) eye = kingstonEye(scene, 1020, -540, phase);
  signs(scene);
  // The new quarter has its names on the buildings.
  limits(scene);
  for (const auto& [name, at] : places) {
    if (name == "Garage" || name == "Airport" || name == "Big Ben" || name == ::names->speedway || util::some(quarter, [&](auto& q) { return q.name == name; })) continue;
    const double x = at.x, z = at.z;
    Canvas ctx(512, 100);
    ctx.fillStyle = hex(world->paint);
    ctx.fillRect(0, 0, 512, 100);
    ctx.strokeStyle = "#fff";
    ctx.lineWidth = 4;
    ctx.strokeRect(5, 5, 502, 90);
    ctx.font = "bold 62px Arial";
    ctx.fillStyle = "white";
    ctx.textAlign = "center";
    ctx.fillText(name, 256, 72, 475);
    auto map = T::CanvasTexture(ctx);

    auto sign = T::Mesh(T::BoxGeometry(6, 1.18, 0.12), T::MeshBasicMaterial({.map = map}));
    sign->position.set(x + laneSign * 7, 5, z - 10);
    scene.add(sign);
    auto pole = T::Mesh(T::BoxGeometry(0.13, 5, 0.13), T::MeshLambertMaterial({.color = 0x525659}));
    pole->position.set(x + laneSign * 9.6, 2.5, z - 10);
    scene.add(pole);
  }
  const auto blades = grass(scene, lawns, clock);
  std::unordered_map<int, std::vector<Block4>> lots;
  const auto lot = [](double x, double z) { return int(std::floor(x / block) * 1000 + std::floor(z / block)); };
  for (const auto& b : obstacles) lots[lot(b.x, b.z)].push_back(b);
  // Streets, pavements, the promenades on both banks, bridges and the upper
  // part of every ramp.
  const auto dry = [=](double x, double z) {
    if (x > -14.2) return inside(util::most(x, -8), z, 0.35);
    if (x > -225.8) return bridgeAt(x, z, 0.35) || (slipAt(x, z, 0.4) ? slipAt(x, z, 0.4)->along : 99) < 11;
    return inside(util::least(x, -232), z, 0.35);
  };
  town.street = street;
  town.quay = quay;
  town.walkable = [=](double x, double z) {
    if (region == Region::uk ? x >= entrance && x < entrance + 96 && std::abs(z - aisle) < 48 : x >= entrance - 8) return terminalFloor(x, z);
    if (!dry(x, z)) return false;
    const auto here = lots.find(lot(x, z));
    return here == lots.end() || !util::some(here->second, [&](const Block4& b) { return std::abs(x - b.x) < b.w && std::abs(z - b.z) < b.l; });
  };
  const auto chunks = stock.chunks;
  town.update = [=, look = halls.update, south = town.quarter.update](const T::Vector3& camera, double seconds, bool economy, double hour) {
    blades(camera, !economy);
    look(camera);
    if (eye) eye(seconds);
    south(camera, seconds);
    if (updateTower) updateTower(camera, hour, economy);
    const double night = std::max(0.0, -phase->value);
    bulb->color.setScalar(1.1 + night * 3.25);
    lettering->color.setScalar(0.8 + night * 0.56);
    for (const auto& root : chunks) {
      const double distance = std::hypot(root->position.x - camera.x, root->position.z - camera.z);
      const bool tall = root->name == "tall";
      root->visible = distance < (tall ? 1500 : economy ? 264 : 540);
      if (!root->visible) continue;
      for (const auto& batch : root->children) {
        batch->visible = tall || !batch->detail || distance < (economy ? 154 : batch->small ? 240 : 290);
        // Small things only throw a shadow in the sharp layer near the camera.
        batch->castShadow = batch->materials.size() && batch->material() != bulb && distance < (batch->detail ? (batch->small ? 210 : 128) : 330);
      }
    }
  };
  return town;
}

// A park lake with a stone edge, lily pads and a little jetty.
static void pond(const Plot& plot, const T::Geometry& round) {
  static const auto PEBBLE = T::SphereGeometry(0.5, 9, 6);
  static const auto POND = T::MeshStandardMaterial({.color = 0x1d4a4c, .metalness = 0.35, .roughness = 0.05});
  const auto shore = [&](double a, double grow = 0) {
    const double k = 1 + 0.07 * std::sin(a * 3 + 0.6) + 0.05 * std::sin(a * 5 + 2);
    return std::pair{std::cos(a) * (31 * k + grow), std::sin(a) * (22 * k + grow)};
  };
  T::Shape shape;
  for (int i = 0; i < 96; i++) {
    const auto [u, v] = shore(i / 96.0 * PI * 2);
    i ? shape.lineTo(u, v) : shape.moveTo(u, v);
  }
  auto water = T::Mesh(T::ShapeGeometry(shape).rotateX(PI / 2).rotateX(PI), POND);
  water->position.y = 0.21;
  water->receiveShadow = true;
  plot.root->add(water);
  for (double i = 0; i < 110; i++) {
    const double a = (i / 110) * PI * 2;
    const auto [u, v] = shore(-a, 0.35);
    const double s = 1.5 + 0.5 * std::sin(i * 7.3);
    plot.box(util::one({0x8f8a7e, 0x9d978a, 0x7f7b71}, util::mod(i, 3)), u, 0.2, v, s * 1.15, 0.62, s, {}, PEBBLE);
  }
  for (double i = 0; i < 26; i++) {
    const double a = i * 2.4;
    const auto [u, v] = shore(-a, -3.2 - (util::mod(i, 4)) * 0.9);
    plot.box(util::mod(i, 5) ? 0x4d8a3c : 0x5f9c48, u, 0.225, v, 0.9 + (util::mod(i, 3)) * 0.25, 0.02, 0.9 + (util::mod(i, 3)) * 0.25, {}, round);
    if (util::mod(i, 5) == 0) plot.box(0xf2c6d8, u, 0.3, v, 0.24, 0.14, 0.24, {}, round);
  }
  for (double i = 0; i < 26; i++) plot.box(util::mod(i, 2) ? 0x8a6a48 : 0x7d5f40, 0, 0.62, 30 - i * 0.62, 3, 0.09, 0.56);
  for (double s : Each{-1.45, 1.45})
    for (double i = 0; i < 6; i++) plot.box(0x5c4630, s, 0.7, 29.6 - i * 3, 0.2, 1.5, 0.2, {}, round);
}
