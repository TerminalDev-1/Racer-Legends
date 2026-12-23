// Port of interior.js: the shop that every ordinary business is in.
#include "career.hpp"
#include "room.hpp"
#include "stock.hpp"

Rooms interior() {
  auto made = std::make_unique<Room>(0x283441, 0xfff4e2, 0xc9a68c, 1.5);
  Room& room = *made;
  T::Scene& scene = room.scene;
  const auto timber = T::MeshStandardMaterial({.color = 0x986346, .roughness = 0.52}), dark = T::MeshStandardMaterial({.color = 0x182327, .roughness = 0.35}),
             cream = T::MeshStandardMaterial({.color = 0xe3d6bb}), accent = T::MeshStandardMaterial({.color = 0x155952}),
             lamp = T::MeshBasicMaterial({.color = T::Color(3, 2.1, 1.23)}), name = T::MeshBasicMaterial();
  const auto cube = T::BoxGeometry();
  const auto make = [&](const T::Mat& m, double x, double y, double z, double w, double h, double d, const T::Geometry& geo = {}) {
    const auto o = T::Mesh(geo ? geo : cube, m);
    o->position.set(x, y, z);
    o->scale.set(w, h, d);
    scene.add(o);
    return o;
  };
  // The plain boxes, for shops without their own stock.
  std::vector<T::Object3D> generic, seating, props;
  const auto products = std::make_shared<Shelves>(scene);
  // Staggered oak boards in four close tones, with a rug up to the counter.
  std::vector<T::Mat> oak;
  for (const int color : {0xb88a62, 0xaa7c56, 0xc29770, 0xb1835c}) oak.push_back(T::MeshStandardMaterial({.color = color, .roughness = 0.42}));
  for (int i = -15; i <= 15; i++)
    for (int k = -2; k <= 2; k++) make(oak[size_t((i * 5 + k * 3 + 90)) % 4], i * 0.4, -0.065, k * 3 + (i & 1) * 1.1, 0.394, 0.13, 2.992);
  const auto rug = T::MeshStandardMaterial({.color = 0x2f4650, .roughness = 1});
  make(cream, 0, 0.006, 1.6, 2.5, 0.016, 6.1);
  make(rug, 0, 0.01, 1.6, 2.34, 0.016, 5.94);
  make(accent, 0, 2.4, -5.85, 12.4, 5, 0.2);
  make(cream, 0, 4.85, 0, 12.4, 0.15, 12);
  const auto metal = T::MeshStandardMaterial({.color = 0xe1b87a, .metalness = 0.4});
  const auto cyl = T::CylinderGeometry(0.5, 0.5, 1, 24);
  // The front: a glazed double door between two shop windows on the street.
  make(cream, 0, 2.4, 5.9, 12.4, 5, 0.2);
  make(timber, 0, 0.45, 5.78, 12.2, 0.9, 0.06);
  make(accent, 0, 0.93, 5.76, 12.2, 0.06, 0.1);
  const auto street = T::MeshBasicMaterial({.map = outdoors()});
  for (const double s : Each{-1, 1}) {
    make(dark, s * 3.5, 2.2, 5.77, 3.5, 2.3, 0.05);
    make(street, s * 3.5, 2.2, 5.74, -3.34, 2.14, 0.02);
    for (const double x : Each{-0.56, 0.56}) make(dark, s * 3.5 + x, 2.2, 5.725, 0.05, 2.14, 0.04);
    make(timber, s * 3.5, 1.03, 5.66, 3.6, 0.07, 0.26);
    make(timber, s * 0.6, 1.36, 5.72, 1.14, 2.72, 0.12);
    make(street, s * 0.6, 1.5, 5.655, -0.82, 2.1, 0.02);
    make(metal, s * 0.14, 1.3, 5.6, 0.035, 0.7, 0.05);
  }
  for (const double x : Each{-1.22, 1.22}) make(dark, x, 1.42, 5.71, 0.1, 2.84, 0.2);
  make(dark, 0, 2.79, 5.71, 2.54, 0.1, 0.2);
  // Ceiling panels light the room evenly, from the door to the shelves.
  const auto panel = T::MeshBasicMaterial({.color = T::Color(1.9, 1.75, 1.5)});
  for (const double z : Each{0.6, 3.9}) {
    for (const double x : Each{-2.7, 2.7}) make(panel, x, 4.76, z, 2.2, 0.04, 0.5);
    room.lamp(0xffecd2, 26, 0, 4.3, z, 14, 1.7);
  }
  make(name, 0, 3.1, -5.69, 5.4, 1.35, 0.03);
  const std::vector<T::Mat> shelfColors{cream, accent, metal, dark, timber};
  for (const double side : Each{-1, 1}) {
    make(cream, 6.1 * side, 2.4, 0, 0.2, 5, 12);
    for (int k = -2; k < 3; k++) {
      make(timber, 5.75 * side, 1.35, k * 2.2, 0.42, 2.7, 0.076);
      for (int j = 0; j < 4; j++) {
        make(dark, 5.65 * side, 0.46 + j * 0.66, k * 2.2 + 0.98, 0.65, 0.05, 1.98);
        for (int q = 0; q < 6; q++) generic.push_back(make(shelfColors[size_t(j + q + 2 * k + 10) % 5], 5.68 * side, 0.69 + j * 0.66, k * 2.2 + 0.2 + q * 0.31, 0.32, 0.4, 0.24));
      }
    }
    for (const double z : Each{1.25, 3.85}) {
      for (auto& o : {make(dark, side * 4, 0.39, z, 0.12, 0.78, 0.12), make(timber, side * 4, 0.8, z, 1.55, 0.1, 1.55, cyl), make(cream, side * 4, 0.99, z, 0.23, 0.34, 0.23, cyl)})
        seating.push_back(o);
      for (double i = 0; i < 7; i++) {
        const auto stem = make(accent, side * 4, 1.26, z, 0.08, 0.42, 0.08, cyl);
        stem->rotation.z = i * 0.43;
        seating.push_back(stem);
      }
      for (const double k : Each{-1, 1}) {
        seating.push_back(make(dark, side * 4 + 0.87 * k, 0.25, z, 0.4, 0.5, 0.45)), seating.push_back(make(accent, side * 4 + 0.87 * k, 0.53, z, 0.52, 0.08, 0.52));
      }
    }
    make(metal, side * 4.52, 2.1, -5.63, 0.09, 4.2, 0.15);
  }
  make(timber, 0, 0.58, -2.6, 8, 1.16, 1.25);
  make(dark, 0, 1.18, -2.6, 8.25, 0.13, 1.45);
  for (double i = -18; i <= 18; i++) make(accent, i * 0.212, 0.59, -1.955, 0.18, 1.01, 0.06);
  make(lamp, 0, 1.09, -1.905, 7.87, 0.025, 0.03);
  make(dark, 1.7, 1.5, -2.6, 0.16, 0.55, 0.13);
  make(dark, 1.7, 1.74, -2.6, 0.85, 0.54, 0.1);
  make(accent, 1.7, 1.74, -2.54, 0.79, 0.48, 0.03);
  for (double i = -1; i <= 1; i++) {
    const auto x = i * 3.35;
    make(dark, x, 4.12, -2.55, 0.04, 1.5, 0.04);
    make(metal, x, 3.45, -2.55, 0.64, 0.38, 0.64, T::CylinderGeometry(0.22, 0.5, 1, 24));
    make(lamp, x, 3.23, -2.55, 0.58, 0.07, 0.58, cyl);
    room.lamp(0xffdfac, 10, x, 3, -2.45, 10);
  }
  for (int j = 0; j < 8; j++) props.push_back(make(cream, -3.5 + j * 0.29, 1.41, -2.5, 0.22, 0.34, 0.22, cyl));
  const auto staff = std::make_shared<Pedestrian>(scene.root, "clerk");
  // Two people doing their shopping.
  struct Shopper {
    Pedestrian draw;
    Person w;
    Pose pose;
    double yaw;
  };
  const auto shoppers = std::make_shared<std::vector<std::unique_ptr<Shopper>>>();
  const auto shopper = [&](const char* who, double x, double z, double yaw, Pose pose) {
    Person w;
    w.x = x, w.z = z, w.yaw = yaw;
    shoppers->push_back(std::unique_ptr<Shopper>(new Shopper{{scene.root, who}, w, pose, yaw}));
  };
  shopper("driver2", -2.98, 2.45, PI / 2 - 0.35, Pose::phone);
  shopper("driver1", 2.95, 1.3, -PI / 2, Pose::none);
  const auto flash = strobes(room, {{-5.3, 4.3, -5.1}, {5.3, 4.3, 5.1}});
  const Duffel loot(scene);
  loot.bag->position.set(0.55, 1.25, -2.45);
  Person clerk;
  clerk.z = -4, clerk.yaw = PI;
  room.allowed = [](double x, double z) { return std::abs(x) < 5.08 && z > -1.44 && z < 4.93 && !(std::abs(x) > 2.52 && z > 0.19); };
  room.spot = [](const Person& w) { return Chance{w.z < 0.5 && std::abs(w.x) < 4 ? "counter" : ""}; };
  room.enter = [=](const Door& door, const std::vector<int>&) {
    const Business& b = businesses[size_t(door.style)];
    accent->color = T::Color(int(b.color));
    products->fill(b);
    for (auto& o : generic) o->visible = b.shelves.empty();
    for (auto& o : seating) o->visible = b.shelves.empty() || b.islands == "cafe";
    // Where there are stools, one of them sits down.
    if (Shopper& s = *(*shoppers)[1]; seating[0]->visible)
      s.pose = Pose::seated, s.w.x = 3.13, s.w.z = 1.25, s.w.lift = 0.1;
    else
      s.pose = Pose::none, s.w.x = 2.95, s.w.z = 1.3, s.w.lift = 0;
    for (size_t i = 0; i < props.size(); i++) {
      props[i]->visible = door.style == 0 || door.style == 3 || door.style == 5;
      props[i]->scale.y = 0.25 + 0.08 * double(i % 3);
    }
    Canvas c(1024, 256);
    c.fillStyle = b.sign.empty() ? Paint("#14212a") : b.band.empty() ? Paint(int(b.color)) : Paint(b.band);
    c.fillRect(0, 0, 1024, 256);
    c.textAlign = "center";
    c.fillStyle = b.ink.empty() ? "#fff2d1" : b.ink;
    c.font = b.font.empty() ? "bold 92px Georgia" : b.font;
    c.fillText(b.sign.empty() ? b.name : b.sign, 512, 122, 960);
    c.fillStyle = b.ink.empty() ? "#e7bd86" : b.ink;
    c.font = "bold 38px Arial";
    std::string items;
    for (auto& item : b.items) items += (items.empty() ? "" : "    /    ") + item;
    c.fillText(items, 512, 199, 980);
    name->map = T::CanvasTexture(c);
  };
  room.draw = [=, &room](Walker& w, T::Camera& cam, bool third, double time, double pitch, double look, const Mood& mood) mutable {
    street->color.setRGB(0.1 + mood.day * 1.15, 0.13 + mood.day * 1.1, 0.24 + mood.day);
    room.avatar->draw(&w, third, time);
    clerk.pose = mood.scared ? Pose::surrender : Pose::none;
    clerk.z += ((mood.scared ? -4.55 : -4) - clerk.z) * 0.08;
    staff->draw(&clerk, true, time);
    for (auto& s : *shoppers) {
      // They put their hands up as well, and turn to look.
      Person& p = s->w;
      p.pose = mood.scared ? Pose::surrender : s->pose;
      const bool near = std::hypot(w.x - p.x, w.z - p.z) < 1.6;
      turnTo(p.yaw, mood.scared ? std::atan2(p.x - w.x, p.z - w.z) : s->yaw + 0.22 * std::sin(time * 0.4 + p.x), 0.06);
      s->draw.draw(&p, third || !near, time);
    }
    flash(mood.alarm, time);
    loot.bag->position.x = w.x + 0.42;
    loot.show(mood.bagging > 0, mood.bagging, {1.7 - loot.bag->position.x, 0.25, -0.1});
    roomCamera(cam, w, third, pitch, look, {-5.6, 5.6, -5.55, 5.55});
  };
  return made;
}
