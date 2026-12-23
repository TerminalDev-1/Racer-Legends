// Port of flat.js: somebody's flat. Nobody is in, and six things in it are
// worth carrying.
#include "room.hpp"

const Loot LOOT[6] = {{300, 1.5, "the television", -2.5, -3.3}, {260, 1, "the laptop", 3.75, -2.5}, {420, 1, "the jewellery box", 3.75, 1.5},
                      {350, 1.4, "the painting", -4.1, 1.3},    {180, 0.9, "the silver", 0.4, 0.9}, {900, 4, "what is in the safe", 1.5, -3.3}};
struct Wallpaper {
  const char *back, *stripe;
  int sofa;
};
static const Wallpaper papers[4] = {{"#7d9188", "#8a9e95", 0x3e5750}, {"#b89a78", "#c3a786", 0x6d4530}, {"#5f7390", "#6b809d", 0x2f3f5c}, {"#a97b76", "#b58983", 0x5c2f30}};
Rooms flat() {
  auto made = std::make_unique<Room>(0x0d1016, 0xdfe8ff, 0x6a5140, 0.9);
  Room& room = *made;
  T::Scene& scene = room.scene;
  const auto mat = [&](int color, double roughness = 0.75, double metalness = 0) {
    return T::MeshStandardMaterial({.color = color, .metalness = metalness, .roughness = roughness});
  };
  const auto floor = T::MeshStandardMaterial({.map = oak(0x9a7350, 6), .roughness = 0.5});
  const auto walnut = T::MeshStandardMaterial({.map = oak(0x5b3d29, 1), .roughness = 0.45});
  const auto white = mat(0xefece4, 0.8);
  const auto black = mat(0x131518, 0.4);
  const auto steel = mat(0x9aa2a8, 0.35, 0.7);
  const auto gold = mat(0xe3b23c, 0.25, 0.9);
  const auto silver = mat(0xe6ebf0, 0.16, 0.95);
  const auto fabric = mat(0x3f5566, 0.95);
  const auto cushion = mat(0xd08a3c, 0.95);
  const auto rug = mat(0x8c3f37, 1);
  const auto rim = mat(0xe2cfa4, 1);
  const auto leaf = mat(0x3f7a44, 0.8);
  const auto safe = mat(0x343b42, 0.4, 0.5);
  const auto warm = T::MeshBasicMaterial({.color = T::Color(2.4, 1.8, 1.1)});
  const auto cube = T::BoxGeometry();
  const auto cyl = T::CylinderGeometry(0.5, 0.5, 1, 26);
  const auto ball = T::SphereGeometry(0.5, 18, 12);
  const auto make = [&](const T::Mat& m, double x, double y, double z, double w, double h, double d, const T::Geometry& geo = {}, const T::Object3D& parent = {}) {
    const auto o = T::Mesh(geo ? geo : cube, m);
    o->position.set(x, y, z);
    o->scale.set(w, h, d);
    o->castShadow = o->receiveShadow = m->kind != T::Material::basic;
    (parent ? parent : scene.root)->add(o);
    return o;
  };
  // ---- Shell: striped wallpaper, a different one in every building ---------------------
  const auto wall = T::MeshStandardMaterial({.roughness = 0.95});
  make(floor, 0, -0.05, 0, 10.2, 0.1, 9.4);
  make(white, 0, 2.95, 0, 10.2, 0.1, 9.4);
  for (const auto& [x, z, w, d] : Rows<4>{{0, -4.7, 10.2, 0.2}, {0, 4.7, 10.2, 0.2}, {-5.1, 0, 0.2, 9.4}, {5.1, 0, 0.2, 9.4}}) {
    make(wall, x, 1.45, z, w, 2.9, d);
    make(white, x * 0.99, 0.09, z * 0.99, w, 0.18, d);
    make(white, x * 0.99, 2.84, z * 0.99, w, 0.12, d);
  }
  // The front door, with a broken lock.
  make(white, 0, 1.1, 4.58, 1.3, 2.3, 0.08);
  make(walnut, 0, 1.05, 4.54, 1.05, 2.1, 0.07);
  make(gold, 0.4, 1.02, 4.49, 0.07, 0.07, 0.07, ball);
  make(black, 0.4, 1.18, 4.495, 0.09, 0.12, 0.02);
  // Two sash windows on the right, over the street.
  const auto street = T::MeshBasicMaterial({.map = outdoors()});
  for (const double z : Each{-0.6, 3}) {
    make(white, 4.98, 1.6, z, 0.08, 1.65, 1.25);
    const auto pane = make(street, 4.93, 1.6, z, 1.1, 1.5, 0.01, T::PlaneGeometry(1, 1));
    pane->rotation.y = -PI / 2;
    make(white, 4.92, 1.6, z, 0.03, 0.05, 1.1);
    for (const double s : Each{-1, 1}) {
      const auto drape = make(rug, 4.86, 1.5, z + s * 0.78, 0.1, 2.3, 0.32);
      drape->scale.z = 0.3;
    }
    make(steel, 4.86, 2.68, z, 0.03, 0.03, 2);
  }
  std::vector<std::array<double, 4>> solid;
  const auto block = [&](double x, double z, double w, double d) { solid.push_back({x, z, w / 2 + 0.2, d / 2 + 0.2}); };
  // ---- Living room ------------------------------------------------------------------------
  make(rim, -2.5, 0.006, -1.3, 3.3, 0.012, 2.5);
  make(rug, -2.5, 0.01, -1.3, 3.1, 0.014, 2.3);
  make(walnut, -2.5, 0.27, -4.3, 2, 0.5, 0.46);
  block(-2.5, -4.3, 2, 0.46);
  for (const auto& [x, y, z, w, h, d] :
       Rows<6>{{-2.5, 0.28, -0.15, 2.3, 0.36, 0.9}, {-2.5, 0.64, 0.24, 2.3, 0.55, 0.22}, {-3.72, 0.46, -0.15, 0.22, 0.62, 0.9}, {-1.28, 0.46, -0.15, 0.22, 0.62, 0.9}})
    make(fabric, x, y, z, w, h, d);
  for (const double x : Each{-3.25, -1.75}) make(cushion, x, 0.62, 0.02, 0.46, 0.4, 0.16)->rotation.x = -0.25;
  block(-2.5, 0, 2.6, 1);
  make(walnut, -2.5, 0.34, -1.75, 1.1, 0.06, 0.6);
  for (const double x : Each{-0.48, 0.48})
    for (const double z : Each{-0.24, 0.24}) make(black, -2.5 + x, 0.16, -1.75 + z, 0.04, 0.32, 0.04);
  make(white, -2.7, 0.385, -1.72, 0.22, 0.03, 0.3)->rotation.y = 0.3;
  block(-2.5, -1.75, 1.1, 0.6);
  // Bookcase between the windows of the other side.
  make(walnut, -4.82, 1.1, -2.6, 0.34, 2.2, 1.3);
  for (int k = 0; k < 4; k++) {
    make(black, -4.66, 0.32 + k * 0.52, -2.6, 0.06, 0.44, 1.2);
    for (int i = 0; i < 11; i++)
      make(mat(util::one<int>({0x8c2f2c, 0x2d5570, 0xc9a24a, 0x3c5f41, 0xe5dcc8, 0x51386a}, (i * 5 + k) % 6), 0.8), -4.62, 0.27 + k * 0.52, -3.1 + i * 0.1, 0.14,
           0.28 + ((i * 3 + k) % 4) * 0.03, 0.07);
  }
  block(-4.8, -2.6, 0.4, 1.3);
  // ---- Dining table in the middle -----------------------------------------------------------
  make(walnut, 0.4, 0.74, 0.1, 1.5, 0.06, 0.95);
  for (const double x : Each{-0.66, 0.66})
    for (const double z : Each{-0.38, 0.38}) make(walnut, 0.4 + x, 0.36, 0.1 + z, 0.07, 0.72, 0.07);
  for (const auto& [x, z, r] : Rows<3>{{-0.75, 0.1, 1}, {1.55, 0.1, -1}}) {
    make(walnut, x, 0.45, z, 0.42, 0.05, 0.42);
    make(walnut, x - r * 0.19, 0.76, z, 0.05, 0.6, 0.42);
    for (const double a : Each{-0.17, 0.17})
      for (const double c : Each{-0.17, 0.17}) make(walnut, x + a, 0.22, z + c, 0.04, 0.44, 0.04);
  }
  block(0.4, 0.1, 2.5, 0.95);
  // ---- Desk and bed on the right ---------------------------------------------------------------
  make(walnut, 4.6, 0.73, -2.5, 0.7, 0.05, 1.5);
  for (const double z : Each{-3.2, -1.8}) make(walnut, 4.6, 0.36, z, 0.66, 0.72, 0.05);
  make(black, 3.95, 0.48, -2.5, 0.46, 0.08, 0.46);
  make(black, 3.74, 0.8, -2.5, 0.06, 0.55, 0.42);
  make(black, 3.95, 0.24, -2.5, 0.06, 0.45, 0.06);
  block(4.6, -2.5, 0.7, 1.5);
  block(3.9, -2.5, 0.4, 0.4);
  // Chest of drawers with a mirror.
  make(walnut, 4.72, 0.5, 1.5, 0.5, 1, 1.3);
  for (int k = 0; k < 3; k++)
    for (const double z : Each{-0.3, 0.3}) make(gold, 4.45, 0.24 + k * 0.28, 1.5 + z, 0.03, 0.03, 0.1);
  make(gold, 4.96, 1.62, 1.5, 0.05, 1.02, 0.82);
  make(T::MeshStandardMaterial({.color = 0xaec2cc, .metalness = 0.9, .roughness = 0.08}), 4.93, 1.62, 1.5, 0.03, 0.92, 0.72);
  block(4.72, 1.5, 0.5, 1.3);
  // Plant and lamps.
  const auto plant = [&](double x, double z) {
    make(rug, x, 0.18, z, 0.36, 0.36, 0.36, cyl);
    for (int i = 0; i < 12; i++) {
      const auto o = make(leaf, x + std::cos(i * 2.4) * 0.15, 0.72 + (i % 4) * 0.12, z + std::sin(i * 2.4) * 0.15, 0.13, 0.75, 0.03, ball);
      o->rotation.set(std::sin(i * 2.4) * 0.5, -i * 2.4, -std::cos(i * 2.4) * 0.5);
    }
    block(x, z, 0.4, 0.4);
  };
  plant(-4.6, -4.2);
  plant(4.55, 4.1);
  // ---- What can be taken. Each one is a group that can vanish ------------------------------------
  std::vector<T::Object3D> items;
  for (int i = 0; i < 6; i++) scene.add(items.emplace_back(T::Group()));
  const auto on = [&](int i, const T::Mat& m, double x, double y, double z, double w, double h, double d, const T::Geometry& geo = {}) {
    return make(m, x, y, z, w, h, d, geo, items[size_t(i)]);
  };
  on(0, black, -2.5, 1.16, -4.42, 1.75, 1.02, 0.06);
  const auto screen = T::MeshBasicMaterial({.color = 0x1b2a3c});
  on(0, screen, -2.5, 1.16, -4.385, 1.68, 0.94, 0.01);
  on(0, black, -2.5, 0.58, -4.35, 0.6, 0.04, 0.24);
  on(1, steel, 4.55, 0.77, -2.5, 0.28, 0.018, 0.4);
  on(1, black, 4.69, 0.89, -2.5, 0.015, 0.26, 0.4)->rotation.z = -0.22;
  on(1, T::MeshBasicMaterial({.color = T::Color(0.5, 0.95, 1.5)}), 4.68, 0.89, -2.5, 0.016, 0.22, 0.36)->rotation.z = -0.22;
  on(2, walnut, 4.65, 1.06, 1.5, 0.24, 0.12, 0.34);
  on(2, gold, 4.65, 1.14, 1.5, 0.2, 0.05, 0.3);
  for (int i = 0; i < 7; i++) on(2, i % 2 ? silver : gold, 4.6 + (i % 3) * 0.05, 1.18, 1.39 + i * 0.037, 0.05, 0.035, 0.05, ball);
  // The painting: a harbour in thick paint.
  Canvas art(256, 192);
  Canvas& c = art;
  for (int i = 0; i < 900; i++) {
    const auto y = (i * 37) % 192;
    const auto x = (i * 101) % 256;
    c.fillStyle =
        y < 92 ? util::one<const char*>({"#e8a24c", "#e87b47", "#f2c66d", "#9d6b8a"}, i % 4) : util::one<const char*>({"#2c5a7a", "#1f4460", "#4c86a0", "#e59a55"}, (i * 7) % 4);
    c.fillRect(x - 12, y - 2, 26, 5);
  }
  c.fillStyle = "#1c1a22";
  for (const auto& [x, s] : Rows<2>{{60, 1}, {128, 1.5}, {196, 0.8}}) {
    c.fillRect(x, 92 - 44 * s, 3, 50 * s);
    c.beginPath();
    c.moveTo(x - 22 * s, 94);
    c.lineTo(x + 24 * s, 94);
    c.lineTo(x + 16 * s, 94 + 9 * s);
    c.lineTo(x - 15 * s, 94 + 9 * s);
    c.fill();
  }
  const auto oils = T::CanvasTexture(art);
  on(3, gold, -4.97, 1.65, 1.3, 0.06, 1, 1.3);
  const auto canvas = on(3, T::MeshStandardMaterial({.map = oils, .roughness = 0.6}), -4.93, 1.65, 1.3, 1.14, 0.84, 1, T::PlaneGeometry(1, 1));
  canvas->rotation.y = PI / 2;
  // A paler patch on the wallpaper where it used to hang.
  const auto ghost = make(T::MeshStandardMaterial({.color = 0xffffff, .roughness = 1, .opacity = 0.2, .transparent = true}), -4.985, 1.65, 1.3, 0.02, 1, 1.3);
  ghost->castShadow = false;
  for (const double x : Each{0.1, 0.7}) {
    on(4, silver, x, 0.79, 0.1, 0.12, 0.03, 0.12, cyl);
    on(4, silver, x, 0.91, 0.1, 0.03, 0.22, 0.03, cyl);
    on(4, white, x, 1.1, 0.1, 0.028, 0.17, 0.028, cyl);
  }
  on(4, silver, 0.4, 0.8, 0.1, 0.34, 0.05, 0.24, ball);
  // The safe: the door swings open and the shelf is empty afterwards.
  make(safe, 1.5, 0.45, -4.34, 0.8, 0.9, 0.06);
  for (const double x : Each{-0.37, 0.37}) make(safe, 1.5 + x, 0.45, -4.2, 0.06, 0.9, 0.5);
  for (const double y : Each{0.03, 0.45, 0.87}) make(safe, 1.5, y, -4.2, 0.8, 0.06, 0.5);
  block(1.5, -4.25, 0.8, 0.6);
  const auto hinge = T::Group();
  hinge->position.set(1.1, 0.45, -3.94);
  scene.add(hinge);
  make(safe, 0.4, 0, 0, 0.8, 0.9, 0.06, cube, hinge);
  const auto wheel = make(steel, 0.42, 0.05, 0.05, 0.2, 0.2, 0.05, T::TorusGeometry(0.4, 0.1, 10, 28), hinge);
  make(black, 0.42, 0.26, 0.04, 0.16, 0.06, 0.02, cube, hinge);
  for (int i = 0; i < 9; i++) on(5, i % 4 ? mat(0x7fa878, 0.9) : gold, 1.28 + (i % 3) * 0.2, 0.53 + std::floor(i / 3) * 0.05, -4.2, 0.16, 0.045, 0.1);
  // ---- Light: one lamp left on. The original's moon never gets past the wall ----------------
  room.lamp(0xffc88c, 7, -4.5, 1.5, 0.4, 8, 1.6);
  room.lamp(0xffc88c, 13, 0.4, 2.3, 0.1, 8, 1.6);
  room.lamp(0xffc88c, 5, 4.4, 1.35, -3.6, 8, 1.6);
  make(black, 0.4, 2.72, 0.1, 0.02, 0.5, 0.02);
  const auto shade = mat(0xe2cfa4, 1);
  shade->side = T::DoubleSide;
  make(shade, 0.4, 2.4, 0.1, 0.6, 0.28, 0.6, T::CylinderGeometry(0.3, 0.5, 1, 26, 1, true));
  make(warm, 0.4, 2.36, 0.1, 0.14, 0.14, 0.14, ball);

  const auto gone = std::make_shared<std::vector<int>>();
  const auto swing = std::make_shared<double>(0);
  const auto show = [=] {
    for (int i = 0; i < 6; i++) items[size_t(i)]->visible = !util::has(*gone, i);
  };
  room.reflections = 0.3;
  room.start = {0, 3.7, 0};
  room.welcome = " · Nobody home. Take what you can";
  room.allowed = [solid](double x, double z) {
    return std::abs(x) < 4.75 && std::abs(z) < 4.4 && !util::some(solid, [&](auto& s) { return std::abs(x - s[0]) < s[2] && std::abs(z - s[1]) < s[3]; });
  };
  room.spot = [=](const Person& w) {
    Chance best;
    double reach = 1.25;
    for (int i = 0; i < 6; i++) {
      const Loot& item = LOOT[i];
      const double d = std::hypot(item.x - w.x, item.z - w.z);
      if (util::has(*gone, i) || d > reach) continue;
      reach = d;
      best = {"take", "", i == 5 ? "Crack the safe" : std::string("Take ") + item.name, i, item.value, item.seconds, item.name};
    }
    return best ? best : w.z > 3.2 && std::abs(w.x) < 1.2 ? Chance{"door", "Leave the flat"} : best;
  };
  room.enter = [=](const Door& door, const std::vector<int>& broken) {
    *gone = broken;
    *swing = util::has(broken, 5);
    const Wallpaper& p = papers[size_t(std::abs(util::round(door.x * 7 + door.z))) % 4];
    Canvas ink(256, 256);
    ink.fillStyle = p.back;
    ink.fillRect(0, 0, 256, 256);
    ink.fillStyle = p.stripe;
    for (int x = 0; x < 256; x += 64) ink.fillRect(x, 0, 32, 256);
    wall->map = T::CanvasTexture(ink);
    wall->map->repeatX = wall->map->repeatY = true;
    wall->map->repeat.set(5, 1.4);
    fabric->color = T::Color(p.sofa);
    show();
  };
  room.open = [=](int i) { gone->push_back(i), show(); };
  room.draw = [=, &room](Walker& w, T::Camera& cam, bool third, double time, double pitch, double look, const Mood& mood) {
    street->color.setRGB(0.08 + mood.day * 1.1, 0.1 + mood.day * 1.05, 0.2 + mood.day);
    screen->color.setRGB(0.1 + 0.05 * std::sin(time * 3), 0.16, 0.24 + 0.05 * std::sin(time * 2.1));
    // Turning the wheel takes a while.
    if (mood.taking == 5) wheel->rotation.z = mood.t * 2.6;
    *swing += ((util::has(*gone, 5) ? 1 : 0) - *swing) * 0.08;
    hinge->rotation.y = -1.9 * *swing;
    room.avatar->draw(&w, third, time);
    roomCamera(cam, w, third, pitch, look, {-4.95, 4.95, -4.55, 4.5});
  };
  return made;
}
