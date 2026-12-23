// Port of waterfront.js.
#include "waterfront.hpp"

#include "navigation.hpp"
#include "world.hpp"

static T::Geometry cube(double w, double h, double l, double x, double y, double z) { return T::BoxGeometry(w, h, l).translate(x, y, z); }
static bool beside(const std::vector<double>& list, double z, double reach) {
  return util::some(list, [&](double v) { return std::abs(v - z) < reach; });
}

// Both banks of the river: promenade, quay walls, railings that give way,
// ramps into the water, landings, moored boats and the bridges.
Quay waterfront(T::Scene& scene, const Grouper& group, const Random& random, const T::Object3D& street, const T::Mat& stone, const T::Geometry& round) {
  const double SOUTH = RIVER_SOUTH;
  Quay quay;
  quay.panels = std::make_shared<std::vector<Panel>>();
  auto& panels = *quay.panels;
  auto iron = T::MeshStandardMaterial({.color = 0x2c3a3c, .metalness = 0.5, .roughness = 0.5});
  auto ashlar = T::MeshStandardMaterial({.color = 0xcfc6b2, .roughness = 0.9});
  std::vector<T::Geometry> rails;
  for (double z : Each{-1.95, -1.15, -0.35, 0.45, 1.25}) rails.push_back(cube(0.05, 0.86, 0.05, 0, 0.68, z));
  util::append(rails, std::vector{cube(0.11, 1.28, 0.11, 0, 0.64, -1.95), cube(0.17, 0.09, 0.17, 0, 1.3, -1.95), cube(0.075, 0.07, 4, 0, 1.14, 0), cube(0.06, 0.06, 4, 0, 0.24, 0)});
  const auto rail = T::mergeGeometries(rails);
  auto baluster = T::CylinderGeometry(0.085, 0.12, 0.6, 7);
  std::vector<T::Geometry> stones{cube(0.42, 0.22, 4, 0, 0.2, 0), cube(0.5, 0.16, 4, 0, 1, 0), cube(0.46, 1.16, 0.5, 0, 0.6, -1.85)};
  for (double z : Each{-1.2, -0.7, -0.2, 0.3, 0.8, 1.3}) stones.push_back(baluster.clone().translate(0, 0.6, z));
  const auto parapet = T::mergeGeometries(stones);
  T::Object3D dummy = T::Dummy();
  // A row of 4 m panels from a to b, along x or along z.
  auto fence = [&](const T::Object3D& root, const T::Geometry& geometry, const T::Mat& material, P origin, const std::vector<P>& list) {
    auto mesh = T::InstancedMesh(geometry, material, int(list.size()));
    for (int i = 0; i < int(list.size()); i++) {
      const double x = list[size_t(i)].x, z = list[size_t(i)].z, turn = list[size_t(i)].yaw;
      dummy->position.set(x - origin.x, 0, z - origin.z);
      dummy->rotation.y = turn;
      dummy->scale.setScalar(1);
      dummy->updateMatrix();
      mesh->setMatrixAt(i, dummy->matrix);
      panels.push_back({x, z, turn, mesh, i, dummy->matrix, material == ashlar, false});
    }
    mesh->still = true;
    mesh->castShadow = mesh->receiveShadow = true;
    mesh->detail = true;
    root->add(mesh);
  };
  std::vector<double> crossings;
  for (auto& b : bridges) crossings.push_back(b.z);
  const auto ramp = T::ExtrudeGeometry(std::vector<T::Vector2>{{0, 0.02}, {RUN, slipHeight(RUN)}, {RUN, BED}, {0, BED}}, SLIP * 2).translate(0, 0, -SLIP);
  auto concrete = T::MeshStandardMaterial({.color = 0x8d8a80, .roughness = 0.95});
  concrete->onBeforeCompile = [=](T::Shader& s) {
    s.vertexShader = "varying vec3 at;\n" + T::replaced(s.vertexShader, "#include <begin_vertex>", "#include <begin_vertex>\n at=(modelMatrix*vec4(position,1.)).xyz;");
    s.fragmentShader = "varying vec3 at;\n" + T::replaced(s.fragmentShader, "#include <color_fragment>",
                                                          R"~(#include <color_fragment>
 float groove=smoothstep(.36,.5,abs(fract(at.x*1.6)-.5))*step(-40.,at.x-cameraPosition.x);
 diffuseColor.rgb*=1.-.22*groove;
 // Weed and wet stone below the tide line.
 diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.045,.062,.03),smoothstep()~" +
                                                              T::fixed(WATER + 1.0, 2) + "," + T::fixed(WATER + 0.2, 2) + R"~(,at.y));)~");
  };

  auto bank = [&](double x0, double s, double from, double to) {
    std::vector<double> rampsHere;
    for (auto& p : slips)
      if (p.out == s) rampsHere.push_back(p.z);
    for (double z = from + 60; z < to; z += 120) {
      const auto coast = group(x0, z);
      const auto under = group(x0, z);
      under.root->noReflection = true;
      const auto u = [&](double n) { return s * n; };
      // Landings and moored boats on either side of the marina.
      const bool pier = s < 0 && z == placeOf("North Pier")->z + 60;
      if (s < 0 && (std::abs(z - placeOf("Marina")->z) == 60 || pier)) {
        const double length = pier ? 92 : 46, end = -15 - length;
        coast.box(0x816552, -15 - length / 2, -0.18, -39, length, 0.34, 5);
        for (double i = -17; i > end; i -= 5)
          for (double side : Each{-1, 1}) {
            coast.box(0x584739, i, WATER / 2 - 1, -39 + side * 2.23, 0.3, -WATER + 2, 0.3);
            coast.box(0xf1ead3, i, 1, -39 + side * 2.23, 0.29, 0.13, 0.29);
          }
        if (pier) {
          coast.box(0xb1b9bc, end, 1.5, -39, 7, 3.2, 6);
          coast.box(0x426273, end, 3.25, -39, 8, 0.45, 7);
          coast.box(0x26495c, end + 3.55, 1.7, -39, 0.2, 1.2, 5.8);
        } else
          for (double i = -24; i > end; i -= 10)
            for (double side : Each{-1, 1}) {
              const double v = -39 + side * 10, y = WATER + 0.42;
              coast.box(util::one({0x1c3043, 0x5b1f22, 0x24443a}, util::mod(std::abs(i + side), 3)), i, y - 0.25, v, 3, 0.9, 10);
              coast.box(0xe3e5e4, i, y + 0.3, v, 3.3, 0.3, 11);
              coast.box(0xb98d5c, i, y + 0.47, v, 2.9, 0.06, 10.4);
              coast.box(0xd4d9d6, i, y + 0.85, v, 2.2, 0.75, 4.1);
              coast.box(0x243d4a, i, y + 0.95, v, 2.26, 0.28, 3.5);
              coast.box(0xa9b6b7, i, y + 5.9, v, 0.1, 11, 0.1);
              coast.box(0xe5ded5, i, y + 2.3, v + 1.9, 0.22, 0.24, 4);
            }
      }
      // The promenade, cut open where a bridge comes in.
      std::vector<double> cuts;
      for (double b : crossings)
        if (std::abs(b - z) <= 72) cuts.push_back(b - z);
      const double lo = util::has(cuts, -60) ? -50.7 : -60, hi = util::has(cuts, 60) ? 50.7 : 60;
      coast.box(0xa5998a, u(12), 0.025, (lo + hi) / 2, 6, 0.14, hi - lo);
      coast.box(0xd9d1c0, u(9.15), 0.03, (lo + hi) / 2, 0.3, 0.15, hi - lo);
      // Wall, capping stones and a dark tide mark.
      const double* gapAt = util::find(rampsHere, [&](double r) { return std::abs(r - z) < 60; });
      const double gap = gapAt ? *gapAt : 0;
      const auto stretches =
          !gapAt ? std::vector{std::array<double, 2>{-60, 60}} : std::vector{std::array<double, 2>{-60, gap - z - SLIP}, std::array<double, 2>{gap - z + SLIP, 60}};
      for (const auto& [a, b] : stretches) {
        under.box(0x8f8775, u(15.1), BED / 2 - 0.1, (a + b) / 2, 0.8, -BED, b - a);
        coast.box(0xc9c0ac, u(15), -0.02, (a + b) / 2, 1.15, 0.26, b - a);
        under.box(0x3a4030, u(15.53), WATER - 1.2, (a + b) / 2, 0.08, 3.6, b - a);
      }
      std::vector<P> posts;
      for (double j = -58; j < 60; j += 4) {
        const double at = z + j;
        if (beside(crossings, at, 12.6) || beside(rampsHere, at, SLIP + 2)) continue;
        posts.push_back({.x = x0 + u(14.6), .z = at, .yaw = 0});
      }
      fence(coast.root, rail, iron, {.x = x0, .z = z}, posts);
      for (double j = -40; j <= 40; j += 40) {
        coast.lamp(u(9.6), j, -s);
        for (double k : Each{j + 8, j - 12})
          if (!beside(crossings, z + k, 19)) region == Region::in ? coast.palmTree(u(13), k) : coast.tree(u(13), k);
        // Life rings, red and white, where everybody can reach them.
        if (j == 0 && !beside(rampsHere, z + j, 9)) {
          coast.box(0xd8341f, u(14.35), 0.86, j + 4, 0.09, 0.62, 0.62);
          coast.box(0xf4efe4, u(14.31), 0.86, j + 4, 0.1, 0.3, 0.3);
        }
      }
      // Ladders down to the water.
      for (double k : Each{-30, 34}) {
        for (double side : Each{-0.2, 0.2}) coast.box(0x9aa3a5, u(15.62), WATER / 2, k + side, 0.05, -WATER + 0.6, 0.05);
        for (double y = -0.3; y > WATER; y -= 0.33) coast.box(0x9aa3a5, u(15.62), y, k, 0.04, 0.04, 0.4);
      }
      if (gapAt) {
        auto slope = T::Mesh(ramp, concrete);
        slope->position.set(u(14.6), 0, gap - z);
        if (s < 0) slope->rotation.y = PI;
        slope->receiveShadow = true;
        slope->detail = false;
        under.root->add(slope);
        for (double side : Each{-1, 1}) {
          coast.box(0xf2c230, u(14.5), 0.62, gap - z + side * (SLIP + 0.25), 0.24, 1.24, 0.24);
          coast.box(0x23272b, u(14.5), 0.78, gap - z + side * (SLIP + 0.25), 0.25, 0.2, 0.25);
        }
        board(scene, "SLIPWAY   ↓", x0 + u(14.2), 2.5, gap + (SLIP + 1.7) * -1, 3.2, 0.74, (-s * PI) / 2, "#0e4c86");
        coast.box(0x3f4a50, u(14.35), 1.1, gap - z - SLIP - 1.7, 0.1, 2.2, 0.1);
      }
      coast.finish();
      under.finish();
    }
  };
  bank(0, -1, NORTH - 8, SOUTH + 8);
  if (hasWick()) bank(-240, 1, wick.north, wick.south);

  for (const auto& bridge : bridges) {
    const double z = bridge.z;
    const std::string name = bridge.name;
    const double span = 222, mid = -120;
    const auto deck = group(mid, z, name);
    // Flat arches between the piers, cut out of one block of stone.
    T::Shape shape;
    shape.moveTo(EAST - 0.2 - mid, BED);
    shape.lineTo(EAST - 0.2 - mid, -0.02);
    shape.lineTo(WEST + 0.2 - mid, -0.02);
    shape.lineTo(WEST + 0.2 - mid, BED);
    for (double a = WEST + 1.5; a < EAST - 2;) {
      const double b = util::least(EAST - 1.5, a + (a < WEST + 2 ? EAST - SPAN * 4 - 1.6 - WEST - 1.5 : SPAN - 3.2));
      const double l = a - mid, r = b - mid, spring = -1.62, crown = -0.42;
      shape.lineTo(l, BED);
      shape.lineTo(l, spring);
      for (double k = 1; k < 12; k++) {
        const double t = k / 12;
        shape.lineTo(l + (r - l) * t, spring + (crown - spring) * std::pow(std::sin(PI * t), 0.8));
      }
      shape.lineTo(r, spring);
      shape.lineTo(r, BED);
      a = b + 3.2;
    }
    auto body = T::Mesh(T::ExtrudeGeometry(shape, {.depth = 21.6, .bevelEnabled = false}).translate(0, 0, -10.8), ashlar);
    body->castShadow = body->receiveShadow = true;
    deck.root->add(body);
    for (double side : Each{-1, 1}) {
      deck.box(0xa5998a, 0, 0.025, side * 9.9, span, 0.14, 1.9);
      deck.box(0xd9d1c0, 0, 0.03, side * 9.02, span, 0.15, 0.28);
      deck.box(0xbab09a, 0, -0.12, side * 11.02, EAST - WEST, 0.34, 0.5);
      for (double x = EAST - SPAN; x > WEST + 10; x -= SPAN) {
        // Cutwaters, and a pair of lamps on top of each pier.
        deck.box(0xb9af9b, x - mid, BED / 2 - 0.5, side * 11.3, 2.6, -BED - 1, 2.6, stone, round);
        deck.box(0x354049, x - mid, 2.3, side * 10.55, 0.16, 4.5, 0.16);
        deck.box(0xfff0cb, x - mid, 4.75, side * 10.55, 0.42, 0.55, 0.42, deck.bulb);
        deck.box(0x2b3439, x - mid, 5.08, side * 10.55, 0.52, 0.1, 0.52);
      }
      std::vector<P> row;
      for (double x = EAST - 2.2; x > WEST + 2; x -= 4) row.push_back({.x = x, .z = z + side * 10.95, .yaw = PI / 2});
      fence(deck.root, parapet, ashlar, {.x = mid, .z = z}, row);
    }
    board(scene, util::upper(name), -2, 4.4, z + 12.6, 5.4, 0.9, -PI / 2, "#123e2d");
    board(scene, util::upper(name), -238, 4.4, z - 12.6, 5.4, 0.9, PI / 2, "#123e2d");
    for (const auto& [x, side] : std::vector{std::array<double, 2>{0, 1}, std::array<double, 2>{-240, -1}})
      deck.box(0x3f4a50, x + (x ? 2.1 : -2.1) - mid, 2.2, side * 12.6, 0.12, 4.4, 0.12);
    deck.finish();
    // Its roadway shares the wet tarmac of every other street.
    auto g = T::PlaneGeometry(span + 2, 18);
    for (size_t i = 0; i < g->uv.size(); i += 2) g->uv[i] = float(g->uv[i] * (span + 2) / (east + 20)), g->uv[i + 1] = float(g->uv[i + 1] * 18 / (::south - north + 20));
    auto surface = T::Mesh(g, street->material());
    surface->position.set(mid - street->position.x, street->position.z - z, 0);
    surface->receiveShadow = true;
    street->add(surface);
  }
  // Weirs close off both ends, with a line of buoys in front of them.
  for (const auto& [z, way] : std::vector{std::array<double, 2>{NORTH, -1}, std::array<double, 2>{SOUTH, 1}}) {
    const double width = util::least(EAST - WEST, 420);
    const auto weir = group(EAST - width / 2, z);
    weir.box(0x7d7a70, 0, WATER - 0.9, way * 6, width, 3, 2.4);
    for (double x = -width / 2 + 12; x < width / 2; x += 24) {
      weir.box(0x8d897d, x, WATER / 2 - 2, way * 6, 1.6, 5.4, 4.6);
      weir.box(0x3f5a4b, x + 12, WATER - 0.1, way * 5.2, 20, 1.9, 0.3);
    }
    weir.box(0x51605c, 0, 0.1, way * 6, width, 0.14, 1.4);
    for (double x = -width / 2 + 3; x < width / 2; x += 6) weir.box(0xff6a14, x, WATER + 0.12, way * -1.5, 0.75, 0.75, 0.75, stone, T::SphereGeometry(0.5, 12, 8));
    weir.finish();
  }
  // Land on the far side that is not part of town.
  if (region != Region::in) {
    const double from = -2400, to = SOUTH + 8;
    for (double z = from + 60; z < to; z += 120) {
      if (hasWick() && z > wick.north && z < wick.south) continue;
      const auto bank = group(WEST - 13, z);
      bank.box(0x5d6f38, -72, -6.02, 0, 170, 12, 120);
      bank.box(0x8f8775, 13.2, -5.6, 0, 0.8, 11.2, 120);
      for (double j = -55; j < 60; j += 12) bank.tree(-1 + random() * 7, j);
      for (double j = -40; j < 60; j += 40) bank.house(-39, j, 12 + random() * 15);
      bank.finish();
    }
  }
  if (hasWick()) {
    auto meadow = T::Mesh(T::PlaneGeometry(1500, 5200).rotateX(-PI / 2), T::MeshStandardMaterial({.color = 0x46572a, .roughness = 1}));
    meadow->position.set(WEST - 0.8 - 750, -0.07, -700);
    meadow->receiveShadow = true;
    scene.add(meadow);
    for (double z = wick.north - 60; z <= wick.south + 60; z += 120) {
      const auto edge = group(wick.west - 60, z);
      for (double k = 0; k < 13; k++) {
        const double dice[] = {random(), random()};
        edge.tree(-20 - dice[0] * 90, -60 + dice[1] * 120, -0.07);
      }
      for (double k = 0; k < 10; k++) {
        const double dice[] = {random(), random()};
        edge.bush(30 + dice[0] * 8, -60 + k * 12, 2 + dice[1], -0.07);
      }
      edge.finish();
    }
  }

  return quay;
}

static const T::Matrix4 gone = T::Matrix4().makeScale(0, 0, 0);
std::vector<Panel*> Quay::smash(P hit, double reach) const {
  std::vector<Panel*> out;
  for (auto& p : *panels)
    if (!p.broken && std::hypot(p.x - hit.x, p.z - hit.z) < reach) out.push_back(&p);
  for (Panel* p : out) {
    p->broken = true;
    p->mesh->setMatrixAt(p->i, gone);
  }
  return out;
}
void Quay::mend(const P* from, double far) const {
  for (auto& p : *panels) {
    if (!p.broken || (from && std::hypot(p.x - from->x, p.z - from->z) < far)) continue;
    p.broken = false;
    p.mesh->setMatrixAt(p.i, p.matrix);
  }
}
bool Quay::broken(double z, double x) const {
  return util::some(*panels, [&](const Panel& p) { return p.broken && std::hypot(p.x - x, p.z - z) < 3; });
}
