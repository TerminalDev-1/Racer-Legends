#include "traffic.hpp"
#include "interceptor.hpp"
#include "mirrors.hpp"
#include "models.hpp"
#include "world.hpp"
#include "wreck.hpp"

P beside(P car, double right, double back) { return {car.x + right * std::cos(car.yaw) + back * std::sin(car.yaw), car.z - right * std::sin(car.yaw) + back * std::cos(car.yaw)}; }
Seen relative(P car, P p) {
  const double dx = p.x - car.x, dz = p.z - car.z, c = std::cos(car.yaw), s = std::sin(car.yaw);
  return {dx * c - dz * s, -dx * s - dz * c};
}
Light signal(double time, bool vertical) {
  const double phase = util::mod(time + (vertical ? 0 : 8), 16);
  return phase < 5.5 ? Light::green : phase < 6.7 ? Light::amber : Light::red;
}
std::vector<Car> fleet() {
  std::vector<Car> cars;
  for (auto& grid : grids)
    for (bool vertical : {true, false}) {
      double lo = vertical ? grid.north : grid.west;
      const double hi = vertical ? grid.south : grid.east;
      for (double axis = vertical ? grid.west : grid.north; axis <= (vertical ? grid.east : grid.south); axis += block) {
        // Streets with a bridge run on across the river, as one road.
        const bool bridge = !vertical && util::some(bridges, [&](auto& b) { return b.z == axis; }), beyond = hasWick() && grid.west == wick.west;
        if (bridge && beyond) continue;
        if (!vertical) lo = bridge && grid.west == 0 && hasWick() ? wick.west : grid.west;
        for (int dir : {-1, 1}) {
          const double lane = axis + (vertical ? -dir : dir) * laneSign * 5.2, stride = vertical ? 145 : 179;
          for (int i = 0; i < int(std::floor((hi - lo) / stride)); i++) {
            Car c;
            c.id = int(cars.size());
            c.vertical = vertical, c.dir = dir, c.lane = lane, c.lo = lo, c.hi = hi, c.speed = 8;
            c.s = lo + i * stride + util::mod(util::mod(axis * 13 + 19 * dir, 83) + 83, 83) + 20;
            c.police = c.id % 13 == 3 || (axis == 120 && vertical && dir == 1 && i == 16);
            c.yaw = vertical ? (dir == 1 ? PI : 0) : -dir * PI / 2;
            cars.push_back(c);
          }
        }
      }
    }
  for (auto& edge : links)
    for (int dir : edge.dir ? std::vector<int>{edge.dir} : std::vector<int>{-1, 1})
      for (double x = edge.start + 80; x < edge.end - 80; x += 185) {
        Car c;
        c.id = int(cars.size());
        c.edge = &edge, c.dir = dir, c.s = x, c.vertical = false;
        c.lane = dir * laneSign * (edge.dir ? 0 : edge.lanes[c.id % 2 ? 2 : 0]);
        c.speed = edge.dir ? 19 : 27;
        c.police = c.id % 19 == 0;
        cars.push_back(c);
      }
  return cars;
}

void knock(Car& c, const Motion& motion, const Dent& dent) {
  if (!c.motion && c.stalled <= 0) c.lawful = c.yaw;
  c.motion = motion;
  c.stalled = 20;
  c.stray.reset();
  if (!c.dent || dent.power > c.dent->power) c.dent = dent;
}
static void rejoin(Car& c, double dt) {
  constexpr double wayBack = 13; // metres it takes to steer back into the lane
  if (!c.stray) return;
  c.stray->left -= c.speed * dt / wayBack;
  if (c.stray->left <= 0) {
    c.stray.reset();
    c.yaw = c.lawful;
    return;
  }
  const double t = c.stray->left * c.stray->left * (3 - 2 * c.stray->left);
  if (!c.edge) c.yaw = c.lawful;
  c.x += c.stray->x * t;
  c.z += c.stray->z * t;
  c.yaw += c.stray->yaw * t;
}
void advanceTraffic(std::vector<Car>& cars, double dt, double time, const Body& player, const std::vector<P>& urgent, const std::vector<P>& people, bool parked,
                    const std::optional<P>& kerb, bool turning) {
  static std::map<double, std::vector<Car*>> lanes;
  // How long the player has been standing here.
  static P stood;
  static double still = 0;
  still = std::hypot(player.x - stood.x, player.z - stood.z) > 0.02 ? 0 : still + dt;
  stood = {player.x, player.z};
  for (auto& [key, list] : lanes) list.clear();
  for (auto& c : cars) lanes[c.vertical ? c.lane : c.lane + 5000].push_back(&c);
  for (auto& c : cars) {
    if (c.motion) {
      const P to = slide(c.at(), *c.motion, dt);
      if (road(to.x, to.z))
        c.move(to);
      else
        c.motion->still = true;
      c.s = c.edge || !c.vertical ? c.x : c.z;
      c.speed = 0;
      if (c.motion->still) c.motion.reset();
      continue;
    }
    if (c.stalled > 0) {
      c.speed = 0;
      if (c.empty) continue;
      c.stalled -= dt;
      if (c.stalled <= 0 && !std::isnan(c.lawful))
        c.stray = Car::Stray{1, c.edge || !c.vertical ? 0 : c.x - c.lane, c.edge ? c.z - c.edge->at(c.s) - c.lane : c.vertical ? 0 : c.z - c.lane, angle(c.yaw - c.lawful)};
      continue;
    }
    const bool vertical = c.vertical;
    const int dir = c.dir;
    const double lane = c.lane, s = c.s;
    const auto& ahead = lanes[vertical ? lane : lane + 5000];
    if (c.edge) {
      const Link& edge = *c.edge;
      c.x = s, c.z = edge.at(s) + lane;
      c.yaw = std::atan2(-dir, edge.at(s) - edge.at(s + dir));
      rejoin(c, dt);
      double gap = 100;
      auto behind = [&](double x, double z) {
        if ((x - s) * dir > 0 && std::abs(z - edge.at(x) - lane) < 2.3) gap = std::min(gap, (x - s) * dir - 6);
      };
      behind(player.x, player.z);
      for (const P& p : people) behind(p.x, p.z);
      for (const Car* other : ahead) {
        if (other->edge != &edge || other->dir != dir) continue;
        const double far = (other->s - s) * dir;
        if (far > 0) gap = std::min(gap, far - 6);
      }
      const double was = c.speed, cruise = edge.dir ? 19 : s > (edge.name.empty() ? 4080 : 2260) + SHIFT || s < 860 + SHIFT ? 13 : 27;
      c.speed = std::min({cruise, c.speed + dt * 3, std::sqrt(10 * std::max(0., gap))});
      if (c.halt) c.speed = std::min(c.speed, std::max(0., was - 6 * dt));
      c.s += dir * std::min(std::max(0., gap), c.speed * dt);
      if (c.s > edge.end - 40) c.s = edge.start + 40;
      if (c.s < edge.start + 40) c.s = edge.end - 40;
      continue;
    }
    c.x = vertical ? lane : s;
    c.z = vertical ? s : lane;
    rejoin(c, dt);
    // Nobody leaves a car in the middle of a junction: up to the line, or past it.
    const bool afloat = !vertical && bridgeAt(s, lane);
    const double junction = afloat ? (dir > 0 ? 0 : -240) : snap(s), until = (junction - s) * dir;
    const bool leaving = c.halt && (until > 10.5 || until < -13.5);
    if (leaving || c.pull > 0) {
      const double way = leaving ? 1 : -1;
      c.pull = util::clamp(c.pull + way * c.speed * dt / 9, 0, 1);
      const double out = util::sign(lane - snap(lane)) * 1.15, aside = out * c.pull * c.pull * (3 - 2 * c.pull), drift = way * out * 6 * c.pull * (1 - c.pull) / 9;
      (vertical ? c.x : c.z) += aside;
      c.yaw = vertical ? std::atan2(-drift, -dir) : std::atan2(-dir, -drift);
    }
    // Around somebody who has parked in the lane, by way of the free one next to it.
    const double middle = -util::sign(lane - snap(lane)), beyond = ((vertical ? player.z : player.x) - s) * dir, over = (vertical ? player.x : player.z) - lane;
    if (!c.passing && parked && still > 2.5 && c.speed < 0.6 && beyond > 7 && beyond < 13 && std::abs(over) < 2.2 && (until < -8 || until > 24))
      c.passing = true, c.room = middle * util::clamp(over * middle + 3.6, 3, 5.6);
    if (c.passing && (beyond < -7 || beyond > 30 || std::abs(over - c.room) < 2.3)) c.passing = false;
    if (c.passing || c.round > 0) {
      const double way = c.passing ? 1 : -1, was = c.round;
      c.round = util::clamp(c.round + way * c.speed * dt / 7.5, 0, 1);
      const double drift = c.round != was ? way * c.room * 6 * c.round * (1 - c.round) / 7.5 : 0;
      (vertical ? c.x : c.z) += c.room * c.round * c.round * (3 - 2 * c.round);
      c.yaw = vertical ? std::atan2(-drift, -dir) : std::atan2(-dir, -drift);
    }
    const double street = snap(lane), cx = vertical ? street : junction, cz = vertical ? junction : street;
    // Once the player reaches the approach, hold new arrivals at the line.
    // Vehicles already in the junction retain priority and can clear it.
    const bool reserved = std::abs(player.x - cx) < 16 && std::abs(player.z - cz) < 16;
    // Everybody waits for a siren at the junction.
    const bool giveWay = util::some(urgent, [&](P p) { return std::hypot(p.x - cx, p.z - cz) < 42; });
    // At a stop sign everybody stops, and then they take turns.
    const bool sign = !afloat && stopSigned(cx, cz);
    if (until < 0) c.waved = false;
    const Light light = signal(time, vertical);
    const bool red = reserved || giveWay || (sign && !c.waved) || (!c.waved && light == Light::red);
    double gap = red && until > 10 && until < 55 ? until - 11.5 : 99;
    if (sign && !reserved && !giveWay && until < 13 && until > 10 && c.speed < 0.6 && light == Light::green) c.waved = true;
    auto behind = [&](double x, double z, double room) {
      const double far = ((vertical ? z : x) - s) * dir;
      if (far > 0 && std::abs((vertical ? x : z) - lane) < 2.2) gap = std::min(gap, far - room);
    };
    if (!c.passing) behind(player.x, player.z, 10.5);
    if (turning && !c.passing && beyond > 4.5 && beyond < 40 && std::abs(over) < 4.5) gap = std::min(gap, beyond - 10);
    // Let somebody in who wants to stop at this kerb.
    if (kerb && beyond > 4.5 && beyond < 40 && std::abs((vertical ? kerb->x : kerb->z) - lane) < 3.5 && ((vertical ? kerb->z : kerb->x) - s) * dir > 0)
      gap = std::min(gap, beyond - 8);
    for (const P& p : people) behind(p.x, p.z, 3.2);
    for (const Car* other : ahead) {
      if (other == &c || other->vertical != vertical || other->lane != lane || other->edge) continue;
      const double far = (other->s - s) * dir;
      if (far > 0) gap = std::min(gap, far - 5.8);
      // Never onto a junction without room to get off it again.
      if (until > 10 && far > until - 9 && far < until + 17 && other->speed < 1) gap = std::min(gap, until - 11.5);
    }
    const double target = std::min(9. + c.id % 5, std::sqrt(8 * std::max(0., gap)));
    c.speed = std::max(c.speed - 7 * dt, std::min(leaving ? 0 : target, c.speed + 3.3 * dt));
    c.s += dir * std::min(std::max(0., gap), c.speed * dt);
    // Off the edge of the map and back on at the other end, but never right in
    // front of the player.
    if (const bool past = c.s > c.hi + 4; past || c.s < c.lo - 4) {
      const double to = past ? c.lo - 4 : c.hi + 4;
      if (std::hypot(player.x - (vertical ? lane : to), player.z - (vertical ? to : lane)) > 45)
        c.s = to;
      else
        c.s = past ? c.hi + 4 : c.lo - 4, c.speed = 0;
    }
  }
}

// ---- Making way ----------------------------------------------------------------
constexpr double HALF_W = 1.1, HALF_L = 2.43, ROOM = 0.6; // metres of air between two cars that pass
struct Axes {
  double fx, fz, rx, rz;
  explicit Axes(double yaw) : fx(-std::sin(yaw)), fz(-std::cos(yaw)), rx(std::cos(yaw)), rz(-std::sin(yaw)) {}
};
void settle(std::vector<Car>& cars) {
  for (auto& c : cars) c.yaw -= c.tilt, c.tilt = 0;
}
static Body bodyOf(P p) { return {p.x, p.z, p.yaw}; }
// Back to their own line, unless the police car is standing on it.
static void ease(Car& c, double dt, const Lead* lead) {
  if (!c.shy) return;
  const double size = std::hypot(c.shy->x, c.shy->z), by = std::min(size, dt * std::min(1.8, 0.5 + c.speed * 0.3));
  if (size < 0.01) return c.shy.reset();
  Body to = c;
  to.x = c.x - c.shy->x / size * by, to.z = c.z - c.shy->z / size * by;
  if (lead && clearance(to, bodyOf(lead->at)) < 0.6) return;
  c.x = to.x, c.z = to.z;
  c.shy = P{c.shy->x * (1 - by / size), c.shy->z * (1 - by / size)};
}
static void shift(Car& c, const Axes& a, double by, bool still, double dt) {
  c.x += a.rx * by;
  c.z += a.rz * by;
  if (!still) c.shy = P{(c.shy ? c.shy->x : 0) + a.rx * by, (c.shy ? c.shy->z : 0) + a.rz * by};
  // The nose goes first.
  const Axes own(c.yaw);
  const double sideways = (a.rx * own.rx + a.rz * own.rz) * by / std::max(dt, 1e-3), lean = -util::clamp(sideways / std::max(9., c.speed), -0.3, 0.3);
  c.tilt += lean;
  c.yaw += lean;
}
void clearway(std::vector<Car>& cars, const Lead* lead, double dt) {
  for (auto& c : cars) {
    const bool still = c.motion || c.stalled > 0; // these stay where they are put
    if (c.shy && !still)
      c.x += c.shy->x, c.z += c.shy->z;
    else if (still)
      c.shy.reset();
    if (!lead && !c.shy) continue;
    if (!lead || std::abs(c.x - lead->at.x) + std::abs(c.z - lead->at.z) > 190) {
      ease(c, dt, nullptr);
      continue;
    }
    const Axes a(lead->at.yaw);
    const double dx = c.x - lead->at.x, dz = c.z - lead->at.z, along = dx * a.fx + dz * a.fz, co = std::abs(std::cos(c.yaw - lead->at.yaw)),
                 si = std::abs(std::sin(c.yaw - lead->at.yaw)), w = co * HALF_W + si * HALF_L, l = co * HALF_L + si * HALF_W, reach = std::min(along, 30.);
    // Where they are next to the line that the police car is on.
    const double off = dx * a.rx + dz * a.rz + (along > 0 ? lead->curve * reach * reach * 0.5 : 0), need = HALF_W + w + ROOM,
                 facing = -(std::sin(c.yaw) * a.fx + std::cos(c.yaw) * a.fz) * c.speed, closing = std::max(lead->speed - facing, 0.1), time = (along - HALF_L - l) / closing;
    const bool coming = lead->speed > 5 && along > -(HALF_L + l) && time < 1.9;
    if (coming && std::abs(off) < need) {
      auto fits = [&](double side) {
        const double by = side * need - off - util::sign(side * need - off) * 0.6;
        return road(c.x + a.rx * by, c.z + a.rz * by);
      };
      double side = c.side ? c.side : off < 0 ? -1 : 1;
      if (!fits(side) && fits(-side)) side = -side;
      c.side = side;
      const double by = side * need - off, pace = std::min(18., std::max(2.6, std::abs(by) / std::max(0.1, time * 0.55)));
      shift(c, a, util::sign(by) * std::min(std::abs(by), pace * dt), still, dt);
    } else {
      if (along < -12 || along > 70 || lead->speed < 3) ease(c, dt, lead);
      if (!coming) c.side = 0;
    }
    // Whatever happens, the two never touch.
    if (clearance(c, bodyOf(lead->at)) < 0.12) {
      const double side = c.side ? c.side : off < 0 ? -1 : 1, by = side * (need - ROOM + 0.15) - off;
      if (util::sign(by) == side) shift(c, a, side * std::min(std::abs(by), 70 * dt), still, dt);
    }
  }
}
Hand guard(P car, double kmh, double steer, const std::vector<const Body*>& solid, const std::vector<const Body*>& soft, double grip) {
  static const double tries[] = {0, 0.07, -0.07, 0.15, -0.15, 0.28, -0.28, 0.45, -0.45, 0.7, -0.7, 1, -1, 1.4, -1.4, 1.9, -1.9, 2.5, -2.5};
  const double v = kmh / 3.6;
  if (v < 1) return {steer, kmh};
  const double look = std::min(52., std::max(7., v * 1.25)), step = std::max(0.9, look / 30), per = 0.19 * std::min(1.12, grip) / (1 + std::pow(kmh / (38 * grip), 2));
  const Body me = bodyOf(car);
  auto near = [&](auto& list) { return util::filter(list, [&](const Body* o) { return std::hypot(o->x - car.x, o->z - car.z) < look + 7 && clearance(me, *o) > 0.05; }); };
  const auto walls = near(solid), others = near(soft);
  struct Way {
    double s, brush, tight;
  };
  auto free = [&](double u) {
    P p = car;
    double s = 0, brush = 0, tight = 0;
    while (s < look) {
      p.yaw += u * per * step;
      p.x -= std::sin(p.yaw) * step;
      p.z -= std::cos(p.yaw) * step;
      if (!road(p.x, p.z)) return Way{s, brush, tight};
      // Half a metre from the kerb is better than right along it.
      const double cx = std::cos(p.yaw) * 0.5, cz = -std::sin(p.yaw) * 0.5;
      if (!tight && s < 30 && !(road(p.x + cx, p.z + cz) && road(p.x - cx, p.z - cz))) tight = 1;
      const Body here = bodyOf(p);
      if (util::some(walls, [&](auto* o) { return clearance(here, *o) < 0.25; })) return Way{s, brush, tight};
      if (!brush && s < 24 && util::some(others, [&](auto* o) { return clearance(here, *o) < 0.1; })) brush = 1;
      s += step;
    }
    return Way{look, brush, tight};
  };
  double cost = INF, best = steer, reach = 0;
  for (double d : tries) {
    const double u = util::clamp(steer + d, -1.7, 1.7);
    const Way way = free(u);
    // Any way that is clear beats every way that is not.
    const double c = way.s >= look ? std::abs(u - steer) + way.brush * 0.35 + way.tight * 0.6 : 10 + look - way.s + std::abs(u - steer) * 0.5;
    if (c < cost - 1e-9) cost = c, best = u, reach = way.s;
    if (c == 0) break;
  }
  const double safe = reach >= look ? INF : std::sqrt(2 * 13 * std::max(0.4, reach - 2)) * 3.6;
  return {best, std::min(kmh, safe)};
}

// ---- On the screen ---------------------------------------------------------------
T::Object3D Traffic::copies(T::Scene& scene, const T::Geometry& g, const T::Mat& m, int capacity, bool dents, bool casts) {
  auto mesh = T::InstancedMesh(g, m, capacity);
  mesh->frustumCulled = false;
  mesh->castShadow = casts;
  mesh->receiveShadow = true;
  mesh->count = 0;
  if (dents) {
    T::GeometryData::Attribute a;
    a.name = "dent";
    a.size = 4;
    a.instanced = true;
    a.data.assign(size_t(capacity) * 4, 0);
    mesh->geometry->extra.push_back(a);
  }
  scene.add(mesh);
  meshes.push_back(mesh);
  return mesh;
}
// Where the doors are cut out, from the hinge to the back.
constexpr double DOOR[2] = {-0.74, 0.34}, REAR[2] = {0.37, 1.1};
Traffic::Traffic(T::Scene& scene) : cars(fleet()) {
  // Every model shares four materials, so a busy street stays at a couple of
  // dozen draws however many cars are on it.
  auto coat = [] {
    return T::MeshPhysicalMaterial({.color = 0xffffff, .metalness = 0.25, .roughness = 0.34, .clearcoat = 0.9, .clearcoatRoughness = 0.08, .side = T::DoubleSide});
  };
  auto paint = dentable(coat(), {.instanced = true}), livery = dentable(policePaint(coat()), {.instanced = true});
  auto glass = dentable(T::MeshStandardMaterial({.color = 0x0a0f14, .roughness = 0.07, .side = T::DoubleSide}), {.instanced = true, .glass = true});
  for (auto& m : {paint, livery}) polish(m, {.gain = 1.2, .coat = 1.9});
  polish(glass, {.gain = 2.4});
  auto trim = T::MeshStandardMaterial({.color = 0x0d0f12, .roughness = 0.7}), skirt = dentable(T::MeshStandardMaterial({.color = 0x0d0f12, .roughness = 0.7}), {.instanced = true});
  auto alloy = T::MeshStandardMaterial({.color = 0xb9bec4, .metalness = 0.85, .roughness = 0.3});
  const Fittings kit = fittings();
  auto shapes = streetShapes;
  static std::map<std::string, CarSpec> specs;
  specs = {shapes.begin(), shapes.end()};
  specs["police"] = interceptor;
  for (auto& [name, spec] : specs) {
    const bool police = name == "police";
    const Greenhouse cabin = greenhouse(spec);
    std::vector<T::Geometry> dark = liners(spec, spec.w - 0.26);
    util::append(dark, std::vector{boxAt(spec.w * 0.92, 0.11, 0.05, 0, spec.nose - 0.13, spec.front - 0.025), boxAt(spec.w * 1.3, 0.1, 0.07, 0, 0.3, spec.front - 0.015),
                                   boxAt(spec.w * 1.5, 0.12, 0.08, 0, 0.32, spec.back)});
    for (double s : Each{-1, 1}) {
      dark.push_back(boxAt(0.04, 0.09, 1.9, s * (spec.w - 0.035), 0.25, (spec.arches[0] + spec.arches[1]) / 2));
      dark.push_back(boxAt(0.2, 0.12, 0.09, s * (spec.w + 0.06), spec.mirror, spec.cabin[0][0] + 0.52));
    }
    if (police) util::append(dark, kit.dark);
    const T::Geometry shell = merge({lower(spec), cabin.panels});
    looks[name] = {&spec,
                   shell,
                   copies(scene, shell.clone(), police ? livery : paint, 90, true, true),
                   copies(scene, cabin.glass, glass, 90, true, true),
                   copies(scene, merge(dark), skirt, 90, true, false),
                   {},
                   {},
                   {},
                   {}};
    // The driver's door, or the rear one of a police car, on the pavement side.
    const double side = police ? laneSign : -laneSign, from = police ? REAR[0] : DOOR[0], to = police ? REAR[1] : DOOR[1];
    double sill = 9;
    for (auto& row : spec.cabin) sill = std::min(sill, row[1] - 0.01);
    const auto shift = [&](const T::Geometry& g, double x) { return g.clone().translate(side * x, 0, 0); };
    const T::Geometry panel = cutDoor(lower(spec), side, police ? 0.24 : 0.31, from, to), pane = cutDoor(cabin.glass, side, sill, from, to);
    // The inside of the door faces the other way.
    T::Geometry lining = shift(panel, -0.035);
    for (size_t i = 0; i + 8 < lining->position.size(); i += 9)
      for (size_t k = 0; k < 3; k++) std::swap(lining->position[i + k], lining->position[i + 3 + k]), std::swap(lining->normal[i + k], lining->normal[i + 3 + k]);
    for (auto& n : lining->normal) n = -n;
    Look& look = looks[name];
    look.hole = copies(scene, merge({shift(panel, 0.006), shift(pane, 0.017)}), skirt, 12, true, false);
    look.leaf = copies(scene, merge({shift(panel, 0.012), cutDoor(cabin.panels, side, sill, from, to)}), police ? livery : paint, 12, true, true);
    look.lining = copies(scene, lining, skirt, 12, true, false);
    look.pane = copies(scene, pane, glass, 12, true, false);
  }
  metal = copies(scene, kit.chrome, alloy, 90, false, false);
  policeHubs = copies(scene, kit.rim, alloy, 360, false, false);
  shadow = copies(scene, T::PlaneGeometry(1.89, 4.52).rotateX(-PI / 2).translate(0, 0.019, 0),
                  T::MeshBasicMaterial({.color = 0x08090a, .opacity = 0.35, .transparent = true, .depthWrite = false}), 90, false, false);
  const Wheel parts = wheel(0.33, 0.22, 7);
  tires = copies(scene, merge({parts.tire, parts.disc}), trim, 500, false, false);
  hubs = copies(scene, parts.rim, alloy, 500, false, false);
  bulbs = copies(scene, T::BoxGeometry(1, 1, 1), T::MeshBasicMaterial(), 1800, false, false);
  poles = copies(scene, T::BoxGeometry(1, 1, 1), T::MeshStandardMaterial({.color = 0x344150}), 400, false, true);
  lenses = copies(scene, T::SphereGeometry(1, 8, 6), T::MeshBasicMaterial(), 400, false, false);
}
std::string Traffic::kindOf(const Car& c) {
  static const char* const kinds[] = {"suv", "sedan", "hatch", "sedan", "van", "hatch", "suv"};
  return c.police ? "police" : kinds[c.id % 7];
}
int Traffic::paintOf(const Car& c) {
  static const int colors[] = {0xe4e6e6, 0x1d2733, 0x8f1f1a, 0x24463c, 0xb9ab92, 0x24477f, 0x5a5f66, 0x101215, 0xc9ccd0, 0x6d1830};
  if (c.police) return 0xf4f7ff;
  if (region == Region::us && c.id % 4 == 0) return 0xffb71b;
  if (region == Region::pk && c.id % 4 == 0) return 0xe8e7d8;
  return colors[c.id * 7 % 10];
}
static void put(T::Node& mesh, P c, const T::Color& color, double x, double y, double z, double w, double h, double d, double spin = 0) {
  if (size_t(mesh.count + 1) * 15 > mesh.instances.size()) return;
  const double co = std::cos(c.yaw), si = std::sin(c.yaw);
  T::Euler turn;
  turn.yawFirst = true;
  turn.set(spin, c.yaw, 0);
  mesh.setMatrixAt(mesh.count, T::Matrix4().compose({c.x + co * x + si * z, y, c.z + co * z - si * x}, T::Quaternion().setFromEuler(turn), {w, h, d}));
  mesh.setColorAt(mesh.count++, color);
}
static T::Color lit(int hex, double power) { return T::Color(hex).multiplyScalar(power); }
void Traffic::lights(P pos, double time) {
  static const int tones[] = {0xff3122, 0xffaf1a, 0x24ee98};
  for (auto& g : grids)
    for (double x = std::max(g.west, snap(pos.x - 240)); x <= std::min(g.east, pos.x + 240); x += block)
      for (double z = std::max(g.north, snap(pos.z - 240)); z <= std::min(g.south, pos.z + 240); z += block) {
        if (stopSigned(x, z) || std::hypot(x - pos.x, z - pos.z) > 180) continue;
        for (int j = 0; j < 4; j++) {
          const P at{x, z, j * PI / 2};
          put(*poles, at, {1, 1, 1}, laneSign * 9.42, 2.86, -9.42, 0.14, 5.72, 0.14);
          put(*poles, at, {1, 1, 1}, laneSign * 6.6, 5.66, -9.42, 5.7, 0.12, 0.12);
          put(*poles, at, 0x9a9a9a, laneSign * 4.05, 5.14, -9.42, 0.55, 1.44, 0.32);
          const Light now = signal(time, j % 2 == 0);
          for (int i = 0; i < 3; i++) put(*lenses, at, lit(tones[i], int(now) == 2 - i ? 3 : 0.035), laneSign * 4.05, 5.57 - 0.43 * i, -9.24, 0.164, 0.164, 0.072);
        }
      }
}
void Traffic::update(double dt, double time, const Body& player, double day, const std::vector<Car*>& units, const Lead* lead, const std::function<void(Car&)>& hit,
                     const std::vector<P>& people, bool onFoot, const std::optional<P>& rushing) {
  settle(cars);
  std::vector<P> urgent;
  if (lead) urgent.push_back(lead->at);
  if (rushing) urgent.push_back(*rushing);
  advanceTraffic(cars, dt, time, player, urgent, people, parked, kerb, turning);
  const P me = onFoot ? people[0] : P{player.x, player.z, player.yaw};
  // Nobody is in the way of a police car in pursuit.
  clearway(cars, lead, dt);
  visible.clear();
  // Cross traffic stops at occupied space too, including parked radar cars.
  std::vector<const Body*> occupied(units.begin(), units.end());
  if (!lead) occupied.push_back(&player);
  for (auto& c : cars) {
    // Streets closed for a race are empty, and fill up again out of sight.
    const double away = std::hypot(c.x - me.x, c.z - me.z);
    if (closed)
      c.cleared = true;
    else if (away > 110)
      c.cleared = false;
    if (away >= 205) {
      // Out of sight it gets towed away and comes back fixed.
      if (c.dent || c.empty || c.taken) {
        c.dent.reset(), c.motion.reset(), c.stray.reset();
        c.halt = c.empty = c.active = c.taken = false;
        c.ajar = 0;
        if (!std::isnan(c.lawful)) c.yaw = c.lawful;
        c.stalled = 0;
      }
      c.previous.reset();
      continue;
    }
    if (c.taken || c.cleared) {
      c.previous.reset();
      continue;
    }
    if (!c.previous || std::hypot(c.x - c.previous->x, c.z - c.previous->z) > 15) {
      if (util::some(occupied, [&](auto* p) { return std::abs(c.x - p->x) < 6 && std::abs(c.z - p->z) < 6 && clearance(c, *p) < 0; })) continue;
    } else if (const auto met = sweep(*c.previous, c.at(), occupied)) {
      c.move(met->at);
      if (c.motion)
        c.motion.reset();
      else if (met->other == &player && c.speed > 3 && hit)
        hit(c);
      c.s = c.edge || !c.vertical ? c.x - (c.shy ? c.shy->x : 0) : c.z - (c.shy ? c.shy->z : 0);
      c.speed = 0;
    }
    c.previous = c.at();
    occupied.push_back(&c);
    visible.push_back(&c);
  }
  for (Car* c : units)
    if (std::hypot(c->x - me.x, c->z - me.z) < 220) visible.push_back(c);

  for (auto& m : meshes) m->count = 0;
  lights(me, time);
  for (Car* car : visible) {
    Car& c = *car;
    if (c.bike || c.medical) continue;
    const Look& look = looks.at(kindOf(c));
    const CarSpec& spec = *look.spec;
    const double back = spec.rows.back()[0];
    // Weight shifts forward under braking.
    c.pitch += (util::clamp((util::orElse(c.before, c.speed) - c.speed) * 0.12, -0.02, 0.02) - c.pitch) * 0.12;
    c.before = c.speed;
    T::Euler turn;
    turn.yawFirst = true;
    turn.set(-c.pitch, c.yaw, 0);
    T::Matrix4 root = T::Matrix4().compose({c.x, 0, c.z}, T::Quaternion().setFromEuler(turn), {1, 1, 1});
    auto stamp = [&](const T::Object3D& mesh, const T::Color& color = {1, 1, 1}) {
      T::Node& m = *mesh;
      if (size_t(m.count + 1) * 15 > m.instances.size()) return;
      m.setMatrixAt(m.count, root);
      m.setColorAt(m.count, color);
      if (!m.geometry->extra.empty()) {
        auto& a = m.geometry->extra.back();
        float* d = &a.data[size_t(m.count) * 4];
        d[0] = d[1] = d[2] = d[3] = 0;
        if (c.dent) d[0] = float(c.dent->x), d[1] = float(c.dent->z), d[2] = float(c.dent->power), d[3] = float(std::atan2(c.dent->nx, c.dent->nz));
        a.dirty = true;
      }
      m.count++;
    };
    stamp(look.body, c.police ? T::Color(1, 1, 1) : T::Color(paintOf(c)));
    stamp(look.glass);
    stamp(look.dark);
    if (c.police) stamp(metal), stamp(shadow);
    if (const double open = c.police ? c.door : c.ajar; open > 0.002) {
      stamp(look.hole);
      // Swing it about its front edge.
      const double side = c.police ? laneSign : -laneSign, x = side * (spec.w - 0.02), z = c.police ? REAR[0] : DOOR[0];
      const T::Matrix4 straight = root;
      T::Euler swing;
      swing.set(0, side * 1.13 * open, 0);
      root = root * T::Matrix4().compose({x, 0, z}, T::Quaternion().setFromEuler(swing), {1, 1, 1}) * T::Matrix4().compose({-x, 0, -z}, {}, {1, 1, 1});
      stamp(look.leaf, c.police ? T::Color(1, 1, 1) : T::Color(paintOf(c)));
      stamp(look.lining);
      stamp(look.pane);
      root = straight;
    }
    c.spin = util::mod(c.spin - c.speed * dt / 0.33, PI * 2);
    const bool stopping = c.speed < 3 || c.pitch > 0.004;
    // Lamps behind a hard hit are gone.
    auto broken = [&](double side, double z) { return c.dent && c.dent->power > 0.16 && std::hypot(c.dent->x - side * 0.65, c.dent->z - z) < 0.75 + 0.6 * c.dent->power; };
    const P at = c.at();
    for (double side : Each{-1, 1}) {
      for (double z : spec.arches) {
        put(*tires, at, {1, 1, 1}, side * (spec.w - 0.13), 0.33, z, 1, 1, 1, c.spin);
        put(*(c.police ? policeHubs : hubs), at, {1, 1, 1}, side * (spec.w - 0.13), 0.33, z, 1, 1, 1, c.spin);
      }
      if (!broken(side, back)) put(*bulbs, at, lit(0xff1018, stopping ? 5 : 1.3), side * (spec.w - 0.25), spec.tail - 0.02, back + (c.police ? 0.032 : 0.005), 0.36, 0.095, 0.07);
      if (!broken(side, spec.front))
        put(*bulbs, at, lit(0xfff1d4, 1.1 + 5 * (1 - day)), side * (spec.w - 0.31), spec.nose - 0.04, spec.front + (c.police ? -0.042 : 0.03), 0.34, 0.075, 0.1);
      if (c.stalled > 0 && std::sin(time * 9) > 0)
        for (double z : Each{spec.front - 0.055, back + 0.05})
          if (!broken(side, z)) put(*bulbs, at, lit(0xff8e09, 6), side * 0.78, 0.58, z, 0.135, 0.1, 0.035);
      if (!c.police) continue;
      const double pulse = util::mod(time * 2.15 + (side > 0 ? 0.5 : 0), 1);
      const bool flash = c.active && (pulse < 0.128 || (pulse > 0.208 && pulse < 0.336));
      const int beacon = side == 1 && region != Region::uk ? 0xff1028 : 0x155aff;
      for (int j = 0; j < 4; j++) put(*bulbs, at, lit(j ? beacon : 0xd3eeff, flash ? 14 : 0.49), side * (0.09 + 0.159 * j), 1.742, 0.135, 0.15, 0.084, 0.303);
      put(*bulbs, at, lit(beacon, flash ? 12 : 0.32), side * 0.298, 0.569, -2.414, 0.144, 0.054, 0.023);
      put(*bulbs, at, lit(beacon, flash ? 9 : 0.26), side * 0.52, 1.144, 2.111, 0.186, 0.046, 0.032);
      put(*bulbs, at, lit(0xe3f7ff, 1.6), side * 0.614, 0.724, -2.396, 0.354, 0.022, 0.016);
      put(*bulbs, at, lit(0xe3f7ff, 1.6), side * 0.778, 0.687, -2.396, 0.022, 0.096, 0.016);
      put(*bulbs, at, lit(0xff1828, stopping ? 6 : 1.5), side * 0.617, 0.926, 2.369, 0.4, 0.024, 0.014);
      put(*bulbs, at, lit(0xff1828, stopping ? 6 : 1.5), side * 0.796, 0.86, 2.369, 0.028, 0.13, 0.014);
      put(*bulbs, at, lit(0xff2323, stopping ? 5 : 0.23), side * 0.153, 1.571, 1.876, 0.301, 0.021, 0.012);
    }
    if (!c.police) put(*bulbs, at, lit(0xdfe6df, 0.35 + 0.35 * day), 0, 0.56, back + 0.02, 0.46, 0.11, 0.02);
  }
}
std::vector<Car*> Traffic::nearby() const {
  return util::filter(visible, [](Car* c) { return c->id >= 0 && !c->suspect; });
}
static bool yields(const Car* c) { return c->id >= 0 && !c->suspect; }
std::vector<const Body*> Traffic::solid() const {
  std::vector<const Body*> list;
  for (Car* c : visible)
    if (!yields(c)) list.push_back(c);
  return list;
}
std::vector<const Body*> Traffic::soft() const {
  std::vector<const Body*> list;
  for (Car* c : visible)
    if (yields(c)) list.push_back(c);
  return list;
}
std::optional<Sweep> Traffic::contact(P from, P to, bool lead) const { return sweep(from, to, lead ? solid() : std::vector<const Body*>(visible.begin(), visible.end())); }
void Traffic::hide() {
  for (auto& m : meshes) m->count = 0;
}
void Traffic::recover() {
  visible.clear();
  for (auto& c : cars) {
    c.shy.reset(), c.dent.reset(), c.motion.reset(), c.stray.reset(), c.previous.reset();
    c.halt = c.empty = c.active = c.passing = c.cleared = c.taken = false;
    c.ajar = 0;
    c.stalled = c.round = 0;
    if (!std::isnan(c.lawful)) c.yaw = c.lawful;
  }
}
