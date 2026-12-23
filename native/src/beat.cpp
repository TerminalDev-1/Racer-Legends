#include "beat.hpp"
#include "world.hpp"

constexpr double MPH = 0.44704, SIGHT = 34, // metres ahead in which a siren makes a suspect pull over
    HEARD = 120,                            // and in which everybody else makes way
    LOST = 300,                             // metres after which somebody has got away
    KERB = 3.55,                            // metres from the inside lane to the kerb
    ARREST = 150, FLEE = 62;                // mph, less the longer somebody is right behind them
constexpr int SPEEDERS = 2, WANTED = 1;
static const char* const crimes[] = {"burglary", "armed robbery", "car theft", "assault", "fraud"};
static const char* const people[] = {"Daniel Marsh", "Aisha Khan", "Marcus Cole", "Tom Ellery", "Ellen Price", "Omar Farouk",   "Joe Hartley",  "Priya Nair",
                                     "Vikram Shah",  "Katie Lowe", "Ryan Doyle",  "Sana Malik", "Ben Okafor",  "Zara Siddiqui", "Leila Haddad", "Nina Rossi"};
static const char* const excuses[] = {"“I'm so sorry, officer. I'm late to pick up my kid.”", "“Was I really going that fast? It didn't feel like it.”",
                                      "“Everybody drives like that here. Why me?”", "“My speedometer has been acting up all week.”", "“Look, I know. I wasn't paying attention.”"};
static const char* const fled[] = {"“Okay! Okay. I panicked, alright?”", "“I didn't think you'd actually catch me.”", "“I can't afford to lose my licence. Please.”"};
static const char* const calm[] = {"“Evening, officer. Did I do something wrong?”", "“Hello. Is one of my lights out?”",
                                   "“Can I help you? I was doing the limit, I'm sure of it.”"};

// A drive through town that never leaves it: `n` decides where it turns.
static Route wander(P from, int n, int legs = 9) {
  static const int turns[] = {0, 1, 0, -1, 0, 0, -1, 1, 0, 1, -1}; // straight on, right, left
  bool vertical = std::abs(std::cos(from.yaw)) > 0.7;
  int dir = (vertical ? std::cos(from.yaw) : std::sin(from.yaw)) > 0 ? -1 : 1;
  double street = snap(vertical ? from.x : from.z);
  const double s = vertical ? from.z : from.x;
  double next = (dir > 0 ? std::floor(s / block + 0.12) + 1 : std::ceil(s / block - 0.12) - 1) * block;
  // Lanes are 2.2 m from the middle, on the side people drive on here.
  auto point = [](bool v, double axis, int d, double along) {
    const double lane = axis + (v ? -d : d) * laneSign * 2.2;
    return v ? P{lane, along} : P{along, lane};
  };
  auto open = [&](bool v, double axis, int d, double at) {
    const P p = point(v, axis, d, at + d * block / 2), end = point(v, axis, d, at + d * block);
    return road(p.x, p.z) && district(p.x, p.z) && district(end.x, end.z) && !bridgeAt(p.x, p.z);
  };
  std::vector<P> nodes{{from.x, from.z}};
  if ((next - s) * dir > 50) nodes.push_back(point(vertical, street, dir, s + dir * 24));
  for (int k = 0; k < legs; k++) {
    bool found = false;
    for (int t : {turns[(n * 5 + k) % 11], 0, 1, -1}) {
      // Right of somebody heading along +z is -x.
      const bool v = t ? !vertical : vertical;
      const double axis = t ? next : street, at = t ? street : next;
      const int d = t ? (vertical ? -t * dir : t * dir) : dir;
      if (!open(v, axis, d, at)) continue;
      if (v != vertical) {
        const P a = point(vertical, street, dir, next), b = point(v, axis, d, street);
        nodes.push_back(vertical ? P{a.x, b.z} : P{b.x, a.z});
      }
      vertical = v, street = axis, dir = d;
      next = at + d * block;
      found = true;
      break;
    }
    if (!found) break;
  }
  nodes.push_back(point(vertical, street, dir, next - dir * block / 2));
  Route plan = followRoad("Drive", nodes);
  plan.through = true;
  return plan;
}
// How many metres it is to the next junction, or from the last one.
static double clear(const Car& c) {
  const double s = std::abs(std::cos(c.yaw)) > 0.7 ? c.z : c.x;
  return std::abs(s - snap(s));
}
// Where the lane is for somebody who is at the kerb.
static P onLane(const Suspect& c) { return {c.x - c.offset * std::cos(c.yaw), c.z + c.offset * std::sin(c.yaw), c.yaw}; }

void Beat::reset() {
  for (Car* c : flagged) c->halt = false;
  if (held) held->stalled = 0;
  cars.clear(), flagged.clear();
  stop.reset(), aim.reset();
  held = nullptr;
  siren = settled = false;
  wait = shown = 0;
  message.clear();
}
std::vector<SuspectRef> Beat::suspects() const {
  return util::filter(cars, [](auto& c) { return !c->done; });
}
SuspectRef Beat::target() const { return aim && !aim->done ? aim : nullptr; }
bool Beat::pursuit() const {
  return util::some(cars, [](auto& c) { return !c->done && c->state == Suspect::State::flee && c->range < 220; });
}
bool Beat::urgent() const { return siren || pursuit(); }
Suspect* Beat::talking() const { return stop && mph < 2 && distance(stop->at(), {me.x, me.z}) < 17 ? stop.get() : nullptr; }
void Beat::next() {
  auto list = suspects();
  if (list.empty()) return;
  std::sort(list.begin(), list.end(), [](auto& a, auto& b) { return a->range < b->range; });
  size_t i = 0;
  while (i < list.size() && list[i] != aim) i++;
  aim = list[i >= list.size() ? 0 : (i + 1) % list.size()];
}
std::string Beat::label(const Suspect& c) {
  return c.kind == "wanted" ? "Wanted · " + c.crime : c.kind == "speeding" ? std::to_string(c.clocked) + " in a " + std::to_string(c.zone) : "Traffic stop";
}
bool Beat::spawn(const std::string& kind) {
  static const int extra[] = {18, 24, 31, 22, 14};
  const int n = ledger.duty.calls++;
  const P here{me.x, me.z};
  std::vector<P> spots;
  for (int i = -3; i <= 3; i++)
    for (int j = -3; j <= 3; j++)
      for (bool vertical : {true, false})
        for (int dir : {1, -1}) {
          const double axis = snap(vertical ? me.x : me.z) + i * block, s = snap(vertical ? me.z : me.x) + j * block + block / 2,
                       off = axis + (vertical ? -dir : dir) * laneSign * 2.2;
          const P at = vertical ? P{off, s, dir == 1 ? PI : 0} : P{s, off, -dir * PI / 2};
          const double far = distance(at, here);
          if (far < 140 || far > 300 || !road(at.x, at.z) || !district(at.x, at.z) || bridgeAt(at.x, at.z)) continue;
          if (util::some(cars, [&](auto& c) { return distance(c->at(), at) < 60; })) continue;
          spots.push_back(at);
        }
  if (spots.empty()) return false;
  auto c = std::make_shared<Suspect>();
  const P at = spots[size_t(n * 37 + 11) % spots.size()];
  const Zone z = zone(at);
  c->id = 90000 + n;
  c->n = n;
  c->move(at);
  c->vertical = std::abs(std::cos(at.yaw)) > 0.7;
  c->speed = z.limit * MPH, c->kmh = z.limit * 1.609;
  c->suspect = true;
  c->kind = kind;
  c->name = people[n % 16];
  // Every third one thinks they can get away with it.
  c->bold = kind == "wanted" || n % 3 == 2;
  c->crime = crimes[n % 5];
  c->prior = n % 3;
  c->pace = z.limit;
  if (kind == "speeding") c->over = extra[n % 5], c->clocked = int(z.limit) + c->over, c->pace = c->clocked, c->zone = int(z.limit), c->where = z.name;
  c->range = distance(at, here);
  c->plan = wander(at, n);
  cars.push_back(c);
  return true;
}
void Beat::update(double dt, const Body& car, double speed, double time) {
  me = car;
  mph = speed;
  shown = std::max(0., shown - dt);
  const P here{car.x, car.z, car.yaw};
  for (auto& c : cars) c->range = distance(c->at(), here);
  // Cars that are done with disappear once nobody is near them.
  cars = util::filter(cars, [&](auto& c) { return c != stop && c->id < 0 ? false : !(c->done && c->range > (c->empty ? 75 : 170)); });
  for (auto& c : suspects()) {
    c->far = c->range > LOST && c != stop ? c->far + dt : 0;
    if (c->far < 6) continue;
    if (c->state == Suspect::State::flee) {
      ledger.duty.escaped++;
      ledger.save();
      say("They got away");
    }
    c->done = true;
  }
  wait -= dt;
  auto count = [&](const char* kind) {
    const auto list = suspects();
    return int(std::count_if(list.begin(), list.end(), [&](auto& c) { return c->kind == kind; }));
  };
  if (wait <= 0 || !count("speeding") || !count("wanted")) {
    if (count("speeding") < SPEEDERS)
      spawn("speeding");
    else if (count("wanted") < WANTED)
      spawn("wanted");
    // The first ones are there at once. Later calls come in one by one.
    const bool full = count("speeding") + count("wanted") >= SPEEDERS + WANTED;
    settled |= full;
    wait = settled ? 9 : 0;
  }
  if (!target()) next();
  const auto list = cars;
  for (auto& c : list) drive(c, dt, time);
  flag(dt);
  // Driving off ends a stop without a decision.
  if (stop && distance(stop->at(), here) > 60) release();
}
void Beat::drive(const SuspectRef& ref, double dt, double time) {
  Suspect& c = *ref;
  using State = Suspect::State;
  if (c.motion) {
    // Knocked sideways. They straighten out on their own line again.
    c.motion.reset();
    c.speed *= 0.5, c.kmh *= 0.5;
  }
  if (c.kind == "check") return; // an ordinary car, which traffic.cpp keeps in place
  if (c.state == State::stopped || c.empty) {
    c.speed = c.kmh = 0;
    c.stalled = 5; // hazards on
    return;
  }
  c.stalled = 0;
  c.bumped = std::max(0., c.bumped - dt);
  const P police{me.x, me.z, me.yaw};
  const Seen seen = relative(police, c.at());
  if (c.state == State::cruise && !c.done) {
    const bool scared = siren && seen.ahead > -7 && seen.ahead < SIGHT && std::abs(seen.right) < 9;
    // Somebody who is wanted does not wait for the siren to make up their mind.
    if (c.kind == "wanted" && (scared || c.range < 20))
      bolt(ref);
    else if (scared) {
      if ((c.heard += dt) > 1.2) c.bold ? bolt(ref) : yield(ref);
    } else
      c.heard = 0;
  }
  double target = c.pace * MPH, out = 0;
  if (c.state == State::flee) {
    // Right behind them it takes about nine seconds before they give up.
    const double close = siren ? (c.range < 17 ? 1 / 9. : c.range < 36 ? 1 / 18. : -1 / 30.) : c.range < 10 ? 1 / 14. : -1 / 30.;
    c.pressure = std::max(c.floor, std::min(1., c.pressure + close * dt));
    c.floor = std::max(c.floor, c.pressure * 0.6);
    target = FLEE * MPH * (1 - 0.42 * c.pressure);
    if (c.pressure >= 1) yield(ref, true);
  }
  if (c.state == State::yield) {
    // Not in the middle of a junction: up to it, or past it.
    target = clear(c) > 19 ? 0 : 7;
    out = laneSign * KERB;
  }
  if (c.state == State::leave && std::abs(c.offset) < 0.05) c.state = State::cruise;
  if (c.plan.length - c.plan.s < 70) c.plan = wander(c.offset ? onLane(c) : c.at(), c.n + int(util::round(c.plan.length)));
  const Seen player = relative(c.at(), police);
  // People who are not running keep their distance from what is ahead.
  if (c.state != State::flee) {
    if (player.ahead > 0 && player.ahead < 45 && std::abs(player.right) < 2.1) target = std::min(target, std::sqrt(7 * std::max(0., player.ahead - 6.5)));
    // And those who are swerve around a car that blocks their lane.
  } else if (player.ahead > 2 && player.ahead < 26 && std::abs(player.right) < 2.3)
    out = -laneSign * 3.3;
  // Whoever else is in the way. Running from the police still takes a road.
  std::vector<const Car*> others;
  for (const Car* o : traffic())
    if (distance(o->at(), c.at()) < 30) others.push_back(o);
  for (auto& o : cars)
    if (o != ref && o->kind != "check" && distance(o->at(), c.at()) < 30) others.push_back(o.get());
  const bool ghost = c.jam > 2.5; // two cars waiting for each other
  if (!ghost)
    for (const Car* o : others) {
      const Seen at = relative(c.at(), o->at());
      if (at.ahead > 0 && at.ahead < 28 && std::abs(at.right) < 2 - at.ahead * 0.02)
        target = std::min(target, std::max(0., o->speed * std::cos(o->yaw - c.yaw)) + std::sqrt(9 * std::max(0., at.ahead - 6)));
    }
  if (c.state == State::cruise) target = std::min(target, std::sqrt(8 * std::min(1e6, c.rules.room(c.at(), c.kmh / 1.609, time))));
  const P old = c.at();
  const Body was = c;
  const double progress = c.plan.s;
  c.plan.limit = target;
  c.yaw -= c.lean;
  // The plan runs down the middle of the lane. The offset comes on top.
  P at = c.plan.at(c.plan.s);
  at.yaw = c.yaw;
  c.kmh = autopilot(at, c.plan, c.kmh, dt);
  if (target < 0.5 && c.kmh < 2.5) c.kmh = 0;
  const double step = util::sign(out - c.offset) * std::min(std::abs(out - c.offset), dt * std::min(2.6, 0.35 + c.kmh / 3.6 / 3));
  // Changing lanes turns the nose a little.
  auto place = [&](double offset) { return P{at.x + offset * std::cos(at.yaw), at.z - offset * std::sin(at.yaw), at.yaw}; };
  Body wish = c;
  const P to = place(c.offset + step);
  wish.x = to.x, wish.z = to.z, wish.yaw = to.yaw;
  const bool moves = step && util::every(others, [&](auto* o) { return clearance(wish, *o) > 0.25 || clearance(wish, *o) > clearance(was, *o); });
  if (moves) c.offset += step;
  const double lean = moves ? -util::sign(step) * std::min(0.13, std::abs(step) / std::max(dt, 1e-3) / std::max(6., c.kmh / 3.6)) : 0;
  c.lean += (lean - c.lean) * std::min(1., dt * 5);
  c.move(place(c.offset));
  c.yaw += c.lean;
  c.vertical = std::abs(std::cos(c.yaw)) > 0.7;
  // Never through another car. Being held up by the police car is as good as
  // being caught.
  std::vector<const Body*> solid;
  if (clearance(was, me) > 0) solid.push_back(&me);
  if (!ghost)
    for (auto* o : others)
      if (clearance(was, *o) > 0) solid.push_back(o);
  const auto hit = sweep(old, c.at(), solid);
  c.jam = hit && hit->other != &me ? c.jam + dt : std::max(0., std::min(4., c.jam) - dt * 0.6);
  if (hit) {
    c.move(old);
    c.plan.s = progress;
    c.lean = 0;
    c.kmh *= 0.4;
    if (c.state == State::flee && hit->other == &me) {
      c.pressure = std::min(1., c.pressure + dt * 0.45);
      c.floor = std::max(c.floor, c.pressure * 0.8);
    }
  }
  c.speed = c.kmh / 3.6;
  if (c.state == State::yield && c.speed < 0.15 && clear(c) > 12 && (std::abs(c.offset - out) < 0.4 || (c.still += dt) > 1.2)) halted(ref);
}
void Beat::bolt(const SuspectRef& c) {
  c->state = Suspect::State::flee;
  c->fled = true;
  aim = c;
  say(c->kind == "wanted" ? "They have seen you · Stay on them" : "They are not stopping · Stay on them");
}
void Beat::yield(const SuspectRef& c, bool beaten) {
  c->state = Suspect::State::yield;
  c->still = 0;
  aim = c;
  say(beaten ? "They are giving up" : "They are pulling over");
}
void Beat::halted(const SuspectRef& c) {
  c->state = Suspect::State::stopped;
  c->speed = c->kmh = 0;
  if (stop && stop != c) release();
  stop = aim = c;
  facts.clear();
  c->excuse = c->fled ? fled[c->n % 3] : excuses[c->n % 5];
  say("Stop behind them to talk");
}
// Ordinary people pull over for the siren, on both sides of the road and long
// before the police car gets there. Whoever it stops behind stays there, and
// everybody else goes on once it has passed.
void Beat::flag(double dt) {
  const P police{me.x, me.z, me.yaw};
  const auto list = traffic();
  for (Car* c : list) c->unbothered = std::max(0., c->unbothered - dt);
  const bool now = urgent();
  if (now)
    for (Car* c : list) {
      if (c->unbothered > 0 || c->suspect || c->police || c->motion || c->stalled > 0 || c->halt) continue;
      const Seen at = relative(police, c->at());
      if (at.ahead < 3 || at.ahead > (mph > 2 ? HEARD : SIGHT) || std::abs(at.right) > 9.5 || std::abs(std::cos(c->yaw - me.yaw)) < 0.7) continue;
      c->halt = true;
      flagged.push_back(c);
    }
  // The closest one in front, going the same way.
  Car* first = nullptr;
  for (Car* c : flagged) {
    const Seen at = relative(police, c->at());
    if (at.ahead > 2 && at.ahead < 30 && std::abs(at.right) < 6.5 && std::cos(c->yaw - me.yaw) > 0.7 && (!first || distance(c->at(), police) < distance(first->at(), police)))
      first = c;
  }
  const bool busy = util::some(cars, [](auto& s) { return !s->done && (s->state == Suspect::State::flee || s->state == Suspect::State::yield); });
  if (first && !stop && !busy && mph < 2 && first->speed < 0.3) {
    // What the computer knows about somebody who was only driving past.
    auto s = std::make_shared<Suspect>();
    static_cast<Car&>(*s) = *first;
    s->kind = "check";
    s->n = first->id;
    s->name = people[first->id % 16];
    s->prior = first->id % 3;
    s->state = Suspect::State::stopped;
    s->uninsured = first->id % 4 == 1;
    s->hidden = first->id % 9 == 4 ? crimes[first->id % 5] : "";
    s->excuse = calm[first->id % 3];
    stop = s;
    held = first;
    facts.clear();
  }
  flagged = util::filter(flagged, [&](Car* c) {
    if (c == held) return true;
    const double at = relative(police, c->at()).ahead;
    if (c->unbothered <= 0 && now && at > -8 && at < HEARD + 15) return true;
    c->halt = false;
    return false;
  });
}
void Beat::release() {
  Suspect& c = *stop;
  if (held) {
    held->halt = false;
    held->unbothered = 20; // seconds without being stopped again
    held = nullptr;
  } else if (!c.empty) {
    c.state = Suspect::State::leave;
    c.done = true;
    c.stalled = 0;
    c.pace = zone(c.at()).limit;
    c.yaw -= c.lean;
    c.lean = 0;
    c.plan = wander(onLane(c), c.n + 1);
  }
  if (aim == stop) aim.reset();
  stop.reset();
}
// The player hit somebody with the car. That takes the fight out of them.
bool Beat::rammed(Car* car, double closing) {
  for (auto& c : cars)
    if (c.get() == car) return rammed(*c, closing), true;
  return false;
}
void Beat::rammed(Suspect& c, double closing) {
  c.motion.reset();
  c.kmh *= 0.55;
  c.speed = c.kmh / 3.6;
  if (c.state == Suspect::State::cruise && !c.done) {
    for (auto& ref : cars)
      if (ref.get() == &c) return bolt(ref);
  }
  // One crash is one crash, however often the bumpers touch.
  if (c.state != Suspect::State::flee || c.bumped > 0) return;
  c.bumped = 0.9;
  c.pressure = std::min(1., c.pressure + 0.16 + closing * 0.025);
  c.floor = std::max(c.floor, c.pressure * 0.85);
  say("Hit · Keep pushing");
}
std::string Beat::check() {
  Suspect& c = *stop;
  c.checked = true;
  return facts = (c.hidden.empty() ? c.kind == "wanted" ? "WANTED for " + c.crime : "Licence valid" : "WANTED for " + c.hidden) + (c.uninsured ? " · no insurance" : " · insured") +
                 (c.prior ? " · " + std::to_string(c.prior) + (c.prior == 1 ? " earlier ticket" : " earlier tickets") : " · clean record");
}
// Whether a decision can be defended afterwards, and what it earns.
Verdict Beat::judge(const Suspect& c, const std::string& action) {
  const bool uninsured = c.uninsured && c.checked, offence = c.over > 0 || c.fled || uninsured, serious = c.over >= 20 || c.fled || uninsured || (c.over > 0 && c.prior > 1),
             hidden = !c.hidden.empty() && c.checked;
  if (action == "arrest") return c.kind == "wanted" || c.fled || hidden ? Verdict{true, ARREST, ""} : Verdict{false, -30, "No grounds for an arrest · They filed a complaint"};
  if (action == "ticket") return offence ? Verdict{true, 40. + std::max(0, c.over), ""} : Verdict{false, -30, "They did nothing wrong · They filed a complaint"};
  if (action == "court")
    return serious   ? Verdict{true, 75, ""}
           : offence ? Verdict{false, 0, "The court sent it back · A ticket was enough"}
                     : Verdict{false, -30, "They did nothing wrong · They filed a complaint"};
  if (hidden || c.kind == "wanted") return {false, -30, "You let a wanted person go"};
  return serious ? Verdict{false, 0, "The sergeant says that was too soft"} : Verdict{true, 20, ""};
}
void Beat::decide(const std::string& action) {
  if (!stop) return;
  const Verdict v = judge(*stop, action);
  auto& d = ledger.duty;
  if (v.right) (action == "arrest" ? d.arrests : action == "warn" ? d.warnings : d.tickets)++;
  if (v.pay < 0) d.complaints++;
  if (v.pay > 0)
    ledger.earn(action == "arrest" ? "Arrest" : action == "ticket" ? "Ticket written" : action == "court" ? "Summons served" : "Good judgement", v.pay);
  else if (v.pay < 0)
    ledger.ticket(-v.pay, "Complaint");
  ledger.save();
  const std::string done = action == "arrest" ? "Arrested " + stop->name : action == "ticket" ? "Ticket written" : action == "court" ? "Sent to court" : "Warning given";
  say(v.right ? done + " · +" + money(v.pay) : v.why + (v.pay ? " · −" + money(-v.pay) : ""));
  if (action == "arrest" && v.right) {
    // Their car stays until somebody picks it up.
    stop->done = stop->empty = true;
    if (held) held->halt = false, held->stalled = 60, held->empty = true, held = nullptr;
    if (aim == stop) aim.reset();
    stop.reset();
  } else
    release();
}
std::string Beat::instruction() const {
  if (stop && !talking()) return "Stop behind them to talk";
  if (stop) return "";
  if (shown > 0) return message;
  const auto t = target();
  if (!t) return "";
  if (t->state == Suspect::State::flee) return "Stay on them · " + std::to_string(int(util::round(t->pressure * 100))) + "%";
  if (t->state == Suspect::State::cruise && t->range < 45 && !siren) return "Q · Siren on to pull them over";
  return "";
}
