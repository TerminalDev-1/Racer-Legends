// Port of station.js: the interrogation room, with one table, one lamp and one
// mirror. The player sits cuffed at z = 0.95 and looks towards -z, where Officer
// Reyes sits.
#include "../engine/panel.hpp"
#include "mode.hpp"
#include "room.hpp"

Rooms station() {
  auto made = std::make_unique<Room>(0x07090c, 0xa9c2cc, 0x3b3328, 1.15);
  Room& room = *made;
  T::Scene& scene = room.scene;
  const auto mat = [&](int color, double roughness = 0.85, double metalness = 0) {
    return T::MeshStandardMaterial({.color = color, .metalness = metalness, .roughness = roughness});
  };
  const auto wall = mat(0x59666b, 0.95);
  const auto lower = mat(0x2c3a41, 0.8);
  const auto floor = mat(0x33383a, 0.6);
  const auto steel = mat(0x9aa3a8, 0.35, 0.85);
  const auto dark = mat(0x14181b, 0.5);
  const auto top = mat(0x6d7478, 0.42, 0.55);
  const auto door = mat(0x39474d, 0.5, 0.3);
  const auto paper = mat(0xe9e4d6, 0.95);
  const auto folder = mat(0xb98b4c, 0.9);
  const auto cup = mat(0xf1efe8, 0.6);
  const auto cube = T::BoxGeometry();
  const auto tube = T::CylinderGeometry(1, 1, 1, 24);
  const auto make = [&](const T::Mat& m, double x, double y, double z, double w, double h, double d, const T::Geometry& geo = {}) {
    const auto o = T::Mesh(geo ? geo : cube, m);
    o->position.set(x, y, z);
    o->scale.set(w, h, d);
    o->castShadow = o->receiveShadow = true;
    scene.add(o);
    return o;
  };
  // Room: 4.6 m wide, 5.4 m deep, 2.9 m high.
  make(floor, 0, -0.05, 0, 4.6, 0.1, 5.4);
  make(mat(0x23282b), 0, 2.95, 0, 4.6, 0.1, 5.4);
  for (const auto& [x, z, w, d] : Rows<4>{{0, -2.7, 4.6, 0.1}, {0, 2.7, 4.6, 0.1}, {-2.3, 0, 0.1, 5.4}, {2.3, 0, 0.1, 5.4}}) {
    make(wall, x, 1.95, z, w, 1.9, d);
    make(lower, x, 0.5, z, w + (w < 1 ? 0.03 : 0), 1, d + (d < 1 ? 0.03 : 0));
    make(dark, x, 1.01, z, w + (w < 1 ? 0.04 : 0), 0.035, d + (d < 1 ? 0.04 : 0));
  }
  // Floor joints and wall seams keep the big surfaces from looking flat.
  for (int i = -3; i <= 3; i++) make(dark, 0, 0.001, i * 0.77, 4.6, 0.002, 0.008);
  for (int i = -2; i <= 2; i++) {
    make(dark, i * 0.92, 0.001, 0, 0.008, 0.002, 5.4);
    make(dark, i * 0.92, 1.95, -2.648, 0.006, 1.86, 0.004);
  }
  // One-way mirror behind the officer.
  make(dark, -0.35, 1.78, -2.63, 2.5, 1.12, 0.06);
  const auto mirror = make(T::MeshPhysicalMaterial({.color = 0x1a252b, .metalness = 0.9, .roughness = 0.06, .clearcoat = 1}), -0.35, 1.78, -2.595, 2.36, 0.98, 0.02);
  mirror->castShadow = false;
  // Steel door with a wired window, on the right.
  make(dark, 1.62, 1.06, -2.63, 1.06, 2.16, 0.07);
  make(door, 1.62, 1.05, -2.6, 0.94, 2.08, 0.07);
  make(T::MeshStandardMaterial({.color = 0x9fc2c8, .roughness = 0.3, .emissive = 0x34545c}), 1.62, 1.62, -2.56, 0.3, 0.42, 0.02);
  for (const double i : Each{-1, 0, 1}) make(dark, 1.62 + i * 0.08, 1.62, -2.545, 0.006, 0.42, 0.006);
  make(steel, 1.27, 1.02, -2.54, 0.14, 0.03, 0.05);
  // Sign and clock.
  Canvas board(512, 160);
  Canvas& c = board;
  c.fillStyle = "#16324a";
  c.fillRect(0, 0, 512, 160);
  c.fillStyle = "#f2f5f7";
  c.textAlign = "center";
  c.font = "900 52px Arial";
  c.fillText("INTERVIEW 2", 256, 72);
  c.font = "600 27px Arial";
  c.fillText("You are being recorded", 256, 120);
  const auto sign = T::CanvasTexture(board);
  make(T::MeshStandardMaterial({.map = sign, .roughness = 0.7}), 1.62, 2.4, -2.64, 0.72, 0.225, 0.01);

  // Table, bolted down, with a ring for the handcuffs.
  make(top, 0, 0.74, 0, 1.5, 0.045, 0.9, T::RoundedBoxGeometry(1, 1, 1, 3, 0.02));
  for (const double x : Each{-0.66, 0.66}) {
    make(steel, x, 0.36, 0, 0.05, 0.72, 0.62);
    make(dark, x, 0.015, 0, 0.14, 0.03, 0.8);
  }
  const auto ring = make(steel, 0, 0.775, -0.02, 0.05, 0.05, 0.05, T::TorusGeometry(1, 0.2, 10, 28));
  ring->rotation.y = PI / 2;
  const auto chair = [&](double z, double turn) {
    const auto g = T::Group();
    const auto add = [&](const T::Mat& m, double x, double y, double k, double w, double h, double d) {
      const auto o = make(m, x, y, k, w, h, d);
      scene.root->remove(o);
      g->add(o);
    };
    add(dark, 0, 0.44, 0, 0.44, 0.045, 0.42);
    add(dark, 0, 0.78, 0.2, 0.42, 0.28, 0.035);
    for (const double x : Each{-0.19, 0.19}) {
      add(steel, x, 0.22, -0.17, 0.025, 0.44, 0.025);
      add(steel, x, 0.46, 0.2, 0.025, 0.92, 0.025);
    }
    g->position.z = z;
    g->rotation.y = turn;
    scene.add(g);
  };
  chair(0.98, 0);
  chair(-0.98, PI);
  // What lies on the table: the file, a recorder, a coffee.
  const auto file = T::Group();
  scene.add(file);
  for (const auto& [m, y, w, d, r] : {std::tuple{folder, 0.768, 0.3, 0.38, 0.}, std::tuple{paper, 0.774, 0.26, 0.35, 0.06}, std::tuple{paper, 0.778, 0.26, 0.35, -0.04}}) {
    const auto sheet = make(m, 0, y, 0, w, 0.005, d);
    scene.root->remove(sheet);
    sheet->rotation.y = r;
    file->add(sheet);
  }
  file->position.set(0.42, 0, -0.14);
  file->rotation.y = -0.3;
  make(dark, -0.44, 0.782, -0.05, 0.11, 0.035, 0.17);
  const auto red = T::MeshBasicMaterial({.color = 0xff2a1f});
  make(red, -0.44, 0.803, -0.11, 0.012, 0.008, 0.012, T::SphereGeometry(1, 12, 10));
  make(cup, -0.3, 0.81, -0.28, 0.036, 0.1, 0.036, tube);
  make(mat(0x2b170c, 0.3), -0.3, 0.858, -0.28, 0.031, 0.006, 0.031, tube);
  // Camera in the corner.
  make(dark, -2.12, 2.62, -2.5, 0.1, 0.1, 0.2)->rotation.y = -0.7;
  make(red, -2.03, 2.64, -2.42, 0.011, 0.011, 0.011, T::SphereGeometry(1, 10, 8));

  // A single hard lamp over the table. The rest of the room stays dim.
  make(dark, 0, 2.5, -0.05, 0.012, 0.85, 0.012);
  const auto shade = mat(0x14181b, 0.5);
  shade->side = T::DoubleSide;
  make(shade, 0, 2.08, -0.05, 0.25, 0.14, 0.25, T::CylinderGeometry(0.3, 1, 1, 28, 1, true));
  make(T::MeshBasicMaterial({.color = T::Color(6, 5, 3.5)}), 0, 2.04, -0.05, 0.055, 0.055, 0.055, T::SphereGeometry(1, 18, 14))->castShadow = false;
  const auto spot = room.lamp(0xffe7bd, 19, 0, 2.06, -0.05, 5, 1.7);
  spot->direction.set(0, -1, 0);
  spot->angle = 0.98, spot->penumbra = 0.75;
  spot->shadows = true;
  // Light bouncing off the table keeps faces readable.
  room.lamp(0xffe2b8, 1.25, 0.5, 1.15, 0.5, 3.2, 1.6);

  // Your own cuffed hands, for the first-person view.
  const auto hands = T::Group();
  scene.add(hands);
  const auto sleeve = mat(criminal ? 0x14151a : 0xca5321, 0.85);
  const auto skin = mat(criminal ? 0x0f1013 : 0xc98d68, 0.7);
  for (const double s : Each{-1, 1}) {
    const auto arm = T::Group();
    const auto add = [&](const T::Geometry& geo, const T::Mat& m, double x, double y, double z, double rx = 0) {
      const auto o = T::Mesh(geo, m);
      o->position.set(x, y, z);
      o->rotation.x = rx;
      o->castShadow = o->receiveShadow = true;
      arm->add(o);
    };
    add(T::CapsuleGeometry(0.047, 0.42, 8, 18), sleeve, 0, 0, 0.28, PI / 2);
    add(T::CylinderGeometry(0.05, 0.05, 0.05, 20), dark, 0, 0, 0.035, PI / 2);
    add(T::TorusGeometry(0.044, 0.0085, 10, 28), steel, 0, 0, -0.012);
    add(T::TorusGeometry(0.044, 0.0085, 10, 28), steel, 0, 0, 0.004);
    add(T::CapsuleGeometry(0.036, 0.05, 8, 18), skin, 0, -0.004, -0.06, PI / 2);
    for (int i = 0; i < 4; i++) add(T::CapsuleGeometry(0.0105, 0.045, 5, 10), skin, (i - 1.5) * 0.0205, -0.004 - std::abs(i - 1.5) * 0.003, -0.125, PI / 2 + 0.25);
    add(T::CapsuleGeometry(0.0125, 0.035, 5, 10), skin, -s * 0.043, 0.006, -0.075, PI / 2);
    arm->position.set(s * 0.085, 0.815, 0.12);
    arm->rotation.y = s * 0.3;
    hands->add(arm);
  }
  for (int i = -2; i <= 2; i++) {
    const auto link = T::Mesh(T::TorusGeometry(0.011, 0.0032, 8, 16), steel);
    link->position.set(i * 0.018, 0.812 - 0.006 * (2 - std::abs(i)), 0.115);
    link->rotation.set(i % 2 ? 0 : PI / 2, 0, PI / 2);
    hands->add(link);
  }

  const auto reyes = std::make_shared<Pedestrian>(scene.root, "police"), partner = std::make_shared<Pedestrian>(scene.root, "police");
  struct People {
    Person me, boss, guard;
    double slam = 0, last = 0;
  };
  const auto p = std::make_shared<People>();
  p->me.z = 0.95, p->me.yaw = 0, p->me.pose = Pose::table;
  p->boss.z = -0.95, p->boss.yaw = PI, p->boss.pose = Pose::seated;
  p->guard.x = 1.35, p->guard.z = -1.95, p->guard.yaw = PI * 0.86, p->guard.pose = Pose::waiting;
  room.speaker = &p->boss;
  room.reflections = 0.12;
  room.start = {0, 0.95, 0};
  room.allowed = [](double, double) { return false; };
  // Both hands hit the table.
  room.cue = [p](const std::string& what, const std::string&) {
    if (what == "slam") p->slam = 1;
  };
  room.draw = [=, &room](Walker&, T::Camera& cam, bool third, double time, double pitch, double look, const Mood&) {
    p->slam = std::max(0., p->slam - 1.08 * util::clamp(time - p->last, 0, 0.1));
    p->last = time;
    const double slam = p->boss.lean = p->slam;
    if (third) {
      // The security camera's view.
      const bool narrow = screen.w < 1000;
      const double aside = narrow ? 0 : 0.55;
      cam.position.set(2.05, 2.35, 1.95);
      cam.lookAt({aside, narrow ? 0.5 : 0.85, -aside});
      cam.fov = 56;
    } else {
      cam.position.set(0, 1.27 + 0.003 * std::sin(time * 1.7), 0.86);
      T::Euler turn;
      turn.yawFirst = true;
      turn.set(util::clamp(pitch, -0.95, 0.6) - 0.17, util::clamp(look, -1.5, 1.5), 0);
      cam.quaternion.setFromEuler(turn);
      cam.fov = 62;
    }
    if (slam > 0.75) cam.position.y += (slam - 0.75) * 0.09 * std::sin(time * 90);
    room.avatar->draw(&p->me, third, time);
    reyes->draw(&p->boss, true, time);
    partner->draw(&p->guard, true, time);
    hands->visible = !third;
    hands->position.y = 0.0015 * std::sin(time * 1.7);
    file->position.y = slam > 0.9 ? 0.012 : 0;
    spot->intensity = 19 * (slam > 0.8 ? 0.8 : 1);
  };
  return made;
}
