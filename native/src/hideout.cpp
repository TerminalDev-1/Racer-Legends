// Port of hideout.js: your older brother's place. A map of the world with a red
// thread across it, a wall of screens, a printer for passports, and one table
// with everything you need on it.
#include "escape.hpp"
#include "room.hpp"

static T::Tex brickwork(double across) {
  Canvas p(512, 512);
  p.fillStyle = "#4b423c";
  p.fillRect(0, 0, 512, 512);
  int64_t seed = 4;
  const auto r = [&] { return double(seed = seed * 16807 % 2147483647) / 2147483647; };
  for (int j = 0; j < 16; j++)
    for (int i = -1; i < 8; i++) {
      const double v = 0.78 + r() * 0.4;
      p.fillStyle = rgba(122 * v, 72 * v, 56 * v, 1);
      p.fillRect(i * 64 + j % 2 * 32 + 2, j * 32 + 2, 60, 28);
    }
  const auto t = T::CanvasTexture(p, true, 8);
  t->repeatX = t->repeatY = true;
  t->repeat = {across, 2.6};
  return t;
}
// Rough outlines in degrees of longitude and latitude.
static const std::vector<std::vector<T::Vector2>> land{
    {{-168, 66},
     {-140, 70},
     {-95, 72},
     {-80, 63},
     {-60, 52},
     {-66, 45},
     {-75, 38},
     {-81, 26},
     {-97, 26},
     {-97, 18},
     {-83, 9},
     {-92, 15},
     {-106, 22},
     {-118, 34},
     {-125, 48},
     {-135, 58},
     {-160, 58}},
    {{-78, 9}, {-60, 10}, {-50, 0}, {-35, -7}, {-40, -22}, {-55, -35}, {-66, -45}, {-70, -54}, {-75, -48}, {-71, -30}, {-71, -17}, {-81, -5}},
    {{-17, 15}, {-10, 30}, {-6, 36}, {10, 37}, {32, 31}, {43, 12}, {51, 11}, {40, -10}, {35, -24}, {20, -35}, {12, -17}, {9, 4}, {-8, 5}},
    {{-9, 38},  {-9, 43},  {-1, 46},  {2, 51},   {8, 54},   {11, 59},  {5, 60},   {12, 66},  {25, 71}, {40, 67}, {70, 73}, {105, 77}, {140, 73}, {178, 68},
     {160, 60}, {140, 53}, {128, 42}, {122, 38}, {121, 28}, {108, 20}, {106, 10}, {100, 13}, {98, 8},  {94, 17}, {88, 22}, {80, 14},  {77, 8},   {73, 17},
     {68, 24},  {57, 26},  {58, 20},  {45, 13},  {35, 28},  {36, 36},  {27, 37},  {22, 37},  {16, 40}, {12, 44}, {3, 43},  {-2, 37}},
    {{-5, 50}, {1, 51}, {-1, 55}, {-4, 58}, {-5, 54}},
    {{114, -22}, {131, -12}, {142, -11}, {153, -27}, {147, -38}, {135, -34}, {116, -35}},
    {{96, 5}, {104, -5}, {115, -8}, {119, 1}, {109, 2}, {101, 3}},
    {{-50, 60}, {-30, 68}, {-20, 80}, {-60, 81}, {-55, 69}},
    {{131, 33}, {140, 36}, {142, 44}, {137, 37}}};
static const T::Vector2 cities[] = {{-0.3, 51.4}, {74.3, 31.5}, {72.8, 19}, {-74, 40.7}};
// The world, with a thread from there to here.
static T::Tex atlas(const std::string& from) {
  Canvas ink(1024, 560);
  const auto X = [](double a) { return 40 + (a + 170) / 350 * 944; };
  const auto Y = [](double b) { return 30 + (84 - b) / 142 * 500; };
  ink.fillStyle = "#c9b68e";
  ink.fillRect(0, 0, 1024, 560);
  ink.strokeStyle = "#a48f66";
  ink.lineWidth = 1;
  for (int a = -160; a <= 180; a += 20) ink.beginPath(), ink.moveTo(X(a), 24), ink.lineTo(X(a), 536), ink.stroke();
  for (int b = -40; b <= 80; b += 20) ink.beginPath(), ink.moveTo(34, Y(b)), ink.lineTo(990, Y(b)), ink.stroke();
  for (auto& shape : land) {
    ink.beginPath();
    for (size_t i = 0; i < shape.size(); i++) i ? ink.lineTo(X(shape[i].x), Y(shape[i].y)) : ink.moveTo(X(shape[i].x), Y(shape[i].y));
    ink.closePath();
    ink.fillStyle = "#8a7a4d";
    ink.strokeStyle = "#5c4d2c";
    ink.lineWidth = 5;
    ink.stroke();
    ink.fill();
  }
  ink.strokeStyle = "#5c4d2c";
  ink.lineWidth = 6;
  ink.strokeRect(20, 16, 984, 528);
  int there = 0;
  for (int i = 0; i < 4; i++)
    if (from == worlds[i].key) there = i;
  const T::Vector2 a{X(cities[there].x), Y(cities[there].y)}, b{X(cities[int(region)].x), Y(cities[int(region)].y)};
  ink.strokeStyle = "#c01f1b";
  ink.lineWidth = 5;
  ink.beginPath();
  ink.moveTo(a.x, a.y);
  ink.quadraticCurveTo((a.x + b.x) / 2, std::min(a.y, b.y) - 70, b.x, b.y);
  ink.stroke();
  ink.font = "900 30px Arial";
  for (const auto& [p, name] : {std::pair{a, std::string(from.empty() ? "" : worlds[there].city)}, {b, std::string(world->city)}}) {
    ink.fillStyle = "#c01f1b";
    ink.beginPath();
    ink.arc(p.x, p.y, 11, 0, 7);
    ink.fill();
    if (name.empty()) continue;
    const double w = ink.measureText(name) + 18, u = std::min(1000 - w, std::max(26., p.x - w / 2));
    ink.fillStyle = "#f5eeda";
    ink.fillRect(u, p.y + 16, w, 40);
    ink.fillStyle = "#2a2116";
    ink.fillText(name, u + 9, p.y + 47);
  }
  return T::CanvasTexture(ink, true, 8);
}
static T::Tex cover() {
  static const char* const colors[] = {"#14213f", "#1d4a35", "#1b2445", "#17274d"};
  static const char* const names[] = {"UNITED KINGDOM", "PAKISTAN", "INDIA", "UNITED STATES"};
  Canvas p(176, 250);
  p.fillStyle = colors[int(region)];
  p.fillRect(0, 0, 176, 250);
  p.fillStyle = "#d9b45c";
  p.textAlign = "center";
  p.font = "700 19px Georgia";
  p.fillText(names[int(region)], 88, 46, 160);
  p.font = "700 23px Georgia";
  p.fillText("PASSPORT", 88, 218);
  p.lineWidth = 5;
  p.strokeStyle = "#d9b45c";
  p.beginPath();
  p.arc(88, 125, 36, 0, 7);
  p.stroke();
  for (int i = 0; i < 12; i++) {
    p.save();
    p.translate(88, 125);
    p.rotate(i * PI / 6);
    p.fillRect(-2, -28, 4, 22);
    p.restore();
  }
  return T::CanvasTexture(p);
}
Rooms hideout(const WayOut& escape) {
  auto made = std::make_unique<Room>(0x0b0a0c, 0xbfc9e6, 0x4a3524, 0.75);
  Room& room = *made;
  T::Scene& scene = room.scene;
  const auto mat = [](int color, double roughness = 0.7, double metalness = 0) {
    return T::MeshStandardMaterial({.color = color, .metalness = metalness, .roughness = roughness});
  };
  const auto lit = [](double r, double g, double b) { return T::MeshBasicMaterial({.color = T::Color(r, g, b)}); };
  const auto cube = T::BoxGeometry(), cyl = T::CylinderGeometry(0.5, 0.5, 1, 24), ball = T::SphereGeometry(0.5, 20, 14);
  const auto make = [&](const T::Mat& m, double x, double y, double z, double w, double h, double d, const T::Geometry& geo = {}) {
    const auto o = T::Mesh(geo ? geo : cube, m);
    o->position.set(x, y, z);
    o->scale.set(w, h, d);
    o->castShadow = o->receiveShadow = m->kind != T::Material::basic;
    scene.add(o);
    return o;
  };
  const auto floor = T::MeshStandardMaterial({.map = oak(0x5b4632, 6), .roughness = 0.55}), wood = T::MeshStandardMaterial({.map = oak(0x3f2a1c, 1), .roughness = 0.5}),
             plaster = mat(0x8f897d, 0.95), black = mat(0x141518, 0.5, 0.2), steel = mat(0x7d858b, 0.35, 0.8), cloth = mat(0x33413b, 0.95), cushion = mat(0x6b2d24, 0.95),
             paper = mat(0xe8e2d2, 0.9), card = mat(0xa27c4f, 0.95), rug = mat(0x4b1f22, 1), trim = mat(0xb08a4a, 1), pin = mat(0xd23a2a, 0.4);
  const auto bricks = [](double across) { return T::MeshStandardMaterial({.map = brickwork(across), .roughness = 0.92}); };
  // ---- Shell --------------------------------------------------------------------
  make(floor, 0, -0.05, 0, 9.4, 0.1, 8.6);
  make(plaster, 0, 2.95, 0, 9.4, 0.1, 8.6);
  make(bricks(5), 0, 1.45, -4.25, 9.4, 2.9, 0.1);
  make(plaster, 0, 1.45, 4.25, 9.4, 2.9, 0.1);
  make(bricks(4.6), -4.65, 1.45, 0, 0.1, 2.9, 8.6);
  make(plaster, 4.65, 1.45, 0, 0.1, 2.9, 8.6);
  for (const double x : Each{-3, 0, 3}) make(wood, x, 2.82, 0, 0.18, 0.2, 8.5);
  for (const auto& [x, z, w, d] : Rows<4>{{0, -4.18, 9.2, 0.04}, {0, 4.18, 9.2, 0.04}, {-4.58, 0, 0.04, 8.4}, {4.58, 0, 0.04, 8.4}}) make(black, x, 0.07, z, w, 0.14, d);
  // The door, with more locks than it needs.
  make(wood, 0, 1.06, 4.17, 1, 2.12, 0.07);
  for (const double x : Each{-0.56, 0.56}) make(black, x, 1.08, 4.17, 0.1, 2.2, 0.1);
  make(black, 0, 2.17, 4.17, 1.22, 0.1, 0.1);
  for (const double y : Each{1.0, 1.28, 1.5, 1.72}) make(steel, 0.38, y, 4.11, 0.09, 0.09, 0.05);
  // A window with the blinds down and the city behind it.
  const auto street = T::MeshBasicMaterial({.map = outdoors()});
  make(black, 4.58, 1.65, -0.4, 0.06, 1.5, 2.2);
  make(street, 4.54, 1.65, -0.4, 0.02, 1.36, 2.06);
  for (int i = 0; i < 17; i++) make(plaster, 4.48, 1.02 + i * 0.08, -0.4, 0.06, 0.012, 2.1)->rotation.z = 0.55;
  const auto chart = T::MeshStandardMaterial({.map = atlas(""), .roughness = 0.9});
  make(chart, -1.2, 1.72, -4.17, 3.3, 1.8, 0.02);
  for (const auto& [x, y] : Rows<2>{{-2.8, 2.58}, {0.4, 2.58}, {-2.8, 0.86}, {0.4, 0.86}}) make(pin, x, y, -4.15, 0.05, 0.05, 0.05, ball);
  for (const auto& [x, y, r] : Rows<3>{{1.0, 2.2, 0.08}, {1.35, 1.8, -0.1}, {0.95, 1.45, 0.05}}) make(paper, x, y, -4.17, 0.27, 0.34, 0.01)->rotation.z = r;
  // ---- The desk: screens and a scanner that listens to the police -------------------
  make(wood, 3.2, 0.74, -3.5, 2.3, 0.06, 0.95);
  for (const double x : Each{2.15, 4.25}) make(black, x, 0.37, -3.5, 0.06, 0.74, 0.8);
  std::vector<T::Mat> screens;
  for (const auto& [x, y, r] : Rows<3>{{2.55, 1.16, 0.22}, {3.3, 1.2, 0}, {4.0, 1.16, -0.24}}) {
    make(black, x, y, -3.78, 0.7, 0.44, 0.03)->rotation.y = r;
    screens.push_back(lit(0.12, 0.3, 0.42));
    make(screens.back(), x + std::sin(r) * 0.02, y, -3.76, 0.65, 0.39, 0.005)->rotation.y = r;
    make(black, x, 0.85, -3.8, 0.06, 0.2, 0.06);
  }
  make(black, 2.5, 0.84, -3.35, 0.26, 0.14, 0.3);
  const auto light = make(lit(0.2, 2.4, 0.5), 2.58, 0.9, -3.19, 0.02, 0.02, 0.01);
  make(black, 3.35, 0.785, -3.35, 0.5, 0.02, 0.18);
  make(cushion, 3.2, 0.5, -2.55, 0.5, 0.1, 0.5);
  make(cushion, 3.2, 0.86, -2.3, 0.48, 0.6, 0.08);
  make(steel, 3.2, 0.25, -2.55, 0.06, 0.5, 0.06, cyl);
  // ---- The table in the middle ------------------------------------------------------
  make(rug, 0, 0.012, 0, 4, 0.02, 2.9);
  make(trim, 0, 0.016, 0, 3.6, 0.02, 2.5);
  make(rug, 0, 0.02, 0, 3.45, 0.02, 2.35);
  make(wood, 0, 0.78, -0.2, 1.9, 0.07, 0.95);
  for (const double x : Each{-0.85, 0.85})
    for (const double z : Each{-0.58, 0.18}) make(wood, x, 0.39, z, 0.08, 0.78, 0.08);
  const auto edge = mat(0x14213f, 0.7);
  const auto passport = T::Mesh(T::BoxGeometry(0.19, 0.018, 0.27), {edge, edge, T::MeshStandardMaterial({.map = cover(), .roughness = 0.6}), edge, edge, edge});
  passport->castShadow = true;
  passport->position.set(-0.42, 0.826, -0.1);
  passport->rotation.y = 0.2;
  scene.add(passport);
  // The gun, on an oily cloth.
  make(paper, 0.42, 0.818, -0.12, 0.46, 0.006, 0.34)->rotation.y = -0.15;
  const auto gun = T::Group();
  const auto iron = mat(0x1a1c20, 0.35, 0.75);
  for (const auto& [w, h, d, x, z, r] : Rows<6>{{0.21, 0.034, 0.036, 0, 0, 0}, {0.16, 0.03, 0.03, 0.005, 0.028, 0}, {0.05, 0.03, 0.12, 0.075, 0.085, 0.18}}) {
    const auto b = T::Mesh(cube, iron);
    b->scale.set(w, h, d);
    b->position.set(x, 0, z);
    b->rotation.y = r;
    b->castShadow = true;
    gun->add(b);
  }
  gun->position.set(0.42, 0.842, -0.15);
  gun->rotation.y = -0.4;
  scene.add(gun);
  make(black, 0.78, 0.85, -0.42, 0.14, 0.06, 0.09);
  make(card, -0.75, 0.9, -0.45, 0.24, 0.16, 0.2);
  make(steel, 0.02, 0.86, -0.46, 0.08, 0.09, 0.08, cyl);
  // ---- A sofa that is also a bed, boxes, a printer ------------------------------------
  make(cloth, -3.9, 0.32, 0.5, 0.95, 0.3, 2.4);
  make(cloth, -4.3, 0.66, 0.5, 0.26, 0.62, 2.4);
  for (const double z : Each{-0.7, 1.7}) make(cloth, -3.9, 0.5, z, 0.95, 0.42, 0.2);
  make(cushion, -4.0, 0.56, -0.25, 0.22, 0.4, 0.42)->rotation.z = 0.35;
  make(mat(0x7c8d9c, 0.95), -3.75, 0.49, 1.05, 0.8, 0.06, 1.1);
  for (const auto& [x, y, z, w, h, r] :
       Rows<6>{{-4.0, 0.25, -2.9, 0.7, 0.5, 0.1}, {-3.95, 0.72, -2.95, 0.56, 0.42, -0.2}, {-3.2, 0.22, -3.5, 0.6, 0.44, 0.4}, {4.0, 0.25, 2.9, 0.7, 0.5, -0.2}}) {
    make(card, x, y, z, w, h, w * 0.85)->rotation.y = r;
    make(paper, x, y + h / 2 + 0.002, z, w * 0.16, 0.004, w * 0.86)->rotation.y = r;
  }
  make(wood, 3.9, 0.42, 1.5, 0.7, 0.84, 0.9);
  make(paper, 3.9, 1.0, 1.5, 0.5, 0.3, 0.55);
  make(black, 3.9, 1.16, 1.5, 0.46, 0.02, 0.5);
  const Tall solid{{0, -0.2, 1.1, 0.62}, {3.2, -3.2, 1.35, 1.2}, {-3.95, 0.5, 0.75, 1.4}, {-3.8, -3.1, 1.0, 0.9}, {3.95, 2.0, 0.65, 1.3}};
  // ---- Light ----------------------------------------------------------------------------
  const auto lamp = room.lamp(0xffca86, 62, 0, 2.45, -0.15, 9, 1.5);
  lamp->angle = 0.95, lamp->penumbra = 0.7, lamp->shadows = true;
  make(black, 0, 2.72, -0.15, 0.02, 0.3, 0.02);
  const auto shade = mat(0x141518, 0.5, 0.2);
  shade->side = T::DoubleSide;
  make(shade, 0, 2.5, -0.15, 0.5, 0.22, 0.5, T::CylinderGeometry(0.2, 0.5, 1, 26, 1, true));
  make(lit(3.8, 2.8, 1.5), 0, 2.46, -0.15, 0.13, 0.13, 0.13, ball);
  room.lamp(0x7fb6ff, 5, 3.2, 1.3, -3.1, 7, 1.6);
  room.lamp(0xffb46a, 7, -4.0, 1.7, 2.6, 7, 1.6);
  room.lamp(0xffd9a0, 7, -1.2, 2.6, -3.3, 7, 1.6);
  make(black, -4.0, 0.85, 2.6, 0.05, 1.7, 0.05);
  make(lit(2.2, 1.4, 0.7), -4.0, 1.75, 2.6, 0.34, 0.26, 0.34, cyl);
  // ---- Him -------------------------------------------------------------------------------
  const auto him = std::make_shared<Pedestrian>(scene.root, "brother");
  const auto man = std::make_shared<Person>();
  man->x = 0.1, man->z = -1.5, man->yaw = PI;
  room.speaker = man.get();
  room.reflections = 0.35;
  room.start = {0, 3.2, 0};
  room.allowed = [=](double x, double z) {
    return std::abs(x) < 4.35 && std::abs(z) < 3.9 &&
           !util::some(solid, [&](auto& s) { return std::abs(x - s[0]) < s[2] + 0.2 && std::abs(z - s[1]) < s[3] + 0.2; }) && std::hypot(x - man->x, z - man->z) > 0.55;
  };
  const WayOut* const story = &escape;
  room.spot = [=](const Person& w) -> Chance {
    const bool near = std::hypot(w.x, w.z - 0.3) < 1.9;
    if (story->stage() == WayOut::brother && near) return {"brother", "Talk to your brother"};
    if (story->stage() == WayOut::papers && near) {
      if (!story->renamed && (w.x < 0.05 || story->gun)) return {"passport", "Take your new passport"};
      if (!story->gun) return {"pistol", "Take the gun"};
    }
    if (w.z > 2.7 && std::abs(w.x) < 1 && story->renamed && story->gun) return {"door", "Go outside"};
    return {};
  };
  room.enter = [=](auto&, auto&) { chart->map = atlas(story->from); };
  const auto was = std::make_shared<double>(0);
  room.draw = [=, &room](Walker& w, T::Camera& cam, bool third, double time, double pitch, double look, const Mood& mood) {
    const double dt = util::clamp(time - *was, 0, 0.1);
    *was = time;
    street->color.setRGB(0.1 + mood.day, 0.12 + mood.day, 0.22 + mood.day);
    passport->visible = !story->renamed;
    gun->visible = !story->gun;
    for (size_t i = 0; i < screens.size(); i++) screens[i]->color.setRGB(0.1 + 0.05 * std::sin(time * (2 + double(i))), 0.28 + 0.08 * std::sin(time * 3.1 + double(i)), 0.4);
    light->visible = std::fmod(time, 1) > 0.4;
    turnTo(man->yaw, std::atan2(man->x - w.x, man->z - w.z), std::min(1., dt * 4));
    him->draw(man.get(), true, time);
    room.avatar->draw(&w, third, time);
    roomCamera(cam, w, third, pitch, look, {-4.5, 4.5, -4.1, 4.1});
  };
  return made;
}
