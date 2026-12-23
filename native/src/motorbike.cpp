#include "motorbike.hpp"
#include "world.hpp"

namespace {
constexpr double WHEEL = 0.355, FRONT = -0.74, REAR = 0.76; // forward is -z, like every car
const T::Vector3 grips[2] = {{-0.3, 1.1, -0.38}, {0.3, 1.1, -0.38}};
int blue() { return region == Region::uk ? 0x1d4fb8 : region == Region::us ? 0x16305e : region == Region::pk ? 0x1b3a6b : 0x1f4f95; }
// Battenburg-style squares for the fairing sides and the panniers.
T::Tex checks(int columns, int rows) {
  Canvas c(columns * 32, rows * 32);
  for (int x = 0; x < columns; x++)
    for (int y = 0; y < rows; y++) {
      c.fillStyle = (x + y) % 2 ? blue() : int(world->police);
      c.fillRect(x * 32, y * 32, 32, 32);
    }
  const auto map = T::CanvasTexture(c);
  map->nearest = true;
  return map;
}
// The parts of one bike, by what they are made of. Every bike is made of the
// same ones, apart from its two blue lamps.
struct Kit {
  enum Of { paint, livery, band, dark, rubber, alloy, chrome, seat, screen, lamp, tail, plate, left, right, kinds };
  std::vector<T::Geometry> body[kinds], wheel[kinds];
  std::vector<std::pair<T::Geometry, T::Mat>> whole, wheels;
  T::Geometry lamps[2];

  void add(Of m, const T::Geometry& g, double x, double y, double z, double rx = 0, double ry = 0, double rz = 0) {
    T::Euler turn;
    turn.set(rx, ry, rz);
    body[m].push_back(g.apply(T::Matrix4().compose({x, y, z}, T::Quaternion().setFromEuler(turn), {1, 1, 1})));
  }
  void turning(Of m, const T::Geometry& g, double x, double rx, double ry, double rz) {
    T::Euler turn;
    turn.set(rx, ry, rz);
    wheel[m].push_back(g.apply(T::Matrix4().compose({x, 0, 0}, T::Quaternion().setFromEuler(turn), {1, 1, 1})));
  }
  // A rod from one point to another.
  void rod(Of m, double r, const T::Vector3& a, const T::Vector3& b) {
    const T::Vector3 way = b - a;
    body[m].push_back(
        T::CylinderGeometry(r, r, way.length(), 10).apply(T::Matrix4().compose((a + b) * 0.5, T::Quaternion().setFromUnitVectors({0, 1, 0}, way.clone().normalize()), {1, 1, 1})));
  }
  Kit() {
    const auto rounded = [](double w, double h, double d, double r) { return T::RoundedBoxGeometry(w, h, d, 3, r); };
    // Wheels: tyre, rim and brake disc, turning about the x axis.
    turning(rubber, T::TorusGeometry(0.29, 0.066, 12, 32), 0, 0, PI / 2, 0);
    turning(alloy, T::CylinderGeometry(0.235, 0.235, 0.07, 24), 0, 0, 0, PI / 2);
    turning(dark, T::CylinderGeometry(0.075, 0.075, 0.13, 12), 0, 0, 0, PI / 2);
    for (int i = 0; i < 5; i++) turning(dark, T::BoxGeometry(0.075, 0.03, 0.2).translate(0, 0, 0.12), 0, i * PI * 2 / 5, 0, 0);
    turning(chrome, T::CylinderGeometry(0.16, 0.16, 0.012, 24), -0.05, 0, 0, PI / 2);
    // Front forks, raked back to the headstock.
    for (const double x : Each{-0.085, 0.085}) rod(chrome, 0.03, {x, WHEEL, FRONT}, {x, 0.98, -0.52});
    add(paint, T::TorusGeometry(0.41, 0.035, 8, 20, PI * 0.45), 0, WHEEL, FRONT, 0, PI / 2, PI * 0.3);
    // Swingarm and engine, kept narrow so the rider's legs clear it.
    for (const double x : Each{0.1, -0.1}) rod(dark, 0.035, {x, WHEEL, REAR}, {x, 0.46, 0.12});
    add(dark, rounded(0.3, 0.34, 0.56, 0.06), 0, 0.5, -0.08);
    add(alloy, rounded(0.24, 0.16, 0.3, 0.04), 0, 0.36, -0.12);
    // Exhaust down the right side.
    rod(chrome, 0.03, {0.1, 0.3, -0.3}, {0.15, 0.28, 0.3});
    add(chrome, T::CylinderGeometry(0.06, 0.055, 0.46, 14), 0.2, 0.36, 0.5, PI / 2 - 0.12);
    // Tank, seat and tail.
    add(paint, rounded(0.3, 0.24, 0.44, 0.09), 0, 0.97, -0.22);
    add(seat, rounded(0.34, 0.1, 0.62, 0.045), 0, 0.88, 0.27);
    add(paint, rounded(0.36, 0.2, 0.46, 0.06), 0, 0.84, 0.68);
    add(tail, rounded(0.24, 0.06, 0.03, 0.01), 0, 0.86, 0.915);
    // Number plate on a short hugger under the tail.
    add(dark, T::BoxGeometry(0.06, 0.1, 0.06), 0, 0.72, 0.88);
    add(plate, T::BoxGeometry(0.2, 0.12, 0.012), 0, 0.68, 0.915, -0.15);
    // The fairing: nose, sides in livery, headlamp and screen.
    add(paint, rounded(0.62, 0.48, 0.42, 0.13), 0, 1.0, -0.66);
    add(band, rounded(0.64, 0.14, 0.34, 0.04), 0, 0.86, -0.62);
    add(paint, rounded(0.3, 0.24, 0.38, 0.08), 0, 0.66, -0.16);
    add(lamp, rounded(0.28, 0.12, 0.04, 0.03), 0, 1.0, -0.875);
    add(screen, T::BoxGeometry(0.46, 0.4, 0.012), 0, 1.33, -0.78, -0.45);
    for (const double s : Each{-1, 1}) {
      const Of side = s < 0 ? left : right;
      // Mirrors on stalks, and blue lamps either side of the headlamp.
      rod(dark, 0.008, {s * 0.27, 1.12, -0.7}, {s * 0.36, 1.22, -0.68});
      add(dark, rounded(0.12, 0.07, 0.03, 0.015), s * 0.38, 1.24, -0.68);
      add(side, rounded(0.07, 0.05, 0.03, 0.012), s * 0.22, 1.02, -0.875);
      // Panniers in livery, with a white lid.
      add(livery, rounded(0.2, 0.34, 0.5, 0.05), s * 0.33, 0.66, 0.66);
      add(paint, rounded(0.21, 0.07, 0.51, 0.03), s * 0.33, 0.85, 0.66);
      // Footrests, and the grips on the handlebars.
      add(dark, T::CylinderGeometry(0.018, 0.018, 0.12, 8), s * 0.2, 0.36, 0.08, 0, 0, PI / 2);
      add(rubber, T::CylinderGeometry(0.022, 0.022, 0.11, 10), s * 0.3, 1.1, -0.38, 0, 0, PI / 2);
      // The light bar on a mast behind the seat.
      add(side, rounded(0.13, 0.05, 0.075, 0.015), s * 0.085, 1.475, 0.86);
    }
    rod(dark, 0.016, {-0.33, 1.1, -0.38}, {0.33, 1.1, -0.38});
    rod(dark, 0.014, {0, 0.94, 0.86}, {0, 1.42, 0.86});
    add(dark, rounded(0.32, 0.06, 0.07, 0.02), 0, 1.44, 0.86);

    T::Mat mats[kinds];
    mats[paint] = T::MeshPhysicalMaterial({.color = 0xf2f4f5, .metalness = 0.1, .roughness = 0.3, .clearcoat = 0.9, .clearcoatRoughness = 0.1});
    mats[livery] = T::MeshPhysicalMaterial({.map = checks(4, 2), .roughness = 0.35, .clearcoat = 0.7});
    mats[band] = T::MeshPhysicalMaterial({.map = checks(6, 1), .roughness = 0.35, .clearcoat = 0.7});
    mats[dark] = T::MeshStandardMaterial({.color = 0x1a1c20, .metalness = 0.4, .roughness = 0.55});
    mats[rubber] = T::MeshStandardMaterial({.color = 0x141516, .roughness = 0.92});
    mats[alloy] = T::MeshStandardMaterial({.color = 0x9aa1a8, .metalness = 0.85, .roughness = 0.28});
    mats[chrome] = T::MeshStandardMaterial({.color = 0xd4d8dc, .metalness = 1, .roughness = 0.16});
    mats[seat] = T::MeshStandardMaterial({.color = 0x101113, .roughness = 0.8});
    mats[screen] = T::MeshPhysicalMaterial({.color = 0x9fb4c4, .roughness = 0.04, .opacity = 0.45, .side = T::DoubleSide, .transparent = true});
    mats[lamp] = T::MeshBasicMaterial({.color = T::Color(2.4, 2.3, 2.1)});
    mats[tail] = T::MeshBasicMaterial({.color = T::Color(2.2, 0.06, 0.04)});
    mats[plate] = T::MeshStandardMaterial({.color = 0xf1c40f, .roughness = 0.5});
    for (int i = 0; i < kinds; i++) {
      if (!body[i].empty()) {
        const auto one = T::mergeGeometries(body[i]);
        if (i == left || i == right)
          lamps[i == right] = one;
        else
          whole.emplace_back(one, mats[i]);
      }
      if (!wheel[i].empty()) wheels.emplace_back(T::mergeGeometries(wheel[i]), mats[i]);
    }
  }
};
T::Object3D put(const T::Object3D& parent, const T::Geometry& g, const T::Mat& m) {
  auto o = T::Mesh(g, m);
  o->castShadow = o->receiveShadow = m->kind != T::Material::basic;
  parent->add(o);
  return o;
}
// A full-face helmet, longer than it is wide, with a dark visor across the eyes
// and a stripe over the crown.
T::Object3D helmet() {
  constexpr double R = 0.128;
  const T::Vector3 shape(0.97, 1.06, 1.17);
  auto g = T::Group();
  put(g, T::SphereGeometry(R, 28, 20), T::MeshPhysicalMaterial({.color = 0xf4f5f6, .roughness = 0.25, .clearcoat = 1, .clearcoatRoughness = 0.05}))->scale = shape;
  put(g, T::SphereGeometry(R * 1.035, 28, 10, PI * 1.17, PI * 0.66, PI * 0.37, PI * 0.19),
      T::MeshPhysicalMaterial({.color = 0x0b0d10, .metalness = 0.6, .roughness = 0.05, .clearcoat = 1}))
      ->scale = shape;
  auto stripe = put(g, T::TorusGeometry(R * 1.01, 0.011, 6, 36, PI * 0.9), T::MeshStandardMaterial({.color = blue(), .roughness = 0.4}));
  stripe->rotation.set(0, PI / 2, PI * 0.05);
  stripe->scale.set(1.17, 1.06, 1);
  g->position.set(0, 0.135, -0.004);
  return g;
}
} // namespace

Motorbikes::Motorbikes(T::Scene& scene, int count) {
  const Kit kit;
  // Officers whose hair fits under a helmet, with no bun at the back.
  std::vector<Who> fits;
  for (int i = 0; i < castOf("police"); i++)
    if (dressed("police", i).hair == "under") fits.push_back(dressed("police", i)), fits.back().hat = {};
  for (int i = 0; i < count; i++) {
    Bike b;
    b.root = T::Group();
    b.root->visible = false;
    b.root->rotation.yawFirst = true;
    for (auto& [g, m] : kit.whole) put(b.root, g, m);
    for (int s = 0; s < 2; s++) put(b.root, kit.lamps[s], b.blue[s] = T::MeshBasicMaterial({.color = T::Color(0.1, 0.3, 3)}));
    for (const double z : Each{FRONT, REAR}) {
      auto w = T::Group();
      w->position.set(0, WHEEL, z);
      for (auto& [g, m] : kit.wheels) put(w, g, m);
      b.root->add(w);
      b.wheels.push_back(w);
    }
    scene.add(b.root);
    b.rider = std::make_unique<Pedestrian>(scene.root, fits[size_t(i) % fits.size()], 1, "police");
    b.rider->rig.head->add(helmet());
    b.sitting.pose = Pose::ride;
    b.sitting.lift = 0.445;
    pool.push_back(std::move(b));
  }
}
void Motorbikes::draw(const std::vector<UnitRef>& units, double time, bool show, double dt, const std::function<Officer*(const UnitRef&)>& rider) {
  const auto bikes = util::filter(units, [](auto& u) { return u->bike; });
  for (size_t i = 0; i < pool.size(); i++) {
    Bike& b = pool[i];
    b.root->visible = show && i < bikes.size();
    if (!b.root->visible) {
      b.rider->draw(nullptr, false, time);
      b.last = UNSET;
      continue;
    }
    const UnitRef& u = bikes[i];
    // Lean into the turn from how fast the heading changes, and roll the wheels
    // by the distance covered.
    const double v = u->wrecked ? 0 : util::orElse(u->v, u->speed), turn = std::isnan(b.last) || dt <= 0 ? 0 : angle(u->yaw - b.last) / dt;
    b.last = u->yaw;
    const double want = u->wrecked ? 0 : util::clamp(turn * v * 0.06, -0.5, 0.5);
    b.roll += (want - b.roll) * std::min(1., dt * 6);
    b.spin = util::mod(b.spin - v * dt / WHEEL, 2 * PI);
    for (auto& w : b.wheels) w->rotation.x = b.spin;
    b.root->position.set(u->x, 0.01, u->z);
    const bool on = int(std::floor(time * 6)) % 2 == 0;
    for (int s = 0; s < 2; s++) on == !s ? b.blue[s]->color.setRGB(0.1, 0.3, 3.2) : b.blue[s]->color.setRGB(0.01, 0.02, 0.12);
    // The rider sits on it, unless they are off it on foot.
    Officer* walker = rider(u);
    const bool riding = !u->wrecked && !walker;
    b.root->rotation.set(0, u->yaw, riding || !u->wrecked ? b.roll : PI / 2 - 0.2);
    if (u->wrecked) b.root->position.y = 0.33; // down on its side in the road
    if (!riding) {
      // Off the bike they keep the helmet on.
      b.rider->draw(walker, walker, time);
      continue;
    }
    // Upright first, so the hands find the grips before both tip.
    const double s = std::sin(u->yaw), c = std::cos(u->yaw), back = 0.24;
    Person& w = b.sitting;
    w.x = u->x + s * back, w.z = u->z + c * back, w.yaw = u->yaw;
    for (int k = 0; k < 2; k++) w.reach[k] = T::Vector3(u->x + grips[k].x * c + grips[k].z * s, 0.01 + grips[k].y, u->z - grips[k].x * s + grips[k].z * c);
    b.rider->draw(&w, true, time);
    b.rider->rig.root->rotation.yawFirst = true;
    b.rider->rig.root->rotation.set(0, u->yaw, b.roll);
  }
}
