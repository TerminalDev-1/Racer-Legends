// Port of pub.js: a long counter with lit bottles behind it, a pool table, a
// fire and three regulars. Everybody in here has a wallet.
#include "career.hpp"
#include "room.hpp"

Rooms pub() {
  auto made = std::make_unique<Room>(0x0c0a09, 0xffe2bd, 0x4a3324, 0.85);
  Room& room = *made;
  T::Scene& scene = room.scene;
  const Business& b = businesses[size_t(BAR)];
  const auto mat = [&](int color, double roughness = 0.7, double metalness = 0) {
    return T::MeshStandardMaterial({.color = color, .metalness = metalness, .roughness = roughness});
  };
  const auto lit = [&](double r, double g, double bl) { return T::MeshBasicMaterial({.color = T::Color(r, g, bl)}); };
  const auto wood = T::MeshStandardMaterial({.map = oak(0x5a3822, 1), .roughness = 0.42});
  const auto floor = T::MeshStandardMaterial({.map = oak(0x6f4d33, 6), .roughness = 0.5});
  const auto dark = mat(0x21150f, 0.45);
  const auto wall = mat(b.color, 0.9);
  const auto brass = mat(0xd2a24a, 0.28, 0.85);
  const auto leather = mat(0x6d1f22, 0.45);
  const auto felt = mat(0x1f7050, 0.95);
  const auto slate = mat(0x2a2a2d, 0.8);
  const auto cream = mat(0xe9dfc8, 0.9);
  const auto black = mat(0x141416, 0.5);
  const auto glow = lit(2.8, 1.9, 0.95);
  const auto cube = T::BoxGeometry();
  const auto cyl = T::CylinderGeometry(0.5, 0.5, 1, 28);
  const auto ball = T::SphereGeometry(0.5, 20, 14);
  const auto make = [&](const T::Mat& m, double x, double y, double z, double w, double h, double d, const T::Geometry& geo = {}) {
    const auto o = T::Mesh(geo ? geo : cube, m);
    o->position.set(x, y, z);
    o->scale.set(w, h, d);
    o->castShadow = o->receiveShadow = m->kind != T::Material::basic;
    scene.add(o);
    return o;
  };
  // ---- Shell ------------------------------------------------------------------
  make(floor, 0, -0.05, 0, 12.6, 0.1, 11.2);
  make(cream, 0, 3.75, 0, 12.6, 0.1, 11.2);
  for (const double x : Each{-4.2, -1.4, 1.4, 4.2}) make(dark, x, 3.6, 0, 0.2, 0.24, 11.2);
  for (const auto& [x, z, w, d] : Rows<4>{{0, -5.6, 12.6, 0.2}, {0, 5.6, 12.6, 0.2}, {-6.3, 0, 0.2, 11.2}, {6.3, 0, 0.2, 11.2}}) {
    make(wall, x, 2.5, z, w, 2.5, d);
    make(wood, x * 0.995, 0.62, z * 0.995, w, 1.24, d);
    make(dark, x * 0.985, 1.27, z * 0.985, w, 0.08, d);
    make(dark, x * 0.985, 0.1, z * 0.985, w, 0.2, d);
  }
  // ---- The front: door and two windows on the street ----------------------------
  const auto street = T::MeshBasicMaterial({.map = outdoors()});
  for (const double s : Each{-1, 1}) {
    make(dark, s * 3.6, 2.15, 5.5, 3.1, 1.75, 0.08);
    make(street, s * 3.6, 2.15, 5.46, -2.9, 1.55, 0.02);
    for (const double x : Each{-0.72, 0, 0.72}) make(dark, s * 3.6 + x, 2.15, 5.44, 0.05, 1.55, 0.03);
    make(dark, s * 3.6, 2.15, 5.44, 2.9, 0.05, 0.03);
    make(wood, s * 0.52, 1.12, 5.46, 1, 2.24, 0.1);
    make(street, s * 0.52, 1.55, 5.4, -0.62, 1, 0.02);
    make(brass, s * 0.1, 1.05, 5.39, 0.03, 0.4, 0.05);
  }
  make(dark, 0, 2.3, 5.46, 2.3, 0.14, 0.14);
  // ---- The bar ------------------------------------------------------------------
  make(wood, -1.5, 0.54, -2.75, 7.4, 1.08, 0.62);
  make(dark, -1.5, 1.12, -2.72, 7.7, 0.08, 0.86);
  for (int i = 0; i < 8; i++) make(dark, -4.75 + i * 0.93, 0.54, -2.42, 0.76, 0.8, 0.03);
  const auto rail = make(brass, -1.5, 0.2, -2.22, 0.045, 7.4, 0.045, cyl);
  rail->rotation.z = PI / 2;
  // Pumps, with a badge on every handle.
  for (int i = 0; i < 5; i++) {
    const auto x = -2.6 + i * 0.3;
    make(brass, x, 1.24, -2.86, 0.06, 0.18, 0.06, cyl);
    make(black, x, 1.45, -2.84, 0.045, 0.3, 0.045, cyl);
    make(util::one<T::Mat>({leather, felt, cream, brass, slate}, i), x, 1.37, -2.8, 0.1, 0.11, 0.02);
  }
  // The till.
  make(black, 0.9, 1.28, -2.75, 0.42, 0.24, 0.36);
  make(lit(0.5, 1.5, 1.1), 0.9, 1.5, -2.8, 0.34, 0.2, 0.02)->rotation.x = -0.25;
  // Glasses left standing.
  const auto glassy = T::MeshPhysicalMaterial({.color = 0xffffff, .roughness = 0.05, .opacity = 0.28, .transparent = true, .depthWrite = false});
  const auto beer = mat(0xd98a1f, 0.2);
  const auto head = mat(0xfff4dd, 0.9);
  const auto pint = [&](double x, double y, double z, double full = 0.7) {
    make(glassy, x, y + 0.08, z, 0.085, 0.16, 0.085, cyl)->castShadow = false;
    make(beer, x, y + 0.075 * full, z, 0.075, 0.14 * full, 0.075, cyl);
    make(head, x, y + 0.145 * full + 0.005, z, 0.076, 0.018, 0.076, cyl);
  };
  for (const auto& [x, f] : Rows<2>{{-4.3, 0.9}, {-0.9, 0.4}, {0.25, 0.8}}) pint(x, 1.16, -2.55, f);
  // Behind it: a mirror, four shelves of bottles and the light under them.
  make(dark, -1.5, 2.1, -5.42, 7.2, 2.5, 0.12);
  make(T::MeshStandardMaterial({.color = 0x6f7c84, .metalness = 0.85, .roughness = 0.12}), -1.5, 2.2, -5.35, 6.8, 2.2, 0.02);
  const std::vector<int> shades{0x2f6b3a, 0x7a3b16, 0xd9b25a, 0xe9eef0, 0x1f3a6b, 0x8a1f2c, 0x3a2416, 0xc97b28};
  const auto bottle = T::LatheGeometry({{0, 0}, {0.5, 0}, {0.5, 0.58}, {0.2, 0.74}, {0.17, 1}, {0, 1}}, 16);
  const auto rows = T::InstancedMesh(bottle, T::MeshPhysicalMaterial({.roughness = 0.12, .opacity = 0.9, .transparent = true}), 132);
  for (int k = 0; k < 4; k++) {
    const auto y = 1.2 + k * 0.52;
    make(dark, -1.5, y - 0.025, -5.18, 6.8, 0.045, 0.28);
    make(glow, -1.5, y - 0.055, -5.06, 6.7, 0.014, 0.02);
    for (int i = 0; i < 33; i++) {
      rows->setMatrixAt(k * 33 + i, T::Matrix4().compose({-4.78 + i * 0.205, y, -5.2 + (i % 2) * 0.06}, {}, {0.085, 0.3 + ((i * 7 + k * 5) % 5) * 0.03, 0.085}));
      rows->setColorAt(k * 33 + i, T::Color(shades[size_t(i * 5 + k * 3) % 8]));
    }
  }
  scene.add(rows);
  make(wood, -1.5, 0.5, -5.2, 7, 1, 0.4);
  // The name, painted on a board above it all.
  Canvas board(1024, 160);
  Canvas& pen = board;
  pen.fillStyle = int(b.color);
  pen.fillRect(0, 0, 1024, 160);
  pen.strokeStyle = b.ink;
  pen.lineWidth = 6;
  pen.strokeRect(12, 12, 1000, 136);
  pen.fillStyle = b.ink;
  pen.font = b.font;
  pen.textAlign = "center";
  pen.fillText(b.sign, 512, 112, 940);
  const auto name = T::CanvasTexture(board);
  const auto plate = T::Mesh(T::PlaneGeometry(3.2, 0.5), T::MeshStandardMaterial({.map = name, .roughness = 0.6}));
  plate->position.set(-1.5, 3.38, -2.6);
  scene.add(plate);
  make(dark, -1.5, 3.38, -2.65, 3.34, 0.62, 0.08);
  // Stools along the bar.
  const auto stool = [&](double x, double z, double h = 0.76) {
    make(black, x, 0.02, z, 0.42, 0.04, 0.42, cyl);
    make(brass, x, h / 2, z, 0.05, h, 0.05, cyl);
    make(leather, x, h, z, 0.38, 0.1, 0.38, cyl);
  };
  for (const double x : Each{-4.5, -3.4, -2.1, -0.6, 0.6}) stool(x, -1.86);
  // ---- Pool table -----------------------------------------------------------------
  make(wood, 4, 0.7, -2.7, 1.62, 0.3, 2.9);
  make(felt, 4, 0.856, -2.7, 1.36, 0.02, 2.64);
  for (const auto& [x, z] : Rows<2>{{-0.66, -1.28}, {0.66, -1.28}, {-0.66, 1.28}, {0.66, 1.28}}) make(dark, 4 + x, 0.3, -2.7 + z, 0.16, 0.6, 0.16);
  for (const auto& [x, z] : Rows<2>{{-0.67, -1.3}, {0.67, -1.3}, {-0.69, 0}, {0.69, 0}, {-0.67, 1.3}, {0.67, 1.3}}) make(black, 4 + x, 0.862, -2.7 + z, 0.13, 0.02, 0.13, cyl);
  const std::vector<int> pool{0xf2c418, 0x1c4fa0, 0xc62a22, 0x4a2a7a, 0xe0701c, 0x1d7a45, 0x7a1f22, 0x111214};
  for (int i = 0; i < 8; i++) make(mat(pool[size_t(i)], 0.12), 3.75 + (i * 37 % 10) * 0.06, 0.893, -3.6 + (i * 53 % 17) * 0.11, 0.057, 0.057, 0.057, ball);
  make(mat(0xfaf6ea, 0.12), 4.2, 0.893, -1.75, 0.057, 0.057, 0.057, ball);
  const auto cue = make(mat(0xc99a5c, 0.4), 4.35, 0.93, -1.55, 0.022, 1.4, 0.022, cyl);
  cue->rotation.set(PI / 2 - 0.06, 0, 0.25);
  make(black, 4, 2.35, -2.7, 0.5, 0.12, 1.8);
  make(glow, 4, 2.28, -2.7, 0.42, 0.02, 1.7);
  for (const double z : Each{-3.3, -2.1}) make(black, 4, 3.05, z, 0.02, 1.3, 0.02);
  // Darts.
  const auto dart = T::Group();
  for (const auto& [r, m] : {std::tuple{0.27, black}, std::tuple{0.225, cream}, std::tuple{0.2, leather}, std::tuple{0.185, cream}, std::tuple{0.12, felt},
                             std::tuple{0.105, cream}, std::tuple{0.03, leather}}) {
    const auto o = T::Mesh(cyl, m);
    o->scale.set(r * 2, 0.02 + (0.27 - r) * 0.04, r * 2);
    dart->add(o);
  }
  dart->rotation.z = PI / 2;
  dart->position.set(6.17, 1.85, 1.2);
  scene.add(dart);
  // ---- The fire, on the left ---------------------------------------------------------
  make(mat(0x7b4634, 0.95), -6, 1.4, 1.2, 0.5, 2.8, 2.1);
  make(black, -5.78, 0.62, 1.2, 0.12, 0.95, 1.15);
  make(dark, -5.8, 1.32, 1.2, 0.34, 0.12, 2.2);
  std::vector<T::Object3D> flames;
  for (int i = 0; i < 4; i++) flames.push_back(make(lit(4.6, 1.5 + (i % 2) * 0.6, 0.22), -5.74, 0.42, 1.2 + util::one({-0.3, -0.1, 0.12, 0.32}, i), 0.06, 0.4, 0.17, ball));
  for (const double z : Each{-0.25, 0.2}) make(dark, -5.72, 0.22, 1.2 + z, 0.12, 0.12, 0.6, cyl)->rotation.x = PI / 2;
  // ---- Tables -----------------------------------------------------------------------------
  std::vector<std::array<double, 4>> solid{{-1.5, -2.75, 4.0, 0.62}, {4, -2.7, 0.95, 1.6}, {-6, 1.2, 0.5, 1.2}};
  const auto table = [&](double x, double z) {
    make(black, x, 0.02, z, 0.5, 0.04, 0.5, cyl);
    make(black, x, 0.37, z, 0.08, 0.72, 0.08, cyl);
    make(wood, x, 0.75, z, 0.95, 0.05, 0.95, cyl);
    solid.push_back({x, z, 0.5, 0.5});
  };
  table(-3.7, 2.3);
  table(3.9, 2.3);
  for (const auto& [x, z] : Rows<2>{{-3.7, 2.3}, {3.9, 2.3}}) {
    pint(x + 0.2, 0.775, z - 0.12);
    pint(x - 0.22, 0.775, z + 0.14, 0.3);
    for (const double s : Each{-1, 1}) {
      make(leather, x + s * 0.95, 0.44, z, 0.46, 0.1, 0.5);
      make(leather, x + s * 1.17, 0.78, z, 0.08, 0.6, 0.5);
      for (const double k : Each{-0.18, 0.18})
        for (const double q : Each{-0.18, 0.18}) make(dark, x + s * 0.95 + k, 0.2, z + q, 0.04, 0.4, 0.04);
      solid.push_back({x + s * 1, z, 0.3, 0.3});
    }
  }
  // ---- Light -------------------------------------------------------------------------------------
  const auto lamp = [&](int color, double power, double x, double y, double z, double reach, bool shade = true) {
    auto l = room.lamp(color, power, x, y, z, reach, 1.6);
    if (shade) {
      make(black, x, (3.7 + y) / 2 + 0.16, z, 0.015, 3.6 - y, 0.015);
      make(brass, x, y + 0.2, z, 0.36, 0.2, 0.36, T::CylinderGeometry(0.2, 0.5, 1, 24));
      make(glow, x, y + 0.1, z, 0.16, 0.16, 0.16, ball);
    }
    return l;
  };
  for (const double x : Each{-4.2, -1.5, 1.2}) lamp(0xffc98a, 8, x, 2.35, -2.2, 7);
  lamp(0xffd9a0, 8, -3.7, 2.2, 2.3, 7);
  lamp(0xffd9a0, 8, 3.9, 2.2, 2.3, 7);
  lamp(0xfff0cf, 9, 4, 2.15, -2.7, 5, false);
  lamp(0xffc070, 7, -1.5, 2.2, -4.7, 5, false);
  const auto hearth = lamp(0xff7a2c, 9, -5.2, 0.7, 1.2, 6, false);
  // ---- People ---------------------------------------------------------------------------------------
  const auto staff = std::make_shared<Pedestrian>(scene.root, "clerk");
  Person barman;
  barman.z = -3.75, barman.yaw = PI;
  struct Regular {
    Pedestrian draw;
    Person w;
    Pose pose;
    double yaw;
  };
  const auto regulars = std::make_shared<std::vector<std::unique_ptr<Regular>>>();
  const auto regular = [&](const char* who, double x, double z, double yaw, Pose pose) {
    Person w;
    w.x = x, w.z = z, w.yaw = yaw;
    regulars->push_back(std::unique_ptr<Regular>(new Regular{{scene.root, who}, w, pose, yaw}));
  };
  regular("driver3", -4.65, 2.3, -PI / 2, Pose::seated);
  regular("driver1", 4.85, 2.3, PI / 2, Pose::seated);
  regular("driver4", 2.6, -1.5, -0.9, Pose::waiting);
  solid.push_back({2.6, -1.5, 0.3, 0.3});
  const auto flash = strobes(room, {{-5.6, 3.3, -4.9}, {5.6, 3.3, 4.9}});
  const Duffel loot(scene);
  loot.bag->position.set(0.3, 1.16, -2.6);
  const auto taken = std::make_shared<std::vector<int>>();
  room.reflections = 0.35;
  room.allowed = [solid](double x, double z) {
    return std::abs(x) < 5.75 && z > -4.6 && z < 5 &&
           !util::some(solid, [&](auto& s) { return std::abs(x - s[0]) < s[2] + 0.22 && std::abs(z - s[1]) < s[3] + 0.22; }) && !(z < -2.2 && x < 2.9);
  };
  room.spot = [=](const Person& w) {
    for (int i = 0; i < int(regulars->size()); i++)
      if (const Person& p = (*regulars)[size_t(i)]->w; !util::has(*taken, i) && std::hypot(p.x - w.x, p.z - w.z) < 1.5)
        return Chance{"take", "", "Take their wallet", i, WALLETS[i], 1.1, "a wallet"};
    return Chance{w.z < -0.7 && w.x < 2.4 ? "counter" : ""};
  };
  room.enter = [=](const Door&, const std::vector<int>& broken) { *taken = util::filter(broken, [](int i) { return i < 3; }); };
  room.open = [=](int i) { taken->push_back(i); };
  room.draw = [=, &room](Walker& w, T::Camera& cam, bool third, double time, double pitch, double look, const Mood& mood) mutable {
    street->color.setRGB(0.1 + mood.day * 1.15, 0.13 + mood.day * 1.1, 0.24 + mood.day);
    for (int i = 0; i < 4; i++) {
      T::Node& f = *flames[size_t(i)];
      f.scale.y = 0.36 + 0.13 * std::sin(time * (7 + i) + i * 2);
      f.position.y = 0.26 + f.scale.y / 2;
    }
    hearth->intensity = 9 + 2.4 * std::sin(time * 9) * std::sin(time * 5.3);
    room.avatar->draw(&w, third, time);
    barman.pose = mood.scared ? Pose::surrender : Pose::none;
    barman.x = -0.4 + (mood.scared ? 0 : 1.1 * std::sin(time * 0.17));
    staff->draw(&barman, true, time);
    for (auto& r : *regulars) {
      Person& p = r->w;
      const bool near = std::hypot(w.x - p.x, w.z - p.z) < 1.1;
      p.pose = mood.scared ? Pose::surrender : r->pose;
      p.lift = p.pose == Pose::seated ? 0.02 : 0;
      turnTo(p.yaw, mood.scared ? std::atan2(p.x - w.x, p.z - w.z) : r->yaw + 0.14 * std::sin(time * 0.5 + p.x), 0.07);
      r->draw.draw(&p, third || !near, time);
    }
    flash(mood.alarm, time);
    loot.bag->position.x = std::min(0.5, w.x + 0.4);
    loot.show(mood.bagging > 0, mood.bagging, {0.9 - loot.bag->position.x, 0.2, -0.15});
    roomCamera(cam, w, third, pitch, look, {-6.05, 6.05, -5.1, 5.3});
  };
  return made;
}
