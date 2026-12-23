// Port of car.js.
#include "car.hpp"

#include "effects.hpp"
#include "mirrors.hpp"
#include "patrolcar.hpp"

// The Legend R1, built by hand.
static Rig legend() {
  auto car = T::Group();
  auto paint = T::MeshPhysicalMaterial({.color = 0xff5a00, .metalness = 0.32, .roughness = 0.3, .clearcoat = 1, .clearcoatRoughness = 0.05});
  auto tires = T::MeshStandardMaterial({.color = 0x17191a, .roughness = 0.91});
  auto dark = T::MeshStandardMaterial({.color = 0x16131d, .metalness = 0.6, .roughness = 0.35});
  auto glass = T::MeshPhysicalMaterial({.color = 0x05070b, .metalness = 0.4, .roughness = 0.08, .clearcoat = 1, .clearcoatRoughness = 0.04});
  auto light = T::MeshBasicMaterial({.color = 0xff283b});
  auto silver = T::MeshStandardMaterial({.color = 0xafa6a8, .metalness = 0.85, .roughness = 0.26});
  auto mesh = [&](const T::Geometry& g, const T::Mat& m, double x = 0, double y = 0, double z = 0) {
    auto o = T::Mesh(g, m);
    car->add(o);
    o->position.set(x, y, z);
    return o;
  };
  auto block = [&](const T::Mat& m, double x, double y, double z, double w, double h, double d) { return mesh(T::BoxGeometry(w, h, d), m, x, y, z); };
  auto strip = [&](const T::Mat& m, double x, double y, double X, double Y, double z, double h, double d = 0.025) {
    auto o = block(m, (x + X) / 2, (y + Y) / 2, z, std::hypot(x - X, y - Y), h, d);
    o->rotation.z = std::atan2(Y - y, X - x);
    return o;
  };
  static const CarSpec spec{.floor = 0.15,
                            .hub = 0.373,
                            .radius = 0.41,
                            .arches = {-1.47, 1.46},
                            .rows = {{-2.42, 0.7, 0.36, 0.4},
                                     {-2.37, 0.83, 0.45, 0.485},
                                     {-2.2, 0.94, 0.585, 0.585},
                                     {-1.9, 0.995, 0.75, 0.68},
                                     {-1.47, 1.02, 0.865, 0.765},
                                     {-0.95, 0.985, 0.825, 0.825},
                                     {-0.2, 0.955, 0.79, 0.84},
                                     {0.55, 0.99, 0.83, 0.86},
                                     {1.05, 1.06, 0.9, 0.89},
                                     {1.5, 1.1, 0.94, 0.92},
                                     {1.95, 1.08, 0.91, 0.9},
                                     {2.18, 1.03, 0.87, 0.865},
                                     {2.25, 0.99, 0.83, 0.84}},
                            .cabin = {{-1.28, 0.75, 0.755, 0.72, 0.62},
                                      {-0.9, 0.79, 0.96, 0.8, 0.62},
                                      {-0.42, 0.8, 1.165, 0.835, 0.6},
                                      {0.0, 0.8, 1.235, 0.845, 0.585},
                                      {0.45, 0.81, 1.225, 0.835, 0.57},
                                      {1.05, 0.86, 1.07, 0.78, 0.53},
                                      {1.75, 0.88, 0.9, 0.62, 0.47}},
                            .roof = {-0.3, 0.6},
                            .pillars = {{0.5, 0.66}}};
  const auto cabin = greenhouse(spec, 2);
  for (const auto& [g, m] :
       std::vector<std::pair<T::Geometry, T::Mat>>{{lower(spec, 2), paint}, {cabin.panels, paint}, {cabin.glass, glass}, {merge(liners(spec, 0.72)), tires}}) {
    m->side = T::DoubleSide;
    mesh(g, m);
  }
  // Engine cover louvres follow the falling roofline.
  for (double i = 0; i < 5; i++) block(dark, 0, 1.155 - i * 0.058, 0.82 + i * 0.185, 0.98 - i * 0.03, 0.018, 0.14)->rotation.x = 0.1;
  // Nose: splitter, side intakes, slim headlights and a bonnet crease.
  std::vector<T::Geometry> trim{boxAt(1.62, 0.028, 0.5, 0, 0.135, -2.26), boxAt(0.54, 0.1, 0.05, 0, 0.25, -2.415)};
  for (double s : Each{-1, 1}) {
    trim.push_back(boxAt(0.36, 0.15, 0.1, 0, 0, 0).rotateY(-s * 0.3).translate(s * 0.53, 0.265, -2.39));
    trim.push_back(boxAt(0.055, 0.09, 1.95, s * 0.955, 0.165, 0));
    // Intake ahead of the rear wheel and a shut line for the door.
    trim.push_back(boxAt(0.03, 0.13, 0.46, s * 0.968, 0.6, 0.66, 0.42));
    trim.push_back(boxAt(0.008, 0.46, 0.01, s * 0.957, 0.55, -0.82, 0.1));
    trim.push_back(boxAt(0.008, 0.03, 0.17, s * 0.958, 0.7, 0.12));
  }
  mesh(merge(trim), dark);
  block(dark, 0, 0.636, 2.239, 1.96, 0.262, 0.041);
  block(dark, 0, 0.306, 2.22, 1.89, 0.243, 0.102);
  block(dark, 0, 0.148, 2.17, 2.07, 0.06, 0.28);
  block(paint, 0, 0.863, 2.109, 1.99, 0.046, 0.175);
  block(dark, 0, 0.887, 2.163, 2.05, 0.023, 0.09);
  std::vector<T::Mat> beams;
  std::vector<T::Object3D> wheels;
  const auto tyre = wheel(0.373, 0.32, 10);
  auto yellow = T::MeshStandardMaterial({.color = 0xffc400, .roughness = 0.4});
  for (double s : Each{-1, 1}) {
    for (double z : Each{-1.47, 1.46}) {
      auto assembly = T::Group();
      assembly->position.set(s * (z > 0 ? 0.94 : 0.87), 0.373, z);
      car->add(assembly);
      for (const auto& [g, m] : std::vector<std::pair<T::Geometry, T::Mat>>{{tyre.tire, tires}, {tyre.rim, silver}, {tyre.disc, dark}}) assembly->add(T::Mesh(g, m));
      const auto caliper = block(yellow, assembly->position.x + s * 0.085, 0.45, z + 0.16, 0.09, 0.17, 0.1);
      caliper->rotation.x = -0.5;
      wheels.push_back(assembly);
    }
    auto beam = T::MeshBasicMaterial({.color = T::Color(2.6, 2.5, 2.3)});
    beams.push_back(beam);
    // Swept headlamps laid flush into the falling bonnet.
    for (const auto& [m, lift, from, to, depth] :
         std::vector<std::tuple<T::Mat, double, double, double, double>>{{dark, 0.003, 0.42, 0.85, 0.15}, {beam, 0.007, 0.45, 0.83, 0.03}}) {
      std::vector<double> pts;
      std::vector<unsigned> idx;
      for (double i = 0; i <= 12; i++) {
        const double t = i / 12, x = from + (to - from) * t, front = -2.31 + 0.36 * t * t + (m == beam ? 0.035 : 0);
        for (double z : Each{front, front + depth * (0.55 + 0.7 * t * (1.3 - t))}) pts.push_back(s * x), pts.push_back(deckAt(spec, x, z) + lift), pts.push_back(z);
        if (const unsigned k = unsigned(i))
          idx.push_back(2 * k - 2), idx.push_back(2 * k - 1), idx.push_back(2 * k), idx.push_back(2 * k), idx.push_back(2 * k - 1), idx.push_back(2 * k + 1);
      }
      auto g = T::BufferGeometry(pts, idx).computeVertexNormals();
      m->side = T::DoubleSide;
      mesh(g, m);
    }
    // Mirror on a thin stalk.
    block(dark, s * 0.94, 0.865, -0.56, 0.22, 0.025, 0.05)->rotation.z = s * 0.25;
    const auto mirror = mesh(T::SphereGeometry(1, 16, 10), paint, s * 1.07, 0.93, -0.55);
    mirror->scale.set(0.13, 0.065, 0.08);
    strip(dark, s * 0.82, 0.49, s * 1.046, 0.74, 2.222, 0.119, 0.07);
    for (double i = 0; i < 3; i++) {
      double x = s * (0.351 + i * 0.205);
      strip(light, x, 0.58, x + 0.076 * s, 0.655, 2.268, 0.025);
      strip(light, x + 0.076 * s, 0.655, x + 0.017 * s, 0.715, 2.268, 0.026);
      strip(light, x + 0.076 * s, 0.655, x + 0.204 * s, 0.675, 2.269, 0.029);
    }
    for (double i = 0; i < 2; i++) {
      double x = s * (0.596 + i * 0.2);
      mesh(T::CylinderGeometry(0.098, 0.098, 0.16, 28), silver, x, 0.318, 2.264)->rotation.x = PI / 2;
      mesh(T::CylinderGeometry(0.081, 0.081, 0.17, 28), dark, x, 0.318, 2.266)->rotation.x = PI / 2;
    }
    for (double i = 0; i < 3; i++) block(dark, s * (0.16 + i * 0.14), 0.204, 2.282, 0.028, 0.178, 0.19);
  }
  // Recessed heat shield and perforated rear grille.

  Canvas brush(int(64), int(36));
  brush.fillStyle = "#424954";
  brush.fillRect(0, 0, 64, 36);
  brush.fillStyle = "#080a0c";
  for (double i = -1; i < 3; i++)
    for (double j = 0; j <= 2; j++) {
      brush.beginPath();
      for (double k = 0; k < 6; k++) {
        const double a = (k * PI) / 3;
        brush.lineTo(i * 32 + (util::mod(j, 2)) * 16 + 15 * std::cos(a), 18 * j + 10 * std::sin(a));
      }
      brush.fill();
    }
  auto grille = T::CanvasTexture(brush);

  grille->repeatX = grille->repeatY = true;
  grille->repeat.set(23, 3);
  mesh(T::PlaneGeometry(1.84, 0.227), T::MeshStandardMaterial({.map = grille, .roughness = 0.55}), 0, 0.319, 2.274);
  block(silver, 0, 0.484, 2.251, 1.76, 0.009, 0.016);
  Canvas ctx(384, 96);
  ctx.fillStyle = "#13121b";
  ctx.fillRect(0, 0, 384, 96);
  ctx.fillStyle = "white";
  ctx.textAlign = "center";
  ctx.font = "italic bold 65px Arial";
  ctx.fillText("RACER LEGENDS", 192, 71, 355);
  mesh(T::PlaneGeometry(0.495, 0.124), T::MeshBasicMaterial({.map = T::CanvasTexture(ctx)}), 0, 0.64, 2.272);
  return {.root = car,
          .paint = paint,
          .light = light,
          .beams = beams,
          .wheels = wheels,
          .radius = 0.373,
          .top = 1,
          .tail = {0.64, 0.66, 2.31},
          .jets = {{-0.596, 0.32, 2.42}, {-0.796, 0.32, 2.42}, {0.596, 0.32, 2.42}, {0.796, 0.32, 2.42}},
          .signals = {{0.78, 0.434, -2.385}, {0.78, 0.68, 2.285}},
          .shine = {},
          .hazards = {},
          .glow = {}};
}
// One car, ready to look at: for the showroom as well as the road.
Rig forge(const std::string& id) {
  Rig rig = id == "legend" ? legend() : id == patrolcar.id ? cruiser() : body(modelOf(id));
  rig.root->add(shade());
  rig.root->traverse([](T::Node& o) {
    if (o.materials.size() && !o.material()->transparent) o.castShadow = o.receiveShadow = true;
  });
  return rig;
}
static Rig build(const std::string& id) {
  Rig r = forge(id);
  r.bend = bodyshop(r.root, r.wheels);
  r.bonnet = bonnet(r.root, r.wheels, r.top);
  r.shine = lights(r.root, r.tail, r.jets);
  r.hazards = T::Group();
  auto amber = T::MeshBasicMaterial({.color = T::Color(6, 1.6, 0.02)});
  for (auto& at : r.signals)
    for (double s : Each{-1, 1}) {
      auto lamp = T::Mesh(T::BoxGeometry(0.14, 0.066, 0.048), amber);
      lamp->position.set(at.x * s, at.y, at.z);
      r.hazards->add(lamp);
    }
  r.hazards->visible = false;
  r.root->add(r.hazards);
  r.glow = r.beams[0]->color;
  // Everything shiny reflects the street around it.
  std::vector<T::Mat> finish;
  r.root->traverse([&](T::Node& o) {
    for (auto& m : o.materials)
      if (m->kind == T::Material::physical && !util::has(finish, m)) finish.push_back(m);
  });
  for (auto& m : finish) m->color.r < 0.01 && m->metalness == 0.4 ? polish(m, {2.6, 1.5, false}) : polish(m, {1.25, 2, true});
  return r;
}
PlayerCar::PlayerCar(T::Scene& scene) { scene.add(car); }
Rig& PlayerCar::set(const std::string& id, int color) {
  if (rig) car->remove(rig->root);
  // Every stolen shape is its own body, though they share the one id.
  const std::string key = id == "stolen" ? "stolen " + modelOf(id).name : id;
  if (!built.count(key)) built[key] = build(id);
  rig = &built[key];
  car->add(rig->root);
  rig->paint->color.setHex(color);
  paint = color;
  return *rig;
}
void PlayerCar::roll(double distance, double steering) {
  for (auto& wheel : rig->wheels) {
    wheel->rotation.yawFirst = true;
    wheel->rotation.x -= distance / rig->radius;
    if (wheel->position.z < 0) wheel->rotation.y = steering * 0.41;
  }
}
