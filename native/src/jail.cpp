// Port of jail.js: a bunk, a steel sink and toilet, a barred window and a guard
// who walks past. The tally on the wall counts the nights already served.
#include "room.hpp"
#include <utility>

constexpr double WIDTH = 2.9, BACK = -1.9, BARS = 1.75; // the corridor starts here
Rooms jail() {
  auto made = std::make_unique<Room>(0x06080a, 0xc9d8dd, 0x4a4a42, 0.9);
  Room& room = *made;
  T::Scene& scene = room.scene;
  const auto mat = [&](int color, double roughness = 0.85, double metalness = 0) {
    return T::MeshStandardMaterial({.color = color, .metalness = metalness, .roughness = roughness});
  };
  const std::vector<T::Mat> block{mat(0x8b928c, 0.95), mat(0x848b86, 0.95), mat(0x929890, 0.95)};
  const auto mortar = mat(0x5d635f, 1);
  const auto green = mat(0x50665b, 0.8);
  const auto floor = mat(0x5a5c59, 0.65);
  const auto steel = mat(0xb4bbc0, 0.32, 0.85);
  const auto paint = mat(0x3d464a, 0.5, 0.5);
  const auto dark = mat(0x15191b, 0.6);
  const auto mattress = mat(0x47607c, 0.95);
  const auto blanket = mat(0x6d6f66, 1);
  const auto sheet = mat(0xd9d6cb, 0.95);
  const auto cube = T::BoxGeometry();
  const auto cyl = T::CylinderGeometry(0.5, 0.5, 1, 20);
  const auto make = [&](const T::Mat& m, double x, double y, double z, double w, double h, double d, const T::Geometry& geo = {}) {
    const auto o = T::Mesh(geo ? geo : cube, m);
    o->position.set(x, y, z);
    o->scale.set(w, h, d);
    o->castShadow = o->receiveShadow = true;
    scene.add(o);
    return o;
  };
  const auto soft = [&](const T::Mat& m, double x, double y, double z, double w, double h, double d, double r) {
    return make(m, x, y, z, 1, 1, 1, T::RoundedBoxGeometry(w, h, d, 4, r));
  };
  const auto side = WIDTH / 2;
  make(floor, 0, -0.05, 1.5, 9, 0.1, 7.2);
  make(mat(0x73777a, 0.95), 0, 2.75, 1.5, 9, 0.1, 7.2);
  // Painted block walls laid in courses, one draw call per colour.
  struct Brick {
    double x, y, z, w, h, d;
  };
  std::vector<Brick> bricks[4];
  // `hole` is where the window goes.
  const auto wall = [&](bool across, double fixed, double from, double to, bool hole) {
    const double size = 0.48, row = 0.225;
    for (int r = 0; r < 12; r++) {
      int i = 0;
      for (double u = from - (r % 2 ? size / 2 : 0); u < to; u += size, i++) {
        const double y = r * row + row / 2;
        auto& heap = bricks[y < 1.15 ? 3 : (i * 7 + r * 5) % 3];
        // Blocks next to the window are cut to size.
        const auto lay = [&](double left, double right) {
          const double a = std::max(left, u), b = std::min(right, u + size), mid = (a + b) / 2, length = b - a - 0.012;
          if (b - a < 0.02) return;
          heap.push_back(across ? Brick{mid, y, fixed, length, row - 0.012, 0.16} : Brick{fixed, y, mid, 0.16, row - 0.012, length});
        };
        if (hole && y > 1.74 && y < 2.3)
          lay(from, -0.5), lay(0.5, to);
        else
          lay(from, to);
      }
    }
  };
  wall(true, BACK - 0.08, -side - 0.1, side + 0.1, true);
  for (const double s : Each{-1, 1}) wall(false, s * (side + 0.08), BACK, BARS - 0.05, false);
  for (int k = 0; k < 4; k++) {
    const auto mesh = T::InstancedMesh(cube, k == 3 ? green : block[size_t(k)], int(bricks[k].size()));
    for (size_t i = 0; i < bricks[k].size(); i++) {
      const Brick& b = bricks[k][i];
      mesh->setMatrixAt(int(i), T::Matrix4().compose({b.x, b.y, b.z}, {}, {b.w, b.h, b.d}));
    }
    mesh->castShadow = mesh->receiveShadow = true;
    scene.add(mesh);
  }
  for (const auto& [x, y, w, h] : Rows<4>{{-1.02, 1.35, 1.1, 2.7}, {1.02, 1.35, 1.1, 2.7}, {0, 0.87, 1, 1.74}, {0, 2.52, 1, 0.42}}) make(mortar, x, y, BACK - 0.08, w, h, 0.14);
  for (const double s : Each{-1, 1}) {
    make(mortar, s * (side + 0.08), 1.35, (BACK + BARS) / 2, 0.14, 2.7, BARS - BACK);
    make(dark, s * (side - 0.004), 1.125, (BACK + BARS) / 2, 0.01, 0.03, BARS - BACK);
  }
  make(dark, 0, 1.125, BACK + 0.004, WIDTH, 0.03, 0.01);
  // The window: sky outside, five bars across.
  const auto sky = T::MeshBasicMaterial({.color = 0xbfe0f5});
  make(sky, 0, 2.02, BACK - 0.5, 1.9, 1.2, 0.02)->castShadow = false;
  for (int i = -2; i <= 2; i++) make(paint, i * 0.19, 2.02, BACK - 0.06, 0.028, 0.62, 0.028, cyl);
  make(paint, 0, 1.8, BACK - 0.03, 1.1, 0.045, 0.2);
  make(paint, 0, 2.25, BACK - 0.05, 1.06, 0.045, 0.16);
  for (const double s : Each{-1, 1}) make(paint, s * 0.5, 2.025, BACK - 0.05, 0.045, 0.48, 0.16);

  // Bunk along the left wall, with the pillow at the back.
  make(paint, -side + 0.42, 0.42, -0.75, 0.84, 0.05, 2.1);
  for (const double z : Each{-1.72, 0.22}) make(paint, -side + 0.8, 0.21, z, 0.05, 0.42, 0.05);
  soft(mattress, -side + 0.42, 0.51, -0.75, 0.78, 0.14, 2, 0.05);
  soft(sheet, -side + 0.42, 0.61, -1.5, 0.5, 0.12, 0.34, 0.055);
  soft(blanket, -side + 0.42, 0.6, 0.02, 0.8, 0.06, 0.42, 0.025);
  // Steel toilet with a sink on top, in the far corner.
  make(steel, side - 0.3, 0.52, BACK + 0.24, 0.5, 1.04, 0.42);
  make(steel, side - 0.3, 0.36, BACK + 0.62, 0.36, 0.1, 0.5, cyl);
  make(steel, side - 0.3, 0.18, BACK + 0.58, 0.26, 0.36, 0.34, cyl);
  make(dark, side - 0.3, 0.413, BACK + 0.64, 0.26, 0.006, 0.36, cyl);
  make(dark, side - 0.3, 1.042, BACK + 0.26, 0.3, 0.006, 0.24, cyl);
  make(steel, side - 0.3, 1.12, BACK + 0.1, 0.03, 0.16, 0.03, cyl);
  make(steel, side - 0.3, 1.2, BACK + 0.15, 0.028, 0.028, 0.12);
  make(mat(0xa9bcc4, 0.12, 0.95), side - 0.3, 1.62, BACK + 0.012, 0.36, 0.46, 0.012);
  // A shelf with two books and a cup.
  make(paint, side - 0.12, 1.42, 0.1, 0.22, 0.03, 0.6);
  make(mat(0x8a2f2a), side - 0.12, 1.54, -0.06, 0.15, 0.21, 0.035);
  make(mat(0x2d4d7a), side - 0.12, 1.53, -0.015, 0.14, 0.19, 0.03);
  make(sheet, side - 0.12, 1.485, 0.22, 0.075, 0.1, 0.075, cyl);

  // Bars, a sliding door with a lock box, and the corridor beyond.
  const auto bar = T::CylinderGeometry(0.016, 0.016, 2.7, 12);
  for (double x = -side + 0.06; x < side; x += 0.118) make(paint, x, 1.35, BARS, 1, 1, 1, bar);
  for (const double y : Each{0.04, 1.12, 2.1, 2.66}) make(paint, 0, y, BARS, WIDTH, 0.055, 0.035);
  make(paint, 0.95, 1.12, BARS + 0.02, 0.26, 0.24, 0.07);
  make(steel, 0.95, 1.12, BARS - 0.025, 0.05, 0.07, 0.02);
  for (const double x : Each{0.16, 1.32}) make(paint, x, 1.35, BARS + 0.025, 0.05, 2.7, 0.04);
  make(green, 0, 0.6, 4.6, 9, 1.2, 0.1);
  make(block[0], 0, 1.95, 4.6, 9, 1.5, 0.1);
  make(dark, 0, 1.2, 4.54, 9, 0.03, 0.02);
  Canvas label(512, 128);
  Canvas& c = label;
  c.fillStyle = "#e9e6db";
  c.fillRect(0, 0, 512, 128);
  c.fillStyle = "#1c2a24";
  c.font = "900 58px Arial";
  c.textAlign = "center";
  c.fillText("CELL BLOCK A", 256, 84);
  const auto labelMap = T::CanvasTexture(label);
  const auto sign = T::Mesh(T::PlaneGeometry(1.4, 0.35), T::MeshStandardMaterial({.map = labelMap, .roughness = 0.8}));
  sign->position.set(-0.4, 1.95, 4.54);
  sign->rotation.y = PI;
  scene.add(sign);
  // The cell across the corridor, dark and empty.
  make(dark, 2.6, 1.15, 4.52, 1.7, 2.3, 0.02);
  for (int i = 0; i < 12; i++) make(paint, 1.85 + i * 0.136, 1.15, 4.49, 0.026, 2.3, 0.026, cyl);

  // Nights served, scratched into the wall above the bunk.
  const auto tallyMat = T::MeshStandardMaterial({.roughness = 1, .transparent = true});
  const auto tally = T::Mesh(T::PlaneGeometry(0.9, 0.45), tallyMat);
  tally->position.set(-side + 0.012, 1.55, -0.6);
  tally->rotation.y = PI / 2;
  scene.add(tally);
  auto count = [=, drawn = -1](int nights) mutable {
    if (nights == drawn) return;
    drawn = nights;
    tally->visible = nights > 0;
    Canvas pen(512, 256);
    pen.strokeStyle = "#f1eee2";
    pen.s.roundCap = true;
    pen.lineWidth = 8;
    for (int i = 0; i < nights; i++) {
      const int k = i % 5, x = 40 + i / 5 * 190;
      pen.beginPath();
      if (k < 4)
        pen.moveTo(x + k * 32 + (i % 2) * 4, 60), pen.lineTo(x + k * 32 - 3, 188);
      else
        pen.moveTo(x - 20, 160), pen.lineTo(x + 122, 84);
      pen.stroke();
    }
    tallyMat->map = T::CanvasTexture(pen);
  };
  count(1); // so its material knows it has a picture

  // A lamp in the cell and two tubes over the corridor.
  make(T::MeshBasicMaterial({.color = T::Color(2.6, 2.4, 1.9)}), 0, 2.68, 0.1, 0.7, 0.03, 0.14)->castShadow = false;
  const auto lamp = room.lamp(0xfff0d2, 4, 0, 2.45, 0.1, 6, 1.5);
  const auto tubes = T::MeshBasicMaterial({.color = T::Color(2.2, 2.5, 2.6)});
  for (const double x : Each{-2, 2}) {
    make(tubes, x, 2.68, 3.2, 1.3, 0.03, 0.12)->castShadow = false;
    room.lamp(0xdff0ff, 5, x, 2.5, 3.2, 6.5, 1.5);
  }
  // Daylight through the bars, crossing the floor over the day.
  const auto beam = room.lamp(0xfff0d0, 0, 0, 3.1, BACK - 1.9, 9, 1);
  beam->angle = 0.5, beam->penumbra = 0.35;
  beam->shadows = true;

  room.avatar = std::make_shared<Pedestrian>(scene.root, "inmate");
  const auto officer = std::make_shared<Pedestrian>(scene.root, "police");
  struct Block {
    Person guard;
    double last = 0, pause = 0;
    int direction = 1;
    bool looked = false;
    // The guard walks the corridor end to end and stops once per lap to look in.
    void patrol(double dt) {
      if (pause > 0) {
        pause -= dt;
        guard.remaining = 0;
        guard.yaw -= guard.yaw * std::min(1., dt * 5);
        return;
      }
      guard.remaining = INF;
      guard.yaw += (-direction * PI / 2 - guard.yaw) * std::min(1., dt * 5);
      guard.x += direction * dt * 1.05;
      for (guard.progress += dt * 1.05 / STEP; guard.progress >= 1; guard.progress--) guard.steps++;
      if (!looked && direction > 0 && guard.x > -0.1) looked = true, pause = 3.2;
      if (std::abs(guard.x) > 3.9 && (guard.x > 0) == (direction > 0)) {
        direction = -direction;
        if (direction > 0) looked = false;
      }
    }
  };
  const auto b = std::make_shared<Block>();
  b->guard.x = -4, b->guard.z = 3.2, b->guard.yaw = -PI / 2;
  room.reflections = 0.15;
  room.start = {0.45, 0.9, 0.35};
  // Where the player lies down: feet here, head towards the pillow.
  room.bed = {-side + 0.42, 0.66, 0.2}, room.bedYaw = PI;
  room.allowed = [=](double x, double z) {
    return std::abs(x) < side - 0.26 && z > BACK + 0.3 && z < BARS - 0.25 && !(x < -side + 1.06 && z < 0.5) && !(x > side - 0.78 && z < BACK + 1.1);
  };
  room.spot = [](const Person& w) { return w.x < 0.35 && w.z < 1.2 ? Chance{"bunk", "Sleep until morning"} : Chance(); };
  room.draw = [=, &room](Walker& w, T::Camera& cam, bool third, double time, double pitch, double look, const Mood& mood) mutable {
    b->patrol(util::clamp(time - std::exchange(b->last, time), 0, 0.05));
    count(mood.served);
    const double arc = (mood.hour - 6) / 12 * PI, sun = std::max(0., std::sin(arc)), glow = std::min(1., sun * 2.2);
    sky->color.setRGB(0.02 + glow * 1.1, 0.04 + glow * 1.25, 0.1 + glow * 1.45);
    beam->intensity = glow * 46;
    beam->position.set(-std::cos(arc) * 1.1, 3.1, BACK - 1.9);
    beam->direction = (T::Vector3(std::cos(arc) * 0.9, 0, 0.7) - beam->position).normalize();
    beam->color.setRGB(1, 0.72 + 0.23 * sun, 0.42 + 0.45 * sun);
    lamp->intensity = 2.2 + (1 - glow) * 2.2;
    room.scene.ambient = 0.55 + glow * 0.5;
    const bool asleep = w.pose == Pose::asleep;
    if (asleep) {
      cam.position.set(1.05, 1.95, 1.2);
      cam.lookAt({-0.75, 0.5, -0.7});
      cam.fov = 60;
    } else if (third) {
      // High in the corner, above the bars.
      cam.position.set(1.15, 2.35, 1.5);
      cam.lookAt({-0.35, 0.75, -0.75});
      cam.fov = 74;
    } else
      roomCamera(cam, w, false, pitch, look, {-side, side, BACK, BARS});
    officer->draw(&b->guard, true, time);
    room.avatar->draw(&w, third || asleep, time);
  };
  return made;
}
