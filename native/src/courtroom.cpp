// Port of courtroom.js: Court Two, with the bench at -z, the dock in the middle
// and the public behind it.
#include "../engine/panel.hpp"
#include "room.hpp"
#include "world.hpp"

Rooms courtroom() {
  auto made = std::make_unique<Room>(0x0d0a08, 0xfff1dc, 0x5c3d26, 1.15);
  Room& room = *made;
  T::Scene& scene = room.scene;
  const bool wigs = region != Region::us;
  const auto mat = [&](int color, double roughness = 0.8, double metalness = 0) {
    return T::MeshStandardMaterial({.color = color, .metalness = metalness, .roughness = roughness});
  };
  const auto veneer = [&](const T::Tex& grain, double roughness) { return T::MeshStandardMaterial({.map = grain, .roughness = roughness}); };
  const auto planks = oak(0x80664c, 6);
  planks->repeatX = planks->repeatY = true;
  planks->repeat.set(7, 8);
  const auto panel = veneer(oak(0x6d5138, 1), 0.55), dark = veneer(oak(0x3d2c20, 1), 0.5), boards = veneer(planks, 0.48);
  const auto wall = mat(0xd9d0bf, 0.95);
  const auto trim = mat(0xf0e9da, 0.8);
  const auto leather = mat(0x23402f, 0.55);
  const auto brass = mat(0xd9b25a, 0.3, 0.85);
  const auto black = mat(0x191512, 0.6);
  const auto paper = mat(0xf1ecdf, 0.95);
  const auto carpet = mat(0x4a1a20, 1);
  const auto cube = T::BoxGeometry();
  const auto put = [&](const T::Mat& m, double x, double y, double z, double w, double h, double d, double ry = 0) {
    const auto o = T::Mesh(cube, m);
    o->position.set(x, y, z);
    o->scale.set(w, h, d);
    o->rotation.y = ry;
    o->castShadow = o->receiveShadow = true;
    scene.add(o);
    return o;
  };
  // A framed front: rails and stiles around sunken panels.
  const auto front = [&](double x, double y, double z, double w, double h, int n, double ry = 0) {
    const auto g = T::Group();
    const auto add = [&](const T::Mat& m, double px, double py, double pz, double pw, double ph, double pd) {
      const auto o = T::Mesh(cube, m);
      o->position.set(px, py, pz);
      o->scale.set(pw, ph, pd);
      o->castShadow = o->receiveShadow = true;
      g->add(o);
    };
    add(dark, 0, h / 2, 0, w, h, 0.06);
    add(panel, 0, 0.07, 0.035, w, 0.14, 0.05);
    add(panel, 0, h - 0.05, 0.05, w + 0.06, 0.1, 0.14);
    for (int i = 0; i <= n; i++) add(panel, -w / 2 + (i * w) / n, h / 2, 0.035, 0.09, h, 0.05);
    for (int i = 0; i < n; i++) add(panel, -w / 2 + ((i + 0.5) * w) / n, h / 2, 0.03, w / n - 0.24, h - 0.42, 0.035);
    g->position.set(x, y, z);
    g->rotation.y = ry;
    scene.add(g);
  };
  // ---- The room: 14 by 16.4 metres, 5.4 high --------------------------------------
  put(boards, 0, -0.05, 0, 14, 0.1, 16.4);
  put(carpet, 0, 0.004, 1.2, 1.7, 0.01, 13.4);
  put(trim, 0, 5.45, 0, 14, 0.1, 16.4);
  for (const auto& [x, z, w, d] : Rows<4>{{0, -8.2, 14, 0.2}, {0, 8.2, 14, 0.2}, {-7, 0, 0.2, 16.4}, {7, 0, 0.2, 16.4}}) put(wall, x, 2.7, z, w, 5.4, d);
  front(0, 0, -8.07, 13.8, 3.5, 11);
  front(-6.87, 0, 0, 16.2, 1.5, 12, PI / 2);
  front(6.87, 0, 0, 16.2, 1.5, 12, -PI / 2);
  front(-4, 0, 8.07, 5.6, 1.5, 4, PI);
  front(4, 0, 8.07, 5.6, 1.5, 4, PI);
  for (const double z : Each{-8.02, 8.02}) put(trim, 0, 5.22, z, 13.8, 0.36, 0.2);
  for (const double x : Each{-6.84, 6.84}) put(trim, x, 5.22, 0, 0.2, 0.36, 16);
  // Tall windows on the left, with the day behind them.
  const auto sky = T::MeshBasicMaterial({.color = 0xffffff});
  for (const double z : Each{-5, -1, 3}) {
    put(trim, -6.88, 3.3, z, 0.1, 2.9, 1.9);
    put(sky, -6.84, 3.3, z, 0.06, 2.66, 1.66)->castShadow = false;
    put(trim, -6.79, 3.3, z, 0.06, 2.66, 0.06);
    for (const double y : Each{2.65, 3.3, 3.95}) put(trim, -6.79, y, z, 0.06, 0.05, 1.66);
  }
  // Globe lamps on brass stems.
  const auto glow = T::MeshBasicMaterial({.color = T::Color(2.6, 2.2, 1.6)});
  for (const double z : Each{-4.4, 0.4, 5.2})
    for (const double x : Each{-2.8, 2.8}) {
      put(brass, x, 4.85, z, 0.03, 1.1, 0.03);
      const auto globe = T::Mesh(T::SphereGeometry(0.2, 24, 16), glow);
      globe->position.set(x, 4.2, z);
      scene.add(globe);
    }
  // Doors to the street.
  for (const double s : Each{-1, 1}) {
    put(dark, s * 0.58, 1.15, 8.06, 1.12, 2.3, 0.08);
    put(panel, s * 0.58, 1.6, 8.0, 0.8, 1, 0.04);
    put(panel, s * 0.58, 0.55, 8.0, 0.8, 0.7, 0.04);
    put(brass, s * 0.12, 1.05, 7.97, 0.03, 0.34, 0.05);
  }
  // ---- The bench --------------------------------------------------------------------
  put(dark, 0, 0.45, -6.9, 7.2, 0.9, 2.4);
  front(0, 0, -5.66, 7.2, 1.95, 7);
  put(panel, 0, 1.98, -5.86, 7.4, 0.06, 0.62);
  for (const double x : Each{-3.6, 3.6}) front(x, 0, -6.9, 2.4, 1.95, 2, x > 0 ? PI / 2 : -PI / 2);
  // The chair, high-backed, under a canopy with the scales.
  put(dark, 0, 2.15, -7.62, 1.1, 2.1, 0.12);
  put(leather, 0, 2.2, -7.53, 0.86, 1.5, 0.1);
  put(leather, 0, 1.38, -7.2, 0.8, 0.12, 0.7);
  put(dark, 0, 3.75, -7.75, 3.2, 0.16, 0.7);
  for (const double x : Each{-1.5, 1.5}) put(dark, x, 2.35, -7.9, 0.18, 2.9, 0.22);
  const auto crest = T::Group();
  const auto gold = [&](const T::Geometry& geo, double x, double y, double z = 0) {
    const auto o = T::Mesh(geo, brass);
    o->position.set(x, y, z);
    crest->add(o);
    return o;
  };
  gold(T::CylinderGeometry(0.024, 0.04, 1, 16), 0, 0);
  gold(T::SphereGeometry(0.06, 16, 12), 0, 0.54);
  gold(T::BoxGeometry(1.1, 0.035, 0.035), 0, 0.4);
  gold(T::CylinderGeometry(0.2, 0.24, 0.05, 24), 0, -0.52);
  for (const double s : Each{-1, 1}) {
    for (const double t : Each{-1, 1}) gold(T::BoxGeometry(0.008, 0.48, 0.008), s * 0.54 + t * 0.09, 0.16)->rotation.z = t * -0.38;
    gold(T::SphereGeometry(0.2, 22, 10, 0, 6.3, PI * 0.68, PI * 0.32), s * 0.54, 0.1);
  }
  crest->position.set(0, 4.45, -7.96);
  scene.add(crest);
  // Papers, water, a gavel where they use one.
  for (const auto& [x, r] : Rows<2>{{-0.6, 0.2}, {0.2, -0.1}, {0.24, 0.15}}) put(paper, x, 2.02, -5.9, 0.22, 0.02, 0.3, r);
  const auto gavel = T::Group();
  for (const auto& [r, h, rx, z] : {std::tuple{0.045, 0.15, PI / 2, 0.}, std::tuple{0.013, 0.26, 0., 0.14}}) {
    const auto o = T::Mesh(T::CylinderGeometry(r, r, h, 18), dark);
    o->rotation.set(rx ? 0 : PI / 2, 0, rx);
    o->position.z = z;
    o->castShadow = true;
    gavel->add(o);
  }
  gavel->position.set(0.62, 2.07, -5.95);
  gavel->rotation.y = 0.7;
  scene.add(gavel);
  // ---- The well of the court ---------------------------------------------------------
  front(0, 0, -4.3, 2.6, 1.02, 3);
  put(panel, 0, 1.03, -4.5, 2.7, 0.05, 0.75);
  put(black, 0.55, 1.2, -4.55, 0.5, 0.3, 0.03);
  put(paper, -0.4, 1.07, -4.42, 0.22, 0.03, 0.3, 0.1);
  for (const double x : Each{-2.4, 2.4}) {
    front(x, 0, -1.2, 2.5, 0.8, 3, PI);
    put(panel, x, 0.82, -1.08, 2.6, 0.05, 0.75);
    for (const auto& [dx, r] : Rows<2>{{-0.7, 0.1}, {0.1, -0.15}, {0.7, 0.05}}) put(paper, x + dx, 0.855, -1.1, 0.22, 0.02, 0.3, r);
    put(mat(0xb98b4c, 0.9), x - 0.3, 0.86, -1.05, 0.26, 0.035, 0.34, 0.3);
  }
  // Witness stand.
  front(-5.1, 0.2, -3.1, 1.2, 1.05, 2);
  front(-4.5, 0.2, -3.7, 1.2, 1.05, 2, PI / 2);
  put(dark, -5.1, 0.1, -3.7, 1.4, 0.2, 1.4);
  // The jury box: two rows, the one behind higher.
  put(dark, 5.2, 0.08, -2, 1.1, 0.16, 6);
  put(dark, 6.25, 0.24, -2, 1.1, 0.48, 6);
  front(4.5, 0, -2, 6, 1.08, 6, -PI / 2);
  front(5.2, 0, 1.02, 1.5, 1.08, 2);
  for (const auto& [x, y] : Rows<2>{{5.5, 0.16}, {6.55, 0.48}}) {
    put(leather, x - 0.28, y + 0.42, -2, 0.5, 0.1, 5.8);
    put(leather, x + 0.03, y + 0.85, -2, 0.1, 0.75, 5.8);
  }
  // The dock, with glass on three sides.
  const auto glass = T::MeshPhysicalMaterial({.color = 0xd8ecf0, .metalness = 0, .roughness = 0.05, .opacity = 0.12, .transparent = true, .depthWrite = false});
  put(dark, 0, 0.09, 3.3, 2.6, 0.18, 2);
  front(0, 0, 2.28, 2.6, 1.12, 3, PI);
  for (const double x : Each{-1.3, 1.3}) {
    front(x, 0, 3.3, 2, 1.12, 2, x > 0 ? PI / 2 : -PI / 2);
    put(glass, x, 1.75, 3.3, 0.02, 1.2, 2)->castShadow = false;
    put(brass, x, 1.75, 2.28, 0.05, 1.25, 0.05);
  }
  put(brass, 0, 1.19, 2.25, 2.7, 0.04, 0.05);
  // The public gallery.
  front(-3.95, 0, 4.9, 5.8, 1, 5, PI);
  front(3.95, 0, 4.9, 5.8, 1, 5, PI);
  for (const double x : Each{-3.6, 3.6})
    for (const double z : Each{5.9, 7}) {
      put(panel, x, 0.44, z, 4.6, 0.07, 0.46);
      put(panel, x, 0.8, z + 0.24, 4.6, 0.56, 0.06);
      for (const double s : Each{-2.2, 0, 2.2}) put(dark, x + s, 0.22, z, 0.08, 0.44, 0.44);
    }
  // ---- Light ---------------------------------------------------------------------------
  room.sun(0xfff0d8, 2.4, {-11, 8.5, -1}, 9, 9, 26, {1.5, 0, -1.5});
  room.lamp(0xffd9a4, 30, 0, 4.1, -3.6, 14, 1.6);
  room.lamp(0xffd9a4, 20, 0.6, 4, 3, 13, 1.6);
  // ---- People --------------------------------------------------------------------------
  struct Actor {
    std::shared_ptr<Pedestrian> look;
    Person w;
  };
  const auto cast = [&](const std::string& outfit, double x, double z, double yaw, Pose pose, double lift = 0) {
    Actor a{std::make_shared<Pedestrian>(scene.root, outfit), {}};
    a.w.x = x, a.w.z = z, a.w.yaw = yaw, a.w.pose = pose, a.w.lift = lift;
    return a;
  };
  struct Court {
    Actor judge, clerk, prosecutor, defender, guard, me;
    std::vector<Actor> jury, watching;
    std::string shot = "wide";
    double since = 0, last = 0, hammer = 0;
    bool traffic = false, session = false; // traffic: no jury today
    Actor* named(const std::string& who) {
      return who == "judge"        ? &judge
             : who == "clerk"      ? &clerk
             : who == "prosecutor" ? &prosecutor
             : who == "defender"   ? &defender
             : who == "foreman"    ? &jury[3]
             : who == "me"         ? &me
                                   : nullptr;
    }
  };
  const auto c = std::make_shared<Court>();
  c->judge = cast(wigs ? "judge" : "justice", 0, -7.02, PI, Pose::seated, 1.2);
  c->clerk = cast("usher", 0, -5.15, PI, Pose::seated, 0.12);
  c->prosecutor = cast(wigs ? "prosecutor" : "counsel0", -2.4, -0.25, 0, Pose::waiting);
  c->defender = cast(wigs ? "defender" : "counsel1", 2.4, -0.25, 0, Pose::waiting);
  c->guard = cast("police", 1.72, 3.7, 0.35, Pose::waiting);
  c->me = cast("", 0, 3, 0, Pose::cuffed, 0.18);
  for (int i = 0; i < 12; i++)
    c->jury.push_back(cast("driver" + std::to_string((i * 5 + i / 6) % 6), i < 6 ? 5.24 : 6.29, -4.55 + (i % 6) * 1.02, PI / 2, Pose::seated, i < 6 ? 0.16 : 0.48));
  for (int i = 0; i < 5; i++)
    c->watching.push_back(cast("driver" + std::to_string((i * 2 + 1) % 6), util::one<double>({-4.9, -3.1, 2.7, 4.4, -2.2}, i), i < 4 ? 5.82 : 6.92, 0, Pose::seated));
  struct Shot {
    T::Vector3 eye, at;
    double fov;
  };
  static const std::map<std::string, Shot> shots{
      {"wide", {{-5.4, 4.2, 5.9}, {0.9, 0.9, -2.6}, 56}},           {"judge", {{1.1, 2.6, -3.7}, {0.1, 2.42, -7}, 33}},     {"clerk", {{-1.3, 1.75, -2.5}, {0, 1.2, -5.1}, 36}},
      {"prosecutor", {{-0.9, 1.6, -2.9}, {-2.4, 1.25, -0.25}, 40}}, {"defender", {{1, 1.6, -2.9}, {2.4, 1.25, -0.25}, 40}}, {"jury", {{1.5, 2.3, -3.6}, {5.7, 1.15, -1.7}, 48}},
      {"foreman", {{2.6, 1.75, -3.1}, {5.2, 1.35, -1.5}, 38}},      {"me", {{-1.2, 1.8, 0.55}, {0, 1.45, 3}, 42}},          {"pov", {{-0.85, 2.15, 4.7}, {0.35, 1.5, -3.4}, 54}},
  };
  room.reflections = 0.16;
  room.start = {0, 7.3, 0};
  room.welcome = " · Public entrance";
  // As a visitor: the aisle between the benches, up to the rail.
  room.allowed = [](double x, double z) { return z < 7.75 && z > 5.15 && std::abs(x) < 0.95; };
  room.spot = [](const Person& w) {
    if (w.z > 7) return Chance{"door", "Leave the court"};
    return w.z < 5.9 ? Chance{"surrender", "Face your charges"} : Chance();
  };
  room.cue = [c](const std::string& what, const std::string& who) {
    if (what == "begin") {
      // Nobody wears handcuffs for a parking meter, and there is no jury either.
      c->session = true;
      c->traffic = who == "traffic";
      c->me.w.pose = c->traffic ? Pose::waiting : Pose::cuffed;
      c->shot = "wide", c->since = 0;
    } else if (what == "end")
      c->session = false;
    else if (what == "cut" && shots.count(who))
      c->shot = who, c->since = 0;
    else if (what == "gavel")
      c->hammer = 1;
    else if (what == "say" || what == "hush") {
      const bool on = what == "say";
      if (Actor* a = c->named(who)) a->w.talking = on;
      if (who == "foreman") c->jury[3].w.pose = on ? Pose::none : Pose::seated;
    }
  };
  room.draw = [=, &room](Walker& w, T::Camera& cam, bool third, double time, double pitch, double look, const Mood& mood) {
    const double dt = c->last ? util::clamp(time - c->last, 0, 0.1) : 0;
    c->last = time;
    c->since += dt;
    c->hammer = std::max(0., c->hammer - dt * 3.2);
    const double light = c->session ? 1 : mood.day;
    sky->color.setRGB(0.35 + 1.15 * light, 0.42 + 1.2 * light, 0.6 + 1.2 * light);
    room.scene.sunIntensity = 0.1 + 2.6 * light;
    room.scene.ambient = 0.75 + 0.45 * light;
    gavel->position.y = 2.07 + 0.2 * std::abs(std::sin(c->hammer * PI * 2)) * c->hammer;
    gavel->rotation.x = -0.6 * c->hammer;
    if (!c->session)
      roomCamera(cam, w, third, pitch, look, {-6.8, 6.8, -7.9, 7.9});
    else {
      const Shot& s = shots.at(c->shot);
      // Every shot creeps in a little, and dragging looks around.
      cam.position = s.eye + (s.at - s.eye) * (0.045 * (1 - std::exp(-c->since * 0.16)));
      const T::Vector3 way = s.at - cam.position;
      T::Euler turn;
      turn.yawFirst = true;
      turn.set(std::atan2(way.y, std::hypot(way.x, way.z)) + util::clamp(pitch, -0.4, 0.4), std::atan2(-way.x, -way.z) + util::clamp(look, -0.8, 0.8), 0);
      cam.quaternion.setFromEuler(turn);
      cam.fov = screen.w < screen.h ? s.fov * 1.35 : s.fov;
    }
    // Counsel look at whoever they are arguing with.
    c->prosecutor.w.yaw = c->prosecutor.w.talking ? -0.35 : 0;
    c->defender.w.yaw = c->defender.w.talking ? 0.25 : 0;
    for (Actor* a : {&c->judge, &c->clerk, &c->prosecutor, &c->defender, &c->guard}) a->look->draw(&a->w, c->session || a == &c->clerk, time);
    for (int i = 0; i < 12; i++) {
      Actor& a = c->jury[size_t(i)];
      a.w.yaw = PI / 2 + 0.1 * std::sin(time * 0.2 + i * 1.9);
      a.look->draw(&a.w, c->session && !c->traffic, time + i * 0.7);
    }
    for (int i = 0; i < 5; i++) c->watching[size_t(i)].look->draw(&c->watching[size_t(i)].w, true, time + i);
    c->me.look->draw(&c->me.w, c->session, time);
    room.avatar->draw(&w, third && !c->session, time);
  };
  return made;
}
