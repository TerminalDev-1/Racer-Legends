#include "studio.hpp"

Studio::Studio() : Room(0x05070b, 0xc3cfe4, 0x343c4c, 1.9) {}
std::unique_ptr<Studio> studio(const T::Tex& wall, const T::Tex& air, std::function<const Newsroom::Slot&()> program) {
  auto made = std::make_unique<Studio>();
  Studio& room = *made;
  T::Scene& scene = room.scene;
  const auto mat = [](int color, double roughness = 0.6, double metalness = 0) {
    return T::MeshStandardMaterial({.color = color, .metalness = metalness, .roughness = roughness});
  };
  const auto lit = [](double r, double g, double b) { return T::MeshBasicMaterial({.color = T::Color(r, g, b)}); };
  const auto floor = mat(0x10151c, 0.16, 0.35), dark = mat(0x151a21, 0.85), black = mat(0x0b0d10, 0.5), steel = mat(0x8d979e, 0.35, 0.8), white = mat(0xeef1f4, 0.3),
             red = mat(0xc81e33, 0.35), strip = lit(3.4, 0.35, 0.5), cool = lit(0.9, 1.8, 3.2), tally = T::MeshBasicMaterial({.color = 0x300404});
  const auto glassy = T::MeshPhysicalMaterial({.color = 0x9fc6d6, .roughness = 0.08, .opacity = 0.16, .transparent = true, .depthWrite = false});
  const auto cube = T::BoxGeometry();
  const auto put = [&](const T::Mat& m, double x, double y, double z, double w, double h, double d, double ry = 0, double rx = 0) {
    const auto o = T::Mesh(cube, m);
    o->position.set(x, y, z);
    o->scale.set(w, h, d);
    o->rotation.set(rx, ry, 0);
    o->castShadow = o->receiveShadow = m->kind != T::Material::basic;
    scene.add(o);
    return o;
  };
  const auto shape = [&](const T::Geometry& geo, const T::Mat& m, double x, double y, double z) {
    const auto o = T::Mesh(geo, m);
    o->position.set(x, y, z);
    scene.add(o);
    return o;
  };
  // ---- The shell -------------------------------------------------------------------
  put(floor, 0, -0.05, 0, 16, 0.1, 14);
  put(black, 0, 5.85, 0, 16, 0.1, 14);
  for (const auto& [x, z, w, d] : Rows<4>{{0, -7, 16, 0.2}, {0, 7, 16, 0.2}, {-8, 0, 0.2, 14}, {8, 0, 0.2, 14}}) put(dark, x, 2.9, z, w, 5.8, d);
  // Acoustic panels.
  const T::Mat felt[2] = {mat(0x202832, 0.98), mat(0x1b222b, 0.98)};
  for (int i = 0; i < 9; i++)
    for (const double y : Each{1.1, 2.3, 3.5}) put(felt[i % 2], -7 + i * 1.75, y, 6.86, 1.6, 1.1, 0.07);
  // ---- The set ----------------------------------------------------------------------
  const auto display = [&](const T::Tex& map, double x, double y, double z, double w, double h, double ry = 0, double k = 1, int part = -1) {
    auto geo = T::PlaneGeometry(w, h);
    if (part >= 0)
      for (size_t i = 0; i < geo->uv.size(); i += 2) geo->uv[i] = (geo->uv[i] + float(part)) / 3;
    shape(geo, T::MeshBasicMaterial({.color = T::Color(k, k, k), .map = map}), x, y, z)->rotation.y = ry;
  };
  // A curved video wall in three pieces.
  for (const auto& [x, z, ry, part] : Rows<4>{{-3.55, -5.95, 0.32, 0}, {0, -6.5, 0, 1}, {3.55, -5.95, -0.32, 2}}) {
    put(black, x, 2.5, z - 0.06, 3.62, 3.3, 0.1, ry);
    display(wall, x, 2.5, z, 3.5, 3.15, ry, 0.82, int(part));
  }
  put(strip, 0, 0.82, -6.3, 11, 0.04, 0.04);
  put(strip, 0, 4.22, -6.3, 11, 0.04, 0.04);
  // The podium and the desk.
  shape(T::CylinderGeometry(4, 4.1, 0.16, 64), mat(0x1c2430, 0.2, 0.3), 0, 0.08, -4.1)->receiveShadow = true;
  shape(T::TorusGeometry(4.06, 0.018, 8, 90), strip, 0, 0.13, -4.1)->rotation.x = PI / 2;
  T::Shape top;
  top.divisions = 40;
  top.absarc(0, 0, 2.35, PI * 0.1, PI * 0.9);
  top.absarc(0, 0.25, 1.45, PI * 0.85, PI * 0.15, true);
  const auto slab = shape(T::ExtrudeGeometry(top, {.depth = 0.07, .bevelThickness = 0.015, .bevelSize = 0.015, .curveSegments = 40}), white, 0, 1.0, -5.2);
  slab->rotation.x = PI / 2;
  slab->castShadow = slab->receiveShadow = true;
  const auto front = mat(0xc81e33, 0.35);
  front->side = T::DoubleSide;
  shape(T::CylinderGeometry(2.2, 2.05, 0.76, 48, 1, true, -PI * 0.4, PI * 0.8), front, 0, 0.54, -5.2)->castShadow = true;
  for (const double y : Each{0.24, 0.85}) shape(T::TorusGeometry(y > 0.5 ? 2.2 : 2.09, 0.014, 8, 60, PI * 0.8), strip, 0, y, -5.2)->rotation.set(PI / 2, 0, PI * 0.1);
  Canvas plate(512, 128);
  plate.fillStyle = "#c81e33";
  plate.fillRect(0, 0, 512, 128);
  plate.fillStyle = "#fff";
  plate.textAlign = "center";
  plate.font = "italic 900 92px Barlow Condensed";
  plate.fillText("RLN NEWS", 256, 96);
  shape(T::PlaneGeometry(1.5, 0.38), T::MeshStandardMaterial({.map = T::CanvasTexture(plate), .roughness = 0.4}), 0, 0.56, -2.975);
  const auto paper = mat(0xf6f3ea, 0.9);
  for (const double x : Each{-0.85, 0.85}) {
    put(paper, x - 0.1, 1.02, -3.42, 0.2, 0.012, 0.28, x * 0.2);
    put(black, x * 1.75, 1.1, -3.62, 0.3, 0.2, 0.015, -x * 0.5, -0.3);
    shape(T::CylinderGeometry(0.04, 0.036, 0.1, 18), red, x * 0.45, 1.06, -3.38);
  }
  // ---- Cameras, prompters and cables ------------------------------------------------
  Tall solid;
  const std::array<double, 3> pedestals[] = {{-2.9, -0.4, -0.55}, {0, 0.25, 0}, {2.9, -0.4, 0.55}};
  for (const auto& [x, z, ry] : pedestals) {
    const auto g = T::Group();
    const auto add = [&](const T::Mat& m, double px, double py, double pz, double w, double h, double d, double rx = 0) {
      const auto o = T::Mesh(cube, m);
      o->position.set(px, py, pz);
      o->scale.set(w, h, d);
      o->rotation.x = rx;
      o->castShadow = m != glassy;
      g->add(o);
    };
    const auto turned = [&](const T::Geometry& geo, const T::Mat& m, double y, double pz) {
      const auto o = T::Mesh(geo, m);
      o->position.set(0, y, pz);
      g->add(o);
    };
    turned(T::CylinderGeometry(0.42, 0.5, 0.14, 24), black, 0.1, 0);
    turned(T::CylinderGeometry(0.1, 0.15, 1.1, 18), steel, 0.7, 0);
    add(black, 0, 1.45, 0.05, 0.3, 0.32, 0.72);
    add(dark, 0, 1.5, 0.5, 0.2, 0.2, 0.2);
    turned(T::CylinderGeometry(0.12, 0.1, 0.36, 24).rotateX(PI / 2), black, 1.45, -0.46);
    // The sheet of glass the script is mirrored in.
    add(glassy, 0, 1.5, -0.72, 0.48, 0.4, 0.01, -0.7);
    add(black, 0, 1.2, -0.74, 0.46, 0.03, 0.34);
    add(tally, 0, 1.66, -0.28, 0.09, 0.05, 0.05);
    for (const double s : Each{-1, 1}) add(steel, s * 0.22, 1.28, 0.62, 0.025, 0.025, 0.6, 0.3);
    g->position.set(x, 0, z);
    g->rotation.y = ry;
    scene.add(g);
    solid.push_back({x, z, 0.7, 0.9});
  }
  for (const auto& [x, z, l, r] : Rows<4>{{-1.6, 2.2, 4.6, 0.5}, {1.4, 2.5, 4.8, -0.35}, {0.1, 3, 4.4, 0.06}}) put(black, x, 0.012, z, 0.04, 0.02, l, r);
  // ---- The grid above -----------------------------------------------------------------
  for (const double z : Each{-4.5, -2, 0.5, 3}) put(steel, 0, 5.1, z, 15, 0.05, 0.05);
  for (const double x : Each{-6, -2, 2, 6}) put(steel, x, 5.16, -0.8, 0.05, 0.05, 12);
  const auto glow = lit(5, 4.5, 3.8);
  for (const auto& [x, z, t] :
       Rows<3>{{-4, -2, 0.7}, {-2, -2, 0.6}, {0, -2, 0.55}, {2, -2, 0.6}, {4, -2, 0.7}, {-3, 0.5, 0.8}, {3, 0.5, 0.8}, {-1.5, -4.5, -0.3}, {1.5, -4.5, -0.3}}) {
    const auto can = T::Group();
    can->add(T::Mesh(T::CylinderGeometry(0.13, 0.17, 0.4, 18), black));
    const auto face = T::Mesh(T::CircleGeometry(0.15, 20), glow);
    face->rotation.x = PI / 2;
    face->position.y = -0.201;
    can->add(face);
    for (const double s : Each{-1, 1}) {
      const auto flap = T::Mesh(cube, black);
      flap->scale.set(0.02, 0.16, 0.3);
      flap->position.set(s * 0.2, -0.26, 0);
      flap->rotation.z = s * 0.5;
      can->add(flap);
    }
    can->position.set(x, 4.8, z);
    can->rotation.x = t;
    scene.add(can);
  }
  // ---- The control room behind glass, on the left ---------------------------------------
  put(dark, -6.3, 0.5, 2.6, 0.14, 1, 5.4);
  put(dark, -6.3, 3.7, 2.6, 0.14, 2, 5.4);
  put(glassy, -6.3, 1.85, 2.6, 0.03, 1.7, 5.4)->castShadow = false;
  for (const double z : Each{-0.1, 1.7, 3.5, 5.3}) put(steel, -6.3, 1.85, z, 0.1, 1.7, 0.06);
  put(dark, -7.15, 2.2, -0.15, 1.6, 4.4, 0.12);
  for (int i = 0; i < 4; i++)
    for (const double y : Each{1.6, 2.35}) display(i == 1 && y > 2 ? air : (i + (y > 2)) % 2 ? wall : air, -7.84, y, 0.9 + i * 1.22, 1.12, 0.65, PI / 2, 0.8);
  put(black, -7.0, 0.82, 2.7, 0.7, 0.07, 4.6);
  const T::Mat buttons[3] = {strip, cool, steel};
  for (int i = 0; i < 40; i++) put(buttons[i % 3], -6.86 + i % 4 * 0.09, 0.865, 0.7 + i / 4 * 0.44, 0.04, 0.02, 0.05);
  solid.push_back({-7, 2.6, 1.0, 3.1});
  // ---- The weather wall, on the right ------------------------------------------------------
  put(black, 7.8, 2.1, 1.6, 0.1, 2.5, 4.2);
  display(air, 7.74, 2.1, 1.6, 4, 2.25, -PI / 2, 0.9);
  put(cool, 7.74, 0.78, 1.6, 0.03, 0.03, 4.2);
  // The way out, and the sign that says when to be quiet.
  const auto door = mat(0x2c3641, 0.5);
  for (const double s : Each{-1, 1}) {
    put(door, s * 0.5, 1.1, 6.82, 0.98, 2.2, 0.08);
    put(steel, s * 0.1, 1.05, 6.76, 0.03, 0.5, 0.04);
  }
  Canvas ink(256, 80);
  ink.fillStyle = "#d3152c";
  ink.fillRect(0, 0, 256, 80);
  ink.fillStyle = "#fff";
  ink.textAlign = "center";
  ink.font = "900 54px Arial";
  ink.fillText("ON AIR", 128, 60, 236);
  const auto onAir = T::CanvasTexture(ink);
  display(onAir, 0, 2.62, 6.76, 0.9, 0.28, PI, 1.8);
  display(onAir, -6.2, 3.1, 2.6, 0.9, 0.28, PI / 2, 1.8);
  // ---- Light ----------------------------------------------------------------------------------
  const auto key = room.lamp(0xfff1df, 95, -1.8, 4.9, -0.2, 14, 1.6), fill = room.lamp(0xdfe9ff, 42, 2.6, 4.6, 0, 14, 1.6);
  for (auto& l : {key, fill}) l->direction = (T::Vector3(0, 1.1, -4.6) - l->position).normalize();
  key->angle = 0.62, key->penumbra = 0.6, key->shadows = true;
  fill->angle = 0.7, fill->penumbra = 0.8;
  room.lamp(0xff5570, 9, 0, 3.6, -6, 7, 1.8);
  room.lamp(0xc9d8f2, 60, 0.5, 4.4, 3.6, 15, 1.5);
  room.lamp(0x7fb4ff, 7, -6.9, 2.9, 2.6, 5, 1.5);
  // ---- People ----------------------------------------------------------------------------------
  struct Someone {
    Pedestrian look;
    Person w;
    Someone(const T::Object3D& in, const char* outfit, double x, double z, double yaw, Pose pose) : look(in, outfit, 0) { w.x = x, w.z = z, w.yaw = yaw, w.pose = pose; }
  };
  using People = std::vector<std::shared_ptr<Someone>>;
  People anchors, crew;
  const auto cast = [&](const char* outfit, double x, double z, double yaw, Pose pose) { return std::make_shared<Someone>(scene.root, outfit, x, z, yaw, pose); };
  for (int i = 0; i < 2; i++) {
    anchors.push_back(cast(i ? "anchor1" : "anchor0", i ? 0.78 : -0.78, -4.28, PI + (i ? -0.08 : 0.08), Pose::seated));
    anchors.back()->w.lift = 0.2;
  }
  for (const auto& [x, z, ry] : pedestals) {
    crew.push_back(cast("crew", x + std::sin(ry) * 0.98, z + std::cos(ry) * 0.98, ry, Pose::waiting));
    solid.push_back({crew.back()->w.x, crew.back()->w.z, 0.32, 0.32});
  }
  crew.push_back(cast("reporter", 5.1, -1.9, 0.9, Pose::phone));
  crew.push_back(cast("crew", -6.62, 1.6, PI / 2, Pose::seated));
  crew.push_back(cast("crew", -6.62, 3.7, PI / 2, Pose::seated));
  solid.push_back({5.1, -1.9, 0.4, 0.4});
  room.reflections = 0.3;
  room.start = {0, 5.7, 0};
  room.welcome = " · Quiet please, we are on air";
  room.allowed = [=](double x, double z) {
    return std::abs(x) < 7.4 && z < 6.5 && z > -1.6 && !util::some(solid, [&](auto& s) { return std::abs(x - s[0]) < s[2] && std::abs(z - s[1]) < s[3]; });
  };
  room.spot = [](const Person& w) { return w.z > 5.1 && std::abs(w.x) < 1.4 ? Chance{"door", "Leave the studio"} : Chance{}; };
  const auto eye = std::make_shared<T::Camera>();
  room.shot = [=](const Newsroom::Slot& p) -> T::Camera& {
    const double creep = 0.06 * std::min(1., p.t / 8);
    if (p.shot == Newsroom::Slot::weather) {
      eye->position.set(-1.5, 2.1, -0.9);
      eye->lookAt({0.75, 1.15, -4.4});
      eye->fov = 38;
    } else {
      const double x = p.who ? 0.78 : -0.78;
      eye->position.set(x * 0.7, 1.5, -1.25 - creep * 4);
      // Leave room for the picture next to the head.
      eye->lookAt({x + (p.who ? -0.42 : 0.42), 1.24, -4.3});
      eye->fov = 22;
    }
    eye->near = 0.1, eye->far = 40, eye->aspect = 16.0 / 9;
    eye->updateProjectionMatrix();
    eye->updateMatrixWorld();
    return *eye;
  };
  room.people = [=](double time, const Newsroom::Slot& p) {
    using Slot = Newsroom::Slot;
    for (size_t i = 0; i < anchors.size(); i++) {
      anchors[i]->w.talking = p.shot != Slot::photo && p.shot != Slot::live && size_t(p.who) == i;
      anchors[i]->look.draw(&anchors[i]->w, true, time + double(i) * 1.3);
    }
    for (size_t i = 0; i < crew.size(); i++) crew[i]->look.draw(&crew[i]->w, true, time + double(i) * 0.9);
    if (p.shot == Slot::live)
      tally->color.setRGB(0.25, 0.02, 0.02);
    else
      tally->color.setRGB(5, 0.2, 0.2);
  };
  room.draw = [&room, program](Walker& w, T::Camera& cam, bool third, double time, double pitch, double look, const Mood&) {
    room.people(time, program());
    room.avatar->draw(&w, third, time);
    roomCamera(cam, w, third, pitch, look, {-6.1, 7.7, -6, 6.8});
  };
  room.settle();
  return made;
}
