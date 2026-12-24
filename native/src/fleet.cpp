#include "fleet.hpp"
#include "glsl/fleet.hpp"

constexpr int DROPS = 1100, FOAM = 260, SILT = 220;
constexpr size_t TRAIL = 70;
// A pointed hull: `rows` are z, half width, keel depth and deck height, bow first.
static T::Geometry shell(const std::vector<std::array<double, 4>>& rows) {
  constexpr unsigned ring = 9;
  std::vector<double> pos;
  std::vector<unsigned> idx;
  for (const auto& [z, w, keel, deck] : rows)
    for (unsigned i = 0; i < ring; i++) {
      const double u = double(i) / (ring - 1) * 2 - 1, // port rail to starboard rail
          a = std::abs(u);
      // A V below, with a hard chine where the side begins.
      const double x = a < 0.6 ? a / 0.6 * 0.86 * w : w * (0.86 + 0.14 * (a - 0.6) / 0.4),
                   y = a < 0.6 ? -keel + keel * 0.8 * a / 0.6 : -keel * 0.2 + (deck + keel * 0.2) * (a - 0.6) / 0.4;
      util::append(pos, std::array{u < 0 ? -x : x, y, z});
    }
  const unsigned last = unsigned(rows.size() - 1) * ring;
  for (unsigned j = 0; j < last; j += ring)
    for (unsigned a = j; a < j + ring - 1; a++) util::append(idx, std::array{a, a + ring, a + 1, a + 1, a + ring, a + ring + 1});
  // The transom.
  for (unsigned i = 1; i < ring - 1; i++) util::append(idx, std::array{last, last + i + 1, last + i});
  return T::BufferGeometry(pos, idx).toNonIndexed().computeVertexNormals();
}
T::Object3D Fleet::part(const T::Object3D& parent, const T::Geometry& g, const T::Mat& m, double x, double y, double z, double rx, double ry, double rz) {
  auto o = T::Mesh(g, m);
  o->position.set(x, y, z);
  o->rotation.set(rx, ry, rz);
  o->castShadow = o->receiveShadow = true;
  parent->add(o);
  return o;
}
Fleet::Discs Fleet::discs(int count, const char* look) {
  Discs d;
  d.light = T::ref(1.0);
  const size_t n = size_t(count);
  auto g = T::PlaneGeometry(1, 1);
  g->extra = {{"at", 4, std::vector<float>(n * 4), true, 0}, {"look", 2, std::vector<float>(n * 2), true, 0}};
  d.mesh = T::InstancedMesh(
      g, T::ShaderMaterial(glsl::discVertex, T::fillIn(glsl::discFragment, {{"fragment", look}}), {{"light", d.light}}, {.transparent = true, .depthWrite = false}), count);
  d.mesh->frustumCulled = d.mesh->visible = false;
  d.mesh->renderOrder = 6;
  d.mesh->noReflection = true;
  d.list.resize(n);
  scene.add(d.mesh);
  return d;
}
Fleet::Fleet(T::Scene& s, Ocean& w) : scene(s), water(w) {
  carbon = T::MeshStandardMaterial({.color = 0x15191d, .metalness = 0.45, .roughness = 0.36, .side = T::DoubleSide});
  tube = T::MeshStandardMaterial({.color = 0x2b3238, .roughness = 0.62});
  steel = T::MeshStandardMaterial({.color = 0xb9c1c6, .metalness = 0.85, .roughness = 0.25});
  strip = T::MeshBasicMaterial({.color = 0xcdf23c});
  port = T::MeshBasicMaterial({.color = T::Color(3, 0.1, 0.08)});
  starboard = T::MeshBasicMaterial({.color = T::Color(0.1, 2.6, 0.4)});
  // ---- The hull under the car -------------------------------------------------
  under->visible = false;
  scene.add(under);
  under->add(keel), under->add(bow), under->add(jets);
  part(keel, shell({{-2.1, 1.02, 0.42, 0.2}, {-1, 1.16, 0.5, 0.22}, {0.6, 1.2, 0.46, 0.22}, {2.5, 1.16, 0.36, 0.22}}), carbon);
  part(bow, shell({{-1.75, 0.04, -0.16, 0.36}, {-1.5, 0.3, 0.02, 0.34}, {-1.05, 0.62, 0.2, 0.3}, {-0.5, 0.88, 0.34, 0.25}, {0.15, 1.04, 0.43, 0.2}}), carbon);
  // The foredeck takes the colour of the car.
  enamel = T::MeshPhysicalMaterial({.metalness = 0.25, .roughness = 0.28, .clearcoat = 1, .clearcoatRoughness = 0.06, .side = T::DoubleSide});
  part(bow, T::ShapeGeometry({{0, 1.72}, {0.31, 1.46}, {0.63, 1.02}, {0.89, 0.48}, {1.04, -0.16}, {-1.04, -0.16}, {-0.89, 0.48}, {-0.63, 1.02}, {-0.31, 1.46}}).rotateX(-PI / 2),
       enamel, 0, 0.27, 0);
  for (double side : {-1., 1.}) {
    part(bow, T::BoxGeometry(0.022, 0.03, 1.8), strip, side * 0.665, 0.285, -0.63, 0, side * 0.43);
    part(bow, T::SphereGeometry(0.045, 10, 8), side > 0 ? starboard : port, side * 0.4, 0.31, -1.02);
    // Side floats swing out from under the sills.
    auto arm = T::Group(), body = T::Group();
    arm->position.set(side * 0.92, 0.2, 0.1);
    body->position.x = side * 0.36;
    arm->add(body);
    part(body, T::CapsuleGeometry(0.235, 3.3, 8, 18).rotateX(PI / 2), tube);
    part(body, T::ConeGeometry(0.2, 0.7, 16).rotateX(-PI / 2), tube, 0, 0.02, -2.12);
    part(body, T::BoxGeometry(0.02, 0.05, 3.2), strip, side * 0.235, 0.05, 0);
    for (double z : {-1.1, 0.2, 1.4}) part(arm, T::BoxGeometry(0.42, 0.06, 0.16), steel, side * 0.14, 0.03, z);
    under->add(arm);
    wings.push_back({arm, side});
    // Twin water jets at the back.
    part(jets, T::CylinderGeometry(0.2, 0.25, 0.75, 20).rotateX(PI / 2), steel, side * 0.48, 0.02, 0.1);
    part(jets, T::TorusGeometry(0.21, 0.016, 8, 28), strip, side * 0.48, 0.02, 0.48);
    part(jets, T::BoxGeometry(0.06, 0.42, 0.5), carbon, side * 0.82, 0.05, 0.05);
  }
  part(jets, T::BoxGeometry(1.8, 0.07, 0.5), carbon, 0, 0.26, 0.05);

  // ---- Spray, foam and wakes ----------------------------------------------------
  spray = discs(DROPS, glsl::sprayColor);
  bubbles = discs(FOAM, glsl::bubbleColor);
  std::vector<unsigned> idx;
  for (unsigned i = 0; i < TRAIL - 1; i++)
    for (unsigned k : {0u, 1u, 2u, 2u, 1u, 3u}) idx.push_back(i * 2 + k);
  const auto foam =
      T::ShaderMaterial("attribute vec3 tone;varying vec3 k;varying vec2 w;void main(){k=tone;w=position.xz;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}",
                        glsl::wakeFragment, {{"light", spray.light}}, {.side = T::DoubleSide, .transparent = true, .depthWrite = false});
  for (Wake& trail : wakes) {
    // Where it is and what it looks like both change all the time.
    auto g = T::BufferGeometry(std::vector<double>(TRAIL * 6), idx);
    g->extra = {{"tone", 3, std::vector<float>(TRAIL * 6), false, 0}};
    trail.mesh = T::Mesh(g, foam);
    trail.mesh->frustumCulled = trail.mesh->visible = false;
    trail.mesh->renderOrder = 4;
    trail.mesh->noReflection = true;
    scene.add(trail.mesh);
  }

  // ---- Under the surface ----------------------------------------------------------
  // Sunlight comes down in slanted shafts that drift and flicker.
  constexpr int rays = 16;
  auto beam = T::PlaneGeometry(1, 1).translate(0, -0.5, 0);
  std::vector<float> where;
  for (int i = 0; i < rays; i++) {
    const double a = i * 2.4, r = 1.5 + 8 * std::sqrt((i + 0.5) / rays);
    util::append(where, std::array{float(std::cos(a) * r), float(std::sin(a) * r), float(0.5 + 1.3 * std::fmod(i * 0.618, 1)), float(i * 1.7)});
  }
  beam->extra = {{"at", 4, where, true, 0}};
  shafts = T::InstancedMesh(beam,
                            T::ShaderMaterial(T::fillIn(glsl::shaftVertex, {{"WATER.toFixed(2)", T::fixed(WATER)}}), glsl::shaftFragment,
                                              {{"clock", depthClock}, {"centre", centre}, {"lean", lean}, {"light", depthLight}},
                                              {.side = T::DoubleSide, .transparent = true, .depthWrite = false, .blending = T::AdditiveBlending}),
                            rays);
  shafts->frustumCulled = shafts->visible = false;
  shafts->renderOrder = 7;
  shafts->noReflection = true;
  scene.add(shafts);
  // Silt hanging in the water.
  silt = discs(SILT, glsl::siltColor);
  for (size_t i = 0; i < SILT; i++)
    silt.put(i, (util::random() - 0.5) * 22, WATER - 0.4 - util::random() * 6, (util::random() - 0.5) * 22, 0.02 + 0.045 * util::random(), 0.12 + 0.35 * util::random(), 0);
}
Fleet::Patrol Fleet::patrolBoat() {
  static T::Mat white, navy, pane, skin, vest, uniform, livery;
  static T::Tex glow;
  if (!white) {
    white = T::MeshStandardMaterial({.color = 0xeef1f3, .roughness = 0.4, .side = T::DoubleSide});
    navy = T::MeshStandardMaterial({.color = 0x14305f, .roughness = 0.5, .side = T::DoubleSide});
    pane = T::MeshStandardMaterial({.color = 0x0c141b, .metalness = 0.6, .roughness = 0.08});
    skin = T::MeshStandardMaterial({.color = 0xc08e6d, .roughness = 0.8});
    vest = T::MeshStandardMaterial({.color = 0xd8f03a, .roughness = 0.8});
    uniform = T::MeshStandardMaterial({.color = 0x141a24, .roughness = 0.9});
    Canvas pen(512, 96);
    pen.fillStyle = "#14305f";
    pen.fillRect(0, 0, 512, 96);
    for (int i = 0; i < 22; i++) {
      pen.fillStyle = i % 2 ? "#d8f03a" : "#1f56b8";
      pen.fillRect(i * 24, 70, 24, 26);
    }
    pen.fillStyle = "#fff";
    pen.font = "900 60px Arial";
    pen.textAlign = "center";
    pen.fillText("POLICE", 256, 57);
    livery = T::MeshStandardMaterial({.map = T::CanvasTexture(pen), .roughness = 0.5});
    Canvas soft(64, 64);
    auto fade = soft.createRadialGradient(32, 32, 0, 32, 32, 32);
    fade.addColorStop(0, "#fff");
    fade.addColorStop(0.25, "#ffffff70");
    fade.addColorStop(1, "#ffffff00");
    soft.fillStyle = fade;
    soft.fillRect(0, 0, 64, 64);
    glow = T::CanvasTexture(soft);
  }
  Patrol boat;
  auto g = boat.root = T::Group();
  g->visible = false;
  part(g, shell({{-3.5, 0.05, -0.35, 0.95}, {-3.1, 0.42, -0.02, 0.92}, {-2.3, 0.92, 0.3, 0.84}, {-1.2, 1.2, 0.46, 0.74}, {0.5, 1.3, 0.46, 0.68}, {2.9, 1.25, 0.38, 0.66}}), navy);
  part(g, T::BoxGeometry(2.3, 0.08, 4.1), white, 0, 0.56, 0.85);
  part(g, T::ShapeGeometry({{0, 3.3}, {0.46, 2.95}, {0.92, 2.2}, {1.16, 1.15}, {-1.16, 1.15}, {-0.92, 2.2}, {-0.46, 2.95}}).rotateX(-PI / 2), white, 0, 0.8, 0);
  // Rubbing strake, cabin, windows and the arch with the blue lights.
  for (double s : {-1., 1.}) {
    part(g, T::CapsuleGeometry(0.11, 4.2, 6, 12).rotateX(PI / 2), tube, s * 1.28, 0.68, 0.75);
    part(g, T::PlaneGeometry(2.2, 0.42), livery, s * 1.302, 0.4, 0.9, 0, s * PI / 2);
    part(g, T::BoxGeometry(0.06, 0.85, 1.2), pane, s * 0.79, 1.4, -0.15);
    part(g, T::BoxGeometry(0.07, 1.25, 0.1), white, s * 0.95, 1.75, 1.25);
  }
  part(g, T::BoxGeometry(1.6, 0.55, 1.7), white, 0, 0.85, -0.1);
  part(g, T::BoxGeometry(1.52, 0.8, 0.06), pane, 0, 1.42, -0.86, 0.42);
  part(g, T::BoxGeometry(1.75, 0.09, 1.75), white, 0, 1.86, -0.02);
  part(g, T::BoxGeometry(2, 0.12, 0.2), white, 0, 2.35, 1.25);
  for (int i = 0; i < 2; i++) {
    const double s = i ? 1 : -1;
    boat.blue[i] = T::MeshBasicMaterial({.color = 0x0a1a66});
    part(g, T::BoxGeometry(0.62, 0.17, 0.24), boat.blue[i], s * 0.5, 2.5, 1.25)->castShadow = false;
    part(g, T::SphereGeometry(0.06, 8, 6), i ? starboard : port, s * 0.95, 1.0, -2.1);
    part(g, T::BoxGeometry(0.42, 0.62, 0.5), uniform, s * 0.45, 0.95, 3.05);
    part(g, T::BoxGeometry(0.16, 0.9, 0.26), uniform, s * 0.45, 0.2, 3.1);
    // Two officers, one at the wheel and one with a rifle.
    auto o = T::Group();
    o->position.set(i ? 0.45 : -0.32, 0.6, i ? 1.75 : 0.5);
    g->add(o);
    for (double leg : {-1., 1.}) {
      part(o, T::CapsuleGeometry(0.085, 0.58, 4, 8), uniform, leg * 0.11, 0.38, 0);
      part(o, T::CapsuleGeometry(0.058, 0.46, 4, 8), uniform, leg * 0.25, 1.06, -0.2, i ? -1.45 : -1.1);
    }
    part(o, T::CapsuleGeometry(0.21, 0.38, 6, 12), vest, 0, 1.02, 0)->scale.z = 0.72;
    part(o, T::SphereGeometry(0.135, 14, 12), skin, 0, 1.5, 0);
    part(o, T::CylinderGeometry(0.15, 0.145, 0.1, 16), uniform, 0, 1.6, 0);
    part(o, T::BoxGeometry(0.2, 0.02, 0.12), uniform, 0, 1.56, -0.16);
    if (!i) continue;
    part(o, T::BoxGeometry(0.05, 0.09, 0.62), carbon, 0.1, 1.3, -0.42);
    part(o, T::CylinderGeometry(0.016, 0.016, 0.42, 8).rotateX(PI / 2), carbon, 0.1, 1.32, -0.9);
    part(o, T::BoxGeometry(0.035, 0.17, 0.06), carbon, 0.1, 1.2, -0.48);
  }
  boat.halo = T::Sprite(T::SpriteMaterial({.color = 0x2f5cff, .map = glow, .transparent = true, .depthWrite = false, .blending = T::AdditiveBlending}));
  boat.halo->position.set(0, 2.5, 1.25);
  boat.halo->scale.set(5.5, 3.6, 1);
  g->add(boat.halo);
  scene.add(g);
  return boat;
}

// ---- Drops --------------------------------------------------------------------
static double any() { return util::random() - 0.5; }
void Fleet::Discs::add(const Drop& d) {
  auto& at = list[next++ % list.size()];
  live += !at;
  at = d;
}
void Fleet::Discs::put(size_t i, double x, double y, double z, double size, double alpha, double seed) {
  float *p = &at()[i * 4], *l = &look()[i * 2];
  p[0] = float(x), p[1] = float(y), p[2] = float(z), p[3] = float(size);
  l[0] = float(alpha), l[1] = float(seed);
}
void Fleet::Discs::send() {
  for (auto& a : mesh->geometry->extra) a.dirty = true;
}
void Fleet::Discs::settle(double dt, const std::function<bool(const Drop&)>& gone) {
  mesh->visible = live > 0;
  if (!live) return;
  for (size_t i = 0; i < list.size(); i++) {
    if (!list[i]) continue;
    Drop& p = *list[i];
    p.t += dt;
    p.vy -= p.fall * dt;
    p.x += p.vx * dt, p.y += p.vy * dt, p.z += p.vz * dt;
    p.size += p.grow * dt * 0.6;
    const double u = p.t / p.life;
    if (u >= 1 || gone(p)) {
      list[i].reset();
      live--;
      put(i, 0, -50, 0, 0, 0, 0);
    } else
      put(i, p.x, p.y, p.z, p.size, p.a * std::min(1., p.t * 12) * std::pow(1 - u, 0.8), p.seed);
  }
  send();
}
void Fleet::splash(const P& at, double power) {
  // A crown that stands up round the car, and a column in the middle.
  for (int i = 0; i < 420 * power; i++) {
    const double a = util::random() * 6.283;
    const bool column = i % 4 == 0;
    const double out = (column ? 0.8 : 3 + util::random() * 4.5) * power;
    spray.add({at.x + std::cos(a) * (column ? 0.6 : 1.7), WATER + 0.1, at.z + std::sin(a) * (column ? 0.6 : 2.3), std::cos(a) * out,
               (column ? 7.5 + util::random() * 5 : 4 + util::random() * 5) * power, std::sin(a) * out, 0.12 + util::random() * (column ? 0.75 : 0.5), 0.6,
               1 + util::random() * 0.8, 12, 0.6 + 0.4 * util::random(), util::random()});
  }
  // Mist hangs about a little longer.
  for (int i = 0; i < 16 * power; i++)
    spray.add({at.x + any() * 5, WATER + 0.3 + util::random(), at.z + any() * 6, any() * 2, 0.8, any() * 2, 1.2 + util::random() * 1.2, 0.9, 0.9 + 0.5 * util::random(), 3, 0.14,
               util::random()});
}
void Fleet::Wake::update(const Marine::Boat* boat, double dt, double clock, double rough) {
  for (auto& p : line) p.t += dt;
  while (!line.empty() && line.back().t > 5.5) line.pop_back();
  if (boat) {
    const double x = boat->x + std::sin(boat->yaw) * 2.1, z = boat->z + std::cos(boat->yaw) * 2.1;
    if (!line.empty() && std::hypot(line[0].x - x, line[0].z - z) > 25) line.clear();
    if (line.empty() || std::hypot(line[0].x - x, line[0].z - z) > 0.9) line.insert(line.begin(), {x, z, boat->yaw, std::min(1., std::abs(boat->speed) / 14)});
    if (line.size() > TRAIL) line.resize(TRAIL);
  }
  mesh->visible = line.size() > 1;
  if (!mesh->visible) return;
  auto& tone = mesh->geometry->extra[0].data;
  for (size_t i = 0; i < TRAIL; i++) {
    const Point& p = line[std::min(i, line.size() - 1)];
    const double age = p.t / 5.5, half = 0.9 + 4.6 * std::pow(age, 0.8) * (0.4 + 0.6 * p.v);
    for (size_t s = 0; s < 2; s++) {
      const double side = s ? 1 : -1, x = p.x + side * half * std::cos(p.yaw), z = p.z - side * half * std::sin(p.yaw);
      mesh->geometry.setAt(int(i * 2 + s), x, surface(x, z, clock, rough).y + 0.045, z);
      float* t = &tone[(i * 2 + s) * 3];
      t[0] = float(side), t[1] = float(age), t[2] = float(p.v * std::pow(1 - age, 1.2));
    }
  }
  mesh->geometry->dirty = true;
}

void Fleet::hull(const PlayerCar& car, double k) {
  under->visible = k > 0.01;
  enamel->color = T::Color(car.paint);
  // The wheels lie down flat into their arches to make room.
  const double lie = std::min(1., k * 2.2);
  for (auto& w : car.rig->wheels) {
    const double home = dry.try_emplace(w.get(), w->position.y).first->second;
    w->rotation.yawFirst = true;
    w->rotation.z = -(w->position.x < 0 ? -1 : 1) * lie * 1.35;
    w->position.y = home + lie * 0.13;
  }
  if (!under->visible) return;
  under->position = car.car->position;
  under->rotation = car.car->rotation;
  const auto step = [k](double from, double to) {
    const double t = util::clamp((k - from) / (to - from), 0, 1);
    return t * t * (3 - 2 * t);
  };
  keel->position.y = 0.34 - 0.16 * step(0, 0.45);
  keel->scale.set(0.8 + 0.2 * step(0.05, 0.5), 0.12 + 0.88 * step(0, 0.45), 1);
  const double b = step(0.35, 0.85), w = step(0.3, 0.8), j = step(0.55, 1);
  bow->position.set(0, 0.2, -0.9 - 1.25 * b);
  bow->scale.setScalar(0.55 + 0.45 * b);
  for (auto& [arm, side] : wings) {
    arm->rotation.z = side * (1 - w) * -2.1;
    arm->scale.setScalar(0.35 + 0.65 * w);
    arm->visible = w > 0.02;
  }
  jets->position.set(0, 0.14, 1.75 + 0.95 * j);
  jets->scale.setScalar(0.4 + 0.6 * j);
}
void Fleet::update(double dt, double clock, const Scenery& now) {
  shafts->visible = silt.mesh->visible = now.under;
  if (now.under) {
    centre->value.set(at.x, 0, at.z);
    depthClock->value = clock;
    depthLight->value = silt.light->value = 0.08 + now.light;
    const T::Vector3& sun = water.direction->value;
    const double k = std::min(0.55, 0.5 / std::max(0.3, sun.y));
    lean->value.set(-sun.x * k, -sun.z * k);
    silt.mesh->position.set(at.x, 0, at.z);
  }
  spray.light->value = 0.1 + 0.95 * now.light;
  bubbles.light->value = 0.35 + 0.8 * now.light;
  std::vector<const Marine::Boat*> boats;
  if (now.me) boats.push_back(now.me);
  for (auto& b : now.police) boats.push_back(&b);
  // The foam ring in the water's own shader.
  for (size_t i = 0; i < 6; i++)
    if (i < boats.size())
      water.boats[i]->value.set(boats[i]->x, boats[i]->z, boats[i]->yaw, 1 + std::min(1., std::abs(boats[i]->speed) / 16));
    else
      water.boats[i]->value.w = 0;
  wakes[0].update(now.me, dt, clock, now.rough);
  for (size_t i = 0; i < 3; i++) wakes[i + 1].update(i < now.police.size() ? &now.police[i] : nullptr, dt, clock, now.rough);
  // Spray off the bow and the jets, the faster the more.
  throwing += dt;
  if (throwing > 0.03) {
    throwing = 0;
    for (auto* b : boats) {
      const double v = std::min(1., (std::abs(b->speed) - 3) / 17), s = std::sin(b->yaw), c = std::cos(b->yaw);
      if (v <= 0) continue;
      for (double side : {-1., 1.})
        for (int n = 0; n < 5; n++) {
          const double back = -0.9 + util::random() * 1.5, out = 1.25;
          spray.add({b->x + side * out * c + back * s, WATER + 0.08, b->z - side * out * s + back * c, side * c * (2 + 3.4 * v) - s * b->speed * 0.55 + any(),
                     0.9 + 2.5 * v * util::random(), -side * s * (2 + 3.4 * v) - c * b->speed * 0.55 + any(), 0.06 + 0.24 * v * util::random(), 0.8, 0.3 + 0.35 * util::random(), 8,
                     0.28 + 0.34 * v, util::random()});
        }
      if (util::random() < 0.7)
        spray.add({b->x + s * 3 + any(), WATER + 0.15, b->z + c * 3 + any(), s * 4 + any(), 1 + 2.4 * v * util::random(), c * 4 + any(), 0.12 + 0.24 * v, 0.9, 0.5, 6, 0.4 * v,
                   util::random()});
    }
  }
  spray.settle(dt, [](auto& p) { return p.y < WATER - 0.25 && p.vy < 0; });
  breath += dt;
  if ((now.sinking || now.unfolding) && !now.me && breath > 0.02) {
    breath = 0;
    for (int n = 0; n < (now.unfolding ? 2 : 3); n++)
      bubbles.add({at.x + any() * 1.9, at.y + 0.3 + util::random() * 0.9, at.z + any() * 4.2, any() * 0.5, 1.1 + util::random() * 1.3, any() * 0.5,
                   0.04 + 0.16 * std::pow(util::random(), 2), 0.05, 3, -0.4, 0.85, util::random()});
  }
  bubbles.settle(dt, [](auto& p) { return p.y > WATER - 0.15; });
  // Police boats ride the same swell.
  for (size_t i = 0; i < std::min<size_t>(now.police.size(), 4); i++) {
    if (squad.size() <= i) squad.push_back(patrolBoat());
    const auto& b = now.police[i];
    const Patrol& g = squad[i];
    const Surface w = surface(b.x, b.z, clock, now.rough);
    const double s = std::sin(b.yaw), c = std::cos(b.yaw), plane = std::min(1., b.speed / 22), n = double(i);
    g.root->visible = true;
    g.root->position.set(b.x, w.y - 0.02 + 0.16 * plane, b.z);
    g.root->rotation.yawFirst = true;
    g.root->rotation.set((-w.sx * s - w.sz * c) * (1 + b.speed * 0.05) + 0.075 * plane + 0.02 * std::sin(clock * 7 + n) * plane, b.yaw,
                         (w.sx * c - w.sz * s) * (1 + b.speed * 0.04) + b.spin * 0.2 * plane);
    g.halo->material()->opacity = b.active ? (std::sin(now.time * 13 + n) > 0 ? 0.85 : 0.3) * (1.15 - 0.75 * now.light) : 0;
    for (int j = 0; j < 2; j++) {
      const bool on = b.active && std::sin(now.time * 13 + j * PI + n) > -0.1 && std::sin(now.time * 52) > -0.6;
      g.blue[j]->color = on ? T::Color(0.5, 1.3, 9) : T::Color(0.02, 0.05, 0.3);
    }
  }
  for (size_t i = now.police.size(); i < squad.size(); i++) squad[i].root->visible = false;
}
Fleet::Shot Fleet::shot(const Voyage& sea, const P& vehicle) {
  const P n = sea.plan.normal, side{-n.z, n.x}, hit = sea.plan.hit;
  const T::Vector3 me{vehicle.x, sea.y + 0.7, vehicle.z};
  const double t = sea.t;
  if (sea.mode == Voyage::glide || sea.mode == Voyage::fall) {
    // Out over the river, looking back: the railing bursts towards you.
    const double e = sea.mode == Voyage::fall ? std::min(1., t) : 0, out = 13.5 + e * 2, along = 6.5 - e * 2.5;
    return {{hit.x + n.x * out + side.x * along, 0.9 - e * 1.5, hit.z + n.z * out + side.z * along}, me, 44 - e * 4};
  }
  if (sea.mode == Voyage::sink) {
    if (t < 0.7) return {{me.x + side.x * 8.5 + n.x * 5.5, WATER + 1.5, me.z + side.z * 8.5 + n.z * 5.5}, {me.x, WATER + 0.9, me.z}, 50};
    // Under the surface, drifting down with it.
    const double r = 8.4 - t * 0.5, b = std::atan2(n.x, n.z) + 0.75 + t * 0.1;
    return {{me.x + std::sin(b) * r, std::max(BED + 1, std::min(WATER - 0.9, me.y + 0.4 - t * 0.25)), me.z + std::cos(b) * r}, me, 50};
  }
  if (sea.mode == Voyage::turning) {
    // Around the front while the hull comes out.
    const double u = t / 2.7, b = vehicle.yaw + PI - 1.25 + u * 1.05, r = 6.3 - 0.7 * std::sin(u * PI);
    return {{me.x + std::sin(b) * r, me.y - 0.5 + u * 0.7, me.z + std::cos(b) * r}, {me.x, me.y - 0.2, me.z}, 48};
  }
  const double b = vehicle.yaw + PI - 0.62;
  return {{me.x + std::sin(b) * 8.2, WATER + 0.75, me.z + std::cos(b) * 8.2}, {me.x, std::max(WATER + 0.5, me.y), me.z}, 50};
}
