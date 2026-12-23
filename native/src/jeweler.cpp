// Port of jeweler.js: dark walls, brass, and glass you can break.
#include "room.hpp"

// Where the four display cases stand. The player walks down the middle.
static const double spots[CASES][2] = {{-3.45, 2.35}, {3.45, 2.35}, {-3.45, -0.35}, {3.45, -0.35}};
static double hash(double n) {
  const double v = std::sin(n * 127.1 + 3.7) * 43758.5453;
  return v - std::floor(v);
}
namespace {
struct Case {
  T::Object3D star, jewels, glass, jagged;
  double x, z;
};
struct Splinter {
  T::Object3D o;
  T::Vector3 v, spin;
};
}
Rooms jeweler() {
  auto made = std::make_unique<Room>(0x0b0f18, 0xfff1dc, 0x6a6472, 0.9);
  Room& room = *made;
  T::Scene& scene = room.scene;
  const auto mat = [&](int color, double roughness = 0.8, double metalness = 0) {
    return T::MeshStandardMaterial({.color = color, .metalness = metalness, .roughness = roughness});
  };
  const auto navy = mat(0x1a2740, 0.85);
  const auto panel = mat(0x23345a, 0.7);
  const std::vector<T::Mat> marble{mat(0xdcd7cf, 0.22), mat(0xcfc9c0, 0.22)};
  const auto vein = mat(0x5c5a58, 0.3);
  const auto brass = mat(0xd2a64c, 0.28, 0.9);
  const auto walnut = mat(0x3b2519, 0.45);
  const auto velvet = mat(0x10131d, 1);
  const auto display = mat(0x2d3346, 0.95);
  const auto cream = mat(0xe9e1d0, 0.9);
  const auto dark = mat(0x12161e, 0.5);
  const auto gold = mat(0xffc94d, 0.18, 1);
  const auto silver = mat(0xe8eef4, 0.12, 1);
  const auto warm = T::MeshBasicMaterial({.color = T::Color(2.6, 2.1, 1.35)});
  const auto gem = [&](int color) {
    return T::MeshPhysicalMaterial({.color = color, .metalness = 0.1, .roughness = 0.02, .clearcoat = 1, .emissive = color, .emissiveIntensity = 0.35});
  };
  const std::vector<T::Mat> gems{gem(0xf3fbff), gem(0x2fd08a), gem(0xff3b5c), gem(0x3f7dff)};
  const auto pane = T::MeshPhysicalMaterial(
      {.color = 0xcfe6ee, .metalness = 0, .roughness = 0.03, .clearcoat = 1, .opacity = 0.16, .side = T::DoubleSide, .transparent = true, .depthWrite = false});
  const auto cube = T::BoxGeometry();
  const auto cyl = T::CylinderGeometry(0.5, 0.5, 1, 28);
  const auto ring = T::TorusGeometry(0.034, 0.0065, 10, 28);
  const auto stone = T::OctahedronGeometry(0.02);
  const auto chain = T::TorusGeometry(0.084, 0.0085, 10, 40);
  const auto dial = T::CylinderGeometry(0.032, 0.032, 0.014, 24);
  const auto make = [&](const T::Mat& m, double x, double y, double z, double w, double h, double d, const T::Geometry& geo = {}, const T::Object3D& parent = {}) {
    const auto o = T::Mesh(geo ? geo : cube, m);
    o->position.set(x, y, z);
    o->scale.set(w, h, d);
    o->receiveShadow = true;
    (parent ? parent : scene.root)->add(o);
    return o;
  };
  // A necklace on a velvet bust.
  const auto bust = [&](double x, double y, double z, double yaw, int seed, const T::Object3D& parent) {
    const auto g = T::Group();
    g->position.set(x, y, z);
    g->rotation.y = yaw;
    parent->add(g);
    const auto form = make(display, 0, 0.14, 0, 0.26, 0.3, 0.13, T::SphereGeometry(0.5, 24, 18), g);
    form->rotation.x = -0.15;
    make(display, 0, 0.31, 0, 0.085, 0.14, 0.085, cyl, g);
    make(brass, 0, 0.385, 0, 0.09, 0.012, 0.09, cyl, g);
    const auto loop = make(seed % 3 ? gold : silver, 0, 0.225, 0.052, 1, 1.15, 1, chain, g);
    loop->rotation.x = -0.55;
    make(gems[size_t(seed) % 4], 0, 0.13, 0.098, 1.7, 2.2, 1.3, stone, g);
    return g;
  };
  // Marble in a checker of two close tones, with brass strips between.
  for (int i = -3; i <= 3; i++)
    for (int k = -3; k <= 3; k++) make(marble[size_t(i + k + 8) % 2], i * 1.75, -0.05, k * 1.75, 1.742, 0.1, 1.742);
  make(vein, 0, -0.09, 0, 12.4, 0.08, 12.4);
  make(navy, 0, 0.012, 1.1, 2.3, 0.016, 7.2);
  for (const double x : Each{-1.1, 1.1}) make(brass, x, 0.016, 1.1, 0.04, 0.018, 7.2);
  make(cream, 0, 4.4, 0, 12.4, 0.15, 12.4);
  make(dark, 0, 4.3, 0, 7, 0.06, 8);
  for (const auto& [x, w, z, d] : Rows<4>{{0, 7.1, 4, 0.07}, {0, 7.1, -4, 0.07}, {-3.5, 0.07, 0, 8}, {3.5, 0.07, 0, 8}}) make(warm, x, 4.31, z, w, 0.03, d);
  make(navy, 0, 2.2, -5.9, 12.4, 4.5, 0.2);
  make(navy, 0, 2.2, 5.95, 12.4, 4.5, 0.2);
  make(walnut, 0, 1.3, 5.82, 2.3, 2.62, 0.14);
  for (const double x : Each{-0.58, 0.58}) {
    make(T::MeshStandardMaterial({.color = 0x8fb4c4, .roughness = 0.2, .emissive = 0x27404c}), x, 1.45, 5.74, 0.9, 1.9, 0.04);
    make(brass, x * 0.2, 1.2, 5.7, 0.04, 0.7, 0.06);
  }
  for (const double s : Each{-1, 1}) {
    make(navy, 6.05 * s, 2.2, 0, 0.2, 4.5, 12);
    for (int k = -2; k <= 2; k++) {
      // Wall panels framed in brass, each with a lit niche.
      make(panel, 5.9 * s, 2.1, k * 2.3, 0.08, 3.3, 1.9);
      for (const double z : Each{-0.97, 0.97}) make(brass, 5.86 * s, 2.1, k * 2.3 + z, 0.05, 3.3, 0.025);
      for (const double y : Each{0.45, 3.75}) make(brass, 5.86 * s, y, k * 2.3, 0.05, 0.025, 1.96);
      make(velvet, 5.84 * s, 2.15, k * 2.3, 0.06, 1.15, 0.95);
      make(warm, 5.78 * s, 2.74, k * 2.3, 0.05, 0.03, 0.9);
      bust(5.74 * s, 1.72, k * 2.3, (-s * PI) / 2, k + 3 + (s > 0 ? 2 : 0), scene.root);
      make(brass, 5.76 * s, 1.6, k * 2.3, 0.18, 0.02, 0.95);
    }
  };
  // One row of rings, watches and stones on velvet.
  const auto tray = [&](const T::Object3D& parent, double length, double width, double y, int seed) {
    for (int i = 0; i < 9; i++) {
      const auto z = (i - 4) / 9. * length;
      const auto kind = std::floor(hash(seed + i) * 3);
      for (const auto& [row, x] : {std::tuple{0, -width * 0.2}, std::tuple{1, width * 0.16}}) {
        const auto n = seed * 7 + i * 2 + row;
        const auto metal = hash(n) > 0.45 ? gold : silver;
        if (row == 0 || kind < 2) {
          make(velvet, x, y + 0.02, z, 0.07, 0.04, 0.07, cyl, parent);
          const auto band = make(metal, x, y + 0.062, z, 1, 1, 1, ring, parent);
          band->rotation.y = hash(n + 5) * 1.4;
          make(gems[size_t(n) % 4], x, y + 0.104, z, 0.95, 0.95, 0.95, stone, parent);
        } else {
          const auto face = make(metal, x, y + 0.05, z, 1.2, 1, 1.2, dial, parent);
          face->rotation.z = 0.5;
          const auto strap = make(walnut, x, y + 0.035, z, 1.15, 1.15, 2.6, T::TorusGeometry(0.03, 0.007, 8, 24), parent);
          strap->rotation.x = 0.2;
        }
      }
    }
  };
  // A small diffraction star catches the light as the camera passes each display.
  Canvas pen(128, 128);
  pen.translate(64, 64);
  for (int i = 0; i < 4; i++) {
    Paint gradient = Canvas::createLinearGradient(0, 0, 60, 0);
    gradient.addColorStop(0, "#fff");
    gradient.addColorStop(1, "#ffefb900");
    pen.fillStyle = gradient;
    pen.beginPath();
    pen.moveTo(0, -4);
    pen.lineTo(60, 0);
    pen.lineTo(0, 4);
    pen.fill();
    pen.rotate(PI / 2);
  }
  const auto sparkle = T::CanvasTexture(pen);
  std::vector<Case> cases;
  for (int index = 0; index < CASES; index++) {
    const auto [x, z] = spots[index];
    const auto root = T::Group();
    root->position.set(x, 0, z);
    scene.add(root);
    const auto L = 1.95;
    const auto W = 0.82;
    make(walnut, 0, 0.42, 0, W, 0.84, L, cube, root)->castShadow = true;
    make(brass, 0, 0.05, 0, W + 0.03, 0.1, L + 0.03, cube, root);
    make(brass, 0, 0.86, 0, W + 0.05, 0.035, L + 0.05, cube, root);
    make(velvet, 0, 0.885, 0, W - 0.04, 0.03, L - 0.04, cube, root);
    const auto jewels = T::Group();
    root->add(jewels);
    const auto star = T::Sprite(T::SpriteMaterial({.map = sparkle, .transparent = true, .depthWrite = false, .blending = T::AdditiveBlending}));
    star->position.set(-util::sign(x) * .115, 1.05, .7);
    jewels->add(star);
    tray(jewels, L - 0.15, W, 0.9, index + 1);
    bust(0, 0.9, -L * 0.36, x < 0 ? PI / 2 : -PI / 2, index, jewels);
    bust(0, 0.9, L * 0.36, x < 0 ? PI / 2 : -PI / 2, index + 1, jewels);
    const auto glass = T::Group();
    root->add(glass);
    const auto H = 0.46;
    const auto y = 0.9 + H / 2;
    for (const double s : Each{-1, 1}) {
      make(pane, (s * W) / 2, y, 0, 0.012, H, L, cube, glass);
      make(pane, 0, y, (s * L) / 2, W, H, 0.012, cube, glass);
    }
    make(pane, 0, 0.9 + H, 0, W, 0.012, L, cube, glass);
    for (const double a : Each{-1, 1})
      for (const double b : Each{-1, 1}) make(brass, (a * W) / 2, y, (b * L) / 2, 0.022, H, 0.022, cube, root);
    for (const double a : Each{-1, 1}) {
      make(brass, (a * W) / 2, 0.9 + H, 0, 0.022, 0.022, L, cube, root);
      make(brass, 0, 0.9 + H, (a * L) / 2, W, 0.022, 0.022, cube, root);
    }
    make(warm, 0, 0.9 + H - 0.02, L / 2 - 0.03, W - 0.1, 0.012, 0.012, cube, root);
    make(warm, 0, 0.9 + H - 0.02, -L / 2 + 0.03, W - 0.1, 0.012, 0.012, cube, root);
    room.lamp(0xfff0cf, 1.1, x, 1.28, z, 2.6, 1.6);
    // Teeth of glass left standing in the frame after a hit.
    const auto jagged = T::Group();
    const auto tooth = T::BufferGeometry({-0.5, 0, 0, 0.5, 0, 0, 0.1, 1, 0}).computeVertexNormals();
    for (int i = 0; i < 22; i++) {
      const auto s = i % 2 ? 1 : -1;
      const auto t = make(pane, (s * W) / 2, 0.9, (hash(i + index * 30) - 0.5) * (L - 0.2), 0.12 + hash(i) * 0.16, 0.05 + hash(i + 9) * 0.2, 1, tooth, jagged);
      t->rotation.y = PI / 2;
    }
    jagged->visible = false;
    root->add(jagged);
    cases.push_back({star, jewels, glass, jagged, x, z});
  }
  // Flying and fallen splinters, shared by all four cases.
  const auto shard = T::MeshPhysicalMaterial({.color = 0xdff3fa, .roughness = 0.02, .emissive = 0x24404a, .opacity = 0.55, .side = T::DoubleSide, .transparent = true});
  const auto pieces = std::make_shared<std::vector<Splinter>>();
  for (int i = 0; i < 160; i++) {
    const double size = 0.02 + hash(i) * 0.07;
    const auto o = T::Mesh(T::BufferGeometry({-size, 0, -size * 0.6, size, 0, -size * 0.4, size * (hash(i + 1) - 0.5), 0, size}).computeVertexNormals(), shard);
    o->visible = false;
    scene.add(o);
    pieces->push_back({o, {}, {}});
  }
  // Counter and the back wall with the name.
  make(walnut, 0, 0.52, -3, 6.4, 1.04, 0.9);
  for (int i = -7; i <= 7; i++) make(brass, i * 0.44, 0.52, -2.54, 0.018, 0.92, 0.02);
  make(marble[0], 0, 1.07, -3, 6.6, 0.07, 1.06);
  make(brass, 0, 1.025, -2.5, 6.6, 0.025, 0.03);
  make(dark, 1.9, 1.28, -3, 0.62, 0.36, 0.05)->rotation.x = -0.25;
  make(dark, 1.9, 1.13, -2.95, 0.3, 0.05, 0.22);
  bust(-1.9, 1.1, -2.95, 0, 2, scene.root);
  bust(-2.5, 1.1, -2.95, 0.2, 5, scene.root);
  Canvas board(1024, 256);
  Canvas& c = board;
  c.fillStyle = "#0e1524";
  c.fillRect(0, 0, 1024, 256);
  c.textAlign = "center";
  c.fillStyle = "#f0c977";
  c.font = "bold 92px Georgia";
  c.fillText("CROWN", 512, 112);
  c.font = "500 44px Georgia";
  c.fillText("J  E  W  E  L  E  R  S", 512, 186);
  const auto map = T::CanvasTexture(board);
  map->anisotropy = 4;
  make(brass, 0, 3, -5.79, 4.3, 1.14, 0.04);
  make(T::MeshBasicMaterial({.map = map}), 0, 3, -5.76, 4.2, 1.05, 0.03);
  for (const double s : Each{-1, 1})
    for (int j = 0; j < 3; j++) {
      make(walnut, s * 4.1, 1.5 + j * 0.75, -5.66, 1.9, 0.05, 0.34);
      make(warm, s * 4.1, 1.47 + j * 0.75, -5.52, 1.8, 0.014, 0.014);
      for (int q = -1; q <= 1; q++) bust(s * 4.1 + q * 0.55, 1.53 + j * 0.75, -5.66, 0, j * 3 + q + 4, scene.root);
    }
  room.sun(0xfff0d8, 0.7, {2, 6, 4}, 0, 0, 0);
  for (const auto& [x, z, power] : Rows<3>{{0, 3.4, 24}, {0, -0.6, 22}, {0, -3.6, 20}}) {
    room.lamp(0xffe9c8, power, x, 3.9, z, 11, 1.7);
  }
  const auto staff = std::make_shared<Pedestrian>(scene.root, "clerk");
  const auto flash = strobes(room, {{-5.4, 4, -5.2}, {5.4, 4, 5.2}});
  Person clerk;
  clerk.x = 0.3, clerk.z = -4.2, clerk.yaw = PI;
  const auto show = [=](int i, bool gone) {
    const Case& c = cases[size_t(i)];
    c.jewels->visible = c.glass->visible = !gone;
    c.jagged->visible = gone;
  };
  room.reflections = 0.5;
  room.allowed = [](double x, double z) { return std::abs(x) < 2.72 && z > -2.1 && z < 4.93; };
  room.spot = [](const Person& w) {
    for (int i = 0; i < CASES; i++)
      if (std::abs(spots[i][1] - w.z) < 1.25 && std::abs(spots[i][0] - w.x) < 1.75) return Chance{"case", "", "", i};
    return Chance{w.z < -0.9 ? "counter" : ""};
  };
  // `broken` lists the cases that were already hit on an earlier visit.
  room.enter = [=](const Door&, const std::vector<int>& broken) {
    for (int i = 0; i < CASES; i++) show(i, util::has(broken, i));
    for (size_t i = 0; i < pieces->size(); i++)
      if (!util::has(broken, int(i % CASES))) (*pieces)[i].o->visible = false;
  };
  room.open = [=](int index) {
    show(index, true);
    const auto [x, z] = spots[index];
    for (int i = index; i < int(pieces->size()); i += CASES) {
      auto& p = (*pieces)[size_t(i)];
      p.o->visible = true;
      p.o->position.set(x + (hash(i) - 0.5) * 0.8, 1 + hash(i + 3) * 0.4, z + (hash(i + 7) - 0.5) * 1.8);
      p.v.set((x < 0 ? 1 : -1) * (0.4 + hash(i + 11) * 2.1) * (i % 3 ? 1 : -0.4), 0.6 + hash(i + 2) * 2.2, (i % 8 < 4 ? 1 : -1) * hash(i + 5) * 1.5);
      p.spin.set(hash(i) * 14, hash(i + 1) * 12, hash(i + 2) * 14);
    }
  };
  room.draw = [=, &room, last = 0.](Walker& w, T::Camera& cam, bool third, double time, double pitch, double look, const Mood& mood) mutable {
    const double dt = util::clamp(time - last, 0, 0.05);
    last = time;
    room.avatar->draw(&w, third, time);
    clerk.pose = mood.scared ? Pose::surrender : Pose::none;
    clerk.z += ((mood.scared ? -4.9 : -4.2) - clerk.z) * 0.08;
    staff->draw(&clerk, true, time);
    flash(mood.alarm, time);
    for (size_t i = 0; i < cases.size(); i++) {
      cases[i].star->scale.setScalar(0.075 + 0.21 * std::pow(std::max(0., std::cos(time * 2.4 + double(i) * 3.87 + w.z * 0.6)), 10));
    }
    for (auto& [o, v, spin] : *pieces) {
      if (!o->visible || o->position.y <= 0.02) continue;
      v.y -= 9.8 * dt;
      o->position.addScaledVector(v, dt);
      o->rotation.x += spin.x * dt;
      o->rotation.z += spin.z * dt;
      if (o->position.y < 0.02) o->position.y = 0.0199, o->rotation.set(0, spin.y, 0);
    }
    roomCamera(cam, w, third, pitch, look, {-5.6, 5.6, -5.5, 5.5});
  };
  return made;
}
