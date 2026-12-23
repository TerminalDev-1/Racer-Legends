#include "patrol.hpp"
#include "network.hpp"
#include "world.hpp"

constexpr double PATIENCE = 4, // seconds over the limit before anybody minds
    EASING = 4,                // extra seconds to slow down where the limit drops
    REPEAT = 18,               // seconds over the limit before the next fine
    MPH = 0.44704;
static std::string inZone(double limit) { return (limit == 80 ? "an " : "a ") + std::to_string(int(limit)) + " zone"; }
static bool upright(double yaw) { return std::abs(std::cos(yaw)) > 0.7; }

Patrol::Patrol(Ledger& l, Setup setup) : ledger(l), on(std::move(setup)) {
  cases.open();
  reset();
}
void Patrol::announce(const std::string& text) { message = text, messageTime = 5; }
UnitRef Patrol::cruiser(P at) {
  auto u = std::make_shared<Unit>();
  u->id = -1 - ids++;
  u->police = u->active = true;
  u->move(at);
  u->vertical = upright(at.yaw);
  return u;
}
void Patrol::reset() {
  posts.clear();
  if (on.speedChecks)
    for (P p : {P{120, -53, 0}, P{360, -654, PI}, P{600, -1500, 0}, P{480, 424, PI}, P{240, -1130, 0}, P{2640 + SHIFT, -1740, PI}, P{4440 + SHIFT, 60, 0}, P{960, -414, 0},
                P{1200, 520, PI}}) {
      if (!district(p.x, p.z)) continue;
      P at = beside(p, laneSign * 7.65, 0);
      at.yaw = p.yaw;
      Post post{cruiser(at), at};
      post.unit->id = -200 - int(posts.size());
      post.unit->active = false;
      posts.push_back(post);
    }
  phase = Phase::clear;
  stage = Stage::none;
  over = overTotal = slow = far = elapsed = chased = limit = former = easing = travel = mph = backup = messageTime = 0;
  cooldown = on.wanted ? 12 : 0; // a head start
  trail.clear(), units.clear(), props.clear(), wrecks.clear(), leaving.clear();
  calls = range = ids = 0;
  plan.reset(), strip.reset(), wreck.reset(), pending.reset(), boarding.reset(), episode.reset();
  flat = false;
  message.clear();
}
std::vector<Car*> Patrol::streetCars() const {
  std::vector<Car*> list;
  for (auto* from : {&units, &props, &wrecks})
    for (auto& u : *from) list.push_back(u.get());
  for (auto& l : leaving) list.push_back(l.unit.get());
  for (auto& p : posts)
    if (!p.away) list.push_back(p.unit.get());
  return list;
}
std::optional<Unit> Patrol::leavePost(const std::function<bool(P)>& sees) {
  for (auto& p : posts)
    if (!p.away && sees(p.unit->at())) {
      p.away = true;
      return *p.unit;
    }
  return std::nullopt;
}

// ---- The path of the player --------------------------------------------------------
// Cruisers follow the actual path taken around corners. Distance along the
// trail is independent of the frame rate and the player's speed.
void Patrol::record() {
  const P me{car.x, car.z, car.yaw};
  // Backing up rolls the trail back in, so cruisers stay behind the car.
  while (trail.size() > 1 && relative(me, trail.back()).ahead > 0.4 && distance(me, trail.back()) < 3) {
    trail.pop_back();
    travel = trail.back().s;
  }
  if (!trail.empty()) {
    const double delta = distance(me, trail.back());
    if (delta < 0.75) return;
    travel += delta;
  }
  trail.push_back({car.x, car.z, car.yaw, travel});
  while (trail.size() > 2 && travel - trail[1].s > 450) trail.pop_front();
}
// Where the trail puts a cruiser `s` metres along it, `lane` to the side.
P Patrol::spot(double s, double lane) const {
  size_t i = 0;
  while (i + 1 < trail.size() && trail[i].s < s) i++;
  const Point &b = trail[i], &a = trail[i ? i - 1 : 0];
  const double t = std::min(1., (s - a.s) / (b.s - a.s ? b.s - a.s : 1));
  const P at{a.x + t * (b.x - a.x), a.z + t * (b.z - a.z), a.yaw + t * angle(b.yaw - a.yaw)};
  // Past the end of the trail a cruiser is in front of the player.
  P to = beside(at, lane, std::min(0., travel - s));
  // Stay on the same carriageway when following a bend or a narrow slip road.
  if (at.x > 728 && !district(at.x, at.z)) {
    const Link* edge = segment(at.x, at.z);
    const Link& trunk = edge && !edge->name.empty() ? *edge : motorway();
    if (!road(to.x, to.z) || (divided(at.x, trunk) && (to.z - trunk.at(to.x)) * (at.z - trunk.at(at.x)) < 0)) to = {at.x, at.z};
  }
  to.yaw = at.yaw;
  return to;
}
static P behind(const P& p, double by) {
  P q = beside(p, 0, by);
  q.yaw = p.yaw;
  return q;
}
void Patrol::add(double gap, double lane) {
  auto extend = [&](double by) {
    const Point first = trail.front();
    const P p = behind(first, by);
    trail.push_front({p.x, p.z, p.yaw, first.s - by});
  };
  // With no road behind the player yet, assume it is straight.
  if (travel - trail.front().s < gap) extend(gap);
  auto u = cruiser({});
  u->offset = lane;
  u->along = std::max(trail.front().s, travel - gap);
  u->speed = 13;
  place(*u);
  // Not inside a car that is already on the trail.
  const auto others = streetCars();
  for (int i = 0; i < 12 && (clearance(*u, car) < 0.05 || util::some(others, [&](Car* o) { return clearance(*u, *o) < 0.05; })); i++) {
    u->along -= 5.2;
    if (u->along < trail.front().s) extend(trail.front().s - u->along);
    place(*u);
  }
  units.push_back(u);
}
// `dt` is given while a cruiser is really driving in a chase. Without it the
// cruiser is put exactly where the trail says, as on a stop.
void Patrol::place(Unit& u, double dt) {
  if (!u.free) {
    const P goal = spot(u.along, u.offset);
    if (dt && u.driven)
      motor(u, goal, dt);
    else
      u.move(goal);
  }
  u.vertical = upright(u.yaw);
}
// It turns no tighter than a car can, speeds up and brakes like one, and goes
// where the trail goes by aiming a little way along it. Knocked off its line, it
// drives back instead of jumping.
void Patrol::motor(Unit& u, P goal, double dt) {
  // In front of the player it only knows which way the player was going. If they
  // turn off, it cannot turn with them: it overshoots and brakes.
  if (u.along > travel + 1 && std::abs(angle(car.yaw - u.yaw)) > 0.55) {
    if (plan && plan->name == "box_in" && !units.empty() && &u == units[0].get()) settle(false);
    u.free = true;
    u.drift = 0;
    u.speed = util::orElse(u.v, u.speed);
    return;
  }
  const double was = util::orElse(u.v, u.speed);
  if (u.stun > 0) {
    u.v = std::max(0., was - 30 * dt);
    return u.move(beside(u.at(), 0, -u.v * dt));
  }
  const P look = spot(std::min(u.along + 4 + was * 0.35, std::max(u.along, travel + 2)), u.offset);
  const double dx = look.x - u.x, dz = look.z - u.z;
  // Lined up with the goal itself once there, otherwise at the look-ahead point.
  const double want = std::hypot(dx, dz) > 0.8 ? std::atan2(-dx, -dz) : goal.yaw, error = angle(want - u.yaw), rate = std::max(1.4, was) / (5.5 + was * 0.1);
  u.yaw += util::clamp(error, -rate * dt, rate * dt);
  // Keep up with the goal: faster when behind it, slower when past it.
  const double late = relative(u.at(), goal).ahead, away = std::hypot(goal.x - u.x, goal.z - u.z);
  double target = std::max(0., std::min(u.speed * 1.3 + 8, u.speed + late * 1.6));
  if (std::abs(error) > 1.1) target = std::min(target, 5.);
  // Never into the back of the car it is chasing.
  const Seen them = relative(u.at(), {car.x, car.z});
  if (std::abs(them.right) < 2 && them.ahead > 0 && them.ahead < 25) target = std::min(target, std::max(0., mph * MPH + (them.ahead - 5.4) * 2));
  u.v = was + util::clamp(target - was, -24 * dt, 13 * dt);
  const P to = beside(u.at(), 0, -u.v * dt);
  if (road(to.x, to.z) || !road(u.x, u.z))
    u.move(to);
  else
    u.v *= 0.5;
  // A goal running away from the car comes back to it, so the chase picks up
  // from where the cruiser really is.
  if (away > 16) {
    u.along -= (away - 16) * 0.5;
    u.speed = std::min(u.speed, u.v + 6);
  }
}
// The trail point nearest a cruiser that went its own way, or nothing.
const Patrol::Point* Patrol::rejoin(const Unit& u) const {
  const Point* best = nullptr;
  double d = 45;
  for (auto& p : trail)
    if (const double e = distance(p, u.at()); e < d) d = e, best = &p;
  return best;
}

// ---- Starting ------------------------------------------------------------------------
void Patrol::start(const std::string& why, const std::string& what, double gap, UnitRef parked) {
  if (trail.empty()) record();
  phase = Phase::stop;
  reason = why;
  detail = what;
  elapsed = slow = far = chased = 0;
  cases.stops++;
  cases.save();
  if (parked) {
    parked->along = std::max(trail.front().s, travel - gap);
    size_t i = 0;
    while (i + 1 < trail.size() && trail[i].s < parked->along) i++;
    parked->offset = relative(trail[i], parked->at()).right;
    units.push_back(parked);
  } else
    add(gap, -3.1);
  on.emit("siren");
  // Nobody asks somebody in a mask to pull over.
  if (on.wanted) pursue();
}
void Patrol::pursue() {
  if (on.wanted && phase == Phase::chase) return;
  phase = Phase::chase;
  slow = far = 0;
  next = 5;
  if (units.size() == 1) add(48, 3);
  if (on.wanted && units.size() == 2) add(84, -3.1);
  on.emit("chase");
}
// The mask went past a police car, which gives chase from right where it is.
std::string Patrol::recognise(Unit seen) {
  auto u = cruiser(seen.at());
  u->speed = std::max(8., seen.speed);
  const double gap = std::max(5.5, -relative({car.x, car.z, car.yaw}, u->at()).ahead);
  if (travel - trail.front().s < gap) {
    const Point first = trail.front();
    const double more = gap + 1 - (travel - first.s);
    const P p = behind(first, more);
    trail.push_front({p.x, p.z, p.yaw, first.s - more});
  }
  start("Wanted", "Wanted by the police", gap, u);
  return "Recognised by a police car · Run";
}
std::string Patrol::checkSpeed(double dt, double allowed) {
  const P me{car.x, car.z, car.yaw};
  const int now = int(util::round(mph));
  for (size_t i = 0; i < posts.size(); i++) {
    Post& post = posts[i];
    if (post.away) {
      if (units.empty() && leaving.empty() && distance(me, post.home) > 230) {
        post.unit = cruiser(post.home);
        post.unit->active = post.away = false;
      }
      continue;
    }
    const Seen seen = relative(post.unit->at(), me);
    const bool approaching = std::abs(seen.right + laneSign * 5) < 4.1 && std::abs(angle(post.unit->yaw - car.yaw)) < 0.55;
    if (!boarding && units.empty() && approaching && seen.ahead >= -4 && seen.ahead < 18 && now > allowed && !(episode && episode->responded)) {
      boarding = Boarding{i, now, limit, travel - seen.ahead, 0, known()};
      episode = Episode{known(), true, false};
      post.unit->active = true;
      announce("Radar · " + std::to_string(now) + " mph · Officer responding");
    }
    if (!boarding || boarding->post != i) continue;
    if (!units.empty()) {
      post.unit->active = false;
      boarding.reset();
      continue;
    }
    if ((boarding->t += dt) < 0.8) continue;
    const Boarding b = *boarding;
    boarding.reset();
    post.away = true;
    const std::string where = inZone(b.limit);
    charge(b.reading > b.limit + 30 ? 60 : 25, "Speeding fine");
    if (episode) episode->fined = true;
    over = 0;
    start("Speeding", "Radar, " + std::to_string(b.reading) + " mph in " + where, std::max(0., travel - b.at), post.unit);
    if (b.repeat) pursue();
    return "Radar · " + std::to_string(b.reading) + " mph · " + (phase == Phase::chase ? "Police in pursuit" : "Pull over");
  }
  return "";
}
// Whoever was being stopped for speeding is let go.
std::string Patrol::waive() {
  over = overTotal = 0;
  episode.reset();
  if (boarding) posts[boarding->post].unit->active = false;
  boarding.reset();
  if (units.empty() || reason != "Speeding" || wreck) return "";
  settle(false, true);
  finish();
  return "Police have let you go";
}
// A red light, a stop sign or the wrong side of the road, from rules.cpp. Like
// speeding it always costs a fine, and a patrol always comes for it.
std::string Patrol::violation(const Offence& o) {
  if (stage != Stage::none || on.wanted || lenient) return "";
  if (!units.empty()) {
    // One more for the list. The people behind have other things to do.
    cases.add(o.title + " " + o.detail);
    announce(o.title + " · The police saw it");
    return message;
  }
  const std::string event = o.title + charge(o.fine, o.detail);
  if (!cooldown) start(o.title, o.detail);
  announce(event + (units.empty() ? "" : " · Pull over"));
  return message;
}
// A crash the player caused, reported by whoever saw it. It always costs a fine
// and a patrol always comes. Nothing happens for being hit.
std::string Patrol::collision(const Car* other, double speed, double closing, P at) {
  if (stage != Stage::none || (truce && units.empty())) return "";
  const bool police = other && other->police;
  const int impact = std::max(1, int(util::round(closing / MPH)));
  // A second bump in the same crash is the same crash.
  if (wreck && distance(at, wreck->at) < 45 && (!police || wreck->police)) {
    wreck->impact = std::max(wreck->impact, impact);
    return "";
  }
  cases.crashes++;
  cases.save();
  wreck = Wreck{at, police, !!other, impact};
  const std::string name = police  ? "Hit a police car"
                           : other ? "Collision"
                                   : "Crash",
                    event = name + " at " + std::to_string(impact) + " mph" + charge(police ? 80 : 40, police ? "Hitting a police car" : "Careless driving"),
                    what = std::string(police  ? "Hitting a police car"
                                       : other ? "Collision with another car"
                                               : "Crashing off the road") +
                           ", impact at " + std::to_string(impact);
  (void)speed;
  if (!units.empty()) {
    // They saw it happen. On a normal stop that is one more thing to explain.
    if (phase == Phase::stop) reason = name, detail = what;
  } else if (police || !on.crashDelay || on.nearby(at))
    start(name, what, 95);
  else
    pending = Pending{on.crashDelay, name, what};
  announce(event + (phase == Phase::stop || pending ? " · Stay at the scene" : ""));
  return message;
}
std::string Patrol::charge(double amount, const std::string& title) {
  cases.add(title);
  // Nobody sends a fine to a mask. The court collects later.
  if (on.wanted) return "";
  const double paid = ledger.ticket(amount, title);
  return paid ? " · −" + money(paid) : " · Wallet empty";
}

// ---- Driving --------------------------------------------------------------------------
void Patrol::follow(double dt) {
  const bool chase = phase == Phase::chase;
  // `catchUp` (City Chase) lets them keep up with that share of the player's
  // speed, so a fast car pulls away slowly instead of vanishing.
  const double most = chase ? std::max(top, catchUp * mph * MPH) : 34;
  const P me{car.x, car.z, car.yaw};
  const auto list = units;
  for (size_t index = 0; index < list.size(); index++) {
    Unit& u = *list[index];
    if (u.wrecked) continue;
    if (u.free) {
      // Cutting in: slide across to the player's line while braking.
      u.speed = std::max(0., u.speed - 7.5 * dt);
      const double aside = u.drift * std::min(1., dt * 1.6);
      u.drift -= aside;
      const P to = beside(u.at(), aside, -u.speed * dt);
      if (road(to.x, to.z))
        u.move(to);
      else
        u.speed = 0;
      // Once the player is past it, it joins the pursuit from behind, from the
      // nearest bit of the player's path. One that overshot drives back to it.
      const Seen seen = relative(me, u.at());
      u.loose += dt;
      // In a chase it brakes first: a car cannot turn round at speed.
      if (chase ? u.speed < 3 && u.loose > 0.8 : seen.ahead < -5) {
        const Point* back = chase ? rejoin(u) : nullptr;
        if (back || !chase) {
          u.free = false;
          u.loose = 0;
          u.offset = chase ? 0 : seen.right;
          u.along = std::max(trail.front().s, std::min(travel - 2, back ? back->s : travel + seen.ahead));
          u.v = u.speed;
        } else if (u.loose > 8 && distance(u.at(), me) > 70) {
          // Lost: it goes home, and another car is called in.
          units = util::filter(units, [&](auto& v) { return v.get() != &u; });
          u.active = false;
          leaving.push_back({list[index], 2});
          call(1, 6);
          continue;
        }
      }
      place(u);
      continue;
    }
    u.driven = chase;
    if (u.stun > 0) {
      u.stun -= dt;
      u.speed = 0;
      place(u, dt);
      continue;
    }
    // On a stop the cruiser parks behind; in a chase the two flank the car.
    const double keep = util::orElse(u.hold, chase ? 4.5 + double(index) * 2.5 : 8.4);
    // On the way to a crash, pull out around whatever is in the way.
    if (wreck && !chase && u.blocked > 0.5) {
      u.detour = u.detour ? -u.detour : -laneSign * 3.2;
      u.blocked = 0;
    }
    if (travel - u.along < 13) u.detour = 0;
    const double flank = index ? 3 : -3.1;
    // Stuck behind somebody in a chase: go round them on the other side.
    if (chase && u.blocked > 0.5 && u.dodge <= 0) {
      u.dodge = 3;
      u.swap = util::orElse(u.want, flank) > 0 ? -3.1 : 3;
      u.blocked = 0;
    }
    if (u.dodge > 0) u.dodge -= dt;
    const double lane = u.dodge > 0 ? u.swap : util::orElse(u.want, chase ? flank : u.detour ? u.detour : laneSign * 0.3), gap = travel - u.along;
    const double desired = std::min(most, std::max(0., mph * MPH + (gap - keep) * 0.92));
    u.speed = std::max(u.speed - 14 * dt, std::min(desired, u.speed + dt * 11));
    u.along += std::min(std::max(0., gap - keep + 1), u.speed * dt);
    // A player backing up pushes the cruiser behind them back as well.
    if (!chase && travel - u.along < 6.6) u.along = travel - 6.6;
    u.offset += (lane - u.offset) * std::min(1., dt * 1.5) * std::max(u.detour || u.dodge > 0 ? 0.5 : 0, std::min(1., u.speed / 4));
    place(u, dt);
  }
  if (units.empty()) return;
  const Unit& first = *units[0];
  range = int(first.free ? util::round(distance(first.at(), me)) : std::max(0., util::round(travel - first.along)));
}
// The player hit a cruiser. A knock stuns it for a moment; a hard one, or enough
// knocks, wrecks it.
bool Patrol::rammed(Car* c, double closing) {
  for (auto& u : units) {
    if (u.get() != c || u->wrecked) continue;
    u->health -= closing / 15;
    u->stun = std::min(2.4, 0.5 + closing * 0.11);
    u->speed = u->v = 0;
    if (closing < 12 && u->health > 0) return false;
    disable(UnitRef(u));
    return true;
  }
  return false;
}
void Patrol::disable(const UnitRef& u) {
  const bool first = u == units[0];
  units = util::filter(units, [&](auto& v) { return v != u; });
  if (first && plan) settle(false, true);
  u->wrecked = true;
  u->active = u->free = u->driven = false;
  u->speed = u->v = 0;
  u->hold = u->want = UNSET;
  wrecks.push_back(u);
  on.emit("wrecked");
  // Every car taken out of a chase is replaced, a little later.
  if (phase == Phase::chase) call(1, units.empty() ? 4 : 7);
  announce("Cruiser wrecked");
}
// Ask for `count` more cars, the first in `delay` seconds.
void Patrol::call(int count, double delay) {
  calls += count;
  backup = backup > 0 ? std::min(backup, delay) : delay;
}
// Cars that were called in arrive from behind, along the player's path.
void Patrol::reinforce(double dt) {
  if (!calls || phase != Phase::chase) return;
  if ((backup -= dt) > 0) return;
  add(util::clamp(std::min(travel - trail.front().s - 4, 90.), 70, 90), units.size() % 2 ? 3 : -3.1);
  calls--;
  backup = 6;
}
// Wrecks are left behind once nobody can see them.
void Patrol::tidy() {
  wrecks = util::filter(wrecks, [&](auto& u) { return distance(u->at(), {car.x, car.z}) < 160; });
}

// ---- The end of it ----------------------------------------------------------------------
void Patrol::finish() {
  wreck.reset(), pending.reset();
  for (auto& p : posts) p.unit->active = false;
  for (auto& u : units) {
    u->active = false;
    leaving.push_back({u, 0});
  }
  units.clear();
  calls = 0;
  backup = 0;
  release(4);
  stage = Stage::none;
  plan.reset(), strip.reset();
  flat = false;
  phase = Phase::clear;
  cooldown = 20;
  on.emit("clear");
}
// Parked cruisers leave one after another, nearest to the left first.
void Patrol::release(double delay) {
  double i = 0;
  for (auto it = props.rbegin(); it != props.rend(); ++it) {
    (*it)->active = false;
    leaving.push_back({*it, -delay - i++ * 2.5});
  }
  props.clear();
}
void Patrol::depart(double dt) {
  const P me{car.x, car.z, car.yaw};
  leaving = util::filter(leaving, [&](const Leaving& gone) {
    Leaving& l = const_cast<Leaving&>(gone);
    Unit& u = *l.unit;
    l.t += dt;
    if (l.t > 22) return false;
    if (l.t > 1.2) {
      // Pull out past the player, then away down the street.
      u.speed = std::min(u.turn ? 5. : 17., u.speed + 4 * dt);
      if (u.turn && relative(*u.turn, u.at()).right < 0.6) {
        // From across the road, round into the opposite lanes.
        const double left = angle(u.turn->yaw + PI - u.yaw);
        u.yaw += util::sign(left) * std::min(std::abs(left), u.speed / 4.6 * dt);
        u.vertical = upright(u.yaw);
        if (std::abs(left) < 0.02) u.turn.reset();
      }
      const Seen seen = relative(u.at(), me);
      const bool around = !u.turn && seen.ahead > -4 && seen.ahead < 22 && std::abs(seen.right) < 2.9;
      const P to = beside(u.at(), around ? (seen.right > 0 ? -1 : 1) * 3.2 * dt : 0, around && seen.ahead > 0 && seen.ahead < 6 ? 0 : -u.speed * dt);
      if (!road(to.x, to.z)) return distance(u.at(), me) < 45;
      u.move(to);
    }
    return distance(u.at(), me) < 95;
  });
}
std::string Patrol::bust() {
  settle(true);
  cases.busts++;
  cases.save();
  if (on.arcade) {
    // City Chase says how long the run lasted instead.
    on.emit("bust");
    finish();
    return "";
  }
  const std::string event = "Busted" + charge(45, "Failure to stop");
  stage = Stage::out;
  sceneTime = 0;
  sceneChased = true;
  scene = {car.x, car.z, car.yaw};
  for (auto& u : units) u->speed = 0;
  on.emit("bust");
  return event;
}
std::string Patrol::escape() {
  settle(false);
  cases.escapes++;
  cases.add("Evading police");
  finish();
  on.emit("lost");
  return "Police lost you";
}
// The officer looks you up. What happens next depends on your record, and on
// whether they had to chase you.
std::string Patrol::talk(double dt) {
  sceneTime += dt;
  if (stage == Stage::out) {
    if (sceneTime > 1.6) stage = Stage::talk, sceneTime = 0;
    return "";
  }
  if (sceneTime < 3.4) return "";
  if (on.wanted || sceneChased || cases.weight() >= 8) {
    stage = Stage::ride;
    sceneTime = 0;
    nights = cases.nights();
    on.emit("arrest");
    return "Under arrest";
  }
  std::string event = "Check complete · Free to go";
  // The first time, a few miles an hour over the limit are forgiven.
  int fast = 0, zone = 0;
  const size_t at = detail.find(", ");
  if (at != std::string::npos) fast = std::atoi(detail.c_str() + at + 2);
  if (const size_t in = detail.rfind(" in a"); in != std::string::npos) zone = std::atoi(detail.c_str() + detail.find_first_of("0123456789", in));
  if (reason == "Speeding" && cases.stops <= 1 && zone && fast <= zone + 15) {
    event = "Warning given · Free to go";
    if (ledger.forgive("Speeding fine")) cases.drop("speeding"), event = "Warning given · Fine cancelled";
  } else if (wreck)
    event = "Details taken · Free to go";
  finish();
  return event;
}
// Dark, a night in a cell and a morning in court. Then back to the car.
std::string Patrol::detain(double dt) {
  sceneTime += dt;
  if (stage == Stage::ride) {
    if (sceneTime < 3.6) return "";
    stage = Stage::free;
    sceneTime = 0;
    on.emit("free");
    return "";
  }
  if (sceneTime < 0.9) return "";
  const double paid = ledger.ticket(cases.fines(), "Court fine");
  cases.docket.clear();
  cases.trials++;
  finish();
  // They are long gone by the time the player is back on the street.
  leaving.clear();
  cooldown = 45;
  cases.save();
  return nightsIn(nights) + " in a cell" + (paid ? " · Court fine −" + money(paid) : " · Nothing left to pay with");
}

// ---- Tactics ------------------------------------------------------------------------------
// A clear stretch of road ahead in the direction of travel, mid-block.
std::optional<Patrol::Ahead> Patrol::ahead(double from, double to) const {
  if (car.x > 728 && !district(car.x, car.z)) {
    const Link* edge = segment(car.x, car.z);
    const double dir = -util::sign(std::sin(car.yaw));
    if (!edge || edge->dir || !dir || from > to) return std::nullopt;
    const double x = car.x + dir * from;
    if (!divided(x, *edge) || !divided(car.x, *edge)) return std::nullopt;
    return Ahead{{x, edge->at(x) + dir * laneSign * edge->lanes[0], std::atan2(-dir, edge->at(x) - edge->at(x + dir))},
                 laneSign * edge->lanes[0] - (car.z - edge->at(car.x)) * dir};
  }
  const double yaw = util::round(car.yaw / (PI / 2)) * PI / 2;
  if (std::abs(angle(car.yaw - yaw)) > 0.2) return std::nullopt;
  const bool vertical = upright(yaw);
  const double center = vertical ? (snap(car.x) - car.x) * std::cos(yaw) : -(snap(car.z) - car.z) * std::sin(yaw);
  if (std::abs(center) > 8) return std::nullopt;
  for (double d = from; d <= to; d += 5) {
    P p = beside({car.x, car.z, yaw}, center, -d);
    const double along = vertical ? p.z : p.x;
    p.yaw = yaw;
    if (road(p.x, p.z) && std::abs(along - snap(along)) > 24) return Ahead{p, center};
  }
  return std::nullopt;
}
std::vector<std::string> Patrol::options() const {
  std::vector<std::string> list;
  if (units.empty()) return list;
  const bool close = range < 18 && !units[0]->free;
  if (mph > 30) {
    if (ahead(reach(), 300)) list = {"spike_strip", "roadblock"};
    if (close && mph < 115) list.push_back("pit_maneuver");
  }
  if (close && mph > 14 && mph < 95) list.push_back("box_in");
  return list;
}
void Patrol::launch(const std::string& name) {
  plan = Plan{name};
  auto park = [&](P at, double yaw) {
    at.yaw = yaw;
    auto u = cruiser(at);
    props.push_back(u);
    return u;
  };
  if (name == "spike_strip") {
    const auto p = ahead(reach(), 300);
    if (!p) return plan.reset();
    // Across the lane being driven in. Changing lanes gets around it.
    P at = beside(p->at, -p->center, 0);
    at.yaw = p->at.yaw;
    strip = Strip{at, 2.6};
    park(beside(p->at, laneSign * 5.9, 9), p->at.yaw);
  } else if (name == "roadblock") {
    auto p = ahead(std::max(125., reach()), 320);
    if (!p) p = ahead(reach(), 300);
    if (!p) return plan.reset();
    plan->at = p->at;
    // Two cruisers nose to tail. The far lane stays open for a good driver.
    for (double side : Each{5.1, 0.2}) park(beside(p->at, laneSign * side, 0), p->at.yaw + PI / 2)->turn = p->at;
  }
  on.emit(name);
}
// Record how it went, so dispatch knows better next time.
void Patrol::settle(bool worked, bool cancelled) {
  if (!plan) return;
  if (!cancelled) cases.note(plan->name, worked);
  for (auto& u : units) u->hold = u->want = UNSET;
  plan.reset();
  strip.reset();
  if (!worked) release(0);
  next = worked ? 9 : 5;
}
void Patrol::tactics(double dt) {
  if (!plan) {
    if ((next -= dt) > 0) return;
    const auto ready = options();
    if (ready.empty()) {
      next = 1;
      return;
    }
    launch(cases.best(cases.sensible(ready)));
    if (!plan) next = 1;
    return;
  }
  const P me{car.x, car.z, car.yaw};
  plan->t += dt;
  Unit& u = *units[0];
  if (plan->name == "spike_strip") {
    const Seen seen = relative(strip->at, me);
    if (seen.ahead > 0.5) {
      const bool hit = std::abs(seen.right) < strip->half + 0.85 && seen.ahead < 30;
      if (hit) {
        flat = true;
        on.emit("flat");
        announce("Tyres blown · Spike strip");
      }
      settle(hit);
    } else if (plan->t > 16 || std::abs(seen.right) > 30)
      settle(false);
  } else if (plan->name == "roadblock") {
    const Seen seen = relative(plan->at, me);
    if (mph < 6 && seen.ahead > -30 && seen.ahead < 4)
      settle(true);
    else if (seen.ahead > 4 || plan->t > 20 || std::abs(seen.right) > 30)
      settle(false);
  } else if (plan->name == "pit_maneuver") {
    if (plan->stage == 0) {
      u.hold = 4.45;
      u.want = -2.24;
      if (travel - u.along < 4.8 && clearance(u, car) < 0.2 && plan->t > 1.3) {
        plan->stage = 1;
        plan->t = 0;
        on.emit("pit");
      } else if (plan->t > 7)
        settle(false);
    } else if (mph < 14)
      settle(true);
    else if (plan->t > 4)
      settle(false);
  } else if (plan->stage == 0) { // box in
    u.hold = -9;
    u.want = -3.3;
    if (travel - u.along < -7.5) {
      // In front: cut across and brake on its own path from here.
      plan->stage = 1;
      plan->t = 0;
      u.free = true;
      u.loose = 0;
      u.drift = -u.offset;
      u.speed = std::max(u.speed, mph * MPH);
    } else if (plan->t > 9)
      settle(false);
  } else if (mph < 4)
    settle(true);
  else if (relative(me, u.at()).ahead < -1 || plan->t > 9)
    settle(false);
}

// ---- Every frame ---------------------------------------------------------------------------
std::string Patrol::update(double dt, const Body& player, double speed) {
  struct Old {
    P at;
    double along, offset;
  };
  std::map<const Unit*, Old> previous;
  auto all = [&] {
    std::vector<UnitRef> list;
    for (auto* from : {&units, &props, &wrecks}) util::append(list, *from);
    for (auto& l : leaving) list.push_back(l.unit);
    return list;
  };
  for (auto& u : all()) previous[u.get()] = {u->at(), u->along, u->offset};
  car = player;
  mph = speed;
  const std::string event = advance(dt);
  // Each moving car reserves its old position until its turn. This also protects
  // the player when braking, reversing or cutting across a bend.
  std::vector<const Body*> settled{&car};
  for (Car* c : on.traffic()) settled.push_back(c);
  for (auto& p : posts)
    if (!p.away) settled.push_back(p.unit.get());
  const auto cars = all();
  std::vector<Body> old(cars.size());
  std::vector<char> done(cars.size());
  for (size_t i = 0; i < cars.size(); i++) {
    old[i] = *cars[i];
    if (auto it = previous.find(cars[i].get()); it != previous.end()) old[i].x = it->second.at.x, old[i].z = it->second.at.z, old[i].yaw = it->second.at.yaw;
  }
  for (size_t i = 0; i < cars.size(); i++) {
    Unit& u = *cars[i];
    done[i] = 1;
    const auto it = previous.find(&u);
    if (it != previous.end()) {
      const Old& was = it->second;
      if (was.at.x != u.x || was.at.z != u.z || was.at.yaw != u.yaw) {
        auto others = settled;
        for (size_t k = 0; k < cars.size(); k++)
          if (!done[k]) others.push_back(&old[k]);
        const auto hit = sweep(was.at, u.at(), others);
        const double t = std::min(hit ? hit->fraction : 1, (std::max(u.speed, 12.) + 5) * dt / std::max(0.001, distance(was.at, u.at())));
        if (t < 1) {
          u.move(between(was.at, u.at(), t));
          u.along = was.along + (u.along - was.along) * t;
          u.offset = was.offset + (u.offset - was.offset) * t;
          // A driving cruiser that touches something drops to its speed instead
          // of stopping dead.
          if (hit && u.driven)
            u.speed = u.v = std::min({util::orElse(u.v, u.speed), u.speed, mph * MPH});
          else if (hit)
            u.speed = 0;
          u.blocked = hit ? u.blocked + dt : 0;
          u.vertical = upright(u.yaw);
        }
      }
    }
    settled.push_back(&u);
  }
  return event;
}
std::string Patrol::advance(double dt) {
  if (custody()) {
    messageTime = 0;
    const std::string event = detain(dt);
    if (!event.empty()) announce(event);
    return event;
  }
  messageTime -= dt;
  cooldown = std::max(0., cooldown - dt);
  record();
  depart(dt);
  tidy();
  reinforce(dt);
  if (pending && units.empty() && stage == Stage::none && (pending->t -= dt) <= 0) {
    const Pending p = *pending;
    pending.reset();
    start(p.name, p.detail, 115);
  }
  std::string event;
  auto take = [&](const std::string& s) {
    if (!s.empty()) event = s;
  };
  const P me{car.x, car.z, car.yaw};
  const double posted = limitAt(me);
  if (posted < limit) {
    former = easing > 0 ? std::max(former, limit) : limit;
    easing = EASING;
  }
  limit = posted;
  easing -= dt;
  // Judged by the number on the dashboard, so exactly at the limit is fine.
  const double allowed = easing > 0 ? std::max(former, limit) : limit;
  const int now = int(util::round(mph));
  if (on.wanted) {
    // No tickets for somebody without a face. Every police car is enough.
    if (units.empty() && stage == Stage::none && !cooldown && !lenient && !truce)
      if (const auto seen = on.sighted(me)) take(recognise(*seen));
  } else if (lenient)
    take(waive());
  else if (on.speedChecks)
    take(checkSpeed(dt, allowed));
  if (on.wanted || lenient || now <= allowed || !on.speedChecks) {
    over = overTotal = 0;
    episode.reset();
  } else {
    // Snapshot the record before issuing a fine. Escaping while still over the
    // limit cannot cause another dispatch for the same continuous run.
    if (!episode) episode = Episode{known(), !units.empty(), false};
    const std::string reading = std::to_string(now) + " mph";
    if (episode->repeat && !episode->responded && units.empty() && on.nearby(me)) {
      episode->responded = true;
      start("Speeding", "Speeding, " + reading + " in " + inZone(limit));
      pursue();
      event = "Recognised by a patrol · Police in pursuit";
    }
    const bool first = overTotal < PATIENCE;
    overTotal += dt;
    over += dt;
    if (!boarding && (first && !episode->fined ? overTotal >= PATIENCE : over >= REPEAT)) {
      over = 0;
      event = "Speeding · " + reading + charge(mph > limit + 30 ? 60 : 25, "Speeding fine");
      if (!episode->repeat && !episode->responded && units.empty() && !cooldown) {
        episode->responded = true;
        start("Speeding", "Speeding, " + reading + " in " + inZone(limit));
      }
    }
  }
  if (!units.empty()) take(enforce(dt));
  // Every cruiser wrecked and nobody else on the way: they lost you.
  else if (phase == Phase::chase && !calls && stage == Stage::none)
    event = escape();
  if (!event.empty()) announce(event);
  return event;
}
std::string Patrol::enforce(double dt) {
  const P me{car.x, car.z, car.yaw};
  if (stage != Stage::none) {
    // Driving off, or there is a police car right behind.
    if ((distance(scene, me) <= 7 || mph <= 5) && relative({scene.x, scene.z, car.yaw}, me).ahead >= -2.6) return talk(dt);
    stage = Stage::none;
    detail = "Driving off during a stop";
    pursue();
    return "Fleeing the stop · Police in pursuit";
  }
  if (phase == Phase::chase) chased += dt;
  follow(dt);
  if (units.empty()) return "";
  elapsed += dt;
  if (phase == Phase::chase) tactics(dt);
  double closest = INF;
  for (auto* from : {&units, &props})
    for (auto& u : *from) closest = std::min(closest, distance(u->at(), me));
  slow = mph < 2 && closest < (wreck && elapsed > 18 ? 75 : 24) ? slow + dt : 0;
  if (phase == Phase::stop) {
    if (slow > 1) {
      stage = Stage::out;
      sceneTime = 0;
      sceneChased = false;
      scene = me;
      slow = 0;
      for (auto& u : units) u->speed = 0;
    } else if (wreck && distance(me, wreck->at) > 60) {
      detail = "Leaving the scene of a crash";
      const std::string fine = charge(60, "Leaving the scene");
      pursue();
      return "Left the scene of a crash" + fine + " · Police in pursuit";
    } else if (!wreck && elapsed >= 9 && mph > 8) {
      detail = "Failing to stop, long chase";
      pursue();
      return "Failing to stop · Police in pursuit";
    }
    return "";
  }
  far = range > lead() ? far + dt : 0;
  if (far > 5) return escape();
  if (slow >= 3) return bust();
  return "";
}
std::string Patrol::instruction() const {
  if (custody()) return "";
  if (units.empty() && pending) return pending->name + " · Police on the way · " + std::to_string(int(std::ceil(pending->t))) + "s";
  if (units.empty()) return messageTime > 0 ? message : "";
  if (stage == Stage::talk) return "The officer is checking your record";
  if (messageTime > 2 && util::some(Words{"Radar", "Recognised", "Busted", "Tyres", "Hit a", "Collision", "Crash", "Left"}, [&](auto* w) { return message.rfind(w, 0) == 0; }))
    return message;
  if (stage == Stage::out) return "Stay put · Officer approaching";
  // Steps of five keep the readout calm while the gap closes.
  const std::string gap = std::to_string(range > 10 ? int(util::round(range / 5.)) * 5 : range) + " m";
  if (phase == Phase::stop) return reason + (wreck ? " · Stay at the scene · " : " · Pull over · ") + gap;
  if (slow > 0) return "Hold still · " + std::to_string(int(std::ceil(3 - slow))) + "s";
  const std::string now = plan ? plan->name : "";
  return (now == "spike_strip"    ? "Spikes ahead · Change lanes"
          : now == "roadblock"    ? "Roadblock ahead"
          : now == "pit_maneuver" ? "Ramming · Speed up"
          : now == "box_in"       ? "Boxing you in"
                                  : "Pursuit · Stop now or outrun them") +
         (" · " + gap);
}
