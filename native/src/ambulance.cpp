#include "ambulance.hpp"
#include "bodywork.hpp"
#include "mirrors.hpp"
#include "world.hpp"

static const CarSpec cab{
    .floor = 0.3,
    .hub = 0.36,
    .radius = 0.42,
    .arches = {-1.84},
    .rows = {{-2.84, 0.8, 0.86, 0.93}, {-2.73, 0.95, 1.02, 1.08}, {-2.25, 1.0, 1.15, 1.2}, {-1.5, 1.01, 1.22, 1.25}, {-0.62, 1.01, 1.24, 1.26}},
    .cabin = {{-2.28, 1.15, 1.16, 0.88, 0.8}, {-1.8, 1.19, 1.74, 0.93, 0.81}, {-1.45, 1.21, 2.1, 0.95, 0.83}, {-1.05, 1.23, 2.19, 0.96, 0.85}, {-0.62, 1.23, 2.21, 0.96, 0.85}},
    .roof = {-1.45, -0.72},
    .pillars = {{-0.98, -0.66}},
};
// The part behind the driver.
constexpr double FROM = -0.7, TO = 2.8, SILL = 0.44, TOP = 2.62, AROUND = 1.06, WHEEL = 1.62, FLOOR = 0.64, LONG = TO - FROM, MIDDLE = (TO + FROM) / 2;
struct Livery {
  int paint;
  const char *base, *ink, *band;
  int beacon;
  const char* number;
};
static const Livery& livery() {
  static const std::map<Region, Livery> all{
      {Region::uk, {0xf1d417, "#f1d417", "#0f6b3c", "#0f6b3c", 0x155aff, "999"}},
      {Region::us, {0xf3f5f7, "#f3f5f7", "#16305e", "#e8501c", 0xff1028, "911"}},
      {Region::pk, {0xf4f5f2, "#f4f5f2", "#b81f24", "#b81f24", 0xff1028, "1122"}},
      {Region::in, {0xf4f5f2, "#f4f5f2", "#1f4f95", "#c9272c", 0x155aff, "108"}},
  };
  return all.at(region);
}

static void fill(Canvas& c, const char* color, double x, double y, double w, double h) {
  c.fillStyle = color;
  c.fillRect(x, y, w, h);
}
static void label(Canvas& c, const char* text, const char* color, double x, double y, int size, double most) {
  c.fillStyle = color;
  c.textAlign = "center";
  c.textBaseline = "middle";
  c.font = "900 " + std::to_string(size) + "px Arial";
  c.fillText(text, x, y, most);
}
// Both sides, with the line on a heart monitor as their badge.
static T::Tex flank() {
  const Livery& look = livery();
  const bool uk = region == Region::uk;
  Canvas c(1408, 872);
  fill(c, look.base, 0, 0, 1408, 872);
  if (uk) {
    for (int i = 0; i < 8; i++)
      for (int j = 0; j < 2; j++)
        if ((i + j) % 2 == 0) fill(c, look.band, i * 176, 430 + j * 150, 176, 150);
  } else {
    fill(c, look.band, 0, 470, 1408, 150);
    fill(c, look.ink, 0, 640, 1408, 26);
  }
  label(c, "AMBULANCE", look.ink, 640, 236, 168, 1010);
  c.strokeStyle = look.ink;
  c.lineWidth = 92 * 0.11;
  c.s.roundJoin = c.s.roundCap = true;
  c.beginPath();
  for (const P p : {P{-1, 0}, P{-0.42, 0}, P{-0.24, -0.34}, P{0.02, 0.5}, P{0.24, -0.72}, P{0.42, 0}, P{1, 0}})
    p.x == -1 ? c.moveTo(1268 - 92, 236) : c.lineTo(1268 + p.x * 92, 236 + p.z * 92);
  c.stroke();
  label(c, look.number, uk ? look.ink : "#ffffff", uk ? 968 : 704, uk ? 508 : 546, uk ? 84 : 104, 320);
  // Where the side door is.
  c.strokeStyle = "#20262c66";
  c.lineWidth = 5;
  c.strokeRect(60, 60, 400, 730);
  return T::CanvasTexture(c, true, 8);
}
static T::Tex stern() {
  Canvas c(512, 512);
  fill(c, region == Region::uk ? "#f5e52a" : livery().base, 0, 0, 512, 512);
  c.strokeStyle = "#e23320";
  c.lineWidth = 44;
  for (int k = -3; k < 9; k++) {
    c.beginPath();
    c.moveTo(0, k * 96 + 130);
    c.lineTo(256, k * 96);
    c.lineTo(512, k * 96 + 130);
    c.stroke();
  }
  fill(c, "#101820", 70, 52, 148, 150);
  fill(c, "#101820", 294, 52, 148, 150);
  fill(c, livery().ink, 0, 226, 512, 62);
  label(c, "AMBULANCE", "#ffffff", 256, 258, 56, 440);
  fill(c, "#15191d", 253, 0, 6, 512);
  return T::CanvasTexture(c, true, 8);
}
// Where a point is decides its place in the picture, so one covers a whole side.
static T::Geometry project(const T::Geometry& shape, const std::function<double(T::Vector3)>& u, const std::function<double(T::Vector3)>& v) {
  const T::Geometry g = shape->index.empty() ? shape : shape.toNonIndexed();
  g->uv.clear();
  for (int i = 0; i < g.count(); i++) g->uv.push_back(float(u(g.at(i)))), g->uv.push_back(float(v(g.at(i))));
  return g;
}

void Paramedics::build() {
  van = T::Group();
  scene->add(van);
  const auto glossy = [](int color, const T::Tex& map) {
    return polish(T::MeshPhysicalMaterial({.color = color, .map = map, .metalness = 0.15, .roughness = 0.36, .clearcoat = 0.9, .clearcoatRoughness = 0.08, .side = T::DoubleSide}),
                  {.gain = 1.2, .coat = 1.9});
  };
  const auto paint = glossy(livery().paint, {}), painted = glossy(0xffffff, flank()), striped = glossy(0xffffff, stern()),
             glass = polish(T::MeshStandardMaterial({.color = 0x0a0f14, .roughness = 0.07, .side = T::DoubleSide}), {.gain = 2.4}),
             dark = T::MeshStandardMaterial({.color = 0x0e1114, .roughness = 0.7}), alloy = T::MeshStandardMaterial({.color = 0xb9bec4, .metalness = 0.85, .roughness = 0.3});
  const auto add = [&](const T::Geometry& g, const T::Mat& m, const T::Object3D& to) {
    auto mesh = T::Mesh(g, m);
    mesh->castShadow = mesh->receiveShadow = true;
    to->add(mesh);
    return mesh;
  };
  const Greenhouse front = greenhouse(cab);
  add(merge({lower(cab), front.panels}), paint, van);
  add(front.glass, glass, van);

  // The box: two sides with an arch cut into them, a roof and a front wall.
  T::Shape outline;
  outline.divisions = 18;
  outline.moveTo(FROM, SILL);
  outline.lineTo(WHEEL - 0.45, SILL);
  outline.absarc(WHEEL, SILL, 0.45, PI, 0, true);
  outline.lineTo(TO, SILL);
  outline.lineTo(TO, TOP - 0.1);
  outline.lineTo(FROM, TOP - 0.1);
  outline.closePath();
  for (const double side : Each{-1, 1}) {
    // The shape is drawn in z and y, and stands upright along the side.
    const auto panel =
        T::ExtrudeGeometry(outline, {.depth = 0.04, .bevelEnabled = false, .curveSegments = 18}).rotateY(-PI / 2).translate(side * AROUND + (side > 0 ? 0 : 0.04), 0, 0);
    add(project(panel, [=](auto p) { return side < 0 ? (p.z - FROM) / LONG : 1 - (p.z - FROM) / LONG; }, [](auto p) { return (p.y - SILL) / (TOP - SILL); }), painted, van);
  }
  const auto edge = [](double side) { return T::CylinderGeometry(0.1, 0.1, LONG, 14, 1).rotateX(PI / 2).translate(side * (AROUND - 0.1), TOP - 0.1, MIDDLE); };
  add(merge({boxAt(AROUND * 2 - 0.2, 0.05, LONG, 0, TOP - 0.025, MIDDLE), edge(-1), edge(1), boxAt(AROUND * 2 - 0.04, TOP - 1.1, 0.05, 0, (TOP + 0.95) / 2, FROM),
             boxAt(AROUND * 2 - 0.1, 0.1, 0.06, 0, TOP - 0.1, TO - 0.03), boxAt(0.07, TOP - FLOOR - 0.1, 0.06, -AROUND + 0.05, (TOP + FLOOR) / 2, TO - 0.03),
             boxAt(0.07, TOP - FLOOR - 0.1, 0.06, AROUND - 0.05, (TOP + FLOOR) / 2, TO - 0.03)}),
      paint, van);
  auto trim = liners(cab, 0.72);
  for (const double s : Each{-1, 1})
    util::append(trim, std::vector{tube(0.44, 0.42, s * 0.72, 0.4, WHEEL, 20), boxAt(0.22, 0.3, 0.1, s * 1.14, 1.42, -1.72), boxAt(0.1, 0.04, 0.05, s * 1.02, 1.36, -1.72),
                                   boxAt(0.03, 0.04, 0.16, s * 1.005, 1.1, -0.95)});
  util::append(trim, std::vector{boxAt(1.9, 0.2, 4.6, 0, 0.5, 0.2), boxAt(1.9, 0.2, 0.14, 0, 0.42, -2.83), boxAt(1.28, 0.2, 0.05, 0, 0.74, -2.845),
                                 boxAt(AROUND * 2, 0.14, 0.24, 0, 0.5, TO + 0.02), boxAt(0.03, 1.5, 0.05, 0, 1, FROM - 0.02), boxAt(1.5, 0.05, 0.3, 0, 2.22, -1.05)});
  add(merge(trim), dark, van);
  const Wheel tyre = wheel(0.36, 0.25, 8);
  for (const double s : Each{-1, 1})
    for (const double z : {cab.arches[0], WHEEL}) {
      auto hub = T::Group();
      hub->position.set(s * 0.89, 0.36, z);
      van->add(hub);
      add(merge({tyre.tire, tyre.disc}), dark, hub);
      add(tyre.rim, alloy, hub);
      wheels.push_back(hub);
    }

  // Inside, only visible with the doors open.
  ward = T::Group();
  van->add(ward);
  const T::Material::Look wall{.color = 0xe9eeec, .roughness = 0.6, .emissive = 0xdfeeff, .emissiveIntensity = 0.32};
  auto lining = wall;
  lining.side = T::BackSide;
  const auto inner = [&](const T::Geometry& g, const T::Mat& m) { add(g, m, ward)->castShadow = false; };
  inner(T::BoxGeometry(AROUND * 2 - 0.1, TOP - FLOOR - 0.08, LONG - 0.08).translate(0, (TOP + FLOOR) / 2 - 0.02, MIDDLE), T::MeshStandardMaterial(lining));
  const auto fit = [&](int color, const std::vector<T::Geometry>& list, double glow) {
    inner(merge(list), T::MeshStandardMaterial({.color = color, .roughness = 0.65, .emissive = color, .emissiveIntensity = glow}));
  };
  fit(0x59636a, {boxAt(AROUND * 2 - 0.12, 0.03, LONG - 0.1, 0, FLOOR + 0.02, MIDDLE)}, 0.1);
  fit(0x256b58, {boxAt(0.42, 0.14, 1.6, 0.78, FLOOR + 0.45, 1.3), boxAt(0.1, 0.5, 1.6, 0.96, FLOOR + 0.78, 1.3)}, 0.14);
  fit(0xc9d2d4, {boxAt(0.4, 0.42, 1.5, 0.76, FLOOR + 0.2, 1.3), boxAt(0.3, 0.6, 2.6, -0.86, 2.12, 1.1), boxAt(0.3, 0.75, 1.1, -0.86, FLOOR + 0.4, 0)}, 0.16);
  fit(0xd43b2c, {boxAt(0.16, 0.3, 0.3, -0.88, FLOOR + 1, 0.2), boxAt(0.16, 0.22, 0.4, -0.88, FLOOR + 0.95, 1.5)}, 0.14);
  inner(boxAt(0.26, 0.03, 2.4, 0, TOP - 0.1, 1.2), T::MeshBasicMaterial({.color = T::Color(3, 3.3, 3.5)}));

  for (int i = 0; i < 2; i++) {
    const double side = i ? 1 : -1, wide = AROUND - 0.035, tall = TOP - FLOOR - 0.14;
    auto leaf = T::Group();
    leaf->position.set(side * (AROUND - 0.02), 0, TO);
    const auto panel = T::BoxGeometry(wide, tall, 0.045).translate(-side * wide / 2, FLOOR + tall / 2, 0.02);
    add(project(panel, [=](auto p) { return 0.5 + (side * (AROUND - 0.02) + p.x) / (AROUND * 2); }, [=](auto p) { return (p.y - FLOOR) / tall; }), striped, leaf);
    add(boxAt(wide - 0.06, tall - 0.06, 0.01, -side * wide / 2, FLOOR + tall / 2, -0.01), T::MeshStandardMaterial(wall), leaf);
    add(boxAt(0.05, 0.2, 0.04, -side * (wide - 0.1), FLOOR + 0.85, 0.055), dark, leaf);
    van->add(leaf);
    doors[i] = {int(side), leaf};
  }

  // Lights that are always the same as each other share a material.
  const auto lit = [&](const std::vector<T::Geometry>& list) {
    auto m = T::MeshBasicMaterial();
    van->add(T::Mesh(merge(list), m));
    return m;
  };
  std::vector<T::Geometry> white, red, amber;
  for (const int s : {-1, 1}) {
    blues.push_back({s, 0, lit({boxAt(0.22, 0.12, 0.26, s * 0.16, 2.3, -1.05)})});
    blues.push_back({s, 1,
                     lit({boxAt(0.26, 0.12, 0.26, s * 0.42, 2.3, -1.05), boxAt(0.2, 0.12, 0.26, s * 0.67, 2.3, -1.05), boxAt(0.17, 0.06, 0.03, s * 0.3, 0.75, -2.88),
                          boxAt(0.24, 0.1, 0.08, s * 0.86, TOP - 0.05, TO + 0.02), boxAt(0.03, 0.09, 0.3, s * (AROUND + 0.045), TOP - 0.24, 0),
                          boxAt(0.03, 0.09, 0.3, s * (AROUND + 0.045), TOP - 0.24, 2.2)})});
    white.push_back(boxAt(0.36, 0.15, 0.06, s * 0.7, 0.84, -2.82));
    red.push_back(boxAt(0.3, 0.09, 0.02, s * 0.86, 0.53, TO + 0.145));
    amber.push_back(boxAt(0.1, 0.12, 0.08, s * 0.93, 0.86, -2.76));
    amber.push_back(boxAt(0.16, 0.09, 0.02, s * 0.6, 0.53, TO + 0.145));
  }
  fronts = lit(white), tails = lit(red), hazards = lit(amber);
  van->add(T::Mesh(T::PlaneGeometry(2.2, 5.7).rotateX(-PI / 2).translate(0, 0.019, 0),
                   T::MeshBasicMaterial({.color = 0x050817, .opacity = 0.4, .transparent = true, .depthWrite = false})));
  van->visible = false;
}
void Paramedics::drive(const Ambulance& v, double dt, double time, double day) {
  van->visible = true;
  van->position.set(v.x, 0, v.z);
  van->rotation.y = v.yaw;
  spin = std::fmod(spin - v.speed * dt / 0.36, PI * 2);
  for (auto& hub : wheels) hub->rotation.x = spin;
  ward->visible = v.doors > 0;
  for (auto& [side, leaf] : doors) leaf->rotation.y = side * 1.75 * v.doors;
  const double beat = time * 2.15;
  for (auto& l : blues) {
    const double t = util::mod(beat + (l.side > 0 ? 0.5 : 0), 1);
    const bool on = v.active && (t < 0.128 || (t > 0.208 && t < 0.336));
    l.light->color.setHex(l.order ? livery().beacon : 0xd3eeff).multiplyScalar(on ? 13 : 0.45);
  }
  fronts->color.setHex(0xfff1d4).multiplyScalar(1.4 + 5 * (1 - day));
  tails->color.setHex(0xff1018).multiplyScalar(v.speed < 3 ? 5 : 1.4);
  hazards->color.setHex(0xff8e09).multiplyScalar(v.stage == Ambulance::there && std::sin(time * 9) > 0 ? 6 : 0.4);
}

Paramedics::Paramedics(T::Scene& s, const Rescue& r) : rescue(r), scene(s.root) {
  build();
  bag = T::Group();
  scene->add(bag);
  for (const auto& [color, list] : std::vector<std::pair<int, std::vector<T::Geometry>>>{
           {0x1f7a4b, {T::RoundedBoxGeometry(0.44, 0.28, 0.24, 3, 0.05).translate(0, 0.14, 0)}},
           {0xe8eef0, {boxAt(0.45, 0.035, 0.245, 0, 0.19, 0), boxAt(0.12, 0.1, 0.01, 0, 0.13, -0.122)}},
           {0x14171a, {T::TorusGeometry(0.09, 0.013, 8, 20, PI).translate(0, 0.27, 0)}},
       }) {
    auto mesh = T::Mesh(merge(list), T::MeshStandardMaterial({.color = color, .roughness = 0.8}));
    mesh->castShadow = true;
    bag->add(mesh);
  }
  bag->visible = false;
  for (auto& m : medics) m = std::make_unique<Pedestrian>(scene, "medic");
  for (int i = 0; i < 2; i++) people.push_back({std::make_unique<Pedestrian>(scene, "driver" + std::to_string(i))});
}
void Paramedics::draw(double dt, double time, bool outdoors, double day) {
  // Drawn while the game starts, out of sight below the road. Otherwise the first
  // ambulance would hold up the game while its shaders are built.
  if (rehearsal) {
    const bool on = --rehearsal > 0;
    van->visible = on;
    van->position.set(0, on ? -40 : 0, 0);
    van->traverse([&](T::Node& n) { n.frustumCulled = !on; });
    if (on) return;
  }
  for (Face& f : people) {
    if (f.who >= 0 && !util::some(rescue.victims, [&](auto& v) { return v->id == f.who; })) f.who = -1;
    if (f.who < 0) f.look->draw(nullptr, false, time);
  }
  for (auto& v : rescue.victims) {
    const bool police = v->car->police;
    Face* f = util::find(people, [&](auto& f) { return f.who == v->id; });
    if (!f) f = util::find(people, [&](auto& f) { return f.who < 0 && f.police == police; });
    if (!f) f = &people.emplace_back(std::make_unique<Pedestrian>(scene, police ? "police" : "driver" + std::to_string(people.size() % 3)), -1, police);
    f->who = v->id;
    f->look->draw(v.get(), outdoors, time);
  }
  for (size_t i = 0; i < 2; i++) medics[i]->draw(i < rescue.medics.size() ? rescue.medics[i].get() : nullptr, outdoors && i < rescue.medics.size(), time);
  if (rescue.van && outdoors)
    drive(*rescue.van, dt, time, day);
  else
    van->visible = false;
  // In the hand on the way, on the ground next to the patient after that.
  const Medic* m = rescue.medics.empty() ? nullptr : rescue.medics[0].get();
  bag->visible = m && !m->hidden && outdoors;
  if (!bag->visible) return;
  const bool down = (m->reach[0] || m->reach[1]) && !m->remaining;
  const double c = std::cos(m->yaw), s = std::sin(m->yaw),
               // Not where somebody is about to climb in.
      right = !down                                                                           ? 0.33
              : util::some(rescue.victims, [](auto& v) { return v->stage == Victim::climb; }) ? -0.62
                                                                                              : 0.62,
               back = down ? 0.05 : 0.02;
  if (!down || !spot.on) spot = {{m->x + right * c + back * s, m->z - right * s + back * c, m->yaw + (down ? 0.3 : PI / 2)}, down};
  bag->position.set(spot.at.x, down ? 0.02 : 0.42, spot.at.z);
  bag->rotation.y = spot.at.yaw;
}
