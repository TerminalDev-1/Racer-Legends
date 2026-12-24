// Plays every life without a window: a driver that knows the streets speeds,
// stops, runs and gets caught, and the police have to do the right thing each
// time. Run it with nothing, or with the key of a country.
#include "../src/beat.hpp"
#include "../src/citychase.hpp"
#include "../src/world.hpp"
#include "../src/career.hpp"
#include "../src/crowd.hpp"
#include <cstdio>
#include <utility>
#include <cstring>

static int wrong = 0, checks = 0;
static void check(bool good, const std::string& what) {
  checks++;
  if (!good) wrong++;
  std::printf("  %s %s\n", good ? "ok   " : "WRONG", what.c_str());
}
struct Shift {
  T::Scene scene;
  Ledger ledger;
  Traffic traffic{scene};
  std::unique_ptr<Patrol> police;
  std::unique_ptr<CityChase> run;
  std::unique_ptr<Beat> beat;
  RoadRules rules;
  P me{120 + laneSign * 2.2, 60, 0};
  Route plan;
  std::optional<Walker> walker;
  std::optional<Person> officer; // the player, out of the police car
  std::string next;
  int nights = 0;
  double pause = 0;
  double kmh = 0, want = 0, time = 0, deepest = INF; // m/s for `want`
  int broken = 0, offRoad = 0, most = 0;
  std::vector<std::string> events, said;
  explicit Shift(Mode m) {
    local.all.clear();
    local.set(MODE, nameOf(m));
    startMode();
    ledger = Ledger();
    ledger.open();
    Patrol::Setup s;
    s.speedChecks = s.court = !onDuty && !cityChase;
    s.wanted = criminal || cityChase;
    s.arcade = cityChase;
    s.crashDelay = 60;
    s.traffic = [this] { return traffic.nearby(); };
    s.nearby = [this](P p) { return util::some(traffic.cars, [&](auto& c) { return c.police && distance(c.at(), p) < 58; }); };
    s.sighted = [this](P p, bool) -> std::optional<Unit> {
      auto near = [&](P c) { return distance(c, p) < 34 && relative(p, c).ahead < 1.5; };
      if (auto post = police->leavePost(near)) return post;
      for (auto& c : traffic.cars)
        if (c.police && near(c.at())) {
          Unit u;
          u.move(c.at());
          u.speed = c.speed;
          c.s = c.lo + util::mod(c.s - c.lo + (c.hi - c.lo) / 2, c.hi - c.lo);
          return u;
        }
      return std::nullopt;
    };
    s.bikes = cityChase;
    s.walkable = [](double, double) { return true; };
    s.emit = [this](const std::string& what, const News&) {
      events.push_back(what);
      if (run) run->hear(what);
      // Whatever the police wait for happens at once. The talk, the cell and the
      // trial have a test of their own.
      if (what == "talk" || what == "arrest" || what == "cell" || what == "court" || what == "jail") next = what;
    };
    police = std::make_unique<Patrol>(ledger, s);
    police->lenient = onDuty;
    if (cityChase) run = std::make_unique<CityChase>(*police);
    if (onDuty) {
      Beat::Setup b;
      b.walk = [this](Person& who, std::optional<Way>& way, P to, double dt, double pace) { return police->walk(who, way, to, dt, pace); };
      b.traffic = [this] { return traffic.nearby(); };
      b.emit = [this](const std::string& what, const SuspectRef&) { events.push_back(what); };
      beat = std::make_unique<Beat>(ledger, b);
    }
    loop();
  }
  // Round and round the blocks in the middle of town.
  void loop() {
    const double k = laneSign * 2.2;
    plan = followRoad("Lap", {{me.x, me.z}, {120 + k, -720 + k}, {600 - k, -720 + k}, {600 - k, 240 - k}, {120 + k, 240 - k}, {120 + k, 80}});
    plan.through = true;
  }
  double mph() const { return kmh / 1.609344; }
  Body body() const { return {me.x, me.z, me.yaw, 1.1, 2.43, kmh / 3.6}; }
  void step(double dt, bool drives = true) {
    time += dt;
    if (drives && !police->custody()) {
      if (plan.length - plan.s < 60) loop();
      plan.limit = want;
      // This driver has better brakes than a taxi, and does not mind using them.
      kmh = autopilot(me, plan, kmh, dt);
      if (want < 0.1) kmh = std::max(0., kmh - 40 * dt);
      if (want > 5 && kmh / 3.6 < want) kmh += 14 * dt;
    }
    auto hear = [&](const std::string& s) {
      if (!s.empty()) said.push_back(s);
    };
    if (!onDuty && !criminal && !cityChase && !police->scene)
      for (auto& o : rules.update(dt, me, mph(), time)) hear(police->violation(o));
    if (run) hear(run->update(dt));
    // This driver goes through a roadblock like a ghost. What counts is that no
    // police car drives into the player.
    std::map<Car*, double> before;
    for (Car* c : police->streetCars()) before[c] = clearance(*c, body());
    hear(police->update(dt, body(), mph(), walker ? &*walker : nullptr));
    // The talk takes a moment, so that whoever is watching sees it.
    if (next == "talk" && (pause += dt) < 1) return;
    pause = 0;
    const std::string now = std::exchange(next, "");
    if (now == "talk") police->facts().chased ? police->arrest("record") : void(hear(police->decide(police->crashSite() ? "let_go" : "write_ticket", "Speeding")));
    if (now == "arrest" && !walker) walker.emplace(me.x - laneSign * 1.9, me.z, me.yaw);
    if (now == "cell") police->discharge(60, 2);
    if (now == "court") police->sentenced({2, 60});
    if (now == "jail") nights = police->scene->nights, police->sleepIn();
    if (!police->custody() && walker) walker.reset();
    if (beat) beat->update(dt, body(), mph(), time, officer ? &*officer : nullptr);
    auto units = police->streetCars();
    if (beat)
      for (auto& c : beat->cars) units.push_back(c.get());
    const Lead lead{me, kmh / 3.6, 0};
    traffic.update(dt, time, body(), 1, units, beat && beat->urgent() ? &lead : nullptr, nullptr);
    most = std::max(most, int(police->units.size()));
    for (Car* c : units) {
      if (std::isnan(c->x + c->z + c->yaw + c->speed)) broken++;
      const double gap = clearance(*c, body());
      if (!onDuty && before.count(c) && gap < before[c] - 1e-6) deepest = std::min(deepest, gap);
      if (!road(c->x, c->z)) offRoad++;
    }
    for (auto& c : traffic.cars)
      if (std::isnan(c.x + c.z + c.yaw + c.speed)) broken++;
  }
  bool until(double seconds, const std::function<bool()>& done, bool drives = true) {
    for (double t = 0; t < seconds; t += 1 / 30.) {
      if (done()) return true;
      step(1 / 30., drives);
    }
    return done();
  }
  bool heard(const char* what) const {
    return util::some(said, [&](auto& s) { return s.find(what) != std::string::npos; });
  }
  bool saw(const char* what) const { return util::has(events, std::string(what)); }
  void sane() {
    check(!broken, "every number stays a number");
    check(deepest > -0.35, "nobody drives into the player, closest " + std::to_string(deepest) + " m");
    check(offRoad < 30, "police cars stay on the road, " + std::to_string(offRoad) + " times off it");
  }
  void story() const {
    for (auto& s : said) std::printf("        \"%s\"\n", s.c_str());
  }
};
using Phase = Patrol::Phase;
using Stage = Patrol::Stage;

static void civilian() {
  std::puts("Civilian, nothing wrong");
  {
    Shift s(Mode::civilian);
    s.want = limitAt(s.me) * 0.42;
    // The lights are not this driver's strong point, so they are left out.
    for (int i = 0; i < 30 * 60; i++) s.want = std::min(limitAt(s.me) * 0.42, std::sqrt(8 * std::min(1e6, s.rules.room(s.me, s.mph(), s.time)))), s.step(1 / 30.);
    check(!s.ledger.tickets && s.ledger.cash == 120, "a careful minute costs nothing");
    check(s.police->units.empty(), "and nobody follows");
    s.story();
    s.sane();
  }
  std::puts("Civilian, a little too fast, and stops");
  {
    Shift s(Mode::civilian);
    check(s.until(40,
                  [&] {
                    s.want = (limitAt(s.me) + 9) * 0.447;
                    return s.police->phase == Phase::stop;
                  }),
          "speeding gets a police car");
    const std::string why = s.police->instruction();
    check(why.find("Pull over") != std::string::npos || why.find("Radar") != std::string::npos, "which says so: " + why);
    s.want = 0;
    check(s.until(40, [&] { return s.police->stage() == Stage::talk; }), "the officer comes when the car stands still");
    check(s.until(10, [&] { return s.police->units.empty(); }), "and lets the driver go");
    check(s.ledger.cash <= 120 && s.ledger.cash >= 0, "money left: " + std::to_string(int(s.ledger.cash)));
    s.story();
    s.sane();
  }
  std::puts("Civilian, does not stop, and is caught");
  {
    Shift s(Mode::civilian);
    s.until(40, [&] {
      s.want = 30;
      return s.police->phase == Phase::stop;
    });
    check(s.until(30, [&] { return s.police->phase == Phase::chase; }), "driving on starts a chase");
    s.until(6, [&] { return false; });
    s.want = 0;
    check(s.until(40, [&] { return s.saw("bust"); }), "standing still ends it");
    check(s.until(20, [&] { return s.police->custody(); }), "with an arrest");
    check(s.until(90, [&] { return !s.police->custody() && !s.police->scene; }), "a cell, a morning in court and " + std::to_string(s.nights) + " nights later they are out");
    check(s.police->cases.docket.empty() && s.police->cases.trials == 1, "after which the list is empty");
    s.story();
    s.sane();
  }
  std::puts("Civilian, lights and crashes");
  {
    Shift s(Mode::civilian);
    s.want = 13;
    check(s.until(90, [&] { return s.heard("Ran a red light") || s.heard("Ran a stop sign"); }), "ignoring every light gets noticed");
    s.story();
    Shift c(Mode::civilian);
    c.want = 12;
    c.until(4, [] { return false; });
    Car other;
    other.id = 5;
    const std::string event = c.police->collision(&other, 30, 9, {c.me.x, c.me.z});
    check(event.find("Collision at 20 mph") == 0, "a crash is reported: " + event);
    c.want = 0;
    check(c.until(75, [&] { return !c.police->units.empty(); }), "somebody comes for it");
    check(c.until(60, [&] { return c.heard("Free to go"); }), "and lets them go");
    c.story();
    c.sane();
  }
}
static void crook() {
  std::puts("Criminal");
  Shift s(Mode::criminal);
  s.want = 14;
  check(s.until(150, [&] { return s.police->phase == Phase::chase; }), "a police car recognises the mask");
  s.until(3, [&] { return false; });
  check(s.police->units.size() >= 2, "and calls for help, cars: " + std::to_string(s.police->units.size()));
  s.want = 95;
  check(s.until(80,
                [&] {
                  s.kmh = std::max(s.kmh, 300.);
                  return s.saw("lost");
                }),
        "a very fast car gets away");
  check(s.police->cases.escapes == 1, "which they remember");
  s.story();
  s.sane();
}
static void chase() {
  std::puts("City Chase");
  Shift s(Mode::chase);
  s.want = 33;
  check(s.until(12, [&] { return s.run->stage == CityChase::Stage::chase; }), "it starts after the head start");
  s.until(130, [&] { return s.run->heat >= 4 || s.run->stage == CityChase::Stage::over; });
  check(s.run->heat >= 3 || s.run->stage == CityChase::Stage::over, "the heat goes up: " + std::to_string(s.run->heat) + " after " + clockText(s.run->time));
  check(s.most >= 3, "more cars join in, at most " + std::to_string(s.most));
  std::string tricks;
  for (auto& [name, t] : s.police->cases.tactics) tricks += name + " " + std::to_string(t.worked) + "/" + std::to_string(t.used) + "  ";
  check(!tricks.empty(), "they try things: " + tricks);
  const int before = int(s.police->units.size());
  if (before) {
    UnitRef u = s.police->units[0];
    check(s.police->rammed(u.get(), 20) && u->wrecked && s.run->wrecks == 1, "a hard hit wrecks a cruiser");
  }
  s.want = 0;
  check(s.until(60, [&] { return s.run->stage == CityChase::Stage::over; }), "standing still is the end");
  check(Record::of(Mode::chase).runs == 1 && Record::of(Mode::chase).best > 10, "the record is saved: " + clockText(Record::of(Mode::chase).best));
  check(s.until(10, [&] { return s.run->stage == CityChase::Stage::ready; }) && s.police->units.empty(), "and the next run starts on clear streets");
  s.story();
  s.sane();
}
static void duty() {
  std::puts("Police");
  Shift s(Mode::police);
  s.until(3, [] { return false; }, false);
  auto count = [&](const char* kind) { return std::count_if(s.beat->cars.begin(), s.beat->cars.end(), [&](auto& c) { return c->kind == kind && !c->done; }); };
  check(count("speeding") == 2 && count("wanted") == 1, "two people speed and one is wanted");
  auto tail = [&](const SuspectRef& c, double seconds, const std::function<bool()>& done) {
    return s.until(
        seconds,
        [&] {
          if (done()) return true;
          // Right behind them, wherever they go.
          const P p = beside(c->at(), 0, 11);
          s.me = {p.x, p.z, c->yaw};
          s.kmh = c->kmh;
          return false;
        },
        false);
  };
  // Straight to the goal, which is enough for somebody who sees it.
  auto go = [&](P to, double pace) {
    const double left = distance(s.officer->at(), to), step = std::min(left, pace / 30);
    if (left < 0.22) return;
    s.officer->yaw = std::atan2(s.officer->x - to.x, s.officer->z - to.z);
    s.officer->x += (to.x - s.officer->x) / left * step, s.officer->z += (to.z - s.officer->z) / left * step;
  };
  // Runs after whoever ran away, and brings them back to the car.
  auto run = [&] {
    double took = 0;
    s.until(
        40,
        [&] {
          if (!s.beat->runner || s.beat->canCuff(&*s.officer)) return true;
          go(s.beat->runner->at(), 5.96);
          took += 1 / 30.;
          return false;
        },
        false);
    if (!s.beat->runner) return check(false, "nobody gets away on foot from somebody who sprints");
    const double far = distance(s.beat->runner->at(), s.me);
    check(took < 30 && s.beat->cuff(&*s.officer), "a sprint of " + T::fixed(took, 1) + " s ends in handcuffs, " + std::to_string(int(far)) + " m from the car");
  };
  auto bring = [&] {
    const double cash = s.ledger.cash;
    const int arrests = s.ledger.duty.arrests;
    const P door = beside(s.me, -laneSign * 2.4, 0);
    const bool there = s.until(
        120,
        [&] {
          if (s.beat->canLoad(&*s.officer)) return true;
          go(door, 3);
          return false;
        },
        false);
    check(there && s.beat->load() && s.ledger.cash == cash + 150 && s.ledger.duty.arrests == arrests + 1 && !s.beat->runner, "the prisoner goes in the back of the car, for 150");
  };
  int seen[3] = {};
  double before = s.ledger.cash;
  for (int i = 0; i < 9; i++) {
    s.until(1, [] { return false; }, false);
    if (!s.beat->target()) s.beat->next();
    SuspectRef c;
    for (auto& o : s.beat->cars)
      if (!o->done && (i % 3 == 1 ? o->kind == "wanted" : o->kind == "speeding")) c = o;
    if (!c) {
      check(false, "somebody is there to pull over");
      s.until(12, [] { return false; }, false);
      continue;
    }
    s.beat->siren = true;
    const bool stopped = tail(c, 60, [&] { return c->state == Suspect::State::stopped; });
    s.kmh = 0;
    s.beat->siren = false;
    const P out = beside(s.me, -laneSign * 2, 0);
    s.officer.emplace();
    s.officer->x = out.x, s.officer->z = out.z, s.officer->yaw = out.yaw;
    const std::string label = Beat::label(*c) + (c->fled ? ", ran" : ", stopped");
    if (c->kind == "wanted") {
      check(stopped && s.beat->runner && !s.beat->runner->cuffed && c->empty, label + ", and got out to run");
      if (s.beat->runner) run(), bring();
      seen[2]++;
    } else {
      const P at = Beat::window(*c);
      s.officer->x = at.x, s.officer->z = at.z;
      check(stopped && !s.beat->canTalk(&*s.officer), label + ". The driver has to get out first");
      s.until(1, [] { return false; }, false);
      const bool talks = s.beat->canTalk(&*s.officer);
      const std::string facts = talks ? s.beat->check() : "";
      // The right decision for everybody.
      const char* pick = c->fled ? "arrest" : c->over >= 20 ? "court" : "ticket";
      const auto v = talks ? s.beat->decide(pick) : std::nullopt;
      check(v && v->right && v->pay > 0, facts + " > " + pick + ", " + s.beat->instruction(&*s.officer));
      if (c->fled) {
        check(s.beat->runner && s.beat->runner->cuffed && c->empty && !c->driver, "straight from the window into handcuffs");
        if (s.beat->runner) bring();
      }
      seen[c->fled ? 0 : 1]++;
    }
    s.officer.reset();
    // Off to somewhere else, so that new calls come in.
    s.me = {s.me.x > 400 ? 120 + laneSign * 2.2 : 600 + laneSign * 2.2, -300. + i % 3 * 240, 0};
    s.until(12, [] { return false; }, false);
  }
  check(seen[0] && seen[1] && seen[2], "some run, some do not, and some get out and run");
  check(s.ledger.cash > before && s.ledger.duty.arrests > 0 && s.ledger.duty.tickets > 0, "the work pays: " + std::to_string(int(s.ledger.cash - before)));
  for (const char* what : {"call", "target", "flee", "yield", "stopped", "door", "check", "decided", "bail", "cuffed", "arrested", "release"})
    check(s.saw(what), std::string("everybody hears about: ") + what);
  // Left alone, they get away.
  {
    const SuspectRef c = s.beat->spawn("wanted", s.me);
    if (c) s.beat->bolt(c);
    s.kmh = 0;
    check(c && s.until(120, [&] { return s.saw("escaped"); }, false), "left alone, they get away");
  }
  // Decisions are judged on the facts, and what the computer knows only counts
  // after asking it.
  struct Case {
    int over;
    bool uninsured, checked;
    const char *hidden, *pick;
    bool right;
  };
  for (const Case& k : {Case{0, 0, 0, "", "ticket", false},
                        {0, 0, 0, "", "warn", true},
                        {0, 0, 0, "", "arrest", false},
                        {14, 0, 0, "", "warn", true},
                        {31, 0, 0, "", "warn", false},
                        {31, 0, 0, "", "court", true},
                        {14, 0, 0, "", "arrest", false},
                        {0, 1, 0, "", "ticket", false},
                        {0, 1, 1, "", "ticket", true},
                        {0, 0, 1, "fraud", "arrest", true},
                        {0, 0, 1, "fraud", "warn", false}}) {
    Suspect c;
    c.kind = "check";
    c.over = k.over, c.uninsured = k.uninsured, c.checked = k.checked, c.hidden = k.hidden;
    const Verdict v = Beat::judge(c, k.pick);
    check(v.right == k.right && (k.right || v.pay <= 0), std::to_string(k.over) + " over" + (k.uninsured ? ", uninsured" : "") + (*k.hidden ? ", wanted" : "") +
                                                             (k.checked ? ", checked" : "") + ": " + k.pick + " is " + (k.right ? "right" : "wrong"));
  }
  // A drive through town stays on the road, in its own lane.
  bool stays = true, side = true;
  for (int n = 0; n < 12; n++) {
    const Route plan = wander({600 + laneSign * 2.2, -900, 0}, n);
    stays &= plan.length > 400;
    for (double at = 0; at < plan.length; at += 3) {
      const P p = plan.at(at), q = plan.at(std::min(plan.length, at + 1));
      stays &= road(p.x, p.z) && district(p.x, p.z) != nullptr;
      const double yaw = std::atan2(p.x - q.x, p.z - q.z);
      const auto mid = [](double v) { return v - util::round(v / 120) * 120; };
      if (std::abs(mid(p.z)) > 20 && std::abs(mid(p.x)) < 8) side &= mid(p.x) * std::cos(yaw) * laneSign > 0;
      if (std::abs(mid(p.x)) > 20 && std::abs(mid(p.z)) < 8) side &= -mid(p.z) * std::sin(yaw) * laneSign > 0;
    }
  }
  check(stays, "a drive through town never leaves the road");
  check(side, "and keeps to its own side of it");
  s.sane();
}
// Somebody on foot, and everybody they meet.
static void people() {
  const auto anywhere = [](double, double) { return true; };
  Walker w(0, 0, 0);
  w.start({.count = 10});
  Walker::Event event{};
  for (int i = 0; i < 600 && event == Walker::Event::none; i++) event = w.update(1 / 60., anywhere);
  check(event == Walker::Event::standing && std::abs(w.z + 7.4) < 0.05 && std::abs(w.x) < 1e-9, "ten steps are 7.4 m: " + std::to_string(-w.z));
  check(w.jump() && !w.jump(), "nobody jumps in the air");
  double top = 0, t = 0;
  while (!w.fallen(1 / 120.) && t < 3) top = std::max(top, w.air), t += 1 / 120.;
  check(top > 0.5 && top < 0.6 && t > 0.5 && t < 0.7, "a jump is " + std::to_string(int(top * 100)) + " cm high");
  w = Walker(0, 0, 0);
  w.start({});
  for (int i = 0; i < 300; i++) event = w.update(1 / 60., [](double, double z) { return z > -3; });
  check(w.z > -3 && !w.remaining, "a wall stops them");
  int missing = 0, parts = 0;
  for (auto& who : passers)
    for (int level = 0; level < 4; level++) parts++, missing += shape("head-" + who.face, level).count() == 0 || shape("hair-" + who.face + "-" + who.hair, level).count() == 0;
  check(!missing && passers.size() > 20, std::to_string(passers.size()) + " passers-by have a head, " + std::to_string(missing) + " of " + std::to_string(parts) + " missing");
  // A minute of a busy street.
  T::Scene scene;
  Crowd crowd(scene.root);
  Person me;
  me.x = 105, me.z = 52;
  const T::Vector3 eye{105, 2, 55};
  size_t full = 0, met = 0;
  double fastest = 0;
  std::map<int, P> before;
  for (double s = 0; s < 60; s += 1 / 15.) {
    crowd.update(eye, s, &me, 1);
    std::map<int, P> after;
    for (auto& [id, actor] : crowd.cast) {
      const P at = actor->walker.at();
      after[id] = at;
      if (auto it = before.find(id); it != before.end()) fastest = std::max(fastest, std::hypot(at.x - it->second.x, at.z - it->second.z) * 15);
    }
    before = after;
    full = std::max(full, crowd.cast.size());
    if (const auto p = crowd.nearest(me.x, me.z, 2.5); p && !met) met = 1, crowd.talk(*p, me.at(), 5);
  }
  check(full > 0 && full <= 14, "at most 14 people in full detail: " + std::to_string(full));
  check(fastest < 12, "nobody jumps from place to place, at most " + std::to_string(fastest) + " m/s");
}
int main(int argc, char** argv) {
  for (int i = 0; i < 4; i++) {
    if (argc > 1 && std::strcmp(argv[1], worlds[i].key)) continue;
    std::printf("== %s\n", worlds[i].city);
    startWorld(Region(i));
    startWardrobe();
    startCareer();
    startModels();
    people();
    civilian();
    crook();
    chase();
    duty();
  }
  std::printf("%d checks, %d wrong\n", checks, wrong);
  return wrong ? 1 : 0;
}
