// Port of landmarks.js.
#include "landmarks.hpp"

#include "clock-tower.hpp"
#include "navigation.hpp"
#include "network.hpp"
#include "world.hpp"

static T::Mat paint(int width, int height, const std::function<void(Canvas&)>& draw) {
  Canvas canvas(width, height);
  draw(canvas);
  return T::MeshBasicMaterial({.map = T::CanvasTexture(canvas, true, 4), .alphaTest = 0.4});
}
void signs(T::Scene& scene) {
  const auto face = paint(256, 256, [&](Canvas& c) {
    c.fillStyle = "#c5251e";
    c.lineWidth = 8;
    c.strokeStyle = "white";
    c.beginPath();
    for (double j = 0; j < 8; j++) {
      const double a = ((j + 0.5) * PI) / 4;
      c.lineTo(128 + 123 * std::cos(a), 128 + 123 * std::sin(a));
    }
    c.closePath();
    c.fill();
    c.stroke();
    c.fillStyle = "white";
    c.font = "bold 71px Arial";
    c.textAlign = "center";
    c.fillText("STOP", 128, 153, 199);
  });
  std::vector<P> posts;
  T::Object3D dummy = T::Dummy();
  for (const auto& a1 : grids) {
    const auto west = a1.west;
    const auto east = a1.east;
    const auto north = a1.north;
    const auto south = a1.south;
    for (double x = west; x <= east; x += block)
      for (double z = north; z <= south; z += block) {
        for (double i = 0; i < 4; i++) {
          const double yaw = (i * PI) / 2;
          const double u = util::round(std::sin(yaw)), v = util::round(std::cos(yaw));
          if (x + u * block < west || x + u * block > east || z + v * block < north || z + v * block > south) continue;
          if (!stopSigned(x, z)) continue;
          posts.push_back({.x = x + u * 13 + v * laneSign * 9.4, .z = z + v * 13 - u * laneSign * 9.4, .yaw = yaw});
        }
      }
  }
  auto pole = T::InstancedMesh(T::BoxGeometry(0.07, 2.6, 0.07), T::MeshStandardMaterial({.color = 0x818790}), double(posts.size()));
  auto sign = T::InstancedMesh(T::PlaneGeometry(1.18, 1.18), face, double(posts.size()));
  util::each(posts, [&](const auto& a2, int i) {
    const auto x = a2.x;
    const auto z = a2.z;
    const auto yaw = a2.yaw;
    dummy->rotation.y = yaw;
    dummy->position.set(x, 1.3, z);
    dummy->updateMatrix();
    pole->setMatrixAt(i, dummy->matrix);
    dummy->position.y = 2.58;
    dummy->translateZ(0.06);
    dummy->updateMatrix();
    sign->setMatrixAt(i, dummy->matrix);
  });
  scene.add(pole);
  scene.add(sign);
}
// A speed limit sign after every junction, for each direction of travel.
void limits(T::Scene& scene) {
  std::map<int, std::vector<P>> faces;
  std::vector<P> posts;
  T::Object3D dummy = T::Dummy();
  for (const auto& a3 : grids) {
    const auto west = a3.west;
    const auto east = a3.east;
    const auto north = a3.north;
    const auto south = a3.south;
    for (double x = west; x <= east; x += block)
      for (double z = north; z <= south; z += block)
        for (double i = 0; i < 4; i++) {
          const double yaw = (i * PI) / 2, u = -util::round(std::sin(yaw)), v = -util::round(std::cos(yaw));
          const P next{.x = x + u * block, .z = z + v * block};
          if (next.x < west || next.x > east || next.z < north || next.z > south) continue;
          // On the near kerb, facing the cars that just came through.
          const P post{.x = x + u * 30 - v * laneSign * 9.1, .z = z + v * 30 + u * laneSign * 9.1, .yaw = yaw};
          const auto limit = limitAt({.x = x + u * 30, .z = z + v * 30, .yaw = yaw});

          faces[int(limit)].push_back(post);
          posts.push_back(post);
        }
  }
  for (const auto& edge : links) {
    for (double dir : edge.dir ? std::vector<double>{double(edge.dir)} : std::vector<double>{-1, 1}) {
      const auto positions = util::map(edge.name.size() ? std::vector<double>{780, 935, 1600, 2190, 2320}
                                     : edge.dir       ? std::vector<double>{1370, 2310, 3330}
                                                      : std::vector<double>{780, 935, 1600, 2600, 3150, 3940, 4110},
                                     [&](double x) { return x + SHIFT; });
      for (const auto& x : positions) {
        const auto z = edge.at(x);
        const double yaw = std::atan2(-dir, z - edge.at(x + dir));
        const P post{.x = x, .z = z + dir * laneSign * (edge.width + 1.1), .yaw = yaw};
        const auto limit = limitAt({.x = x, .z = z + dir * laneSign * edge.lanes[size_t(0)], .yaw = yaw});

        faces[int(limit)].push_back(post);
        posts.push_back(post);
      }
    }
  }
  auto steel = T::MeshStandardMaterial({.color = 0x818790});
  auto pole = T::InstancedMesh(T::BoxGeometry(0.08, 3.2, 0.08), steel, double(posts.size()));
  auto back = T::InstancedMesh(region == Region::us ? T::BoxGeometry(1.2, 1.5, 0.04) : T::CircleGeometry(0.6, 32).rotateY(PI), steel, double(posts.size()));
  const auto put = [&](const T::Object3D& mesh, int i, const auto& a4, double y, double out) {
    const auto x = a4.x;
    const auto z = a4.z;
    const auto yaw = a4.yaw;
    dummy->rotation.y = yaw;
    dummy->position.set(x, y, z);
    dummy->translateZ(out);
    dummy->updateMatrix();
    mesh->setMatrixAt(i, dummy->matrix);
  };
  util::each(posts, [&](const auto& post, int i) {
    put(pole, i, post, 1.6, 0);
    put(back, i, post, 2.55, 0.06);
  });
  scene.add(pole);
  scene.add(back);
  for (const auto& face_ : faces) {
    const int limit = face_.first;
    const auto& list = face_.second;
    const auto face = paint(256, 320, [&](Canvas& c) {
      if (region != Region::us) {
        c.scale(1, 1.25);
        c.fillStyle = "white";
        c.beginPath();
        c.arc(128, 128, 115, 0, 2 * PI);
        c.fill();
        c.lineWidth = 22;
        c.strokeStyle = "#d11728";
        c.stroke();
        c.fillStyle = "#101216";
        c.font = "bold 130px Arial";
        c.textAlign = "center";
        c.fillText(std::to_string(limit), 128, 172, 175);
        return;
      }
      c.fillStyle = "#f7f7f2";
      c.fillRect(0, 0, 256, 320);
      c.strokeStyle = "#15181c";
      c.fillStyle = "#15181c";
      c.lineWidth = 8;
      c.strokeRect(13, 13, 230, 294);
      c.textAlign = "center";
      c.font = "bold 50px Arial";
      c.fillText("SPEED", 128, 70);
      c.fillText("LIMIT", 128, 120);
      c.font = std::string(limit > 99 ? "bold 124px Arial" : "bold 158px Arial");
      c.fillText(std::to_string(limit), 128, 270, 212);
    });
    auto sign = T::InstancedMesh(T::PlaneGeometry(1.2, region == Region::us ? 1.5 : 1.2), face, double(list.size()));
    util::each(list, [&](const auto& post, int i) { return put(sign, i, post, 2.55, 0.09); });
    scene.add(sign);
  }
}
void garage(T::Scene& scene, const Plot& lot, const T::Mat& bulb) {
  // The forecourt faces west on the first avenue.
  lot.box(0x313b40, -29, 3.8, 0, 24, 7.6, 28);
  lot.box(0x191e25, -41, 3.6, 0, 0.18, 7.2, 27.9);
  lot.box(0x232a31, -29, 7.67, 0, 25, 0.34, 29);
  lot.box(0xd55124, -41.65, 5.34, 0, 1, 0.34, 28.8);
  lot.box(0xffdfac, -41.2, 5.11, 0, 1.45, 0.1, 28.4, bulb);
  for (double bay : Each{-9, 0, 9}) {
    lot.box(0x101720, -41.25, 2.52, bay, 0.4, 4.95, 8.35);
    for (double i = 0; i < 16; i++) lot.box(i == 10 || i == 11 ? 0x203743 : 0x59616a, -41.55, 0.29 + i * 0.296, bay, 0.12, 0.273, 7.78);
    for (double k = -3; k <= 3; k++) lot.box(0x81929b, -41.46, 3.4, bay + k, 0.06, 0.58, 0.052);
    for (double side : Each{-1, 1}) {
      lot.box(0xc3bca8, -41.45, 2.48, bay + side * 4.25, 0.52, 4.92, 0.47);
      lot.box(0xfdad22, -42.6, 0.56, bay + side * 3.85, 0.25, 1.12, 0.25);
      lot.box(0x312e2c, -42.6, 0.83, bay + side * 3.85, 0.26, 0.18, 0.26);
      lot.box(0xfff0b6, -46.3, 0.13, bay + side * 3.65, 10, 0.025, 0.1);
    }
  }
  const auto fascia = paint(2048, 160, [&](Canvas& c) {
    c.fillStyle = "#16202b";
    c.fillRect(0, 0, 2048, 160);
    c.font = "italic 900 126px Arial";
    c.fillStyle = "#ff692c";
    c.fillText("///", 64, 125);
    c.fillStyle = "white";
    c.fillText(std::string(world->code) + "    GARAGE", 284, 125);
    c.font = "bold 41px Arial";
    c.fillStyle = "#ffaf64";
    c.fillText("SERVICE", 1750, 71);
    c.fillText("01 – 03", 1750, 122);
  });
  auto board = T::Mesh(T::PlaneGeometry(26, 2), fascia);
  board->position.set(136.8, 6.57, -60);
  board->rotation.y = -PI / 2;
  scene.add(board);
}

// A different silhouette above the first shopping street in each city.
std::function<void(const T::Vector3&, double, bool)> skyline(T::Scene& scene, const Grouper& group, const T::Geometry& round, const T::Ref<double>& phase) {
  if (region == Region::uk) return clockTower(scene, phase);
  const auto block = group(120, region == Region::in || region == Region::pk ? -48 : -32);
  ;
  const double sandstone = 0xe6c38a, slate = 0x284048, gold = 0xe1ad50;
  auto dome = T::SphereGeometry(0.5, 24, 16);
  if (region == Region::us) {
    for (double i = 0; i < 7; i++) {
      const double width = 23 - 2.9 * i;
      block.box(0x657589, -27, 12 + i * 19, 0, width, 24, width);
      for (double j = -2; j <= 2; j++) block.box(0xb3b8c2, -27 + j * width * 0.19, 12 + i * 19, width / 2, 0.38, 24, 0.42);
    }
    block.box(0xffc066, -27, 148, 0, 0.7, 34, 0.7);
    for (int i = 0; i < 3; i++) {
      const char* label = util::one<const char*>({"BROADWAY", "N Y C", "MIDTOWN"}, i);
      const double side = util::mod(i, 2) ? 1 : -1;
      block.box(slate, side * 13.5, 15, -i * 33, 0.5, 12, 11);
      board(scene, label, 120 + side * 13.1, 15, -32 - i * 33, 11, 9, (-side * PI) / 2, util::one<const char*>({"#bd294c", "#144bb5", "#ffd143"}, i), i == 2 ? "black" : "white");
    }
  } else if (region == Region::in) {
    // Art Deco cinema marquee over the boulevard, on twin fluted piers.
    const double jade = 0x267879, ivory = 0xf4e5b8, coral = 0xdd6041;
    for (double s : Each{-1, 1}) {
      const double u = s * 11;
      block.box(jade, u, 8, 0, 3, 16, 3);
      for (double dx : Each{-.9, 0, .9}) block.box(ivory, u + dx, 8, 1.55, .28, 16, .34);
      for (double y : Each{1, 9, 14, 16}) block.box(ivory, u, y, 0, 3.5, .45, 3.5);
      block.box(coral, u, 17, 0, 2, 2, 2);
      block.box(gold, u, 19, 0, .18, 3, .18);
    }
    for (double j = 0; j < 4; j++) {
      block.box(jade, 0, 10 + j * 1.5, 0, 24 - j * 4, 1.6, 3);
      block.box(ivory, 0, 10.7 + j * 1.5, 0, 24.5 - j * 4, .22, 3.45);
    }
    for (double j = -3; j <= 3; j++) {
      const double h = 6 - std::abs(j);
      block.box(coral, j * .8, 15 + h / 2, 0, .65, h, 1.8);
      block.box(ivory, j * .8, 15 + h / 2, 1, .21, h, .18);
    }
    for (double s : Each{-1, 1}) board(scene, "M U M B A I", 120, 11.8, -48 + s * 1.85, 17, 3.2, s > 0 ? 0 : PI, "#922d24", "#ffedb9");
  } else {
    const double brick = 0xb04a2e;
    const double cap = 0xf9e4b2;
    // A masonry span with a semicircular opening and flanking towers.
    T::Shape arch;
    arch.divisions = 16;
    arch.moveTo(-11, 5);
    arch.lineTo(-9, 5);
    arch.absarc(0, 5, 9, PI, 0, true);
    arch.lineTo(11, 5);
    arch.lineTo(11, 17);
    arch.lineTo(-11, 17);
    arch.closePath();
    auto span = T::ExtrudeGeometry(arch, {.depth = 3, .bevelEnabled = false});
    block.box(brick, 0, 0, -1.5, 1, 1, 1, {}, span);
    for (double y : Each{15, 17}) block.box(sandstone, 0, y, 0, 23, 0.34, 3.7);
    for (double j = -9; j <= 9; j += 1.5) block.box(sandstone, j, 17.6, 0, 0.7, 1, 1.3);
    for (double s : Each{-1, 1}) {
      const double u = s * 11;
      block.box(brick, u, 10, 0, 4, 20, 4, {}, round);
      for (double y : Each{1, 5, 14, 18, 20}) block.box(sandstone, u, y, 0, 4.6, 0.45, 4.6, {}, round);
      for (double a : Each{-1, 1})
        for (double b : Each{-1, 1}) block.box(sandstone, u + a * 1.15, 21.5, b * 1.15, 0.3, 3, 0.3);
      block.box(cap, u, 23, 0, 4.5, 4, 4.5, {}, dome);
      block.box(gold, u, 25.1, 0, 0.16, 2, 0.16);
      block.box(gold, u, 26.1, 0, 0.55, 0.55, 0.55, {}, dome);
    }
  }
  block.finish();
  return {};
}
