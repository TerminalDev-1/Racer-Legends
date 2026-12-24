// Port of the part of patrol.js that happens outside the cars: officers at a
// window, on the run and in a gunfight, and everything from the handcuffs to the
// day somebody walks free.
#include "network.hpp"
#include "patrol.hpp"
#include "world.hpp"

// Nights in jail run faster than the street: two seconds an hour, and you can
// sleep through them. The first one starts at 20:00, and 08:00 ends each.
constexpr double HOUR = 2, BOOKED = 20, WAKE = 8, BAIL = 60; // for every night that is left
static double ease(double at, double from, double to) {
  const double t = util::clamp((at - from) / (to - from), 0, 1);
  return t * t * (3 - 2 * t);
}

// ---- Wrecked cruisers ---------------------------------------------------------------
OfficerRef Patrol::recruit(const UnitRef& u, int side, P at) {
  auto o = std::make_shared<Officer>();
  o->unit = u;
  o->side = side;
  o->x = at.x, o->z = at.z, o->yaw = at.yaw;
  return o;
}
// A cruiser that drives past officers waiting at the roadside stops for them.
void Patrol::spotCrew(Unit& u) {
  if (u.lifted) return;
  const auto* near = util::find(stranded, [&](auto& o) { return o->stage != Officer::Stranded::run && distance(o->at(), u.at()) < 11; });
  if (!near) return;
  // Both officers of that wreck: nobody is left behind.
  const UnitRef theirs = (*near)->unit;
  const auto crew = util::filter(stranded, [&](auto& o) { return o->unit == theirs && distance(o->at(), u.at()) < 45; });
  for (auto& o : crew) o->stage = Officer::Stranded::wait;
  u.lift = Unit::Lift{crew};
}
void Patrol::board(Unit& u, double dt) {
  auto& lift = *u.lift;
  lift.t += dt;
  if (util::orElse(u.v, 0) > 1.2 && lift.t < 6) return;
  const auto crew = lift.crew;
  lift.crew.clear();
  for (auto& o : crew) {
    if (!walk(*o, beside(u.at(), o->side * 1.5, -0.2), dt, 4.4) && lift.t < 12) {
      lift.crew.push_back(o);
      continue;
    }
    tell("door", {o->at()});
    stranded = util::filter(stranded, [&](auto& x) { return x != o; });
  }
  if (!lift.crew.empty()) return;
  u.lift.reset();
  u.lifted = true;
  announce("Officers picked up · Back in the chase");
}
// What the officers of a wrecked cruiser do. They run at a car that is slow
// enough to catch, give up on one that gets away, radio it in and wait at the
// roadside for a lift.
std::string Patrol::strand(double dt) {
  using Stage = Officer::Stranded;
  if (walker && phase == Phase::chase && !stranded.empty() && !scene) {
    // On foot, they join the foot chase with their own car as the one they will
    // put the suspect in.
    for (auto& o : stranded) {
      o->unit->left = false;
      o->pose = Pose::none;
      if (!util::has(units, o->unit)) units.push_back(o->unit);
      officers.push_back(o);
    }
    stranded.clear();
    return "";
  }
  const P me = this->me();
  OfficerRef close;
  for (auto& ref : stranded) {
    Officer& o = *ref;
    o.t += dt;
    const P door = beside(me, o.side * 1.6, -0.4);
    const double away = distance(o.at(), me);
    if (o.stage == Stage::run) {
      o.pose = Pose::none;
      if (phase == Phase::chase && mph < 9 && away < 45) {
        walk(o, door, dt, mph < 2 ? 5 : 4.2);
        if (distance(o.at(), door) < 1.1 && mph < 2) close = ref;
        o.t = std::min(o.t, 1.);
      } else {
        o.remaining = 0;
        o.yaw += angle(bearing(o.at(), me) - o.yaw) * std::min(1., dt * 4);
        if (o.t > 2.5) o.stage = Stage::radio, o.t = 0;
      }
    } else if (o.stage == Stage::radio) {
      if (o.side > 0 && o.pose != Pose::phone) tell("radio", {o.at()});
      o.remaining = 0;
      o.pose = o.side > 0 ? Pose::phone : Pose::none;
      if (o.t > 2.5) o.stage = Stage::wait, o.t = 0;
    } else {
      o.pose = Pose::waiting;
      o.remaining = 0;
      if (phase == Phase::chase && mph < 2 && away < 14) o.stage = Stage::run;
    }
  }
  slowFoot = close ? slowFoot + dt : 0;
  if (!close || slowFoot <= 0.8 || phase != Phase::chase) return "";
  slowFoot = 0;
  // The arrest is made with the car they came in, wrecked or not.
  const UnitRef theirs = close->unit;
  units.insert(units.begin(), theirs);
  for (auto& o : stranded)
    if (o->unit == theirs) o->pose = Pose::none, officers.push_back(o);
  stranded = util::filter(stranded, [&](auto& o) { return o->unit != theirs; });
  return bust();
}

// ---- Officers on foot ------------------------------------------------------------------
// `side` is -1 at the driver's door and 1 at the passenger's.
void Patrol::deploy(const UnitRef& u, int side) {
  auto o = recruit(u, side, beside(u->at(), side * 1.5, -0.2));
  o->yaw = u->yaw;
  officers.push_back(o);
  tell("door", {o->at()});
}
// The second officer looks after whoever got hurt until the medics are there,
// while the first one talks to the player.
void Patrol::assist(double dt) {
  if (!helper) {
    if (units.empty() || !wreck || !scene || phase != Phase::stop || units[0]->speed > 0.5) return;
    const UnitRef u = units[0];
    const auto list = on.victims();
    const auto* found = util::find(list, [&](auto& v) { return v->hurt && v->stage == Casualty::shaken && distance(v->at(), u->at()) < 60; });
    if (!found) return;
    helper = Helper{recruit(u, laneSign, beside(u->at(), laneSign * 1.5, -0.2)), *found};
    helper->officer->yaw = u->yaw;
    tell("door", {helper->officer->at()});
  }
  Officer& o = *helper->officer;
  Casualty& v = *helper->victim;
  const bool here = phase == Phase::stop && util::has(units, o.unit);
  o.pose = Pose::none;
  o.reach[0].reset(), o.reach[1].reset();
  if (here && (v.stage == Casualty::shaken || v.stage == Casualty::care || v.stage == Casualty::walk)) {
    helper->t += dt;
    if (!helper->care) helper->care = on.aid(v);
    const Aid& care = *helper->care;
    if (v.stage == Casualty::shaken && !helper->relieved) {
      if (!walk(o, care.post, dt, 3.1) && distance(o.at(), care.post) > 0.6) return;
      // The medics are taking over.
      if (v.medicNear) return void(helper->relieved = true);
      o.remaining = 0;
      face(o, care.post.yaw, dt);
      care.hands(o, helper->t);
      v.helped = true;
    } else if (walk(o, care.watch, dt, 1.4)) {
      o.pose = Pose::waiting;
      face(o, bearing(o.at(), v.at()), dt);
    }
    return;
  }
  if (walk(o, beside(o.unit->at(), o.side * 1.5, -0.2), dt, here ? 1.6 : 3.6) || (o.late += dt) > 20) {
    tell("door", {o.at()});
    helper.reset();
  }
}
// Every vehicle somebody on foot has to walk around.
std::vector<const Body*> Patrol::blockers() const {
  std::vector<const Body*> list{&car};
  for (Car* c : streetCars()) list.push_back(c);
  for (Car* c : on.traffic()) list.push_back(c);
  return list;
}
bool Patrol::walk(Person& o, std::optional<Way>& way, P target, double dt, double pace) {
  const double left = distance(o.at(), target);
  o.run = pace > 2;
  if (left < 0.22) {
    o.remaining = 0;
    way.reset();
    return true;
  }
  const bool talking = stage() == Stage::out || stage() == Stage::talk;
  const auto cars = util::filter(blockers(), [&](auto* c) { return std::abs(c->x - o.x) + std::abs(c->z - o.z) < 60; });
  // Plan again when the target moves, and now and then because cars do.
  if (!way || distance(way->to, target) > 0.35 || (way->age += dt) > 0.7) way = Way{target, 0, ::detour(o.at(), target, cars, on.walkable)};
  auto& points = way->points;
  while (points.size() > 1 && distance(o.at(), points[0]) < 0.2) points.erase(points.begin());
  const P next = points.size() > 1 ? points[0] : target;
  const double step = std::min(distance(o.at(), next), pace * dt), ideal = bearing(o.at(), next);
  const auto near = util::filter(cars, [&](auto* c) { return gap(*c, o.at()) < 1; });
  const auto clear = [&](P to) {
    if (!on.walkable(to.x, to.z)) return false;
    // Step around the person being talked to.
    if (walker && walker != &o && distance(to, walker->at()) < std::min(talking ? 0.9 : 0.72, distance(o.at(), walker->at()))) return false;
    return util::every(near, [&](auto* c) {
      const double room = gap(*c, to);
      return room > 0.12 || room > gap(*c, o.at());
    });
  };
  for (const double turn : Each{0, 0.5, -0.5, 1, -1, 1.6, -1.6, 2.2, -2.2}) {
    const double yaw = ideal + turn;
    const P to{o.x - std::sin(yaw) * step, o.z - std::cos(yaw) * step};
    if (!clear(to)) continue;
    o.yaw += angle(yaw - o.yaw) * std::min(1., dt * 9);
    o.x = to.x, o.z = to.z;
    o.remaining = INF;
    for (o.progress += step / STEP; o.progress >= 1; o.progress--) {
      o.steps++;
      tell("step", {o.at()});
    }
    return false;
  }
  o.remaining = 0;
  return false;
}
void Patrol::face(Person& o, double yaw, double dt) { o.yaw += angle(yaw - o.yaw) * std::min(1., dt * 8); }
// Where an officer stands to talk: at the window, or facing someone on foot.
P Patrol::post(const Officer& o) const {
  if (!walker) {
    P at = beside(me(), o.side * 1.5, 0.1);
    at.yaw = car.yaw + o.side * PI / 2;
    return at;
  }
  // In front and to the left, where the player can see them both next to the
  // conversation.
  const double a = scene->facing + (o.side < 0 ? 0.6 : 1.35);
  return {walker->x - std::sin(a) * 1.7, walker->z - std::cos(a) * 1.7, bearing(o.at(), walker->at())};
}
void Patrol::approach(const std::string& why) {
  const P at = walker ? walker->at() : me();
  scene = Scene();
  scene->id = ++scenes;
  scene->reason = why;
  scene->chased = phase == Phase::chase;
  scene->at = at;
  scene->facing = at.yaw;
  slow = 0;
  for (auto& u : units) u->speed = 0;
}
void Patrol::talk(double dt) {
  Scene& s = *scene;
  const double pace = s.chased || (wreck && distance(officers.empty() ? s.at : officers[0]->at(), s.at) > 12) ? 3.1 : 1.6;
  s.t += dt;
  if (s.stage == Stage::out) {
    const size_t crew = std::min<size_t>(units.size(), s.chased ? 2 : 1);
    if (s.t > 0.8 && officers.size() < crew) deploy(units[officers.size()], officers.empty() ? -laneSign : laneSign);
    bool ready = !officers.empty();
    for (auto& o : officers) {
      const P to = post(*o);
      // Next to a car there may be no getting all the way there.
      if (walk(*o, to, dt, pace) || distance(o->at(), to) < 0.45)
        face(*o, to.yaw, dt);
      else if (o == officers[0])
        ready = false;
    }
    if (!ready) return;
    s.stage = Stage::talk;
    s.t = 0;
    // There is nothing to discuss with a mask.
    if (on.wanted || warrant()) return arrest(robbed ? "robbery" : "record");
    return tell("talk");
  }
  for (auto& o : officers) {
    const P to = post(*o);
    if (distance(o->at(), to) < 0.7) {
      o->remaining = 0;
      face(*o, to.yaw, dt);
    } else
      walk(*o, to, dt, pace);
  }
  // Nobody stands at a window forever.
  if (s.t > 75) robbed ? arrest("robbery") : void(decide("let_go"));
}
Facts Patrol::facts() const {
  Facts f;
  f.reason = detail;
  if (wreck && !robbed) f.crash = wreck;
  const auto number = [&](const char* unit) {
    const size_t at = detail.find(unit);
    if (at == std::string::npos) return -1;
    size_t from = at;
    while (from && std::isdigit((unsigned char)detail[from - 1])) from--;
    return from == at ? -1 : std::atoi(detail.c_str() + from);
  };
  f.mph = std::max(0, number(" mph"));
  const int zone = number(" zone");
  f.limit = zone < 0 ? int(limit) : zone;
  f.chased = chased > 0;
  f.seconds = std::max(5, int(util::round(chased)));
  // Half a minute of running, or any running on foot, means the station.
  f.longRun = chased > 28 || ran || robbed;
  f.robbed = robbed;
  f.water = scene && scene->water;
  f.onFoot = ran;
  f.dodged = util::filter(dodged, [](auto& name) { return name == "spike_strip" || name == "roadblock"; });
  f.record = cases.history(prior);
  return f;
}
std::string Patrol::decide(const std::string& action, const std::string& why, bool forgive) {
  if (stage() != Stage::talk) return "";
  std::string event = "Check complete · Free to go";
  if (action == "write_ticket")
    event = why + charge(30, why);
  else if (action == "give_warning") {
    event = "Warning given · Free to go";
    if (forgive && ledger.forgive("Speeding fine")) cases.drop("speeding"), event = "Warning given · Fine cancelled";
  }
  finish();
  announce(event);
  return event;
}

// ---- Under arrest --------------------------------------------------------------------------
void Patrol::arrest(const std::string& why) {
  if (stage() != Stage::talk) return;
  if (!scene->chased) cases.busts++;
  cases.save();
  scene->stage = Stage::cuff;
  scene->t = scene->hold = 0;
  scene->reason = why;
  tell("arrest", {std::nullopt, why});
}
std::string Patrol::detain(double dt) {
  Scene& s = *scene;
  s.t += dt;
  if (walker) walker->arrested = true;
  if (s.stage == Stage::cuff || s.stage == Stage::escort) {
    if (!walker || officers.empty()) return "";
    Walker& w = *walker;
    Officer &lead = *officers[0], *partner = officers.size() > 1 ? officers[1].get() : nullptr;
    if (s.stage == Stage::cuff) {
      // Turn around, with the back to the officer.
      if (!s.hold) w.yaw += angle(bearing(lead.at(), w.at()) - w.yaw) * std::min(1., dt * 6);
      const P behind = beside(w.at(), 0, 0.58);
      const bool there = s.hold || walk(lead, behind, dt, 1.7) || distance(lead.at(), behind) < 0.3 || s.t > 7;
      if (partner && walk(*partner, beside(w.at(), -1.5, 0.5), dt, 1.7)) face(*partner, bearing(partner->at(), w.at()), dt);
      if (!there) return "";
      lead.remaining = 0;
      lead.pose = Pose::cuffing;
      lead.hold = &w;
      face(lead, w.yaw, dt);
      const double before = s.hold;
      s.hold += dt;
      if (before <= 0.7 && s.hold > 0.7) {
        w.pose = Pose::cuffed;
        tell("cuffs", {w.at()});
      }
      if (s.hold > 2.6) {
        s.stage = Stage::escort;
        s.t = 0;
        lead.pose = Pose::escort;
      }
      return "";
    }
    // Whichever cruiser is closer, by the rear door on the pavement side.
    const double side = laneSign;
    if (!s.car) {
      s.car = units[0];
      for (auto& u : units)
        if (distance(u->at(), w.at()) < distance(s.car->at(), w.at())) s.car = u;
    }
    Unit& unit = *s.car;
    if (partner && walk(*partner, beside(partner->unit->at(), partner->side * 1.5, -0.2), dt, 1.6)) face(*partner, partner->unit->yaw + partner->side * PI / 2, dt);
    const P door = beside(unit.at(), side * 1.62, 0.78);
    if (!s.load) {
      const bool there = walk(w, s.way, door, dt, 1.5);
      w.offset = 0;
      steer(lead, dt);
      if (there) {
        s.load = 0.001;
        s.off = {w.x - door.x, w.z - door.z};
      }
      // After a foot chase the cruiser can be far away. Nobody has to watch that.
      else if (s.t > (distance(w.at(), unit.at()) > 9 ? 9 : 22))
        drive(&lead);
      return "";
    }
    // At the car: the door opens, a hand on their head, in, and it shuts.
    const double before = s.load, at = s.load += dt;
    unit.door = ease(at, 0.15, 0.75) * (1 - ease(at, 2.5, 2.95));
    if (before <= 0.15 && at > 0.15) tell("door", {unit.at()});
    w.remaining = lead.remaining = 0;
    const P seat = beside(unit.at(), side * (1.62 - 1.12 * ease(at, 1, 2.1)), 0.78);
    // The last few centimetres to the door, without a jump.
    w.x = seat.x + s.off.x * (1 - ease(at, 0, 0.6));
    w.z = seat.z + s.off.z * (1 - ease(at, 0, 0.6));
    w.yaw += angle(unit.yaw + side * PI / 2 - w.yaw) * std::min(1., dt * 7);
    w.duck = ease(at, 0.8, 1.6);
    w.hidden = at > 2.15;
    const P stand = at < 2.2 ? beside(unit.at(), side * 1.86, 1.28) : beside(unit.at(), side * 1.98, 1.55);
    const double reach = std::min(1., dt * 5);
    lead.x += (stand.x - lead.x) * reach;
    lead.z += (stand.z - lead.z) * reach;
    face(lead, bearing(stand, at < 2.2 ? w.at() : beside(unit.at(), side * 1.1, 0.4)), dt);
    lead.pose = at < 2.2 ? Pose::guide : Pose::shut;
    if (before <= 2.85 && at > 2.85) tell("door", {unit.at()});
    if (at > 3.3) drive(&lead);
    return "";
  }
  if (s.stage == Stage::ride && s.t > 3.4) {
    s.stage = Stage::cell, s.t = 0;
    tell("cell");
  } else if (s.stage == Stage::summons && s.t > 3.4) {
    s.stage = Stage::court, s.t = 0;
    tell("court");
  } else if (s.stage == Stage::booked && s.t > 3.2) {
    s.stage = Stage::jail, s.t = 0, s.hours = 0;
    tell("jail");
  } else if (s.stage == Stage::jail) {
    *s.hours += dt / HOUR;
    if (*s.hours >= term()) unlock("Sentence served");
  } else if (s.stage == Stage::free && s.t > 2.2) {
    const double amount = s.amount, hour = jailHour();
    const std::string how = s.how;
    finish();
    // They are long gone by the time the player is back on the street.
    leaving.clear();
    cooldown = 45;
    tell("free", {std::nullopt, "", hour});
    return how + (amount ? charge(amount, on.court ? "Court fine" : "Police charges") : " · No fine");
  }
  return "";
}
// Half a step behind the person in cuffs, with a hand on their arm. Where there is
// no room beside them, right behind.
void Patrol::steer(Officer& o, double dt) {
  const Walker& w = *walker;
  const auto cars = blockers();
  const auto free = [&](P p) { return on.walkable(p.x, p.z) && util::every(cars, [&](auto* c) { return gap(*c, p) > 0.16; }); };
  P spot = beside(w.at(), -0.5, 0.3);
  if (!free(spot)) spot = beside(w.at(), 0, 0.74);
  const double far = distance(o.at(), spot);
  if (far > 1.4) return void(walk(o, spot, dt, 2.4));
  const double step = std::min(far, std::max(1.35, far * 5) * dt), yaw = bearing(o.at(), spot);
  const P next{o.x - std::sin(yaw) * step, o.z - std::cos(yaw) * step};
  if (far > 0.01 && (free(next) || !free(o.at()))) o.x = next.x, o.z = next.z;
  o.yaw += angle(w.yaw - o.yaw) * std::min(1., dt * 7);
  // In step with each other.
  o.remaining = w.remaining, o.run = false, o.steps = w.steps, o.progress = w.progress;
  o.way.reset();
}
void Patrol::drive(Officer* lead) {
  walker->remaining = lead->remaining = 0;
  walker->hidden = true;
  lead->pose = Pose::none;
  lead->hold = nullptr;
  if (!scene->load) tell("door", {lead->at()});
  scene->car->door = 0;
  scene->stage = Stage::ride;
  scene->t = 0;
  tell("ride");
}
// The interrogation is over: so much to pay, so many nights to serve.
void Patrol::discharge(double amount, int nights) {
  if (stage() != Stage::cell) return;
  scene->amount = amount;
  scene->nights = nights;
  scene->t = 0;
  // A judge has the last word, and hears what was said in here.
  scene->stage = on.court ? Stage::summons : Stage::booked;
  tell(on.court ? "summons" : "verdict", {std::nullopt, "", double(nights)});
}
// Walking into the court and asking for it. `hour` is the time it is now, because
// a hearing only takes the morning.
bool Patrol::surrender(const std::string& why, double hour) {
  if (!units.empty() || custody() || !cases.count()) return false;
  scene = Scene();
  scene->id = ++scenes;
  scene->stage = Stage::summons;
  scene->reason = why;
  scene->called = true;
  scene->hours = util::mod(hour + 1.5 - BOOKED, 24);
  tell("summons");
  return true;
}
// The trial is over, and everything it dealt with is off the list.
void Patrol::sentenced(const Sentence& s) {
  if (stage() != Stage::court) return;
  cases.trials++;
  if (s.free) cases.acquitted++;
  cases.docket.clear();
  cases.hearing.reset();
  cases.warrant = false;
  cases.save();
  if (s.refund) ledger.earn("Fine paid back", s.refund);
  tell("sentenced", {std::nullopt, "", double(s.nights), s.free});
  scene->stage = Stage::booked;
  scene->t = 0;
  scene->amount = s.amount;
  scene->nights = s.nights;
  if (s.nights) return tell("verdict", {std::nullopt, "", double(s.nights)});
  if (!scene->hours) scene->hours = 16; // out by noon
  unlock(s.free ? "Not guilty" : "Free to go");
}
double Patrol::term() const { return 24 * (scene->nights - 1) + (24 - BOOKED) + WAKE; }
double Patrol::jailHour() const { return util::mod(BOOKED + (scene && scene->hours ? *scene->hours : 0), 24); }
int Patrol::served() const { return int(std::floor(((scene && scene->hours ? *scene->hours : 0) + BOOKED - WAKE) / 24)); }
double Patrol::bail() const { return scene ? BAIL * (scene->nights - served()) : 0; }
void Patrol::sleepIn() {
  if (stage() == Stage::jail) scene->hours = 24 * (served() + 1) - (BOOKED - WAKE);
}
bool Patrol::postBail() {
  if (stage() != Stage::jail || !ledger.pay("Bail", bail())) return false;
  unlock("Out on bail");
  return true;
}
void Patrol::unlock(const std::string& how) {
  scene->stage = Stage::free;
  scene->t = 0;
  scene->how = how;
  tell("unlock", {std::nullopt, how});
}

// ---- A chase on foot ----------------------------------------------------------------------
// The driver bailed out, so the officers do too.
void Patrol::onFoot(double dt, Indoors indoors, std::string& event) {
  if (on.armed() && provoked && indoors == Indoors::no) return firefight(dt, event);
  const P them = walker->at();
  for (auto& o : officers) o->aim.reset();
  // They know where a robber is, so hiding in that same shop does not work.
  const bool trapped = indoors == Indoors::robbing, hidden = indoors == Indoors::yes;
  settle(false, true);
  if (officers.empty()) {
    follow(dt, 0);
    if (util::some(units, [](auto& u) { return u->speed > 1.5; })) {
      range = int(util::round(closest(them)));
      return;
    }
    const auto cars = units;
    for (size_t i = 0; i < cars.size(); i++) deploy(cars[i], i ? laneSign : -laneSign);
    ran = true;
    tell("foot");
  }
  double gap = INF;
  for (auto& o : officers) {
    const double away = distance(o->at(), them);
    gap = std::min(gap, away);
    if (hidden || away < (trapped ? 2.2 : 1.2)) {
      o->remaining = 0;
      continue;
    }
    // Split up: the second officer runs to cut the suspect off.
    const double lead = o->side > 0 && walker->remaining && away > 5 ? 4 : 0;
    // They can keep up with a sprint, but not catch it.
    walk(*o, {them.x - std::sin(them.yaw) * lead, them.z - std::cos(them.yaw) * lead}, dt, walker->sprint && walker->remaining ? 5.2 : 3.15);
  }
  range = gap < INF ? int(util::round(gap)) : 0;
  siege = trapped && gap < 3 ? siege + dt : 0;
  if (siege > 6) {
    siege = 0;
    return tell("storm");
  }
  far = gap > 45 || hidden ? far + dt : 0;
  if (far > (hidden ? 14 : 4)) return void(event = escape());
  slow = indoors == Indoors::no && gap < 1.5 ? slow + dt : 0;
  if (slow > 0.35) event = bust();
}
// Against somebody with a gun they keep their distance and shoot. Two get out of
// every car. Once all of them are down, one more lot arrives, and after that nobody
// is left to send.
void Patrol::firefight(double dt, std::string& event) {
  const P them = walker->at();
  settle(false, true);
  fighting += dt;
  if (!ran) {
    ran = true;
    tell("foot");
  }
  if (util::some(units, [](auto& u) { return !u->left; })) {
    follow(dt, 0);
    for (auto& u : std::vector(units)) {
      if (u->left) continue;
      u->out = u->speed < 1.5 || distance(u->at(), them) < 13 ? u->out + dt : 0;
      if (u->out < 0.35) continue;
      u->speed = 0;
      u->hold = travel - u->along;
      u->left = true;
      const int crew = util::count(officers, [&](auto& o) { return o->unit == u; });
      for (int i = crew; i < 2; i++) deploy(u, i ? laneSign : -laneSign);
    }
  }
  double gap = INF;
  for (size_t i = 0; i < officers.size(); i++) {
    Officer& o = *officers[i];
    if (o.down) continue;
    const double away = distance(o.at(), them);
    const bool clear = sees(o.at(), them);
    gap = std::min(gap, away);
    // A half circle of them, each at their own distance.
    const double keep = 9 + double(i % 3) * 2.6;
    if (away > keep || !clear) {
      const double a = bearing(them, o.at()) + (double(i % 3) - 1) * 0.5;
      const P spot{them.x - std::sin(a) * (keep - 1), them.z - std::cos(a) * (keep - 1)};
      walk(o, clear && on.walkable(spot.x, spot.z) ? spot : them, dt, 3.5);
    } else {
      o.remaining = 0;
      face(o, bearing(o.at(), them), dt);
    }
    o.armed = true;
    o.aim.reset();
    if (clear && away < 34) o.aim = them;
  }
  range = int(util::round(gap < INF ? gap : closest(them)));
  const bool standing = util::some(officers, [](auto& o) { return !o->down; });
  if (!standing && util::every(units, [](auto& u) { return u->left; })) {
    if (waves-- <= 0) return void(event = routed());
    add(105, -3.1), add(131, 3);
    announce("More of them on the way");
    return tell("backup");
  }
  far = standing && gap > 60 ? far + dt : 0;
  if (far > 5) event = escape();
}
// Nothing solid between two people.
bool Patrol::sees(P a, P b) const {
  const double d = distance(a, b);
  for (double s = 1.2; s < d - 1; s += 1.2) {
    const double x = a.x + (b.x - a.x) * s / d, z = a.z + (b.z - a.z) * s / d;
    if (!on.walkable(x, z) && !road(x, z)) return false;
  }
  return true;
}
// A round found an officer. Three of those and they are out of it.
void Patrol::wound(Officer& o, double power) {
  if (o.down || !util::some(officers, [&](auto& x) { return x.get() == &o; }) || (o.hp -= power) > 0) return;
  o.down = true;
  o.pose = Pose::hurt;
  o.aim.reset(), o.way.reset();
  o.remaining = 0;
  o.talking = false;
  tell("down", {o.at()});
}
// Whoever is hurt stays where they are, and so does the car they came in, until
// somebody comes for them.
void Patrol::collect() {
  for (auto& o : officers)
    if (o->down) o->t = 0, o->armed = false, fallen.push_back(o);
  officers = util::filter(officers, [](auto& o) { return !o->down; });
  for (auto& o : officers) o->aim.reset(), o->armed = false;
  units = util::filter(units, [&](auto& u) {
    if (!u->left || util::some(officers, [&](auto& o) { return o->unit == u; })) return true;
    u->active = false;
    u->hold = UNSET;
    leaving.push_back({u, nullptr, -30});
    return false;
  });
}
std::vector<Officer*> Patrol::shooters() const {
  std::vector<Officer*> list;
  if (fighting > 1.5)
    for (auto& o : officers)
      if (o->aim && !o->down) list.push_back(o.get());
  return list;
}
std::string Patrol::routed() {
  const bool waited = ambushed;
  const int down = int(officers.size());
  settle(false);
  cases.escapes++;
  cases.save();
  cases.add("Shooting at officers", std::to_string(down) + " injured");
  finish();
  tell("lost", {std::nullopt, "", double(down), waited});
  return "You fought them off";
}
std::string Patrol::bust() {
  settle(true);
  cases.busts++;
  cases.save();
  if (on.arcade) {
    // City Chase says how long the run lasted instead.
    tell("bust");
    finish();
    stranded.clear();
    return "";
  }
  const P at = walker ? walker->at() : me();
  if (fighting) {
    cases.add("Shooting at officers", std::to_string(int(util::round(fighting))) + " seconds");
    const UnitRef unit = units[0];
    collect();
    // Everybody is down, and still somebody has to make the arrest.
    if (units.empty()) {
      leaving = util::filter(leaving, [&](auto& l) { return l.unit != unit; });
      units.push_back(unit);
    }
    std::sort(officers.begin(), officers.end(), [&](auto& a, auto& b) { return distance(a->at(), at) < distance(b->at(), at); });
    fighting = 0;
  }
  const std::string event = "Busted" + charge(45, "Failure to stop", std::to_string(std::max(5, int(util::round(chased)))) + " seconds");
  approach(detail);
  tell("bust");
  return event;
}

// ---- Robberies and the river ---------------------------------------------------------------
bool Patrol::alarm() {
  const bool repeat = known();
  cases.alarms++;
  cases.save();
  return repeat;
}
// A robbery alarm. Two cruisers come for the shop if the robber is on foot there,
// and for the car if it is already on its way.
void Patrol::raid(const Crime& crime, bool foot, bool recognised) {
  if (custody()) return;
  robbed = crime;
  cases.add(crime.burglary ? "Burglary" : "Robbery", crime.name);
  const std::string what = (crime.burglary ? "Breaking into " : "Robbing ") + crime.name;
  if (scene) {
    scene->reason = reason = detail = what;
    return;
  }
  if (units.empty()) {
    if (foot && walker && distance(walker->at(), me()) > 40) approachShop(crime.shop);
    start("Robbery", what, recognised ? 30 : 92);
  } else
    reason = detail = what;
  if (phase != Phase::chase) pursue(recognised);
  if (recognised) announce("Recognised at the scene · Police in pursuit");
}
// They found the house: three cars come down the street with their lights on. The
// way out is the car at the kerb. They are in it for the chase, and only shoot at
// somebody who shoots first.
void Patrol::ambush(Walker& w, const Door& door) {
  if (custody()) return;
  if (!units.empty()) finish();
  walker = &w;
  trail.clear();
  record();
  approachShop(door);
  ambushed = true;
  start("Wanted", "Fleeing the country", 118);
  if (units.size() < 3) add(150, -3.1);
  waves = 1;
  announce("They found you · Jump in the car and lose them");
}
// The player has gone into the river with cruisers behind. Returns what the river
// police need to know about it.
Patrol::Story Patrol::overboard() {
  const Story story{robbed, chased, units.empty() ? "" : detail};
  boarding.reset();
  for (auto& p : posts) p.unit->active = false;
  if (!units.empty()) {
    settle(false, true);
    finish();
    cooldown = 0;
  }
  return story;
}
// Ashore with the river police still looking: two cruisers come along the riverside
// road.
void Patrol::landed(const Body& at, const Story& story) {
  if (!units.empty() || custody()) return;
  const double way = at.z > 0 ? -1 : 1, yaw = way > 0 ? 0 : PI;
  car = at;
  trail = {{at.x, at.z + way * 112, yaw, travel - 112}, {at.x, at.z, yaw, travel}};
  robbed = story.robbed;
  start("Evading police", "Evading police on the river", 70);
  pursue();
  chased = story.seconds;
  announce("Back on land · Police in pursuit");
}
// Pulled out of the water: there is no talk at a window, only the station.
void Patrol::seize(const std::string& what, const Story& story) {
  if (custody()) return;
  cases.busts++;
  cases.add("Evading police", std::to_string(int(std::max(5., story.seconds))) + " seconds");
  detail = reason = what;
  robbed = story.robbed;
  chased = std::max(1., story.seconds);
  ran = false;
  dodged.clear();
  wreck.reset();
  prior = ledger.tickets;
  scene = Scene();
  scene->id = ++scenes;
  scene->stage = Stage::ride;
  scene->reason = what;
  scene->chased = scene->water = true;
  tell("arrest", {std::nullopt, what});
  if (walker) walker->hidden = true;
  tell("ride");
}
// Give the cruisers a straight run along the avenue, up to the door.
void Patrol::approachShop(const Door& door) {
  const bool south = door.side * laneSign < 0;
  const P end{door.avenue - door.side * 3, door.z + (south ? 5 : -5), south ? 0 : PI}, far = beside(end, 0, 112);
  site = true;
  trail = {{far.x, far.z, end.yaw, travel - 112}, {end.x, end.z, end.yaw, travel}};
}
// Back behind the car after that, at a distance that makes sense.
void Patrol::regroup() {
  const P me = this->me(), far = beside(me, 0, 130);
  site = false;
  trail = {{far.x, far.z, me.yaw, travel - 130}, {me.x, me.z, me.yaw, travel}};
  for (auto& u : units) {
    u->along = travel - util::clamp(distance(u->at(), me), 24, 110);
    u->free = false;
  }
}
