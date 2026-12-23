#include "lobby.hpp"
#include "districts.hpp"

// `eye` is where the camera stands, from the middle of a block, and `yaw` where
// it looks. The car stands in whatever room the menu leaves.
struct Spot {
  double share, ahead, turn;
};
struct Set {
  const char* block;
  double u, v, yaw, hour;
  const char* sky;
  double turn;
  bool lights;
  int glow;
  double power;
  std::vector<Spot> chasers;
};
static const Set sets[] = {
    {"fair", -64, -36, -2.2, 17.1, "Sunny", 0.75, false, 0xffffff, 0, {}},
    {"docks", 14, 24, 0.35, 22.6, "Rain", -0.7, false, 0xffd9a0, 75, {}},
    {"police", -40, 38, -0.5, 15.4, "Sunny", 0.7, true, 0xffffff, 0, {}},
    {"bus", 40, 4, 1.45, 13, "Cloudy", -0.7, false, 0xffffff, 0, {}},
    {"stadium", 58, 30, 0.12, 20.4, "Storm", -0.35, false, 0xdfe8ff, 60, {{0.3, 17, 0.12}, {0.93, 21, -0.1}}},
};
constexpr double LENS = 34;

Lobby::Parked Lobby::park(const std::string& id) {
  Parked p{forge(id), T::Group()};
  p.root->add(p.rig.root);
  p.root->visible = false;
  scene.add(p.root);
  return p;
}
void Lobby::clear() {
  for (auto& [id, c] : cars) c.root->visible = false;
  for (auto& c : cruisers) c.root->visible = false;
}
void Lobby::show(int life) {
  clear();
  on = life;
  const Set& set = sets[life];
  const Mode m = Mode(life);
  const Ledger own = Ledger::of(m);
  const std::string id = modelOf(m == Mode::police ? patrolcar.id : own.drives.empty() ? m == Mode::chase ? "legend" : "vantor" : own.drives).id;
  if (!cars.count(id)) cars.emplace(id, park(id));
  car = &cars.at(id);
  car->rig.paint->color = T::Color(own.color(id));
  car->root->visible = true;
  for (size_t i = 0; i < set.chasers.size(); i++) {
    if (cruisers.size() <= i) cruisers.push_back(park(patrolcar.id));
    cruisers[i].root->visible = true;
  }
  if (!before) before = sky.climate;
  Climate& c = sky.climate;
  c.set(set.sky);
  c.hour = set.hour;
  c.flash = c.weatherTime = c.fog = 0;
  c.rain = life == 1 || life == 4 ? 1 : 0;
  c.storm = life == 4 ? 1 : 0;
  c.cover = life == 1 || life == 4 ? 0.95 : life == 3 ? 0.68 : 0.21;
}
void Lobby::hide() {
  if (on < 0) return;
  clear();
  on = -1;
  lamp->color = T::Color(0xffefca);
  lamp->intensity = 0;
  blue->value.set(0, 0, 0, 0);
  const double seconds = sky.climate.seconds;
  if (before) sky.climate = *before, sky.climate.seconds = seconds;
  before.reset();
}
void Lobby::shot(T::Camera& cam, double dt, double taken) {
  if (on < 0) return;
  time += dt;
  const Set& set = sets[on];
  const Quarter b = blockOf(set.block);
  const P eye{b.x + set.u, b.z + set.v};
  // From metres right and ahead of the camera to a place in the city.
  auto place = [&](double right, double ahead) {
    return P{eye.x - ahead * std::sin(set.yaw) + right * std::cos(set.yaw), eye.z - ahead * std::cos(set.yaw) - right * std::sin(set.yaw)};
  };
  auto stand = [&](const T::Object3D& root, double turn, double right, double ahead) {
    const P p = place(right, ahead);
    root->position.set(p.x, 0, p.z);
    root->rotation.set(0, set.yaw + PI + turn, 0);
  };
  const double wide = std::tan(LENS / 2 * PI / 180) * cam.aspect; // half the view, a metre away
  // Far enough back for a whole car to fit next to the menu.
  const double far = util::clamp(6.1 / (2 * wide * (1 - taken)), 8.2, 15), near = far * 0.56, sway = std::sin(time * 0.22) * 0.16;
  auto at = [&](double share, double ahead) { return (2 * (taken + (1 - taken) * share) - 1) * wide * ahead; };
  stand(car->root, set.turn, at(0.52, far), far);
  if (car->rig.beacons) car->rig.beacons(set.lights, time);
  for (size_t i = 0; i < set.chasers.size(); i++) {
    const Spot& s = set.chasers[i];
    stand(cruisers[i].root, s.turn, at(s.share, s.ahead), s.ahead);
    cruisers[i].rig.beacons(true, time + double(i) * 0.37);
  }
  // Blue light on the wet road, and a street lamp over the camera's shoulder.
  const P wet = place(at(0.5, 15), 15), from = place(at(0.05, near), 0.4), to = place(at(0.45, near), near + 1);
  blue->value.set(wet.x, wet.z, time, set.chasers.empty() ? 0 : 0.8);
  lamp->color = T::Color(set.glow);
  lamp->intensity = set.power;
  lamp->position.set(from.x, 3.6, from.z);
  lamp->direction = T::Vector3{to.x - from.x, 0.9 - 3.6, to.z - from.z}.normalize();
  cam.position.set(eye.x + sway * std::cos(set.yaw), 1.42 + std::sin(time * 0.17) * 0.05, eye.z - sway * std::sin(set.yaw));
  T::Euler turn;
  turn.yawFirst = true;
  turn.set(-0.035, set.yaw + sway * 0.05, 0);
  cam.quaternion.setFromEuler(turn);
  cam.fov = LENS;
}
