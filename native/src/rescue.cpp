#include "rescue.hpp"
#include "detour.hpp"
#include "world.hpp"
#include <algorithm>

constexpr double REPORT = 5, // m/s at impact from which anybody calls at all
    CENTRE = 1.7,            // the ambulance drives down the middle, between the lanes
    FAR_OFF = 200, HALF_WIDE = 1.08, HALF_LONG = 2.85;
static int driverSide() { return -laneSign; }
static double ease(double t) { return util::smoothstep(t, 0, 1); }

// Out of town it comes up from behind, in the lane between the others.
static Route alongLink(const Link& edge, P at) {
  const double sign = util::sign(at.z - edge.at(at.x)), dir = edge.dir ? edge.dir : (sign ? sign : 1) * laneSign;
  const auto z = [&](double x) {
    if (x >= edge.start && x <= edge.end) return edge.at(x) + dir * laneSign * (edge.dir ? 2.6 : 6.2);
    if (edge.dir) return motorway().at(x) + dir * laneSign * 9.8;
    return edge.at(x < edge.start ? edge.start : edge.end) + dir * laneSign * CENTRE;
  };
  const auto there = [&](double x) { return road(x, z(x)); };
  std::vector<P> nodes;
  double from = at.x, to = at.x;
  while (std::abs(from - at.x) < 320 && there(from - dir * 20)) from -= dir * 20;
  while (std::abs(to - at.x) < 320 && there(to + dir * 20)) to += dir * 20;
  for (double x = from; (to - x) * dir >= 0; x += dir * 20) nodes.push_back({x, z(x)});
  if (nodes.size() < 2) nodes.push_back({at.x + dir * 8, z(at.x + dir * 8)});
  return followRoad("Ambulance", nodes);
}
std::optional<Route> approach(P at, double yaw) {
  if (const Link* edge = district(at.x, at.z) ? nullptr : segment(at.x, at.z)) return alongLink(*edge, at);
  const bool vertical = std::abs(at.x - snap(at.x)) <= std::abs(at.z - snap(at.z));
  // `u` runs along the street and `v` across it.
  const double axis = vertical ? snap(at.x) : snap(at.z), u = vertical ? at.z : at.x;
  const auto point = [&](double along, double across) { return vertical ? P{across, along} : P{along, across}; };
  const auto exists = [](P p) { return !!district(p.x, p.z); };
  const auto keep = [&](double dir) { return axis + (vertical ? -dir : dir) * laneSign * CENTRE; };
  // The next junction that is far enough away, and a street to turn into.
  struct Corner {
    double j, turn;
  };
  const auto corner = [&](double way) -> std::optional<Corner> {
    const double j = way > 0 ? std::ceil((u + 45) / block) * block : std::floor((u - 45) / block) * block;
    if (!exists(point(j, axis))) return {};
    for (const double s : {1., -1.})
      if (exists(point(j, axis + s * 95))) return Corner{j, s};
    return {};
  };
  const auto side = [&](const Corner& c, bool inward) {
    const double dir = inward ? -c.turn : c.turn;
    return point(c.j + (vertical ? dir : -dir) * laneSign * CENTRE, axis + c.turn * 95);
  };
  const double heads = util::sign(vertical ? std::cos(yaw) : std::sin(yaw)), ahead = heads ? heads : 1;
  for (const double dir : {ahead, -ahead}) {
    const auto from = corner(-dir);
    if (!from) continue;
    const auto to = corner(dir);
    const double line = keep(dir);
    const P first = side(*from, true);
    std::vector<P> nodes{first, vertical ? P{line, first.z} : P{first.x, line}};
    if (to) {
      const P last = side(*to, false);
      nodes.push_back(vertical ? P{line, last.z} : P{last.x, line});
      nodes.push_back(last);
    } else {
      double end = u;
      while (exists(point(end + dir * 5, axis))) end += dir * 5;
      nodes.push_back(point(end, line));
    }
    return followRoad("Ambulance", nodes);
  }
  return {};
}

void Rescue::reset() {
  for (auto& v : victims) discharge(*v);
  victims.clear(), medics.clear();
  van.reset(), patient.reset(), check.reset();
  called = 0, ids = 0;
}
std::vector<CasualtyRef> Rescue::waiting() const {
  std::vector<CasualtyRef> list;
  for (auto& v : victims)
    if (v->stage == Victim::shaken && (!v->hurt || v->settled)) list.push_back(v);
  return list;
}
std::vector<P> Rescue::people() const {
  std::vector<P> list;
  for (auto& v : victims)
    if (!v->hidden && v->stage != Victim::aboard) list.push_back(v->at());
  for (auto& m : medics)
    if (!m->hidden) list.push_back(m->at());
  return list;
}
void Rescue::crash(Car* car, double closing) {
  if (car && car->id >= 0 && closing >= REPORT) {
    // Hit again before they got out: it counts as the harder of the two.
    if (auto* known = util::find(victims, [&](auto& v) { return v->car == car; })) {
      if ((*known)->stage == Victim::inside) (*known)->hurt |= closing >= HURT;
    } else {
      auto v = std::make_shared<Victim>();
      v->x = car->x, v->z = car->z, v->yaw = car->yaw;
      v->car = car, v->id = ids++, v->hurt = closing >= HURT, v->hidden = true;
      victims.push_back(v);
    }
  }
  if (closing >= (car ? HURT : 14) && !check) check = Check{closing};
}
void Rescue::discharge(Victim& v) {
  // With the driver gone, the car stays where it is.
  if (v.stage != Victim::aboard) v.car->ajar = 0;
  v.stage = Victim::gone;
}

// ---- The people in the car ------------------------------------------------
// Nobody stays in the car and nobody lies down in the road. Whoever is fine
// looks at the damage, has words with the player, takes pictures and makes phone
// calls. Whoever is hurt props themselves up against the car.
bool Rescue::free(const Victim& v, P p, double room) const {
  if (!on.walkable(p.x, p.z) || gap(on.player().car, p) <= room) return false;
  return util::every(on.cars(), [&](auto* c) { return gap(*c, p) > room; }) &&
         util::every(victims, [&](auto& o) { return o.get() == &v || o->hidden || distance(o->at(), p) > 1.2; });
}
// Which side of the car has room to stand: the driver's, if there is any.
int Rescue::side(const Victim& v) const {
  const auto open = [&](int s) {
    for (const double back : Each{0.4, 1.4, -0.6})
      if (free(v, beside(v.car->at(), s * 1.95, back)) || free(v, beside(v.car->at(), s * 1.5, back), 0.3)) return true;
    return false;
  };
  return open(driverSide()) || !open(-driverSide()) ? driverSide() : -driverSide();
}
std::vector<Victim::Act> Rescue::scenes(const Victim& v) const {
  using Act = Victim::Act;
  const P car = v.car->at();
  const Player player = on.player();
  const P mine{player.car.x, player.car.z, player.car.yaw}, them = player.walker ? player.walker->at() : mine;
  // Where the crash left its mark, and a spot to look at it from.
  const double dx = v.car->dent ? v.car->dent->x : 0, dz = v.car->dent ? v.car->dent->z : 2.3;
  const P hit = beside(car, dx, dz);
  std::vector<P> look, front;
  if (std::abs(dz) > 1.7) look.push_back(beside(car, dx * 0.4, dz + util::sign(dz) * 1.35));
  for (const double k : Each{1, -1}) look.push_back(beside(car, (dx ? util::sign(dx) : v.side) * k * 2.05, dz));
  if (player.walker)
    for (const double a : Each{0.4, -0.5, 1.2}) front.push_back({them.x - 2.1 * std::sin(them.yaw + a), them.z - 2.1 * std::cos(them.yaw + a)});
  else
    front = {beside(mine, driverSide() * 1.5, -3.4), beside(mine, -driverSide() * 1.6, -3.3), beside(mine, -driverSide() * 2.5, -1.2)};
  const std::vector<P> wide{beside(car, v.side * 3.6, 3.2), beside(car, v.side * 3.6, -3.4), beside(car, -v.side * 3.6, 3.2)};
  std::vector<Act> acts;
  const auto add = [&](Act::Kind kind, const std::vector<P>& spots, P face, double time, std::optional<std::pair<P, P>> pace = {}) {
    for (const P& p : spots)
      if (free(v, p)) return acts.push_back({kind, p, face, time, pace});
  };
  add(Act::inspect, look, hit, 6.5);
  if (distance(them, car) < 30) add(Act::rant, front, them, 8);
  add(Act::film, wide, hit, 6.5);
  add(Act::phone, {beside(car, v.side * 2.4, 1.6), beside(car, v.side * 2.4, -1.6)}, {}, 13, std::pair{beside(car, v.side * 2.5, 2.4), beside(car, v.side * 2.5, -2.2)});
  return acts;
}
void Rescue::getOut(Victim& v, double dt) {
  Car& car = *v.car;
  v.t += dt;
  if (v.stage == Victim::inside) {
    if (car.motion) v.t = 0;
    if (v.t < 1.1) return;
    if (!v.side) v.side = side(v);
    if (v.side == driverSide() && !car.police) {
      if (!car.ajar) on.emit("door", car.at(), 0);
      car.ajar = std::min(1., (v.t - 1.1) / 0.45);
    }
    if (v.t < 1.8) return;
    const P at = beside(car.at(), v.side * 1.42, -0.1);
    v.x = at.x, v.z = at.z, v.yaw = car.yaw - v.side * PI / 2;
    v.hidden = false;
    v.stage = Victim::out;
    v.t = 0;
    v.pose = v.hurt ? Pose::limp : Pose::none;
    return;
  }
  // A moment to steady themselves next to the door.
  v.remaining = 0;
  if (v.t < (v.hurt ? 1.6 : 0.8)) return;
  v.stage = Victim::shaken;
  v.t = 0, v.act = 0;
  v.acts.reset();
}
// What they do until somebody looks after them.
void Rescue::cope(Victim& v, double dt) {
  const Car& car = *v.car;
  v.t += dt;
  if (v.hurt) {
    // Back against the side of the car, holding their ribs, and every few
    // seconds a hand to the head.
    const P post = beside(car.at(), v.side * 1.3, 0.75);
    if (!v.settled) {
      v.pose = Pose::limp;
      if (on.walk(v, v.way, post, dt, 0.8) || distance(v.at(), post) < 0.35 || v.t > 6) v.settled = true;
      return;
    }
    v.remaining = 0;
    face(v, car.yaw - v.side * PI / 2, dt);
    v.pose = std::fmod(v.t, 9) < 5.4 ? Pose::propped : Pose::dizzy;
    return;
  }
  if (!v.acts) v.acts = scenes(v);
  if (v.acts->empty()) {
    v.remaining = 0;
    v.pose = Pose::phone;
    return;
  }
  using Act = Victim::Act;
  const Act act = (*v.acts)[size_t(v.act) % v.acts->size()];
  if (!v.busy) {
    v.pose = act.kind == Act::phone ? Pose::phone : Pose::none;
    v.going += dt;
    if (!on.walk(v, v.way, act.at, dt, 1.7) && v.going < 9) return;
    v.busy = 0.001;
    v.going = 0;
    if (act.kind == Act::rant) on.emit("rant", v.at(), 0);
    if (act.kind == Act::film) on.emit("film", v.at(), 0);
  }
  v.busy += dt;
  if (act.pace) {
    // Up and down next to the car while they talk.
    v.pose = Pose::phone;
    if (on.walk(v, v.way, v.leg ? act.pace->second : act.pace->first, dt, 0.9)) v.leg = 1 - v.leg;
    v.talking = std::fmod(v.busy, 4) < 2.6;
  } else {
    v.remaining = 0;
    v.pose = act.kind == Act::inspect ? Pose::inspect : act.kind == Act::rant ? Pose::rant : Pose::film;
    face(v, bearing(v.at(), act.face), dt);
    v.talking = act.kind == Act::rant;
  }
  if (v.busy > act.time) {
    v.busy = 0;
    v.talking = false;
    // The second time round, look at where everybody is now.
    if (size_t(++v.act) % v.acts->size() == 0) v.acts.reset();
  }
}
// Patched up: into the car, and the door closes.
void Rescue::goHome(Victim& v, double dt) {
  Car& car = *v.car;
  v.t += dt;
  if (v.stage == Victim::up) {
    v.pose = Pose::none;
    v.talking = false;
    if (v.t < 1.1) return;
    if (!on.walk(v, v.way, beside(car.at(), v.side * 1.42, -0.1), dt, 1.3) && v.t < 14) return;
    v.hidden = true;
    v.stage = Victim::home;
    v.t = 0;
    return;
  }
  if (car.ajar) {
    car.ajar = std::max(0., car.ajar - dt / 0.45);
    if (!car.ajar) on.emit("door", car.at(), 0);
  } else if (v.t > 1)
    discharge(v);
}

// ---- The ambulance --------------------------------------------------------
void Rescue::dispatch(P at) {
  if (grounded) return;
  auto path = approach(at, on.player().car.yaw);
  if (!path) return;
  double stop = 0, least = INF;
  for (double s = 0; s <= path->length; s++)
    if (const double d = distance(path->at(s), at); d < least) least = d, stop = s;
  van.emplace();
  van->halfWidth = HALF_WIDE, van->halfLength = HALF_LONG;
  van->id = -500;
  van->active = van->medical = true;
  van->path = std::move(*path);
  van->goal = std::max(0., stop - 11);
  van->speed = 16;
  put();
  on.emit("ambulance", van->at(), 0);
}
P Rescue::pose(double s, double over) const {
  const Route& path = van->path;
  const P a = path.at(std::max(0., s - 1.6)), b = path.at(std::min(path.length, s + 1.6)), at = path.at(s);
  const double yaw = bearing(a, b);
  return {at.x + over * std::cos(yaw), at.z - over * std::sin(yaw), yaw};
}
void Rescue::put() {
  van->move(pose(van->s, van->over));
  van->vertical = std::abs(std::cos(van->yaw)) > 0.7;
}
// How many metres are free ahead, `over` metres off its usual line.
double Rescue::clear(double over, double far, const std::vector<Body>& blocks) const {
  for (double k = 1; k <= far; k += 2) {
    if (van->s + k > van->path.length) break;
    const P at = pose(van->s + k, over);
    const Body p{at.x, at.z, at.yaw, HALF_WIDE, HALF_LONG};
    if ((over && !road(p.x, p.z)) || util::some(blocks, [&](auto& c) { return clearance(p, c) < 0.2 && clearance(p, c) < clearance(*van, c); })) return k - 1;
  }
  return far;
}
void Rescue::drive(double dt) {
  Ambulance& v = *van;
  const Player player = on.player();
  std::vector<Body> blocks;
  const auto add = [&](const Body& b) {
    if (std::hypot(b.x - v.x, b.z - v.z) < 75) blocks.push_back(b);
  };
  const auto small = [&](P p) { add({p.x, p.z, 0, 0.8, 0.8}); };
  for (auto* c : on.cars())
    if (c != &v) add(*c);
  add(player.car);
  for (auto& p : people()) small(p);
  if (player.walker) small(player.walker->at());
  const bool coming = v.stage == Ambulance::coming;
  const double left = (coming ? v.goal : v.path.length) - v.s, far = std::min(std::max(16., v.speed * v.speed / 11 + 8), left + 2);
  // Around whatever is in the way, and back to the middle after that.
  double best = 0, room = -INF;
  for (const double over : {0., v.want, 1.3, -1.3, 2.6, -2.6, 3.9, -3.9, 5.2, -5.2}) {
    const double free = clear(over, far, blocks);
    if (free > room) best = over, room = free;
    if (free >= far) break;
  }
  v.want = best;
  if (coming) room = std::min(room, left);
  const auto* bend = util::find(v.path.bends, [&](auto& p) { return p.s > v.s - 2; });
  const double corner = bend ? std::sqrt(64 + 9 * std::max(0., bend->s - v.s)) : INF, top = district(v.x, v.z) ? 23 : 36,
               aim = util::least(top, corner, std::sqrt(11 * std::max(0., room - 0.3)));
  v.speed = std::max(0., std::max(v.speed - 9 * dt, std::min(aim, v.speed + 5 * dt)));
  v.s = std::min(v.path.length, v.s + v.speed * dt);
  v.over += util::clamp(v.want - v.over, -1, 1) * std::min(1., dt * 2.2) * std::min(1., v.speed / 3);
  put();
  v.still = v.speed < 0.4 ? v.still + dt : 0;
}
void Rescue::crew(double dt) {
  Ambulance& v = *van;
  v.t += dt;
  if (v.t > 0.7 && medics.empty())
    for (const int side : {driverSide(), -driverSide()}) {
      auto m = std::make_shared<Medic>();
      const P at = beside(v.at(), side * 1.5, -1.5);
      m->x = at.x, m->z = at.z, m->yaw = v.yaw, m->side = side;
      on.emit("door", at, 0);
      medics.push_back(m);
    }
  if (medics.empty()) return;
  Medic &a = *medics[0], &b = *medics[1];
  // The people this ambulance came for.
  const auto patients =
      util::filter(victims, [&](auto& o) { return distance(o->car->at(), v.at()) < 70 && o->stage != Victim::home && o->stage != Victim::gone && o->stage != Victim::aboard; });
  // The worst first. Somebody who is fine gets to say their piece to the player
  // and look at the car before a medic takes them aside.
  if (!patient)
    if (auto* p = util::find(patients, [](auto& o) { return o->hurt && o->stage == Victim::shaken; })) patient = *p;
  if (!patient)
    if (auto* p = util::find(patients, [](auto& o) { return o->stage == Victim::shaken && (o->act >= 2 || (o->acts && o->acts->empty())); })) patient = *p;
  if (patient) return treat(*std::shared_ptr(patient), a, b, dt);
  if (check && examine(a, dt)) return idle(b, dt);
  if (util::some(patients, [](auto& o) { return o->stage == Victim::inside || o->stage == Victim::out || o->stage == Victim::up || o->stage == Victim::shaken; }))
    return idle(a, dt), idle(b, dt);
  // All done. Back in, and off they go.
  bool aboard = true;
  for (auto& m : medics) {
    if (m->hidden) continue;
    aboard = false;
    m->pose = Pose::none;
    m->reach[0].reset(), m->reach[1].reset();
    if (on.walk(*m, m->way, beside(v.at(), m->side * 1.5, -1.5), dt, 1.9) || (m->late += dt) > 25) {
      m->hidden = true;
      on.emit("door", m->at(), 0);
    }
  }
  if (!aboard) return;
  v.stage = Ambulance::leaving;
  v.t = v.still = 0;
  v.siren = v.active = util::some(victims, [](auto& o) { return o->stage == Victim::aboard; });
  medics.clear();
}
// Waiting next to the ambulance.
void Rescue::idle(Medic& m, double dt) {
  m.reach[0].reset(), m.reach[1].reset();
  m.pose = on.walk(m, m.way, beside(van->at(), m.side * 1.6, -3.4), dt, 1.6) ? Pose::waiting : Pose::none;
}
void Rescue::face(Person& o, double yaw, double dt) {
  o.remaining = 0;
  o.yaw += angle(yaw - o.yaw) * std::min(1., dt * 8);
}
// Go there and turn round. Gives up on the last bit if something is in the way.
bool Rescue::reachPost(Medic& m, P post, double dt, double pace) {
  if (!m.goal || distance(*m.goal, post) > 0.6) m.spent = 0;
  m.goal = post;
  m.spent += dt;
  if (!on.walk(m, m.way, post, dt, pace) && !(m.spent > 6 && distance(m.at(), post) < 1.2) && m.spent < 30) return false;
  face(m, post.yaw, dt);
  return std::abs(angle(post.yaw - m.yaw)) < 0.25;
}
// Where somebody stands to look after them: -1 and 1 are their two sides.
P Rescue::bedside(P v, double side) const {
  P at = beside(v, side * 0.62, -0.52);
  at.yaw = bearing(at, v);
  return at;
}
Aid Rescue::firstAid(const Casualty& v) const {
  const P post = bedside(v.at(), 1);
  return {post, beside(v.at(), 1.5, -1.9), [post, &v](Person& m, double time) {
            Person there = m;
            there.yaw = post.yaw;
            hands(there, v, time);
            m.reach[0] = there.reach[0], m.reach[1] = there.reach[1];
          }};
}
// A hand on their shoulder and one on their arm, or a light in their eyes.
void Rescue::hands(Person& m, const Person& v, double time) {
  const double ax = std::cos(m.yaw), az = -std::sin(m.yaw);
  const bool light = std::fmod(time, 5) > 2.6;
  for (int i = 0; i < 2; i++) {
    const double s = i ? 1 : -1;
    const bool lit = light && s > 0;
    m.reach[i] = T::Vector3(v.x + ax * s * 0.2 + (lit ? -ax * 0.12 - std::sin(v.yaw) * 0.2 : 0), (s > 0 ? light ? 1.58 : 1.36 : 1.1) + 0.015 * std::sin(time * 3.4 + s),
                            v.z + az * s * 0.2 + (lit ? -az * 0.12 - std::cos(v.yaw) * 0.2 : 0));
  }
}
void Rescue::treat(Victim& v, Medic& a, Medic& b, double dt) {
  const auto empty = [](Medic& m) { m.reach[0].reset(), m.reach[1].reset(); };
  v.claimed = true;
  if (v.stage == Victim::shaken) {
    a.pose = Pose::none;
    empty(a);
    v.medicNear |= distance(a.at(), v.at()) < 3.2;
    // Whoever is up and about stops when the medic gets to them.
    if (v.medicNear && !v.hurt) {
      v.remaining = 0;
      v.pose = Pose::none;
      v.talking = false;
      // Both settle on one way to face, or they would circle each other.
      if (std::isnan(v.facing)) v.facing = bearing(v.at(), a.at());
      face(v, v.facing, dt);
    } else
      cope(v, dt);
    const P post = bedside({v.x, v.z, std::isnan(v.facing) ? v.yaw : v.facing}, -1);
    if (reachPost(a, post, dt, 3.4)) v.stage = Victim::care, v.t = 0;
  } else if (v.stage == Victim::care) {
    v.cared += dt;
    v.remaining = a.remaining = 0;
    v.pose = v.hurt ? Pose::propped : Pose::still;
    a.pose = Pose::none;
    a.talking = std::fmod(v.cared, 4) < 2;
    hands(a, v, v.cared);
    if (v.cared > 4.5) v.bandage = true;
    if (v.cared > (v.hurt ? 6.5 : 8)) {
      a.talking = false;
      empty(a);
      v.t = 0;
      if (!v.hurt) {
        v.stage = Victim::up;
        patient.reset();
        return;
      }
      v.stage = Victim::walk;
    }
  }
  if (!v.hurt) return idle(b, dt);
  help(v, a, b, dt);
}
// Nobody gets carried. One medic opens up the ambulance, the other walks them
// over with an arm round their back, and they climb in together.
void Rescue::help(Victim& v, Medic& a, Medic& b, double dt) {
  Ambulance& to = *van;
  const double rear = to.halfLength;
  const P step = beside(to.at(), 0, rear + 1.25);
  P handle = beside(to.at(), to.halfWidth + 0.45, rear + 0.75);
  handle.yaw = to.yaw + PI / 2;
  if (reachPost(b, handle, dt, 2.6)) {
    if (!to.doors) on.emit("door", to.at(), 0);
    to.opening = true;
  }
  b.pose = Pose::none;
  if (to.opening && v.stage != Victim::aboard) to.doors = std::min(1., to.doors + dt / 0.8);
  const auto high = [](P p, double y) { return T::Vector3(p.x, y, p.z); };
  if (v.stage == Victim::walk) {
    v.t += dt;
    v.pose = Pose::limp;
    const bool there = on.walk(v, v.way, step, dt, 0.95) || (v.t > 8 && distance(v.at(), step) < 0.9) || v.t > 45;
    // Half a step behind, on the outside.
    const P near = beside(v.at(), -0.52, 0.16);
    const double left = distance(a.at(), near);
    if (left > 1.5)
      on.walk(a, a.way, near, dt, 2.2);
    else {
      const double k = std::min(1., dt * 6);
      a.x += (near.x - a.x) * k;
      a.z += (near.z - a.z) * k;
      a.yaw += angle(v.yaw - a.yaw) * k;
      a.remaining = v.remaining, a.steps = v.steps, a.progress = v.progress, a.run = false;
      a.way.reset();
    }
    a.pose = Pose::none;
    a.reach[0].reset(), a.reach[1].reset();
    if (left < 0.9) a.reach[0] = high(beside(v.at(), -0.24, -0.08), 1.02), a.reach[1] = high(beside(v.at(), 0.16, 0.15), 1.3);
    if (there) v.remaining = a.remaining = 0;
    if (there && to.doors >= 1) v.from = v.at(), v.stage = Victim::climb, v.t = 0;
  } else if (v.stage == Victim::climb) {
    v.t += dt;
    const double up = ease((v.t - 0.5) / 1.1), into = ease((v.t - 0.4) / 2.2);
    const P seat = beside(to.at(), 0, rear - 0.75), post = beside(to.at(), -0.62, rear + 1.3);
    face(v, to.yaw, dt);
    v.x = v.from.x + (seat.x - v.from.x) * into;
    v.z = v.from.z + (seat.z - v.from.z) * into;
    v.lift = 0.62 * up;
    v.duck = 0.4 * std::sin(PI * into);
    a.x += (post.x - a.x) * std::min(1., dt * 4);
    a.z += (post.z - a.z) * std::min(1., dt * 4);
    face(a, to.yaw, dt);
    a.reach[0].reset(), a.reach[1].reset();
    if (v.t < 1.7) a.reach[1] = high(beside(v.at(), -0.1, 0.16), 1.15 + v.lift);
    if (v.t > 2.4) v.hidden = true;
    if (v.t > 2.6) to.doors = std::max(0., 1 - (v.t - 2.6) / 0.7);
    if (v.t > 3.4) {
      to.doors = 0;
      to.opening = false;
      on.emit("door", to.at(), 0);
      v.stage = Victim::aboard;
      v.car->empty = true;
      patient.reset();
    }
  }
}
// A look at the player as well, at the other window from the police.
bool Rescue::examine(Medic& m, double dt) {
  const Player player = on.player();
  const P car{player.car.x, player.car.z, player.car.yaw}, at = player.walker ? player.walker->at() : car;
  if (!player.still || distance(at, van->at()) > 60 || (check->late += dt) > 40) {
    check.reset();
    m.talking = false;
    return false;
  }
  P post = player.walker ? beside(at, 0.45, -1) : beside(car, laneSign * 1.5, 0.1);
  post.yaw = bearing(post, at);
  m.reach[0].reset(), m.reach[1].reset();
  m.pose = Pose::none;
  if (!reachPost(m, post, dt, 2.6)) return true;
  if (!check->t) on.emit("examine", at, check->closing);
  check->t += dt;
  m.talking = check->t < 5;
  if (check->t > 5.6) check.reset();
  return true;
}
void Rescue::update(double dt) {
  const auto tidy = [&] { victims = util::filter(victims, [](auto& v) { return v->stage != Victim::gone; }); };
  const Player player = on.player();
  const P car{player.car.x, player.car.z, player.car.yaw}, focus = player.walker ? player.walker->at() : car;
  for (auto& o : victims) {
    Victim& v = *o;
    // Out of sight their car gets towed away.
    if (distance(v.car->at(), focus) > FAR_OFF && v.stage != Victim::aboard)
      discharge(v);
    else if (v.stage == Victim::inside || v.stage == Victim::out)
      getOut(v, dt);
    else if (v.stage == Victim::shaken && patient != o)
      cope(v, dt);
    else if (v.stage == Victim::up || v.stage == Victim::home)
      goHome(v, dt);
    if (v.stage != Victim::gone) v.car->stalled = std::max(v.car->stalled, 2.);
  }
  tidy();
  if (patient && !util::has(victims, patient)) patient.reset();
  if (!van) {
    const auto* open = util::find(victims, [](auto& v) { return !v->claimed && v->stage != Victim::up && v->stage != Victim::home; });
    if (!open && !check) return;
    if ((called += dt) < 1.6) return;
    called = 0;
    dispatch(open ? (*open)->car->at() : car);
    if (!van) check.reset();
    return;
  }
  Ambulance& v = *van;
  if (v.stage == Ambulance::coming) {
    drive(dt);
    // With no way through, they walk the rest.
    if (v.goal - v.s < 0.6 || v.still > 3) {
      v.stage = Ambulance::there;
      v.t = v.speed = 0;
      v.siren = false;
      for (auto& o : victims)
        if (o->claimed && o->stage == Victim::shaken) o->claimed = false;
    }
  } else if (v.stage == Ambulance::there)
    crew(dt);
  else {
    v.t += dt;
    // Blocked in for good: back out the way it came.
    if (v.still > 7) v.stage = Ambulance::reversing;
    if (v.stage == Ambulance::reversing) {
      v.s = std::max(0., v.s - 8 * dt);
      put();
    } else if (v.t > 1)
      drive(dt);
  }
  const double away = distance(v.at(), focus);
  if (away > (v.stage == Ambulance::coming ? 600 : 330) || (v.stage == Ambulance::leaving && v.s >= v.path.length - 1) || (v.stage == Ambulance::reversing && !v.s)) {
    for (auto& o : victims)
      if (o->stage == Victim::aboard) discharge(*o);
    tidy();
    medics.clear();
    van.reset();
    patient.reset();
  }
}
