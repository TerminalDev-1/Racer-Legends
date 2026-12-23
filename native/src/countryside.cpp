// Port of countryside.js.
#include "countryside.hpp"

#include "navigation.hpp"
#include "network.hpp"
#include "terrain.hpp"
#include "world.hpp"

using land::height;
// Reusable enamel signs, lit like the rest of the street.
T::Object3D board(const T::Object3D& parent, const std::string& text, double x, double y, double z, double width, double high, double yaw, const std::string& color,
                  const std::string& ink) {
  Canvas c(int(1024), int(util::most(80, util::round((1024 * high) / width))));

  c.fillStyle = color;
  c.fillRect(0, 0, c.width, c.height);
  c.strokeStyle = ink;
  c.lineWidth = 5;
  c.strokeRect(9, 9, 1006, c.height - 18);
  c.fillStyle = ink;
  c.font = "bold " + std::to_string(c.height * 0.62) + "px Arial";
  c.textAlign = "center";
  c.textBaseline = "middle";
  c.fillText(text, 512, c.height * 0.53, 946);
  auto map = T::CanvasTexture(c);

  map->anisotropy = 8;
  auto sign = T::Mesh(T::PlaneGeometry(width, high), T::MeshBasicMaterial({.map = map}));
  sign->position.set(x, y, z);
  sign->rotation.y = yaw;
  sign->still = true;
  parent->add(sign);
  return sign;
}

static void crossing(const Link& edge, const Grouper& group);
void countryside(T::Scene& scene, const Grouper& group, const Random& random, const T::Object3D& street) {
  land::terrain(scene);
  for (const auto& edge : links) {
    // Shared vertices on each cross section keep the tarmac closed on bends.
    std::vector<double> xyz;
    std::vector<double> uv;
    std::vector<unsigned> idx;
    for (unsigned i = 0; i < edge.nodes.size(); i++) {
      const double x = edge.nodes[i].x, z = edge.nodes[i].z;
      for (double side : Each{-1, 1}) {
        xyz.push_back(x - street->position.x), xyz.push_back(street->position.z - z - side * edge.width), xyz.push_back(edge.dir ? -0.018 : -0.006);
        uv.push_back((side * edge.width) / (east + 20)), uv.push_back(x / (south - north + 20));
      }
      const unsigned k = 2 * i;
      if (i) idx.push_back(k - 2), idx.push_back(k - 1), idx.push_back(k), idx.push_back(k), idx.push_back(k - 1), idx.push_back(k + 1);
    }
    auto geo = T::BufferGeometry(xyz, idx, uv).computeVertexNormals();
    auto surface = T::Mesh(geo, street->material());
    surface->receiveShadow = true;
    street->add(surface);
    for (double n = 0; n < double(edge.nodes.size()) - 1; n += 6) {
      const auto origin = edge.nodes[size_t(n)];
      const auto lot = group(origin.x, origin.z);
      for (double j = n; j < util::least(double(edge.nodes.size()) - 1, n + 6); j++) {
        const auto a = edge.nodes[size_t(j)];
        const auto b = edge.nodes[size_t(j + 1)];
        const double x = a.x + 10;
        const double u = x - origin.x, v = (a.z + b.z) / 2 - origin.z;
        const double yaw = -std::atan2(b.z - a.z, 20), length = std::hypot(20, b.z - a.z);
        auto strip = [&](double color, double offset, double y, double h, double w, double len = 0) { lot.box(color, u, y, v + offset, len ? len : length + 0.05, h, w, {}, {}, yaw); };
        if (!edge.dir && divided(x, edge)) {
          strip(0xa8adb1, 0, 0.38, 0.76, 0.55);
          strip(0xe6e1d4, 0, 0.81, 0.1, 0.6);
          strip(0xffc04b, 0, 0.58, 0.14, 0.61, 0.4);
        }
        for (double s : Each{-1, 1}) {
          const bool merge = util::some(links, [&](const auto& r) { return &r != &motorway() && std::abs(r.at(x) - edge.at(x)) < 18 && &r != &edge && x >= r.start && x <= r.end; });
          if (edge.dir && std::abs(edge.at(x) - motorway().at(x)) < 19) continue;
          if (!merge) strip(0xf5f2da, s * (edge.width - 0.45), 0.008, 0.012, 0.14);
          if (!edge.dir)
            for (double d : Each{4.4, 8}) strip(0xf5f4e9, s * d, 0.009, 0.012, 0.14, 6);
          if (x > edge.end - 40 || x < edge.start + 40) continue;
          if (!edge.dir && !merge && divided(x, edge)) {
            strip(0x97a3ab, s * 12.7, 0.72, 0.24, 0.12);
            for (double d : Each{-5, 5}) {
              const double dz = ((b.z - a.z) * d) / 20;
              lot.box(0x55616a, u + d, 0.41, v + dz + s * 12.7, 0.12, 0.82, 0.15);
              lot.box(0xf9fbde, u + d, 0.014, v + dz + s * 11.23, 0.18, 0.04, 0.11);
            }
          }
          const double at = v + s * (edge.width + 3 + random() * 6);
          if (util::some(links, [&](const auto& r) { return &r != &edge && x >= r.start - 12 && x <= r.end + 12 && std::abs(r.at(x) - origin.z - at) < r.width + 6; })) continue;
          if (edge.name.size() && std::abs(x - SHIFT - ((edge.name[0] == 'A') ? 1560 : 1780)) < 25) continue;
          if (util::mod(j, 3) == 0 && !edge.dir)
            lot.lamp(u, v + s * 14, -s);
          else if (region == Region::in)
            lot.palmTree(u, at);
          else
            lot.tree(u, at, -0.09);
          if (util::mod(j, 2) == 0) lot.tree(u + 5, at + s * 7, -0.09);
          for (double k = 0; k < 4; k++) {
            const double depth = 25 + random() * 52;
            const double across = random() * 15;
            if (!util::some(links, [&](const auto& r) { return &r != &edge && x >= r.start - 25 && x <= r.end + 25 && std::abs(r.at(x) - origin.z - at - s * depth) < r.width + 12; }))
              lot.tree(u + across, at + s * depth, height(origin.x + u + across, origin.z + at + s * depth) - 0.15);
          }
          // A hedgerow of separate bushes, and only where the verge is clear.
          if (util::mod(j, 5) == 1)
            for (double k = 0; k < 11; k++) {
              const double bx = u - 14 + k * 2.7, bz = edge.at(origin.x + bx) - origin.z + s * (edge.width + 13 + random());
              if (land::clearance(origin.x + bx, origin.z + bz) > 8) lot.bush(bx, bz, 2.5 + random());
            }
        }
      }
      lot.finish();
    }
  }
  for (const Link* bypass = bypassesBegin(); bypass != bypassesEnd(); bypass++) {
    const Link& edge = *bypass;
    crossing(edge, group);
    for (double dir : Each{1, -1}) {
      const double x = (dir > 0 ? 800 : 2320) + SHIFT;
      const auto z = edge.at(x);
      const auto g = group(x, z);
      for (double side : Each{-1, 1}) g.box(0x566169, 0, 3.3, side * 13, 0.32, 6.6, 0.32);
      g.box(0x455260, 0, 6.6, 0, 0.35, 0.42, 26);
      g.finish();
      const std::string label = dir < 0 ? "Kingston" : edge.west.z == -960 ? "Hampton Court" : "Twickenham";
      board(scene, edge.name + "   •   " + label + "  ↑", x - dir * 0.24, 6.6, z - dir * 6, 12, 2, (-dir * PI) / 2, (edge.name[0] == 'A') ? "#006249" : "#124687");
    }
  }
  for (const auto& [x, dir, label] :
       std::vector{std::tuple{double(800 + SHIFT), double(1), std::string(world->road + std::string(region == Region::uk ? "    Hounslow   ↑" : "    ✈  Airport   ↑"))},
                   std::tuple{double(1080 + SHIFT), double(1),
                              std::string(std::string(laneSign < 0 ? "↖" : "↗") + (region == Region::uk ? "  Country Road   |   Hounslow ↑" : "  Country Road     |     ✈  ↑"))},
                   std::tuple{double(3880 + SHIFT), double(1), region == Region::uk ? std::string("Hounslow    •    High Street ↑") : std::string("✈   ") + world->code + "   •   Terminal 1"},
                   std::tuple{double(4000 + SHIFT), double(-1), std::string(world->road + std::string("    ") + world->city + "  ↑")},
                   std::tuple{double(3660 + SHIFT), double(-1), std::string(std::string(laneSign < 0 ? "↖" : "↗") + "  Country Road     |     City   ↑")},
                   std::tuple{double(895 + SHIFT), double(-1), std::string("City Center   ↑")}}) {
    const auto z = motorway().at(x);
    const auto gantry = group(x, z);
    for (double s : Each{-1, 1}) gantry.box(0x566169, 0, 3.5, 13 * s, 0.34, 7, 0.34);
    gantry.box(0x4c5964, 0, 6.6, 0, 0.34, 0.5, 26);
    gantry.finish();
    board(scene, label, x - dir * 0.25, 6.6, z + dir * laneSign * 6, 12, 2, (-dir * PI) / 2);
  }
}

// The A3 passes below the railway. A bowstring footbridge spans the M3.
static void crossing(const Link& edge, const Grouper& group) {
  const auto rail = (edge.name[0] == 'A');
  const double x = (rail ? 1560 : 1780) + SHIFT;
  const auto g = group(x, edge.at(x));
  ;
  const double steel = 0x384955, concrete = 0xa89f8f;
  for (double s : Each{-1, 1}) {
    for (double z : Each{17, 38, 59}) g.box(concrete, 0, 3.6, s * z, rail ? 6 : 3, 7.2, 1.6);
  }
  if (rail) {
    g.box(steel, 0, 7, 0, 7, 1.5, 156);
    for (double side : Each{-1, 1}) {
      g.box(concrete, side * 3.5, 7.7, 0, 0.4, 0.55, 156);
      for (double i = 0; i < 9; i++) g.box(0x826952, 0, 3.7, side * (78 + i * 6), 9, 7.4 - i * 0.8, 6);
    }
    for (double i = -3; i <= 3; i++) {
      const double z = i * 19;
      g.box(0x273748, 0, 8.24, z, 2.65, 0.95, 18.8);
      g.box(0xf0ece5, 0, 10, z, 3.1, 3.14, 18.6);
      g.box(0x203854, 0, 10.4, z, 3.15, 1.21, 18.65);
      g.box(0x268693, 0, 9.01, z, 3.18, 0.61, 18.7);
      for (double end : Each{-1, 1}) g.box(0xd77839, 0, 9.9, z + end * 6.5, 3.21, 2.87, 1.8);
      for (double j = -2; j <= 2; j++) g.box(0xeae8df, 0, 10.4, z + j * 2.2, 3.18, 1.23, 0.13);
    }
  } else {
    g.box(steel, 0, 7.1, 0, 4, 0.76, 122);
    for (double side : Each{-1, 1}) {
      for (double h : Each{8, 8.6}) g.box(0xdee8e3, side * 1.9, h, 0, 0.1, 0.12, 122);
      for (double j = -30; j <= 30; j++) g.box(steel, side * 1.9, 8, j * 2, 0.1, 1.16, 0.1);
      // Suspend the deck from the parabolic arch.
      for (double j = -18; j <= 18; j++) {
        const double h = 9 * (1 - std::pow(j / 19, 2));
        g.box(steel, side * 2, 7.4 + h / 2, j, 0.11, h, 0.11);
      }
      for (double j = 0; j < 38; j++) g.box(concrete, 0, 7.3 - j * 0.19, side * (61 + j * 0.35), 4, 0.29, 0.38);
    }
    auto arch = T::CatmullRomCurve3();
    for (double i = 0; i < 39; i++) arch.points.push_back(T::Vector3(0, 16.4 - 9 * std::pow((i - 19) / 19, 2), i - 19));
    auto beam = T::TubeGeometry(arch, 48, 0.34, 8, false);
    for (double side : Each{-1, 1}) g.box(0x267e79, side * 2, 0, 0, 1, 1, 1, {}, beam);
  }
  g.finish();
}
