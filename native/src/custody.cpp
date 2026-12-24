// Port of the parts of main.js and life.js that belong to the police: what the
// game does when they stop, arrest, question, try and lock up the player.
#include "career.hpp"
#include "detour.hpp"
#include "game.hpp"
#include "navigation.hpp"
#include "voices.hpp"
#include "world.hpp"
#include <utility>

using Stage = Patrol::Stage;
constexpr double PATROL = 58; // metres in which a police car on its round sees something

static std::string clockAt(double hour) {
  const int m = int(util::round(util::mod(hour, 24) * 12)) * 5;
  char text[8];
  std::snprintf(text, sizeof text, "%02d:%02d", m / 60 % 24, m % 60);
  return text;
}
void Game::startPolice() {
  Patrol::Setup setup;
  setup.speedChecks = setup.court = !onDuty && !cityChase;
  setup.wanted = criminal || cityChase;
  setup.arcade = setup.bikes = cityChase;
  setup.crashDelay = 60;
  setup.armed = [this] { return ledger.gun; };
  setup.traffic = [this] { return traffic.nearby(); };
  setup.nearby = [this](P p) { return util::some(traffic.cars, [&](auto& c) { return c.police && std::hypot(c.x - p.x, c.z - p.z) < PATROL; }); };
  setup.sighted = [this](P me, bool foot) { return sighted(me, foot); };
  setup.emit = [this](const std::string& what, const News& told) { heard(what, told); };
  setup.walkable = town.walkable;
  setup.choose = [](const Patrol::Chase& c, std::function<void(const std::string&)> give) {
    thinking.dispatch({c.mph, c.range, c.available, c.results}, [give](const Answer& a) { give(a.calls.empty() ? "" : a.calls[0].name); });
  };
  setup.victims = [this] { return rescue ? rescue->waiting() : std::vector<CasualtyRef>(); };
  setup.aid = [this](const Casualty& v) { return rescue->firstAid(v); };
  police = std::make_unique<Patrol>(ledger, setup);
  police->lenient = onDuty;
  summons = std::make_unique<Summons>(*police);
  lastHour = sky.climate.hour;
  Cops::Hands h;
  h.courtroom = [this]() -> Room& { return roomFor(COURT); };
  // Out of the car and into handcuffs. From here the police move the player.
  h.arrest = [this] {
    interrupt();
    talk.clear();
    if (!walker) seat(true);
    walker->stop();
    keys.clear();
    footThird = true;
    look = pitch = 0;
    watching.reset();
    hud.say("Under arrest");
  };
  h.seated = [this] {
    footThird = false;
    look = pitch = 0;
    phone->hide();
  };
  h.jailed = [this](P at) {
    walker.emplace(at.x, at.z, at.yaw);
    footThird = false;
    look = pitch = 0;
    keys.clear();
    nav.reset();
    talk.clear();
  };
  // Back on the street next to the car, a little later in the day.
  h.freed = [this](double hour) {
    walker.reset();
    fade.reset();
    dryDock();
    seat(true);
    sky.climate.hour = hour;
    lastHour = hour;
    beams.reset();
    watching.reset();
  };
  h.storm = [this] {
    leave();
    hud.say("Police are inside");
  };
  // A cruiser hits the rear corner: the car slews round and loses its speed.
  h.spin = [this] {
    nav.reset(), task.reset();
    speed *= 0.2;
    slew = 3.4;
    shake = 1;
  };
  h.shake = [this](double force) { shake = std::max(shake, force); };
  h.facts = [this] {
    Facts f;
    f.hour = sky.climate.hour;
    f.trip = lastTrip;
    if (ledger.job >= 0) f.job = businesses[size_t(ledger.job)].role;
    for (auto& p : places) f.places.push_back(p.name);
    for (auto& b : businesses) f.places.push_back(b.name), f.roles.push_back(b.role);
    return f;
  };
  cops = std::make_unique<Cops>(scene, *police, sound, h);
}
// ---- On duty ---------------------------------------------------------------------
void Game::startDuty() {
  Beat::Setup setup;
  setup.walk = [this](Person& who, std::optional<Way>& way, P target, double dt, double pace) { return police->walk(who, way, target, dt, pace); };
  setup.walkable = town.walkable;
  setup.traffic = [this] { return traffic.nearby(); };
  Duty::Hands h;
  h.car = [this] { return vehicle; };
  h.walker = [this]() -> Walker* { return walker && !shop && !shown() ? &*walker : nullptr; };
  h.board = [this] { board(); };
  h.say = [this](const std::string& text) { hud.say(text); };
  duty = std::make_unique<Duty>(scene, town, traffic, ledger, sound, setup, h);
}
// Whoever is hurt in a crash, and the ambulance that comes for them.
void Game::startRescue() {
  Rescue::Setup on;
  on.walk = [this](Person& who, std::optional<Way>& way, P target, double dt, double pace) { return police->walk(who, way, target, dt, pace); };
  on.cars = [this] {
    std::vector<const Body*> list;
    for (Car* c : traffic.nearby()) list.push_back(c);
    for (Car* c : police->streetCars()) list.push_back(c);
    return list;
  };
  on.player = [this] {
    const Person* foot = shop ? nullptr : walker ? &*walker : nullptr;
    return Rescue::Player{body(), foot, (walker ? !walker->remaining : speed < 0.2) && !shop && !police->custody()};
  };
  on.walkable = town.walkable;
  on.emit = [this](const std::string& what, P at, double power) {
    if (what == "examine") {
      const bool big = power >= 14;
      hud.say(big ? "Paramedic · No serious injuries" : "Paramedic · You're alright");
      // Never over the officer at the other window.
      if (!police->scene)
        voices.speak(big ? "That was a big one. Any pain in your neck or back? No? Alright, you're good to go." : "Let me have a look at you. No cuts, good pulse. You're alright.",
                     "medic");
    } else if (what == "rant") {
      // Taken in turn, so nobody says the same thing twice in a row.
      static const char* const rants[] = {
          "Are you blind, mate? Look at my car!",
          "What was that? Did you even see me?",
          "I only bought this last month! You're paying for it!",
          "I want your insurance. And don't you dare drive off!",
          "Where did you learn to drive, a dodgem track?",
          "Brilliant. Absolutely brilliant. I'm late for work now!",
      };
      const std::string line = rants[rant++ % std::size(rants)];
      hud.say("Driver: “" + line + "”");
      if (!police->scene) voices.speak(line, "driver");
    } else {
      if (what == "ambulance") report(Newsroom::crash);
      cops->cue(what, {at});
    }
  };
  rescue = std::make_unique<Rescue>(on);
  medics = std::make_unique<Paramedics>(scene, *rescue);
}
// Whoever sees the player: a police car on its round or parked with a radar. It
// leaves its round to give chase.
std::optional<Unit> Game::sighted(P me, bool foot) {
  auto near = [&](P c) { return distance(c, me) < (foot ? 24 : 34) && (foot || relative(me, c).ahead < 1.5); };
  if (auto post = police->leavePost(near)) return post;
  for (auto& c : traffic.cars) {
    if (!c.police || c.motion || c.stalled > 0 || !near(c.at())) continue;
    Unit seen;
    seen.move(c.at());
    seen.speed = c.speed;
    // Another one takes over the round, on the far side of town.
    const double lo = c.edge ? c.edge->start + 40 : c.lo, hi = c.edge ? c.edge->end - 40 : c.hi;
    c.s = lo + util::mod(c.s - lo + (hi - lo) / 2, hi - lo);
    return seen;
  }
  return std::nullopt;
}
void Game::heard(const std::string& what, const News& told) {
  // Caught running means standing still, not climbing into the car.
  if (what == "bust" && walker) interrupt(), talk.clear(), keys.clear(), hud.say("Busted");
  if (what == "bust") {
    // The bag goes back, and the police know what was in it.
    if (police->robbed && heist.loot) police->robbed->amount = heist.loot;
    heist.settle();
    escape->abort();
  }
  if (what == "lost" && told.special) escape->settled();
  if (!onDuty && !cityChase && (what == "chase" || what == "bust")) escape->tempt();
  // With the next call already on its way, the bag is not safe yet.
  if (what == "lost" && heist.response == INF) payoff = heist.settle();
  if (run)
    if (const std::string text = run->hear(what); !text.empty()) {
      police->announce(text);
      hud.say(text);
    }
  if (what == "bust") report(Newsroom::arrest);
  if (what == "lost") report(Newsroom::lost);
  if (what == "chase") report(Newsroom::chase);
  if (what == "sentenced") report(Newsroom::trial, {.free = told.special, .nights = int(told.value), .amount = police->scene ? police->scene->amount : 0});
  cops->cue(what, told);
}
Room* Game::shown() const {
  Room* r = cops ? cops->room() : nullptr;
  return r ? r : shop ? room : nullptr;
}
bool Game::jailed() const { return police->stage() == Stage::jail; }
// In handcuffs the police move the player. In a cell they can walk around.
bool Game::arrested() const { return police->custody() && !jailed(); }
// Turn to the officer at the window, then back to the road.
void Game::attend() {
  const bool now = police->stage() == Stage::talk;
  if (now == std::exchange(attending, now) || walker || police->custody()) return;
  // In the driver's seat that means turning to face them and looking up.
  if (third)
    look = pitch = 0;
  else
    gaze = now ? P{laneSign * 1.66, 0.24} : P{0, 0};
}
// On paper, and kept with the texts.
void Game::letter(const std::string& from, const std::string& text) {
  hud.note(from, text);
  escape->note(from, text);
}
// A ticket leads to a hearing, and a missed hearing to a warrant.
void Game::courtDates() {
  const double hour = sky.climate.hour, passed = util::mod(hour - lastHour + 24, 24);
  lastHour = hour;
  if (onDuty) return;
  const std::string news = summons->update(passed), court = venueName(COURT);
  if (news.empty()) return;
  if (news == "summoned") {
    std::string list;
    for (auto& c : summons->charges()) list += (list.empty() ? "" : ", ") + c;
    letter(court, "You are summoned to appear at " + clockAt(hour + summons->due().value_or(0)) + " for " + list +
                      ". Plead guilty or tell the judge your side. Anybody who does not come gets a warrant.");
  } else if (news == "called")
    letter(court, "Your hearing starts now. The doors stay open until " + clockAt(hour + Summons::DOORS) + ".");
  else
    letter(court, "You did not appear. A warrant is out for your arrest, and every police car has it.");
  sound.paper();
}
std::string Game::courtCard() const {
  if (criminal || onDuty || cityChase || shown() || !police->units.empty() || police->custody() || police->afloat || fade) return "";
  const std::string court = venueName(COURT);
  if (summons->warrant()) return "Warrant out for you · Turn yourself in at the " + court;
  const auto due = summons->due();
  if (!due) return "";
  const double hour = sky.climate.hour;
  if (summons->open()) return "Hearing now, until " + clockAt(hour + *due + Summons::DOORS) + " · Take me to the " + court;
  const auto list = summons->charges();
  return "Court at " + clockAt(hour + *due) + (list.empty() ? "" : " · " + list[0]) + (list.size() > 1 ? " and " + std::to_string(list.size() - 1) + " more" : "");
}
void Game::surrender() {
  if (!police->cases.count()) return hud.say("You have no open charges");
  if (heist.hot() || !police->units.empty() || marine.phase) return hud.say("Not with the police after you");
  leave();
  interrupt();
  police->surrender(summons->due() ? "hearing" : "surrender", sky.climate.hour);
}
void Game::bail() {
  if (!jailed() || fade || police->postBail()) return;
  hud.say("Bail is " + std::string(world->money) + util::thousands(police->bail()) + " · You have " + world->money + util::thousands(ledger.cash));
}
// Watch the arrest from the right, then walk behind them to the cruiser. On a
// narrow pavement, from the left.
void Game::watchArrest(double dt) {
  const Walker& w = *walker;
  const bool cuffing = police->stage() == Stage::cuff;
  // Cut to the walk once they have turned towards the cruiser.
  if (!cuffing && !walking && police->scene->t > 0.6)
    walking = true, watching.reset();
  else if (cuffing)
    walking = false;
  const auto spot = [&](double turn) { return P{w.x + 3.1 * std::sin(w.yaw + turn), w.z + 3.1 * std::cos(w.yaw + turn)}; };
  const auto cars = police->blockers();
  P at = spot(cuffing ? 1.25 : 0.75);
  for (const double turn : {cuffing ? 1.25 : 0.75, cuffing ? -1.25 : -0.75, 2.2, -2.2, 0.}) {
    const P p = spot(turn);
    if (!town.walkable(p.x, p.z) || util::some(cars, [&](auto* c) { return gap(*c, p) <= 0.4; })) continue;
    at = p;
    break;
  }
  const T::Vector3 goal(at.x, 1.7, at.z);
  watching = watching ? *watching + (goal - *watching) * (1 - std::exp(-2.4 * std::min(0.1, dt))) : goal;
  cam.position = *watching;
  cam.lookAt({w.x, 1.1, w.z});
  cam.fov = 55;
}
// Like a film: from in front of the car, with the officer at the window and the
// cruiser behind. Dragging looks around them.
void Game::watchTalk() {
  const double a = vehicle.yaw, cos = std::cos(a), sin = std::sin(a), slow = std::min(1., police->scene->t / 25), turn = a + look - laneSign * 0.22, far = 5 - slow * 0.5;
  const bool narrow = screen.w < 1000;
  cam.position.set(vehicle.x - laneSign * 0.8 * cos - far * std::sin(turn), std::max(0.5, 1.75 - pitch * 2), vehicle.z + laneSign * 0.8 * sin - far * std::cos(turn));
  // The officer stands left of the middle, next to the conversation.
  const double aside = laneSign * (narrow ? 1.5 : 2.5);
  cam.lookAt({vehicle.x - aside * cos, narrow ? 0.7 : 1.05, vehicle.z + aside * sin});
  cam.fov = 46;
}
