// Port of the parts of life.js about people and cars on the street and about
// robberies: talking, a punch, taking a car, the till, the display cases, and
// getting away with it.
#include "game.hpp"
#include "voices.hpp"
#include "world.hpp"
#include <utility>

static std::string price(double n) { return world->money + util::thousands(n); }
static std::string capital(std::string s) {
  if (!s.empty()) s[0] = char(std::toupper(s[0]));
  return s;
}
void Game::startStreet() {
  heist = Heist([this](Heist::News what, const Door& at) { robbed(what, at); });
  strangers = std::make_unique<Strangers>(
      crowd,
      [this] {
        Around c;
        c.city = world->city;
        c.time = sky.climate.label.substr(0, sky.climate.label.find(' '));
        c.weather = util::lower(sky.climate.label.substr(sky.climate.label.rfind(' ') + 1));
        c.wanted = !police->units.empty() || heist.hot();
        std::vector<const Door*> open;
        for (auto& d : town.shops)
          if (d.style < HOME) open.push_back(&d);
        if (!open.empty()) c.place = venueName(open[size_t(seconds / 97) % open.size()]->style);
        c.car = model.name;
        return c;
      },
      // Nobody stops for a chat while the police are on to you.
      [this](const Walker& w) { return atLarge() && police->units.empty() && !onDuty && !criminal && !cityChase && !paused && !phone->open && !(w.air > 0) && !games->holding(); });
  // Two red lamps above the door while the alarm rings.
  beacon = T::Mesh(T::BoxGeometry(0.24, 0.34, 0.5), T::MeshBasicMaterial({.color = 0x300806}));
  beacon->visible = false;
  scene.add(beacon);
}
// On the pavement with both hands free.
bool Game::atLarge() const { return walker && !shown() && !police->custody() && !police->scene && !heist.busy() && !fade && !theft; }
// Somebody to talk to, or a car to take, when nothing else is here.
Game::Meet Game::met() const {
  Meet m;
  if (!atLarge() || walker->air > 0 || fleeing || strangers->open() || cityChase || games->events.active()) return m;
  m.person = crowd.nearest(walker->x, walker->z, 2.1);
  if (!onDuty)
    if (const auto prey = stealable(traffic.nearby(), walker->at()); prey && (!m.person || prey->d <= m.person->d)) m.person.reset(), m.car = prey->car;
  return m;
}
void Game::talkTo(const Crowd::Passer& p) {
  const bool wanted = !police->units.empty() || heist.hot(), scared = seconds < frightened;
  const int times = stopped[p.id]++;
  const std::string line = chat({.id = p.id,
                                 .times = times,
                                 .city = world->city,
                                 .weather = sky.climate.label.substr(sky.climate.label.rfind(' ') + 1),
                                 .hour = sky.climate.hour,
                                 .mode = mode,
                                 .wanted = wanted,
                                 .scared = scared});
  if (!crowd.talk(p, walker->at(), 2.2 + double(line.size()) * 0.07)) return;
  walker->stop();
  walker->yaw = std::atan2(walker->x - p.at.x, walker->z - p.at.z);
  look = 0;
  // An ordinary passer-by is up for a proper chat. Somebody scared, tired of
  // you or facing a mask just says their piece.
  if (times < 3 && !scared && !criminal && !onDuty && !wanted) return strangers->start(p, line);
  crowd.meeting(p.id)->talking = true;
  hud.say("“" + line + "”");
  voices.speak(line, p.woman ? "stoppedWoman" : "stoppedMan", {.variant = p.id, .done = [this, id = p.id] {
                                                                 if (auto* m = crowd.meeting(id)) m->talking = false;
                                                               }});
}
// A right hand at whoever is in front.
bool Game::punch() {
  if (paused || !atLarge() || swing || walker->air > 0 || onDuty) return false;
  swing = 1e-4;
  landed = false;
  walker->stop();
  walker->pose = Pose::punch;
  walker->swing = 0;
  if (!muted()) sound.punch(false);
  return true;
}
void Game::blow() {
  const P at = fist(walker->at());
  const auto p = crowd.nearest(at.x, at.z, 0.85);
  if (!p) return;
  crowd.knock(*p, walker->at());
  if (!muted()) sound.punch(true);
  frightened = seconds + 20;
  shake = std::max(shake, 0.25);
  if (criminal || cityChase) return hud.say("Knocked them down");
  hud.say("Knocked them down · Assault reported" + police->charge(80, "Assault", std::string("Punched somebody in ") + world->city));
}
// Glass first, then the door, then the car is yours to drive.
void Game::breakIn(Car& c) {
  theft = Theft{&c};
  c.speed = 0;
  c.stalled = std::max(c.stalled, 3.);
  walker->stop();
  walker->yaw = std::atan2(walker->x - c.x, walker->z - c.z);
  walker->pose = Pose::smash;
  walker->swing = 0;
  hud.say("Breaking in…");
}
void Game::hands(double dt) {
  Walker* w = walker && !shown() ? &*walker : nullptr;
  if (swing) {
    swing += dt;
    if (w) w->swing = swing / 0.42;
    if (!landed && swing > 0.16 && w) landed = true, blow();
    if (swing > 0.42 || !w) {
      swing = 0;
      if (w && w->pose == Pose::punch) w->pose = Pose::none;
    }
  }
  if (!theft) return;
  Car& c = *theft->car;
  theft->t += dt;
  if (w) w->swing = theft->t / 0.55;
  if (theft->t > 0.3 && !theft->glass) {
    theft->glass = true;
    if (!muted()) sound.glass();
  }
  c.ajar = util::clamp((theft->t - 0.55) / 0.45, 0, 1);
  if (theft->t <= 1.15 && w) return;
  theft.reset();
  if (!w) return;
  w->pose = Pose::none;
  c.taken = true;
  c.ajar = c.stalled = 0;
  ledger.steal(Traffic::kindOf(c), Traffic::paintOf(c));
  vehicle = c.at();
  speed = 0;
  interrupt();
  drive("stolen", -1);
  damage.repair();
  showDamage();
  seat(false);
  if (!muted()) sound.door();
  if (criminal || cityChase) return hud.say(model.name + " · Drive");
  const std::string event = police->violation({"Car theft", std::string("Stole a car in ") + world->city, 250});
  hud.say(event.empty() ? model.name + " · The owner is calling the police" : event);
}
// ---- Robbery -----------------------------------------------------------------------
void Game::robbed(Heist::News what, const Door& at) {
  using News = Heist::News;
  static const char* const pleas[] = {"Okay, okay! Take it, just take it!", "Please, don't hurt me! The register's open!", "It's yours! I don't get paid enough for this!"};
  static const char* const wallets[] = {"Alright, alright! Take it! Just don't hurt anybody!", "That's my rent, you absolute… fine. Fine! Here!",
                                        "There's nothing in it but a bus pass and my lunch money!"};
  const bool loud = !muted();
  Walker* w = walker ? &*walker : nullptr;
  const auto pose = [&](Pose p) {
    if (w) w->pose = p;
  };
  switch (what) {
    case News::holdup: {
      w->stop();
      w->yaw = 0;
      pose(Pose::bagging);
      if (loud) sound.cash();
      const std::string line = pleas[plea++ % 3];
      hud.say("Clerk: “" + line + "”");
      voices.speak(line, "clerk");
      if (ledger.job == at.style) ledger.cancel();
      break;
    }
    case News::swing:
      w->stop();
      w->yaw = w->x < 0 ? PI / 2 : -PI / 2;
      pose(Pose::smash);
      if (ledger.job == JEWELER) ledger.cancel();
      break;
    case News::glass:
      room->open(heist.at);
      if (loud) sound.glass();
      pose(Pose::none);
      hud.say("+" + price(CASE_VALUE) + " in the bag");
      break;
    case News::alarm:
      heist.repeat = police->alarm();
      pose(Pose::none);
      sound.stopAlarm();
      if (loud) sound.alarm([this, at]() -> std::optional<P> { return shop && heist.in(*shop) ? std::nullopt : std::optional(P{at.x, at.z}); });
      beacon->position.set(at.x - at.side * 0.62, 4.55, at.z);
      if (shop && shop->style != JEWELER && shop->style != BAR) bolt();
      break;
    case News::lock:
      w->stop();
      w->yaw = at.side * PI / 2;
      pose(Pose::bagging);
      if (loud) sound.lock();
      hud.say("Picking the lock · Stay still");
      break;
    case News::open:
      pose(Pose::none);
      if (loud) sound.door(P{at.x, at.z});
      enter(at);
      break;
    case News::tipped:
      heist.repeat = police->alarm();
      break;
    case News::reach:
      w->stop();
      pose(Pose::bagging);
      if (heist.item.name == "a wallet") {
        const std::string line = wallets[plea++ % 3];
        hud.say("“" + line + "”");
        voices.speak(line, "driver");
      }
      break;
    case News::taken:
      pose(Pose::none);
      room->open(heist.at);
      if (loud) sound.cash();
      hud.say("+" + price(heist.item.value) + " · " + capital(heist.item.name));
      break;
    case News::cleared:
      bolt();
      break;
    case News::raid:
      police->raid(Crime{venueName(at.style), heist.loot, at.style == FLATS, at}, walker || shop, heist.recognized);
      break;
  }
}
// The alarm is ringing: run for the door and on to the car. Any movement key
// takes over.
void Game::bolt() {
  fleeing = true;
  walker->start({.sprint = true});
  hud.say("Alarm! Run!");
}
// The X key.
void Game::crime() {
  if (paused || fade) return;
  if (jailed()) return bail();
  if (!shop) {
    const Door* d = doorNear();
    if (criminal && d && d->style == FLATS && !police->custody() && !heist.busy()) heist.pick(*d);
    return;
  }
  if (police->custody()) return;
  const Chance c = room->spot(*walker);
  ordering = false;
  if (c.id == "case")
    heist.smash(*shop, c.index);
  else if (c.id == "take")
    heist.take(*shop, c.index, {c.value, c.seconds, c.name});
  else if (c.id == "counter" && !heist.raise(*shop) && !heist.busy())
    hud.say(shop->style == JEWELER ? "The money is in the display cases" : "The register is empty");
}
void Game::robbing(double dt) {
  // Grabbing the money and walking away from it do not mix.
  if (heist.busy() && walker) {
    if (walker->remaining) heist.interrupt();
    walker->swing = heist.t / 0.75;
  }
  heist.update(dt);
  if (heist.repeat && heist.response < INF && util::some(traffic.cars, [&](auto& c) { return c.police && distance(c.at(), here()) < 58; })) heist.dispatch(true);
  if (shop && walker && heist.hot() && !fade) {
    Walker& w = *walker;
    if (fleeing) {
      // Around the tables first, then straight for the door.
      const P goal = std::abs(w.x) > 0.8 && w.z < 0.1 ? P{0, 0.3} : P{0, 5.2};
      w.yaw += angle(bearing(w.at(), goal) - w.yaw) * std::min(1., dt * 9);
      if (!w.remaining) fleeing = false;
    }
    if (w.z > 4.2 && std::abs(w.x) < 1.3) {
      const bool onward = std::exchange(fleeing, false);
      leave();
      if (onward && !keys.moving()) perform("Enter");
    }
  }
  if (!heist.alarm() && beacon->visible) sound.stopAlarm();
  beacon->visible = heist.alarm();
  beacon->material()->color = std::sin(sky.climate.seconds * 11) > 0 ? T::Color(6, 0.4, 0.2) : T::Color(0.25, 0.03, 0.02);
  if (payoff) {
    ledger.earn("Robbery", payoff);
    const std::string event = "Got away · +" + price(payoff);
    police->announce(event);
    hud.say(event);
    payoff = 0;
  }
}
// What there is to take around town, the closest one of each kind.
std::vector<Phone::Row> Game::scores() {
  struct Score {
    int style;
    double worth;
    const Door* door;
  };
  std::vector<Score> list;
  const auto add = [&](int style, double worth) {
    if (const Door* d = nearestShop(town.shops, here(), style)) list.push_back({style, worth, d});
  };
  double flat = 0, wallets = 0;
  for (auto& l : LOOT) flat += l.value;
  for (const double w : WALLETS) wallets += w;
  add(FLATS, flat);
  add(JEWELER, CASES * CASE_VALUE);
  for (int i = 0; i < int(businesses.size()); i++)
    if (i != JEWELER) add(i, businesses[size_t(i)].till + (i == BAR ? wallets : 0));
  std::stable_sort(list.begin(), list.end(), [](auto& a, auto& b) { return a.worth > b.worth; });
  std::vector<Phone::Row> rows;
  for (auto& s : list) {
    const double far = distance(here(), {s.door->x, s.door->z});
    rows.push_back({venueName(s.style),
                    (far >= 950 ? T::fixed(far / 1000, 1) + " km" : std::to_string(int(util::round(far))) + " m") + (heist.closed(*s.door) ? " · Already done" : ""),
                    price(s.worth), [this, style = s.style] { phone->hide(), travel(style); }, false});
  }
  return rows;
}
