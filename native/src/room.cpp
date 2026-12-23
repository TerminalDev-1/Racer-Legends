// Port of the parts of interior.js and courtroom.js that every room uses.
#include "room.hpp"
#include "environment.hpp"
#include <utility>

Room::Room(int background, double sky, double ground, double ambient) {
  scene.foggy = true;
  scene.fogColor = T::Color(background);
  scene.sky = T::Color(int(sky)), scene.ground = T::Color(int(ground)), scene.ambient = ambient;
  avatar = std::make_shared<Pedestrian>(scene.root);
}
std::shared_ptr<T::Lamp> Room::lamp(int color, double power, double x, double y, double z, double reach, double decay) {
  auto l = std::make_shared<T::Lamp>();
  l->color = T::Color(color);
  l->intensity = power, l->distance = reach, l->decay = decay;
  l->position.set(x, y, z);
  scene.lamps.push_back(l);
  return l;
}
void Room::sun(int color, double power, const T::Vector3& from, double w, double h, double f, const T::Vector3& to) {
  scene.sunColor = T::Color(color);
  scene.sunIntensity = power;
  scene.sunDirection = (from - to).normalize();
  wide = w, high = h, far = f;
  scene.shadows = w > 0;
  view = T::Matrix4().lookAt(from, to, {0, 1, 0}).setPosition(from).invert();
}
// Puts shapes together that share a material. `shared_ptr` counts who else may
// still move one of them.
static void gather(T::Node& node) {
  struct Heap {
    T::Mat m;
    bool cast, receive;
    std::vector<T::Geometry> shapes;
  };
  std::vector<Heap> heaps;
  std::vector<T::Object3D> kept;
  for (auto& o : node.children) {
    if (o->name != "person") gather(*o);
    const bool loose = o.use_count() == 1 && o->name != "person" && o->children.empty() && o->geometry && o->materials.size() == 1 && !o->instanced && !o->copies && !o->skeleton &&
                       o->visible && !o->renderOrder && o->only.empty() && !o->materials[0]->transparent && o->materials[0]->kind != T::Material::sprite;
    if (!loose) {
      kept.push_back(std::move(o));
      continue;
    }
    auto* heap = util::find(heaps, [&](Heap& h) { return h.m == o->materials[0] && h.cast == o->castShadow && h.receive == o->receiveShadow; });
    if (!heap) heaps.push_back({o->materials[0], o->castShadow, o->receiveShadow, {}}), heap = &heaps.back();
    T::Geometry g = o->geometry.clone().apply(o->local());
    // A mirrored shape shows its corners the other way round.
    if (o->scale.x * o->scale.y * o->scale.z < 0) {
      if (g->index.empty())
        for (int i = 0; i < g.count(); i++) g->index.push_back(unsigned(i));
      for (size_t i = 0; i + 2 < g->index.size(); i += 3) std::swap(g->index[i], g->index[i + 2]);
    }
    heap->shapes.push_back(g);
  }
  node.children = std::move(kept);
  for (auto& h : heaps) {
    auto o = T::Mesh(T::mergeGeometries(h.shapes), h.m);
    o->castShadow = h.cast, o->receiveShadow = h.receive;
    node.add(o);
  }
}
void Room::settle() {
  if (!std::exchange(settled, true)) gather(*scene.root);
}
void Room::light() {
  scene.environment = roomLight();
  scene.environmentIntensity = reflections;
  // Where a single lamp makes the shadows, there is no sun.
  for (auto& l : scene.lamps) {
    if (!l->shadows) continue;
    if (!(scene.shadows = l->intensity > 0)) return;
    auto& c = T::renderer.cascades[0];
    c.projection.makePerspective(2 * l->angle * 180 / PI, 1, 0.2, l->distance);
    // Straight down there is no telling which way is up.
    c.view = T::Matrix4()
                 .lookAt(l->position, l->position + l->direction, std::abs(l->direction.y) > 0.99 ? T::Vector3(0, 0, -1) : T::Vector3(0, 1, 0))
                 .setPosition(l->position)
                 .invert();
    c.normalBias = 0.03, c.bias = -0.002, c.radius = 2;
    c.needsUpdate = true;
    for (int i = 1; i < 3; i++) T::renderer.cascades[i].needsUpdate = false;
    return;
  }
  if (!scene.shadows) return;
  // One sharp layer with room to spare at its edges, where it would fade into
  // the next.
  auto& c = T::renderer.cascades[0];
  c.projection.makeOrthographic(-wide * 1.28, wide * 1.28, high * 1.28, -high * 1.28, 1, far);
  c.view = view;
  c.normalBias = 0.02, c.bias = -0.0006, c.radius = 2;
  c.needsUpdate = true;
  for (int i = 1; i < 3; i++) T::renderer.cascades[i].needsUpdate = false;
}
void roomCamera(T::Camera& cam, const Walker& w, bool third, double pitch, double look, const Walls& in, const Tall& tall) {
  const double a = w.yaw + look, sin = std::sin(a), cos = std::cos(a);
  cam.position.set(w.x, 1.66 + w.bob, w.z);
  if (third) {
    // How far back the camera can go before it meets a wall.
    const auto room = [](double slope, double edge) { return std::abs(slope) < 0.001 ? INF : edge / slope; };
    double d = std::max(0.5, util::least(3.45, room(sin, (sin > 0 ? in.right : in.left) - w.x), room(cos, (cos > 0 ? in.front : in.back) - w.z)));
    for (double s = 0.5; s < d; s += 0.06)
      if (util::some(tall, [&](auto& t) { return std::abs(w.x + s * sin - t[0]) < t[2] + 0.18 && std::abs(w.z + s * cos - t[1]) < t[3] + 0.18; })) d = std::max(0.5, s - 0.06);
    cam.position.set(w.x + d * sin, 2.13, w.z + d * cos);
  }
  T::Euler turn;
  turn.yawFirst = true;
  turn.set(pitch - (third ? 0.24 : 0.04), a, 0);
  cam.quaternion.setFromEuler(turn);
  cam.fov = third ? 62 : 74;
}
std::function<void(bool, double)> strobes(Room& room, const std::vector<T::Vector3>& spots) {
  const auto glass = T::MeshBasicMaterial({.color = 0x3a0a08});
  std::vector<std::shared_ptr<T::Lamp>> lamps;
  for (auto& [x, y, z] : spots) {
    auto dome = T::Mesh(T::SphereGeometry(0.11, 16, 12), glass);
    dome->position.set(x, y, z);
    room.scene.add(dome);
    lamps.push_back(room.lamp(0xff2a1a, 0, x * 0.9, y - 0.25, z * 0.9, 13, 1.5));
  }
  return [=](bool on, double time) {
    const bool lit = on && std::sin(time * 11) > 0;
    glass->color.setRGB(lit ? 5 : 0.2, lit ? 0.35 : 0.04, lit ? 0.2 : 0.03);
    for (size_t i = 0; i < lamps.size(); i++) lamps[i]->intensity = on && lit != (i % 2 == 1) ? 34 : 0;
  };
}
Duffel::Duffel(T::Scene& scene) : bag(T::Group()) {
  const auto cloth = T::MeshStandardMaterial({.color = 0x20242b, .roughness = 0.95}), strap = T::MeshStandardMaterial({.color = 0x8c7a55, .roughness = 0.9}),
             cash = T::MeshStandardMaterial({.color = 0x7fa878, .roughness = 0.9}), band = T::MeshStandardMaterial({.color = 0xe8e2cf, .roughness = 0.9});
  const auto add = [&](const T::Geometry& geo, const T::Mat& m, double x, double y, double z) {
    auto o = T::Mesh(geo, m);
    o->position.set(x, y, z);
    o->castShadow = true;
    bag->add(o);
    return o;
  };
  const auto body = add(T::CapsuleGeometry(0.15, 0.36, 8, 20), cloth, 0, 0.14, 0);
  body->rotation.z = PI / 2;
  body->scale.set(1, 1, 0.92);
  for (const double x : Each{-0.1, 0.1}) add(T::TorusGeometry(0.13, 0.012, 8, 24, PI), strap, x, 0.24, 0.03)->rotation.y = PI / 2;
  for (int i = 0; i < 9; i++) {
    auto stack = add(T::BoxGeometry(0.15, 0.035, 0.075), cash, 0, 0, 0);
    stack->add(T::Mesh(T::BoxGeometry(0.03, 0.037, 0.077), band));
    stack->rotation.y = std::fmod(i * 0.7, 0.6);
    notes.push_back(stack);
  }
  bag->visible = false;
  scene.add(bag);
}
void Duffel::show(bool on, double fill, const T::Vector3& from) const {
  bag->visible = on;
  if (!on) return;
  for (int i = 0; i < 9; i++) {
    const double t = util::clamp(fill * 10 - i, 0, 1);
    auto& stack = *notes[size_t(i)];
    stack.visible = t > 0;
    stack.position = from + (T::Vector3{(i % 3 - 1) * 0.13, 0.27 + i / 3 * 0.03, 0.015 * (i % 2)} - from) * t;
    stack.position.y += std::sin(t * PI) * 0.28;
  }
}
T::Tex outdoors() {
  static T::Tex once;
  if (once) return once;
  Canvas c(512, 320);
  Paint sky = Canvas::createLinearGradient(0, 0, 0, 200);
  sky.addColorStop(0, "#8fc3e8");
  sky.addColorStop(1, "#e2eef2");
  c.fillStyle = sky;
  c.fillRect(0, 0, 512, 320);
  const auto block = [&](const char* color, double x, double y, double w, double h) { c.fillStyle = color, c.fillRect(x, y, w, h); };
  struct Building {
    double x, w, top;
    const char* color;
  };
  for (auto& [x, w, top, color] : {Building{-10, 120, 50, "#9aa7ad"}, {118, 96, 92, "#b98f77"}, {226, 130, 28, "#8798a5"}, {368, 160, 74, "#c0b49f"}}) {
    block(color, x, top, w, 180);
    for (double y = top + 12; y < 178; y += 17)
      for (double i = x + 8; i < x + w - 10; i += 16) block("#4c6172", i, y, 9, 10);
  }
  block("#d3cdbf", 0, 208, 512, 26);
  block("#5f666c", 0, 230, 512, 60);
  for (double x = 10; x < 512; x += 80) block("#e9e6da", x, 257, 42, 4);
  block("#cfc9bb", 0, 286, 512, 34);
  for (const double x : Each{70, 318, 452}) {
    block("#7d6248", x, 120, 7, 98);
    c.fillStyle = "#4d8a4a";
    for (int i = 0; i < 7; i++) {
      c.beginPath();
      c.ellipse(x + 3 + std::cos(i * 0.9) * 22, 116 + std::sin(i * 0.9) * 12, 24, 8, i * 0.9, 0, 7);
      c.fill();
    }
  }
  // Out of focus: the average of the pixels around, three times over.
  for (int turn = 0; turn < 6; turn++) {
    const bool down = turn % 2;
    const int n = down ? 320 : 512, lines = down ? 512 : 320, step = down ? 512 * 4 : 4, next = down ? 4 : 512 * 4;
    std::vector<int> line(size_t(n) * 3);
    for (int l = 0; l < lines; l++) {
      uint8_t* p = c.pixels.data() + size_t(l) * size_t(next);
      for (int i = 0; i < n; i++)
        for (int k = 0; k < 3; k++) {
          int sum = 0;
          for (int d = -2; d <= 2; d++) sum += p[size_t(std::clamp(i + d, 0, n - 1)) * size_t(step) + size_t(k)];
          line[size_t(i * 3 + k)] = sum / 5;
        }
      for (int i = 0; i < n; i++)
        for (int k = 0; k < 3; k++) p[size_t(i) * size_t(step) + size_t(k)] = uint8_t(line[size_t(i * 3 + k)]);
    }
  }
  return once = T::CanvasTexture(c);
}
T::Tex oak(int base, int planks) {
  constexpr double SIZE = 512;
  const auto any = [](double n) {
    const double v = std::sin(n * 91.7) * 43758.5;
    return v - std::floor(v);
  };
  Canvas g(512, 512);
  const auto shade = [](const char* rgb, double a) { return "rgba(" + std::string(rgb) + "," + T::fixed(a, 3) + ")"; };
  g.fillStyle = base;
  g.fillRect(0, 0, SIZE, SIZE);
  for (int p = 0; p < planks; p++) {
    const double x0 = p * SIZE / planks, w = SIZE / planks;
    g.fillStyle = shade(any(p) > 0.5 ? "255,220,170" : "20,8,0", 0.03 + 0.05 * any(p + 7));
    g.fillRect(x0, 0, w, SIZE);
    for (int i = 0; i < 70. / planks + 14; i++) {
      const double x = x0 + any(p * 31 + i) * w, bend = (any(p * 17 + i) - 0.5) * 16;
      g.strokeStyle = shade(any(i + p) > 0.35 ? "30,12,2" : "255,214,160", 0.05 + 0.11 * any(i * 3 + p));
      g.lineWidth = 0.6 + 1.8 * any(i * 7 + p);
      g.beginPath();
      g.moveTo(x, 0);
      g.bezierCurveTo(x + bend, SIZE * 0.3, x - bend, SIZE * 0.7, x, SIZE);
      g.stroke();
    }
    if (planks > 1) g.fillStyle = "rgba(10,4,0,.5)", g.fillRect(x0, 0, 1.5, SIZE);
  }
  auto t = T::CanvasTexture(g, true, 8);
  t->repeatX = t->repeatY = true;
  return t;
}
void turnTo(double& yaw, double to, double share) { yaw += util::wrap(to - yaw) * share; }
