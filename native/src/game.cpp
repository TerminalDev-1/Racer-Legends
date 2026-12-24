#include "game.hpp"
#include "fabric.hpp"
#include "houses.hpp"
#include "../platform/platform.hpp"
#include "greenery.hpp"
#include "microphone.hpp"
#include "../engine/pattern.hpp"
#include "navigation.hpp"
#include "voices.hpp"
#include "terminal-floor.hpp"
#include "world.hpp"
#include <utility>

Options options;
static const char* const MUTED = "racer-muted";
bool Game::muted() { return local.get(MUTED).has_value(); }
void Game::mute(bool on) { on ? local.set(MUTED, "yes") : local.remove(MUTED); }
// Close enough to reach the door handle, in metres from the car's middle.
constexpr double REACH = 3.4;

Game::Game()
    : desktop(ledger,
              {.clock = [this] { return hourNow(); }, .news = [this] { return news.rundown(); }, .drive = [this] { goHome(); }, .closed = [this] { hud.say("Computer off"); }}) {
  cabin.root->visible = false;
  watch(&cam);
  lamp->color = T::Color(0xffefca);
  lamp->distance = 65;
  lamp->angle = 0.56;
  lamp->penumbra = 0.62;
  lamp->decay = 1.2;
  scene.lamps.push_back(lamp);
  sky.climate.set(options.sky.empty() ? world->sky : options.sky);
  if (!options.time.empty()) sky.climate.set(options.time);
  ledger.open();
  changeJacket(ledger.jacket);
  startPolice();
  startRescue();
  if (cityChase) run = std::make_unique<CityChase>(*police);
  if (onDuty) startDuty();
  startGames();
  startStreet();
  startGetaway();
  startNews();
  microphone.hint = Microphone::expected();
  ara = std::make_unique<Ara>(ledger, *police, town.shops, hands());
  phone = std::make_unique<Phone>(*ara, ledger, town.shops, buttons());
  phone->stranger = escape.get();
  phone->news = &news, phone->tv = tv.get();
  phone->unseen = !escape->log.empty() && !escape->log.back().from.empty();
  phone->gossip.heard = [this](const std::string& name, const std::string& text) {
    if (!phone->open || phone->page != "texts") {
      phone->unread = true;
      hud.toast(name, text, Gossip::colorOf(name));
    } else if (phone->thread == name)
      phone->gossip.read(name);
    if (!muted()) sound.ding();
  };
  if (!std::isnan(options.at[0])) vehicle = {options.at[0], options.at[1], options.at[2]};
  if (options.car.empty())
    drive(ledger.drives, ledger.color(ledger.drives));
  else
    drive(options.car, -1);
  advance(0);
  if (options.enter == 99) options.enter = BAR;
  if (options.enter >= 0)
    if (const Door* d = options.enter == HOME ? homeDoor(town.shops, vehicle, ledger.home) : nearestShop(town.shops, vehicle, options.enter)) {
      walker.emplace(d->x + d->side * 1.3, d->z, 0);
      enter(*d);
    }
  for (auto& name : options.cast) {
    const bool number = name.find_first_not_of("0123456789") == std::string::npos;
    lineup.emplace_back(
        number ? std::make_unique<Pedestrian>(scene.root, passers[size_t(std::atoi(name.c_str())) % passers.size()], 0.0) : std::make_unique<Pedestrian>(scene.root, name, 0.0),
        Person{});
    Person& w = lineup.back().second;
    w.x = vehicle.x - 6 + 0.8 * double(lineup.size() - 1);
    w.z = vehicle.z - 8;
    w.yaw = PI;
    w.pose = Pose(options.pose);
    w.arrested = w.pose == Pose::cuffed;
  }
}
Body Game::body() const { return {vehicle.x, vehicle.z, vehicle.yaw, 1.1, 2.43, speed / 3.6 * (reverse ? -1 : 1)}; }
void Game::drive(const std::string& id, int color) {
  model = modelOf(id);
  if (model.colors.empty()) model = modelOf("legend"); // nothing has been stolen yet
  ride.set(model.id, color < 0 ? model.colors[0].color : color);
  cabin.fit(ride.rig->bonnet, 1.12 + model.eye);
  damage.soft = model.soft;
  if (!options.testing()) damage.load(model.id);
  homes.clear();
  showDamage();
}
void Game::restart() {
  shop.reset();
  room = nullptr;
  fade.reset();
  card.reset();
  ordering = false;
  progress = 0, wanted = -1;
  walker.reset();
  third = footThird = true;
  recovery = impactTimer = shake = slew = black = speed = steer = look = pitch = 0;
  motion.reset();
  reverse = paused = leaving = false;
  nav.reset();
  task.reset();
  gaze.reset();
  beams.reset();
  talk.clear();
  talk.last.clear();
  phone->hide();
  gears.clear();
  keys.clear();
  desktop.shutDown();
  guide.toggle(false);
  cab.reset(), pickup.reset(), waiting.reset();
  tickets.open = false;
  escape->abort();
  guns.reset();
  health = 100, cooling = aiming = hurt = 0;
  damage.repair();
  showDamage();
  scars.clear();
  games->reset();
  nitro = 0;
  heist.reset();
  strangers->close();
  sound.stopAlarm();
  fleeing = false;
  payoff = swing = frightened = 0;
  theft.reset();
  rules.reset();
  sea.reset();
  marine.reset();
  dripping = false;
  town.quay.mend();
  traffic.recover();
  if (duty) duty->reset();
  police->reset();
  cops->reset();
  rescue->reset();
  watching.reset();
  attending = false;
  lastTrip.clear();
  if (run) run->restart();
  vehicle = {120 + laneSign * 2.2, 60, 0};
  hud.say(run ? "City Chase · Run" : "Back at the start");
}
void Game::key(Key k) {
  if (desktop.key(k) || guide.key(k)) return;
  if (reel || terminal->boarded) return k == Key::Space ? skipFilm() : void();
  if (cab) return k == Key::Space ? dropOff() : void();
  if (tickets.key(k)) return;
  if (sea.film() && k != Key::P && k != Key::Escape && k != Key::R) return k == Key::Space && !paused ? sea.skip(vehicle) : void();
  Dialog& panel = cops->panel;
  if (panel.typing && panel.key(k)) return;
  if (strangers->panel.typing && strangers->panel.key(k)) return;
  if (!paused && !shown() && !phone->open && !fade && games->key(k)) return;
  if (phone->key(k)) return;
  const bool chat = phone->chatting();
  if (k == Key::Escape && phone->open) return act("Hide");
  if (k == Key::Escape && strangers->open()) return void(strangers->hear("bye"));
  if (k == Key::Escape && (card || ordering)) return closeCard(), void(ordering = false);
  if (k == Key::H) return act("Help");
  if (paused && k == Key::Enter && !police->custody()) return void(switching = true);
  if (k == Key::P || k == Key::Escape) return act(paused ? "Resume" : "Pause");
  if (k == Key::M) return act(muted() ? "Sound" : "Quiet");
  if (k == Key::R) return act("Restart");
  if (k == Key::G) return act(phone->open ? "Hide" : "Phone");
  if (k == Key::N) return act(chat ? "Hide" : "Ara");
  if (k == Key::B) {
    if (microphone.on()) return microphone.stop();
    voices.quiet("nova");
    return microphone.listen([this](const std::string& text) { overhear(text); });
  }
  if (k == Key::C && !phone->open && !paused && boardCab()) return;
  if (k == Key::C) return act(phone->open && phone->page == "cars" ? "Hide" : "Cars");
  if (paused || panel.key(k) || strangers->panel.key(k)) return;
  if (k == Key::Space && police->stage() == Patrol::Stage::court) return cops->trial.skip();
  if (jailed() && !fade) {
    if (k == Key::F) return interact();
    if (k == Key::X) return bail();
    if (k == Key::V) return act(footThird ? "First" : "Third");
  }
  if (police->custody()) return;
  if (ordering && k >= Key::D1 && k <= Key::D3)
    serve(int(k) - int(Key::D1));
  else if (duty && duty->key(k))
    return;
  else if (k == Key::Q)
    punch();
  else if (k == Key::X)
    crime();
  else if (k == Key::V) {
    bool& behind = walker ? footThird : third;
    behind = !behind;
    look = pitch = 0;
    hud.say(walker ? behind ? "Follow camera" : "First person" : behind ? "Outside view" : "Driver's seat");
  } else if (k == Key::F || (k == Key::E && shop))
    interact();
  else if (k == Key::E)
    act(walker ? "Enter" : "Exit");
  else if (k == Key::Space && walker && ledger.gun && !shown())
    shoot();
  else if (k == Key::Space && walker) {
    if (!(nav && nav->foot) && walker->jump(walker->remaining && walker->sprint ? 1.12 : 1) && !muted()) sound.tone(150, 0.08);
  } else if (k == Key::T || k == Key::Y) {
    static const char* const next[] = {"Cloudy", "Rain", "Storm", "Fog", "Sunny", "Sunny"};
    const double h = sky.climate.hour;
    act(k == Key::Y ? next[sky.climate.index] : h < 6 ? "Dawn" : h < 12 ? "Evening" : h < 18 ? "Night" : "Day");
  }
}
void Game::overhear(const std::string& text) {
  const auto order = speechOrder(text);
  if (order && order->mode == "Off") return microphone.stop();
  if (cops->hear(text) || (duty && !shop && duty->hear(text))) return;
  // Whoever is talking to the player hears it, apart from short orders like "get in".
  if (strangers->open() && !(order && std::count(text.begin(), text.end(), ' ') < 3)) return void(strangers->hear(text));
  if (shop && shop->style < HOME &&
      pattern::has(util::lower(text),
                   R"(\b(?:rob(?:bery)?|stick ?up|hold ?up|hands up|smash|empty the (?:register|till)|(?:give me|hand over|gimme) (?:all )?(?:the|your|of the) (?:money|cash))\b)"))
    return crime();
  if (jailed()) {
    const std::string t = util::lower(text);
    if (pattern::has(t, "\\bbail\\b")) return bail();
    if (pattern::has(t, "\\b(?:sleep|nap|bed)\\b")) return lieDown(*shown(), "Lights out", [this] { police->sleepIn(); });
  }
  if (order)
    act(*order);
  else if (!ara->hear(text))
    microphone.heard = text + " · Say it another way";
}
Game::~Game() {
  // Nobody is left to hear the end of it.
  microphone.stop();
  thinking.forget();
  voices.forget();
}
void Game::type(unsigned letter) {
  desktop.open ? desktop.type(letter) : cops->panel.typing ? cops->panel.type(letter) : strangers->panel.typing ? strangers->panel.type(letter) : phone->type(letter);
}
void Game::wheel(double x, double y, double by) { desktop.open ? desktop.wheel(by) : guide.open ? guide.wheel(by) : void(phone->wheel(x, y, by)); }
void Game::click(double x, double y) {
  if (desktop.open) return desktop.click(x, y);
  if (guide.click(x, y)) return;
  if (reel || terminal->boarded || cab || tickets.click(x, y)) return;
  if (!paused && (cops->panel.click(x, y) || strangers->panel.click(x, y))) return;
  if (phone->click(x, y)) return;
  if (!paused && duty && duty->click(x, y)) return;
  if (!paused && games->click(x, y)) return;
  if (hud.offered(x, y) && ara->caption.offer) return Ara::Offer(*ara->caption.offer).run();
  if (const int i = hud.press(x, y); i >= 0) return key(Key(int(Key::D1) + i));
  if (const auto hit = hud.hit(x, y)) return enact(*hit);
  shoot();
}
void Game::turn(double dx, double dy) {
  gaze.reset();
  if (walker && !arrested() && (!footThird || walker->remaining))
    walker->yaw -= dx * 0.005;
  else
    look = util::wrap(look - dx * 0.0045);
  pitch = walker || !third ? util::clamp(pitch - dy * 0.005, -1.25, 1.25) : util::clamp(pitch - dy * 0.003, -0.25, 0.3);
  dragged = true;
}
void Game::advance(double dt) {
  const auto news = lightning.update(dt, sky.climate.storm);
  sky.climate.flash = lightning.flash;
  if (news.strike) bolts.strike(*news.strike, cam.position);
  bolts.update(lightning.flash);
  if (news.thunder) {
    if (!muted()) weather.thunder(*news.thunder, here().yaw + look);
    // A strike nearby can be felt.
    if (news.thunder->far < 450) shake = std::max(shake, 0.16);
  }
  sky.update(scene, dt, water, pavement);
  clouds.paint(sky.climate.seconds, cam.position);
  relight.update(sky.climate.seconds);
}
static const char* nameOf(Drive d) { return d == Drive::Drive ? "Drive" : d == Drive::Brake ? "Brake" : d == Drive::Reverse ? "Reverse" : d == Drive::Boost ? "Boost" : "Coast"; }
void Game::showDamage() {
  if (ride.rig->bend) ride.rig->bend(damage.dents);
  // A lamp goes out when the corner it sits in is crushed.
  lampsLeft = 2;
  for (size_t i = 0; i < ride.rig->beams.size() && i < 2; i++) {
    const double side = i ? 1 : -1;
    const bool gone =
        std::any_of(damage.dents.begin(), damage.dents.end(), [&](const Dent& d) { return d.power > 0.2 && std::hypot(d.x - side * 0.64, d.z + 2.3) < 0.6 + 0.6 * d.power; });
    ride.rig->beams[i]->color = gone ? T::Color(0.03, 0.03, 0.035) : ride.rig->glow;
    if (gone) lampsLeft--;
  }
  // Indicators move with the metal they sit in, or break with it.
  if (!ride.rig->hazards) return;
  for (auto& lamp : ride.rig->hazards->children) {
    const auto home = homes.try_emplace(lamp.get(), lamp->position).first->second;
    const Point3 p = bend({home.x, home.y, home.z}, damage.dents);
    lamp->position.set(p.x, p.y, p.z);
    lamp->visible = std::hypot(p.x - home.x, p.z - home.z) < 0.12;
  }
}
void Game::listen(double dt, bool quiet) {
  quiet |= away || muted();
  motor.update(speed, action == Drive::Drive || action == Drive::Boost, quiet, microphone.on(), walker ? distance(here(), vehicle) + (shop ? 30 : 0) : 0, model.pitch,
               model.electric);
  std::vector<Siren> units;
  if (blaring()) units.push_back({vehicle, speed, true, true, true});
  if (!shown() || shop)
    for (auto& u : police->cruisers()) units.push_back({u->at(), u->speed * 3.6, u->active});
  if (rescue->van) units.push_back({rescue->van->at(), rescue->van->speed * 3.6, rescue->van->active, rescue->van->siren});
  const auto tune = police->units.empty() || police->scene  ? Sirens::Tune::none
                    : police->phase == Patrol::Phase::chase ? Sirens::Tune::chase
                    : police->phase == Patrol::Phase::stop  ? Sirens::Tune::stop
                                                            : Sirens::Tune::none;
  P ear = here();
  ear.yaw += look;
  // Make room for the microphone and for anyone speaking.
  sound.update(ear, units, dt, tune, quiet, police->custody() || shop || microphone.on() || voices.busy());
  weather.update(sky.climate.rain, sky.climate.storm, gale->value,
                 shown()                  ? WeatherSound::Place::indoors
                 : walker                 ? WeatherSound::Place::street
                 : third || sea.sailing() ? WeatherSound::Place::car
                                          : WeatherSound::Place::cabin,
                 walker ? 0 : speed / 3.6, quiet || sea.film());
}
void Game::streets(double dt) {
  std::string event;
  const double time = sky.climate.seconds;
  const bool shut = games->events.closed();
  traffic.closed = shut;
  police->lenient = onDuty || shut || escape->arriving();
  gunfight(dt);
  if (!cityChase) police->truce = shut;
  if (!onDuty && !shut && !walker && !sea.mode && !police->custody())
    for (auto& o : rules.update(dt, {vehicle.x, vehicle.z, vehicle.yaw + (reverse ? PI : 0)}, reverse ? 0 : mph(), time)) event = police->violation(o);
  else
    rules.update(dt, vehicle, 0, time);
  if (run) {
    const bool over = run->stage == CityChase::Stage::over;
    if (const auto said = run->update(dt, !shown() && !sea.mode && !police->custody()); !said.empty()) police->announce(said), event = said;
    // Every run starts in a whole car.
    if (over && run->stage != CityChase::Stage::over) {
      damage.repair();
      showDamage();
    }
  }
  if (!cityChase) rescue->update(dt);
  if (const auto said = police->update(dt, body(), mph(),
                                       shop     ? &outside
                                       : walker ? &*walker
                                                : nullptr,
                                       shop ? heist.hot() && heist.in(*shop) ? Patrol::Indoors::robbing : Patrol::Indoors::yes : Patrol::Indoors::no);
      !said.empty())
    event = said;
  courtDates();
  if (duty) duty->update(dt, time, body(), mph(), sky.climate.day, !shop && !shown(), phone->open, cam);
  // Whoever was hit waits there until the police are done.
  if (!police->units.empty())
    for (Car* c : traffic.nearby())
      if (c->stalled > 0 && police->phase == Patrol::Phase::stop) c->stalled = std::max(c->stalled, 5.);
  auto units = police->streetCars();
  if (duty)
    for (auto& c : duty->beat.cars) units.push_back(c.get());
  if (rescue->van) units.push_back(&*rescue->van);
  const double curve = reverse ? 0 : steer * 0.19 * std::min(1.12, model.grip) / (1 + std::pow(speed / (38 * model.grip), 2));
  const Lead lead{vehicle, speed / 3.6, curve};
  std::vector<P> afoot;
  if (walker && (shop || !shown())) afoot.push_back(here());
  const bool onFoot = !afoot.empty();
  util::append(afoot, rescue->people());
  if (duty && duty->beat.runner) afoot.push_back(duty->beat.runner->at());
  traffic.update(
      dt, time, body(), sky.climate.day, units, pursuing() ? &lead : nullptr,
      [&](Car& c) {
        if (!walker && !nav && !sea.mode && !pursuing() && !motion && !impactTimer && !police->scene && !police->custody()) impact(&c, contact(body(), c));
      },
      afoot, onFoot, rescue->van && rescue->van->siren ? std::optional(rescue->van->at()) : std::nullopt);
  patrolled = util::some(traffic.cars, [&](auto& c) { return c.police && distance(c.at(), here()) < 58; });
  if (!event.empty()) hud.say(event);
}
void Game::frame(double dt) {
  lobby.hide();
  if (flying(dt)) return;
  water.clock->value += dt;
  seconds += dt;
  helping = std::max(0., helping - dt);
  advance(dt);
  recovery = std::max(0., recovery - dt);
  impactTimer = std::max(0., impactTimer - dt);
  shake *= std::exp(-3.2 * dt);
  if (ride.rig->hazards) ride.rig->hazards->visible = impactTimer > 0 && std::sin(seconds * 9) > 0;
  indoors(dt);
  robbing(dt);
  move(dt);
  hands(dt);
  strangers->tick(dt, walker && !shown() ? &*walker : nullptr);
  games->update(dt, sky.climate.seconds, cam.position, shown());
  company(dt);
  streets(dt);
  getaway(dt);
  cops->update(dt);
  attend();
  const bool thundering = sky.climate.storm > 0.5;
  if (thundering && !storming) report(Newsroom::thunder, {.at = vehicle});
  storming = thundering;
  chased();
  news.update(dt);
  if (nav && !nav->foot && (nav->shop || placeOf(nav->name)))
    lastTrip = nav->name, tripAge = 0;
  else if (police->units.empty() && (tripAge += dt) > 20)
    lastTrip.clear();
  wearAndTear(dt);
  const bool dark = cops->dark || fade;
  if (cops->dark && !fade) night = cops->title, subtitle = cops->detail;
  if (cops->dark && cops->sudden) black = 1;
  black = util::clamp(black + (dark ? dt * 1.4 : -dt * 0.9), 0, 1);
  ride.roll(sea.mode ? 0 : speed * dt / 3.6 * (reverse ? -1 : 1), steer * (1 - sea.k));
  Marine::Boat own{vehicle.x, vehicle.z, vehicle.yaw, sea.speed(), sea.spin};
  boats.update(dt, water.clock->value,
               {.me = sea.sailing() && sea.k > 0.4 ? &own : nullptr,
                .police = marine.fleet(),
                .light = sky.climate.day,
                .rough = water.rough->value,
                .time = sky.climate.seconds,
                .sinking = sea.mode == Voyage::sink,
                .unfolding = sea.mode == Voyage::turning || sea.mode == Voyage::rising,
                .under = cam.position.y < WATER - 0.12 || sea.mode == Voyage::sink});
  // The council mends a railing once nobody is there to see it.
  if (std::floor(seconds / 5) != std::floor((seconds - dt) / 5)) town.quay.mend(&vehicle);
  ride.rig->shine(action);
  ride.rig->light->color = T::Color(action == Drive::Brake ? 0xffabb0 : 0xff2034).multiplyScalar(action == Drive::Brake ? 6 : 2.2);
  if (ride.rig->beacons) ride.rig->beacons(blaring(), sky.climate.seconds);
  pavement.vehicle->value.set(vehicle.x, vehicle.z, vehicle.yaw, action == Drive::Brake ? 2.6 : 0.64);
  // Blue light on the road around the nearest police car.
  const Unit* unit = police->units.empty() ? nullptr : police->units[0].get();
  const bool rushing = rescue->van && rescue->van->active;
  const P at = blaring() ? vehicle : unit ? unit->at() : rushing ? rescue->van->at() : P{};
  pavement.beacon->value.set(at.x, at.z, sky.climate.seconds, unit || rushing || blaring() ? 1.7 : 0);
  chase += (((unit && police->stage() != Patrol::Stage::talk) || pursuing() ? 1 : 0) - chase) * (1 - std::exp(-2.1 * dt));
  if (gaze && (nav || walker || speed > 0)) gaze.reset(), look = pitch = 0;
  if (gaze) {
    const double ease = std::min(1., dt * 2.6);
    look += (gaze->x - look) * ease;
    pitch += (gaze->z - pitch) * ease;
    if (std::abs(gaze->x - look) < 0.01) gaze.reset();
  }
  if (dragged)
    dragged = false;
  else if (speed > 12 || (walker && walker->remaining))
    look *= std::exp(-1.6 * dt), pitch *= std::exp(-1.6 * dt);
  aim(dt);
  if (!desktop.covers()) render();
  film(dt);
  dashboard(dt);
  listen(dt, false);
}
// Ara and the voices go on while the game is paused.
void Game::company(double dt) {
  thinking.update();
  voices.update(dt, muted() || away);
  microphone.update(dt, away || voices.heard() < 0.3);
  ara->tick(dt, phone->typing);
  if (!paused) phone->gossip.update(dt);
}
void Game::still(double dt) {
  if (flying(dt)) return;
  company(dt);
  listen(0, true);
  aim(0);
  if (!desktop.covers()) render();
  dashboard(dt);
}
void Game::screenSize() {
  screen.scale = platform::density;
  screen.w = platform::width / screen.scale;
  screen.h = platform::height / screen.scale;
}
void Game::hall(double dt, Menu& menu) {
  screenSize();
  microphone.stop();
  thinking.update();
  voices.update(dt, true);
  motor.update(0, false, true, false, 0, 1, false);
  sound.update(vehicle, {}, dt, Sirens::Tune::none, true);
  weather.update(sky.climate.rain, sky.climate.storm, gale->value, WeatherSound::Place::car, 0, away || muted());
  water.clock->value += dt;
  ride.car->visible = cabin.root->visible = false;
  avatar.draw(nullptr, false, 0);
  cops->draw(0, 0, false, vehicle);
  medics->draw(0, 0, false, 1);
  traffic.hide();
  if (lobby.on != menu.on) lobby.show(menu.on);
  advance(dt);
  cam.aspect = double(platform::width) / platform::height;
  lobby.shot(cam, dt, menu.taken());
  cam.near = 0.35;
  render();
  menu.draw(dt);
}
Situation Game::situation() {
  Situation s;
  s.cash = world->money + util::thousands(ledger.cash);
  if (duty)
    s.status = std::to_string(ledger.duty.arrests) + (ledger.duty.arrests == 1 ? " arrest" : " arrests") + " · " + std::to_string(ledger.duty.tickets) +
               (ledger.duty.tickets == 1 ? " ticket" : " tickets");
  else {
    // The money on a plate, everything else next to it.
    const auto add = [&](const std::string& text) { s.status += (s.status.empty() ? "" : " · ") + text; };
    if (!ledger.alias.empty()) add(ledger.alias);
    if (ledger.gun) add("Armed");
    if (heist.loot) add("Bag " + std::string(world->money) + util::thousands(heist.loot));
    if (ledger.job >= 0) add(businesses[size_t(ledger.job)].role);
    if (!walker && patrolled && !police->custody() && !cityChase) add("Patrol nearby");
    if (s.status.empty() && !cityChase)
      add(criminal ? "Wanted" : ledger.tickets ? std::to_string(ledger.tickets) + (ledger.tickets == 1 ? " ticket" : " tickets") : "Clean record");
  }
  s.ahead = walker || sea.mode ? RoadRules::Sign::none : rules.sign;
  s.walking = walker.has_value();
  s.still = walker && !walker->remaining;
  s.relaxed = police->lenient;
  s.alert = police->instruction();
  if (const std::string river = marine.instruction(); !river.empty()) s.alert = river;
  if (duty && s.alert.empty() && !shop) s.alert = duty->beat.instruction(walker && !shown() ? &*walker : nullptr);
  if (cab)
    s.alert = "In the cab · Heading to the hangar · Space to skip";
  else if (walker && !shown() && police->fighting > 0)
    s.alert = "Gunfight · HP " + std::to_string(int(std::ceil(health))) + "% · Space / Click to shoot";
  else if (const std::string next = escape->instruction(); !next.empty())
    s.alert = next;
  s.hurt = hurt;
  if (s.alert.empty()) {
    s.alert = heist.instruction();
    if (heist.response < INF) {
      s.remaining = heist.response / heist.delay;
      if (!shop || fleeing || !(shop->style == JEWELER || shop->style == BAR || shop->style == FLATS)) s.alert += walker ? " · Get to your car" : " · Drive";
    }
  }
  if (jailed()) {
    const int left = police->scene->nights - police->served();
    s.alert = std::to_string(left) + (left == 1 ? " night left" : " nights left");
  }
  s.custody = police->custody();
  s.court = courtCard();
  s.urgent = summons->open() || summons->warrant();
  s.pursuit = !shown() && (!police->units.empty() || blaring() || marine.phase == Marine::chase);
  if (run) {
    std::tie(s.banner, s.clock) = run->banner();
    s.heat = run->stars() ? run->heat : 0;
  }
  if (fade)
    s.night = fade->title, s.subtitle = fade->detail;
  else if (black > 0)
    s.night = night, s.subtitle = subtitle;
  s.black = black;
  s.place = shop ? doorName(*shop) : "";
  inside(s);
  s.room = phone->open ? phone->width() + 20 : 0;
  if (!talk.queue.empty()) {
    s.queue = "Up next · ";
    for (size_t i = 0; i < std::min<size_t>(3, talk.queue.size()); i++) s.queue += (i ? " → " : "") + describe(talk.queue[i]);
    if (talk.queue.size() > 3) s.queue += " +" + std::to_string(talk.queue.size() - 3);
  }
  if (const auto& c = ara->caption; c.on && c.left > 0) {
    s.said = c.text;
    s.offer = c.offer ? c.offer->label : "";
    s.fade = c.shown;
  }
  s.thinking = ara->wondering();
  // In her chat the text field says the same.
  if (!phone->chatting() || (microphone.on() && !microphone.asking())) {
    s.ears = microphone.status, s.heard = microphone.heard;
    s.level = microphone.level;
  }
  s.paused = paused;
  s.choices = !police->custody();
  s.tips = std::min(1., helping / 1.9); // they fade once there has been time to read them
  if (helping > 0) {
    // H brings the whole list.
    if (sea.mode && !walker)
      s.keys = {{"W", "Throttle"}, {"S", "Astern"}, {"A D", "Steer"}, {"G", "Phone"}, {"N", "Ara"}, {"V", "View"}, {"H", "All keys"}};
    else if (walker && onDuty)
      s.keys = {{"up down", "Run"}, {"left right", "Camera"}, {"F", "Use"}, {"1–5", "Decide"}, {"Z", "Next target"}, {"Space", "Jump"}, {"V", "View"}, {"H", "All keys"}};
    else if (walker)
      s.keys = {{"up down", "Run"}, {"left right", "Camera"}, {"F", "Use"}, {"X", "Rob"}, {"Q", "Punch"}, {"Space", ledger.gun && !shown() ? "Shoot" : "Jump"},
                {"V", "View"},      {"H", "All keys"}};
    else if (onDuty)
      s.keys = {{"W", "Drive"}, {"S", "Brake"}, {"A D", "Steer"}, {"Q", "Siren"}, {"Z", "Next target"}, {"F", "Exit"}, {"V", "View"}, {"H", "All keys"}};
    else
      s.keys = {{"W", "Drive"}, {"S", "Brake"}, {"A D", "Steer"}, {"F", "Exit"}, {"G", "Phone"}, {"N", "Ara"}, {"C", "Cars"}, {"V", "View"}, {"H", "All keys"}};
  }
  s.over = games->tall();
  if (s.over) s.ahead = RoadRules::Sign::none;
  if (s.alert == s.hint) s.alert.clear(); // the button says it already
  if ((s.quiet = games->reading())) s.alert.clear(), s.hint.clear(), s.court.clear();
  if (s.desk || paused || guide.open || !s.alert.empty() || games->events.active() || !s.night.empty() || police->custody() || cops->panel.open || strangers->open() ||
      (duty && duty->dealing()) || s.over || s.quiet)
    s.keys.clear();
  s.bar = {ara->unread, phone->unread, news.live.has_value(), muted()};
  s.mapless = duty && !shop;
  if (s.mapless && !phone->open && !duty->dealing()) s.aside = duty->wide();
  if (s.aside && screen.w < 1260) s.keys.clear(); // no room for them
  return s;
}
void Game::dashboard(double dt) {
  if (options.plain) return;
  screenSize();
  if (desktop.open && (!shop || police->custody())) desktop.shutDown();
  if (desktop.open) return desktop.draw(dt);
  if (sea.film() && !paused) return hud.film(dt, true);
  std::vector<Mark> marks;
  if (duty) {
    const auto aim = duty->beat.target();
    for (auto& c : duty->beat.cars)
      if (!c->done) marks.push_back({c->x, c->z, c == aim ? Mark::goal : Mark::event, c == aim});
  } else
    for (auto& u : police->units) marks.push_back({u->x, u->z, Mark::police, true});
  if (!onDuty && !cityChase)
    if (const Door* home = homeDoor(town.shops, here(), ledger.home)) marks.push_back({home->x, home->z, Mark::home});
  if (!shop)
    for (auto& n : games->events.nodes) marks.push_back({n.x, n.z, Mark::event});
  if (games->supplies)
    for (auto& s : games->supplies->list)
      if (!s.wait) marks.push_back({s.x, s.z, Mark::event});
  if (const Checkpoint* gate = games->events.active() ? games->events.run->next() : nullptr)
    marks.push_back({gate->x, gate->z, Mark::goal, true});
  else if (pinned)
    marks.push_back({alleySpot(*pinned).x, alleySpot(*pinned).z, Mark::goal, true});
  else if (nav)
    marks.push_back({nav->goal.x, nav->goal.z, Mark::goal, true});
  if (walker && !police->custody()) marks.push_back({vehicle.x, vehicle.z, Mark::car});
  const Hud::Dial dial =
      walker ? Hud::Dial{walker->progress, int(walker->steps), doing, "STEPS"} : Hud::Dial{std::min(1., speed / (model.top * KM)), int(util::round(mph())), doing};
  std::string conditions = std::string(world->city) + "\n" + sky.climate.label;
  if (jailed()) {
    // Time passes faster in a cell.
    const double hour = police->jailHour();
    char text[40];
    std::snprintf(text, sizeof text, "%02d:%02d  ·  Cell block A", int(hour), int(std::fmod(hour, 1) * 4) * 15);
    conditions = std::string(world->city) + "\n" + text;
  }
  if (anthropic && !paused && !shown() && !reel && !crowd.cast.empty()) placards.draw(crowd.cast, cam);
  const double turned = (walker ? walker->yaw : vehicle.yaw) + look, gap = util::clamp(screen.w * 0.019, 14, 30);
  if (duty) {
    const auto area = [](const Hud::Rest& r) { return Taken{r.left, r.top, r.right, r.bottom}; };
    duty->tags(cam, turned, {{}, {}, area(hud.meter), area(hud.street), area(hud.money), hud.under()}, gap);
  }
  hud.draw(dt, here(), dial, walker || sea.mode ? 0 : limitAt(vehicle), conditions, damage, nav.get(), marks, situation());
  const double dialled = util::clamp(screen.w * 0.134, 156, 204), side = gap + (phone->open ? phone->width() + 20 : 0);
  if (!fade && black < 0.5) cops->panel.draw(dt, police->custody() || walker || phone->open ? gap + 4 : gap + dialled + 18, side);
  strangers->panel.draw(dt, gap + 4, side);
  if (duty) duty->draw(dt, sky.climate.seconds, turned, gap, gap + 82);
  if (!shown()) ribbon.draw(terminal->ribbon, 140);
  tickets.draw(phone->open ? phone->width() + 20 : 0);
  games->draw(paused ? 0 : dt, phone->open ? phone->width() + 20 : 0);
  Phone::View v;
  v.me = here();
  v.nav = nav.get();
  v.time = hourNow(), v.sky = skyNow();
  if (phone->open && phone->page == "maps") {
    for (auto& b : marine.fleet()) v.cars.push_back({b.x, b.z, Mark::police});
    for (auto& c : traffic.cars) v.cars.push_back({c.x, c.z, c.police ? Mark::police : Mark::car});
    v.wreck = police->crashSite();
  }
  phone->draw(dt, v);
  guide.draw(dt);
}
// Slipways are part of the road, down to where the tyres let go.
static bool drivable(double x, double z) { return road(x, z) || slipAt(x, z, 1); }
// Which way the kerb pushes back: towards wherever there still is road.
static Touch kerb(P car) {
  double nx = 0, nz = 0;
  for (int i = 0; i < 24; i++) {
    const double a = i * PI / 12;
    if (!drivable(car.x + std::cos(a) * 0.9, car.z + std::sin(a) * 0.9)) continue;
    nx += std::cos(a);
    nz += std::sin(a);
  }
  double l = std::hypot(nx, nz);
  if (!l) l = 1;
  nx /= l, nz /= l;
  // The corner that reaches furthest over the edge.
  const double c = std::cos(car.yaw), s = std::sin(car.yaw);
  P corners[4];
  double deep[4], most = -INF;
  for (int i = 0; i < 4; i++) {
    const double r = i < 2 ? -1 : 1, b = i % 2 ? 1 : -1;
    corners[i] = {car.x + r * 1.05 * c + b * 2.35 * s, car.z - r * 1.05 * s + b * 2.35 * c};
    deep[i] = -(corners[i].x - car.x) * nx - (corners[i].z - car.z) * nz;
    most = std::max(most, deep[i]);
  }
  P at;
  int n = 0;
  for (int i = 0; i < 4; i++)
    if (deep[i] > most - 0.3) at.x += corners[i].x, at.z += corners[i].z, n++;
  return {{nx, nz}, {at.x / n, at.z / n}};
}
// In a pursuit nothing is a crash. Bumping whoever is running pushes them and
// costs the police car nothing, and everything else turns it along the side.
bool Game::nudge(Car* other, const Touch& touch, const Rebound& hit, P theirs) {
  const P ahead = velocity(vehicle.yaw, 1);
  auto along = [&](double x, double z) { return x * ahead.x + z * ahead.z; };
  if (other && other->suspect && duty && util::some(duty->beat.cars, [&](auto& c) { return c.get() == other && c->state <= Suspect::State::yield && !c->done; })) {
    speed = std::min(speed, std::max({along(theirs.x, theirs.z), along(hit.a.vx, hit.a.vz), 0.}) * 3.6);
    if (hit.closing < 2.5) return false;
    const Dent dent = dentOn(other->at(), {{-touch.normal.x, -touch.normal.z}, touch.at}, hit.closing);
    if (!other->dent || dent.power > other->dent->power) other->dent = dent;
    scars.burst(touch, hit.closing, {Traffic::paintOf(*other)});
    shake = std::max(shake, std::min(0.3, hit.closing / 30));
    sound.crash(std::min(0.6, hit.closing / 18));
    duty->beat.rammed(other, hit.closing);
    return true;
  }
  const double slip = std::abs(ahead.x * touch.normal.z - ahead.z * touch.normal.x);
  speed = std::min(speed, std::max(11., speed * slip));
  return false;
}
// True when it was a real crash, and not just a brush along something. Without
// `other` it was the edge of the road.
bool Game::impact(Car* other, const Touch& touch, Rival* rival) {
  const int way = reverse ? -1 : 1;
  const P going = motion ? P{motion->vx, motion->vz} : velocity(vehicle.yaw, speed / 3.6 * way), theirs = other   ? velocity(other->yaw, other->speed)
                                                                                                          : rival ? velocity(rival->yaw, rival->speed)
                                                                                                                  : P{0, 0};
  const P where = other ? other->at() : rival ? P{rival->x, rival->z, rival->yaw} : P{};
  const Rebound hit = rebound(vehicle, other || rival ? &where : nullptr, going, theirs, touch, other || rival ? 0.5 : 1);
  const double closing = hit.closing, pace = mph();
  if (pursuing()) return nudge(other, touch, hit, theirs);
  if (rival) return rub(rival, touch, closing);
  if (closing > 4) games->events.bump(nullptr, closing);
  const auto result = accident(speed, vehicle, other, reverse, &touch.normal);
  const P ahead = velocity(vehicle.yaw, way);
  auto mark = [&](double power) {
    damage.hit(vehicle, touch, power);
    showDamage();
  };
  // Brushing along something costs paint and speed, not control of the car.
  if (closing < 2.5) {
    const double was = speed, along = (going.x + touch.normal.x * closing) * ahead.x + (going.z + touch.normal.z * closing) * ahead.z;
    const bool slid = motion.has_value();
    speed = slid ? 0 : std::max(0., std::min(speed, along * 3.6 * 0.985));
    motion.reset();
    if (was > 14 && !slid) {
      scars.scrape(touch.at, touch.normal, 3, speed / 14);
      shake = std::max(shake, 0.14);
      const Dent here = dentOn(vehicle, touch, 2);
      if (util::every(damage.dents, [&](const Dent& d) { return std::hypot(d.x - here.x, d.z - here.z) >= 0.9; })) mark(2.6), sound.scrape();
    }
    if (speed < 2) {
      speed = 0;
      task.reset();
      talk.clear();
      if (!impactTimer) hud.say(other ? "Traffic · lane blocked" : "Road edge · S to reverse");
    }
    return false;
  }
  const Touch back{{-touch.normal.x, -touch.normal.z}, touch.at};
  const double rest = hit.a.vx * ahead.x + hit.a.vz * ahead.z;
  // A police car that pushes a suspect off the road is built for it.
  if (other && other->suspect) {
    speed = std::min(speed, std::max(0., rest) * 3.6);
    mark(closing * 0.3);
    scars.burst(touch, closing, {ride.paint, Traffic::paintOf(*other)});
    const Dent dent = dentOn(other->at(), back, closing);
    if (!other->dent || dent.power > other->dent->power) other->dent = dent;
    shake = std::max(shake, std::min(0.7, closing / 16));
    sound.crash(std::min(1., closing / 14));
    if (duty) duty->beat.rammed(other, closing);
    return true;
  }
  // City Chase has nobody to rescue: no civilians and no ambulance.
  if (!cityChase) rescue->crash(other, closing);
  // Whatever was asked for is over.
  task.reset();
  nav.reset();
  talk.clear();
  mark(other ? closing : closing * 0.8);
  scars.burst(touch, closing, {ride.paint, other ? Traffic::paintOf(*other) : 0x8a8782});
  bool wrecked = false;
  if (other) {
    const Dent dent = dentOn(other->at(), back, closing);
    if (other->id >= 0)
      knock(*other, hit.b, dent);
    else if (!other->dent || dent.power > other->dent->power)
      other->dent = dent;
    // A cruiser in the chase is stunned by a knock and wrecked by a hard one.
    wrecked = other->police && other->id < 0 && police->rammed(other, closing);
    if (other->police && !wrecked) other->active = true;
    other->speed = 0;
  }
  shake = std::max(shake, std::min(1., closing / 14));
  sound.crash(std::min(1., closing / 14));
  if (closing > 6) sound.glass();
  // A light hit leaves the driver in control. A hard one does not.
  if (!motion && closing < 5 && rest > 5)
    speed = std::min(speed, rest * 3.6);
  else {
    motion = hit.a;
    speed = 0;
    reverse = false;
    gears.clear();
  }
  impactTimer = std::max(impactTimer, closing > 7 ? 9. : 4.);
  hud.say(wrecked ? other->bike ? "Bike down · Rider on foot" : "Cruiser wrecked · Officers on foot"
                  : std::string(result ? result->label : "Collision") + (other ? other->police ? " · Police car" : " · Traffic" : " · Road edge"));
  // Being hit while standing still is not the player's fault.
  if (result && result->reported && pace > 5 && !onDuty)
    if (const auto event = police->collision(other, pace, closing, touch.at); !event.empty()) hud.say(event);
  return true;
}
// Nobody drives into a junction that somebody else is still in.
bool Game::yieldAtJunction(P from, P to) const {
  const double x = snap(from.x), z = snap(from.z), d = std::max(std::abs(from.x - x), std::abs(from.z - z));
  if (d < 10 || d > 15 || std::max(std::abs(to.x - x), std::abs(to.z - z)) >= d) return false;
  return util::some(traffic.visible, [&](const Car* c) { return !c->edge && c->id >= 0 && std::abs(c->x - x) < 10 && std::abs(c->z - z) < 10; });
}
// The car slides until the tyres grip, leaving rubber on the road.
void Game::skidding(double dt) {
  auto tyres = [&] {
    std::vector<P> list;
    for (auto& w : ride.rig->wheels) {
      const double x = w->position.x, z = w->position.z, c = std::cos(vehicle.yaw), s = std::sin(vehicle.yaw);
      list.push_back({vehicle.x + x * c + z * s, vehicle.z - x * s + z * c});
    }
    return list;
  };
  const auto before = tyres();
  const P to = slide(vehicle, *motion, dt);
  if (const auto hit = blocked(vehicle, to)) {
    if (drivable(hit->at.x, hit->at.z)) vehicle = hit->at;
    Rival* rival = games->rivalOf(hit->other);
    impact(rival ? nullptr : Traffic::carOf(hit->other), contact(body(), *hit->other), rival);
  } else if (!drivable(to.x, to.z)) {
    // Sliding sideways through the railing counts as well.
    if (sea.dive({vehicle.x, vehicle.z, std::atan2(-motion->vx, -motion->vz)}, std::hypot(motion->vx, motion->vz))) return;
    const Touch edge = kerb(vehicle);
    const double into = -(motion->vx * edge.normal.x + motion->vz * edge.normal.z);
    if (into > 2.5)
      impact(nullptr, edge);
    else {
      motion->vx += edge.normal.x * into;
      motion->vz += edge.normal.z * into;
      motion->spin *= 0.6;
      if (std::hypot(motion->vx, motion->vz) < 0.4) motion.reset();
    }
  } else
    vehicle = to;
  const auto after = tyres();
  for (size_t i = 0; i < before.size(); i++) scars.skid(before[i], after[i], 0.62);
  if (motion && motion->still) motion.reset();
  if (!motion) recovery = std::max(recovery, 0.5);
}
// Smoke from a ruined engine bay.
void Game::wearAndTear(double dt) {
  const double total = damage.total();
  smoking -= dt;
  if (total > 0.3 && damage.front() > 0.5 && smoking <= 0 && !shown()) {
    const bool bad = total > 0.7;
    const double s = std::sin(vehicle.yaw), c = std::cos(vehicle.yaw), x = (util::random() - 0.5) * 0.7;
    smoking = bad ? 0.09 : 0.2;
    scars.puff({vehicle.x + x * c - 1.6 * s, 0.85, vehicle.z - x * s - 1.6 * c}, bad ? 0.12 : 0.85, bad ? 0.42 : 0.2);
  }
  // The Garage puts everything right, for whatever the wallet can cover. Nobody
  // gets stuck with a broken car.
  const P* garage = placeOf("Garage");
  const bool here = !walker && !damage.dents.empty() && !speed && !motion && police->units.empty() && garage && distance(vehicle, *garage) < 9;
  repairing = here ? repairing + dt : 0;
  if (repairing > 1.4) {
    repairing = 0;
    const double paid = std::min(ledger.cash, damage.cost());
    if (paid) ledger.pay("Garage repair", paid);
    damage.repair();
    showDamage();
    if (!muted()) sound.tone(520, 0.2), sound.tone(780, 0.35);
    hud.say(paid ? std::string("Garage · Repaired · −") + world->money + util::thousands(paid) : "Garage · Repaired · On the house");
  }
  scars.update(dt, sky.climate.day);
}
void Game::move(double dt) {
  traffic.parked = true;
  traffic.kerb.reset();
  traffic.turning = false;
  auto [forward, turn, pressed] = keys.sample();
  if (options.forward) forward = 1;
  if (!sea.mode) sea.update(dt, vehicle, 0, 0, {1});
  if (dripping && road(vehicle.x, vehicle.z)) ashore();
  if (cab) return void(doing = "In the cab");
  if (walker) {
    speed = 0;
    action = Drive::Coast;
    reverse = false;
    if (arrested()) {
      if (turn) look = util::clamp(look + turn * 2.65 * dt, -1.5, 1.5), dragged = true;
      return;
    }
    if ((pressed || options.forward) && !walker->manual) {
      nav.reset();
      talk.clear();
      setOff(forward < 0);
    }
    if (forward || pressed) fleeing = false;
    walker->steer(forward);
    // A and D turn the camera for as long as they are held. While walking, the
    // player turns along with it.
    const double panning = (options.turn ? options.turn : turn) * 2.65 * dt;
    (walker->remaining || !footThird ? walker->yaw : look) += panning;
    if (panning) dragged = true;
    return walk(dt);
  }
  double wheel = options.turn ? options.turn : turn;
  const Drive pedal = gears.step(forward > 0, forward < 0, speed == 0, !police->units.empty(), dt);
  // A spin that a cruiser has started runs out by itself.
  if (slew) {
    P rotated = vehicle;
    rotated.yaw += slew * dt;
    if (!blocked(vehicle, rotated))
      vehicle.yaw = rotated.yaw;
    else
      slew = 0;
    slew *= std::exp(-3.6 * dt);
    if (std::abs(slew) < 0.05) slew = 0;
  }
  // On the rims: slow, shaky and pulling to one side.
  if (police->flat) {
    if (speed > 38 * KM) speed = std::max(38 * KM, speed - 60 * dt);
    if (speed > 8) shake = std::max(shake, 0.16);
  }
  if (police->custody()) {
    speed = 0;
    action = Drive::Coast;
    doing = "Custody";
    return;
  }
  if (sea.mode) return boating(dt, forward, wheel);
  const bool hands = forward || pedal != Drive::none;
  if (nav && (hands || wheel)) {
    nav.reset();
    talk.clear();
    hud.say("Manual driving");
  }
  if (hands && !leaving) task.reset(), talk.clear();
  nitro = std::max(0., nitro - dt);
  if (games->holding()) {
    // On the grid, or with the board open: engine running, wheels still.
    speed = 0;
    motion.reset();
    action = Drive::Coast;
    doing = "Ready";
    return;
  }
  if (motion || recovery > 0) {
    speed = 0;
    action = Drive::Coast;
    doing = "Impact";
    if (motion) skidding(dt);
    return;
  }
  if (nav) return chauffeur(dt);
  const bool back = pedal == Drive::Reverse;
  const Drive input = back || pedal == Drive::none ? Drive::Coast : pedal;
  if (speed == 0) reverse = back && !task;
  if (task && !reverse) {
    obey(dt);
    if (walker || nav) return;
  } else if (reverse && (task || input == Drive::Drive))
    speed = std::max(0., speed - 35 * dt), action = Drive::Brake;
  else if (reverse && back)
    speed = std::min(22., speed + 11 * dt), action = Drive::Reverse;
  else {
    action = input;
    doing = input == Drive::Coast && speed == 0 ? "Parked" : "";
    speed = util::clamp(speed + dt * (input == Drive::Brake   ? -35 * model.stop
                                      : input == Drive::Drive ? 18 * model.go * (nitro ? 2.2 : 1)
                                                              : -7),
                        0, model.top * KM * (nitro ? 1.2 : 1));
  }
  if (!task && (doing != "Parked" || action != Drive::Coast || speed)) doing = nameOf(action);
  // A bent car is slower and wants to go its own way. Not in City Chase, where
  // it only has to last.
  const double pace = cityChase ? 1 : damage.pace();
  if (pace < 1) speed = std::min(speed, model.top * KM * pace * pace);
  if (speed > 8) wheel += (cityChase ? 0 : damage.pull()) + (police->flat ? 0.11 * std::sin(seconds / 0.7) : 0);
  steer += (wheel - steer) * (1 - std::exp(-9 * dt));
  const bool hot = pursuing();
  if (hot && !reverse) {
    const Hand safe = guard(vehicle, speed, steer, traffic.solid(), traffic.soft(), model.grip);
    steer = safe.steer;
    speed = std::max(safe.kmh, speed - 60 * dt);
  }
  const double meters = speed * dt / 3.6 * (reverse ? -1 : 1);
  const int slices = std::max(1, int(std::ceil(std::abs(meters))));
  for (int i = 0; i < slices; i++) {
    const double delta = meters / slices, yaw = vehicle.yaw + steer * delta * 0.19 * std::min(1.12, model.grip) / (1 + std::pow(speed / (38 * model.grip), 2));
    const P to{vehicle.x - std::sin(yaw) * delta, vehicle.z - std::cos(yaw) * delta, yaw};
    if (const auto hit = blocked(vehicle, to, hot)) {
      if (drivable(hit->at.x, hit->at.z)) vehicle = hit->at;
      Rival* rival = games->rivalOf(hit->other);
      Car* other = rival ? nullptr : Traffic::carOf(hit->other);
      const Touch touch = contact(body(), *hit->other);
      if (impact(other, touch, rival))
        doing = "Impact";
      else if (speed) {
        // Slide off along the side of it.
        const double face = std::atan2(-touch.normal.x, -touch.normal.z), side = angle(vehicle.yaw - face) < 0 ? -1 : 1;
        P off{vehicle.x + touch.normal.x * 0.04, vehicle.z + touch.normal.z * 0.04, vehicle.yaw};
        off.yaw += angle(face + side * PI / 2 - vehicle.yaw) * std::min(1., dt * (hot ? 9 : 5));
        if (drivable(off.x, off.z) && !blocked(vehicle, off, hot)) vehicle = off;
      }
      break;
    }
    if (road(to.x, to.z)) {
      vehicle = to;
      continue;
    }
    if (const auto ramp = slipAt(to.x, to.z, 1)) {
      vehicle = to;
      if (ramp->along <= 13 || speed <= 1) continue;
      sea.launchHere(vehicle, speed / 3.6 * (reverse ? -1 : 1));
      doing = "Afloat";
      break;
    }
    if (!hot && sea.dive(vehicle, speed / 3.6, reverse)) break;
    const Touch edge = kerb(vehicle);
    if (impact(nullptr, edge))
      doing = "Impact";
    else if (speed) {
      // Along the kerb, and the kerb turns the wheels with it.
      const double face = std::atan2(-edge.normal.x, -edge.normal.z) + (reverse ? PI : 0), side = angle(vehicle.yaw - face) < 0 ? -1 : 1, run = face + side * PI / 2,
                   step = std::abs(delta) * (reverse ? -1 : 1);
      const P along{vehicle.x - std::sin(run) * step + edge.normal.x * 0.02, vehicle.z - std::cos(run) * step + edge.normal.z * 0.02,
                    vehicle.yaw + angle(run - vehicle.yaw) * std::min(1., dt * (hot ? 9 : 4))};
      if (drivable(along.x, along.z) && !blocked(vehicle, along, hot)) vehicle = along;
    } else
      doing = "Parked";
    break;
  }
}
// ---- On foot --------------------------------------------------------------------
void Game::seat(bool out) {
  nav.reset();
  task.reset();
  gears.clear();
  reverse = leaving = false;
  speed = steer = 0;
  keys.clear();
  look = pitch = 0;
  dragged = false;
  helping = 16;
  if (!out) return walker.reset();
  footThird = true;
  // In Kingston the car stops right in front of the terminal.
  if (const P* airport = placeOf("Airport"); region == Region::uk && airport && distance(vehicle, *airport) < 0.15) return void(walker.emplace(entrance - 5.4, aisle, -PI / 2));
  const double a = vehicle.yaw;
  const bool garage = std::abs(vehicle.x - 127) < 1 && std::abs(vehicle.z + 60) < 2;
  for (const double way : Each{1, -1}) {
    const double side = 2.6 * way * (garage ? 1 : -laneSign), x = vehicle.x + side * std::cos(a), z = vehicle.z - side * std::sin(a);
    if (!town.walkable(x, z)) continue;
    walker.emplace(x, z, a);
    return;
  }
  walker.emplace(vehicle.x - 3 * std::sin(a), vehicle.z - 3 * std::cos(a), a);
}
void Game::board() {
  if (shop || fade) return;
  if (walker) {
    if (const double far = distance(walker->at(), vehicle); far > REACH) return hud.say("Your car is " + std::to_string(int(util::round(far))) + " m away");
    seat(false);
    return hud.say("In car");
  }
  act("Exit");
}
bool Game::allowed(double x, double z) const {
  if (const Room* r = shown()) return r->allowed(x, z);
  const double dx = x - vehicle.x, dz = z - vehicle.z, c = std::cos(vehicle.yaw), s = std::sin(vehicle.yaw);
  return town.walkable(x, z) && (std::abs(dx * c - dz * s) > 1.4 || std::abs(dx * s + dz * c) > 2.67);
}
// Set off in the direction the camera is looking.
void Game::setOff(bool back) {
  walker->yaw += look;
  look = 0;
  walker->startSteps = walker->steps;
  walker->start({.offset = back ? PI : 0, .manual = true});
}
// Everybody runs by themselves after the first few steps, but not next to the car.
bool Game::hurried() const {
  if ((hunted() && !shown()) || dashing()) return true;
  if (shown() || !walker->manual || walker->offset) return false;
  // Next to a driver at the kerb and with a prisoner it is a walk.
  if (duty && (duty->beat.runner || (duty->beat.stop && distance(walker->at(), duty->beat.stop->at()) < 9))) return false;
  return walker->held > 0.35 && distance(walker->at(), vehicle) > 2.8;
}
void Game::walk(double dt) {
  const double old = walker->steps;
  if (walker->remaining) {
    walker->held += dt;
    walker->sprint = hurried() || (nav && nav->board);
    walker->dash = dashing();
    // With a prisoner, as fast as they can go in handcuffs.
    walker->run = walker->jog || walker->sprint || (duty && !shown() && duty->beat.runner);
  }
  if (nav && nav->foot) {
    const bool there = followFootpath(*walker, *nav, dt);
    if (!muted() && old != walker->steps) sound.tone(82, 0.13);
    doing = walker->remaining ? walker->sprint ? "Sprinting" : walker->run ? "Running" : "Walking" : "On foot";
    if (!there) return;
    const Trip done = std::exchange(nav, nullptr);
    if (done->board) return perform("Enter");
    hud.say(done->door ? "F · Enter " + done->name : "Arrived on foot · " + done->name);
    pitch = done->name == "Garage" ? 0.19 : 0;
    look = 0;
    return proceed();
  }
  const auto event = walker->update(dt, [this](double x, double z) { return allowed(x, z); });
  if (!muted() && old != walker->steps && !walker->air) sound.tone(82, 0.13);
  if (walker->fallen(dt) && !muted()) sound.tone(64, 0.18);
  if (event == Walker::Event::blocked) hud.say("Something is in the way"), talk.clear();
  if (event == Walker::Event::standing) {
    hud.say("Walked " + std::to_string(int(walker->steps - walker->startSteps)) + " steps");
    proceed();
  } else if (!walker->manual && walker->remaining == INF && !talk.queue.empty() && walker->steps - walker->startSteps >= 2) {
    // An endless walk makes room for whatever is next.
    walker->stop();
    proceed();
  }
  doing = walker->remaining ? walker->sprint ? "Sprinting" : walker->run ? "Running" : "Walking" : "On foot";
}
void Game::follow(double) {
  const Walker& w = *walker;
  T::Euler turn;
  turn.yawFirst = true;
  if (const auto both = footThird && duty ? duty->meeting() : std::nullopt) {
    // Both of them in the picture, from the road, over the officer's shoulder.
    const double out = both->yaw + laneSign * (PI / 2 + 0.5) + look;
    cam.position.set(both->x - 3.5 * std::sin(out), 1.72 - pitch, both->z - 3.5 * std::cos(out));
    cam.lookAt({both->x, 0.98, both->z});
    cam.fov = 55;
    return;
  }
  if (const auto them = footThird ? strangers->meeting() : std::nullopt) {
    // A chat on the street: side on, both faces in the picture, from whichever
    // side has pavement to stand on.
    const double mx = (w.x + them->x) / 2, mz = (w.z + them->z) / 2, across = std::atan2(them->x - w.x, them->z - w.z) + PI / 2 + look;
    const double side =
        town.walkable(mx + 3.2 * std::sin(across), mz + 3.2 * std::cos(across)) || !town.walkable(mx - 3.2 * std::sin(across), mz - 3.2 * std::cos(across)) ? 1 : -1;
    cam.position.set(mx + side * 3.2 * std::sin(across), 1.62 - pitch, mz + side * 3.2 * std::cos(across));
    cam.lookAt({mx, 1.32, mz});
    cam.fov = 55;
    // The conversation sits on the right, so they stand a little to the left.
    if (screen.w >= 1000) cam.position.x += side * 0.75 * std::cos(across), cam.position.z -= side * 0.75 * std::sin(across);
    return;
  }
  if (footThird) {
    const double yaw = w.yaw + look, offset = util::clamp(pitch, -0.6, 0.65);
    double range = 0;
    for (double r = 0.2; r <= 3.7; r += 0.2) {
      if (!town.walkable(w.x + r * std::sin(yaw), w.z + r * std::cos(yaw))) break;
      range = r;
    }
    range = std::max(1., range);
    cam.position.set(w.x + range * std::sin(yaw), std::max(0.6, 2.02 - offset * 2) + w.bob * 0.24 + w.air * 0.8, w.z + range * std::cos(yaw));
    turn.set(offset * 0.65 - 0.21, yaw, 0);
    cam.fov = 55;
    // Make room for the conversation, so both officers can be seen.
    if (attending && screen.w >= 1000) cam.position.x += range * 0.3 * std::cos(yaw), cam.position.z -= range * 0.3 * std::sin(yaw);
  } else {
    cam.position.set(w.x, 1.67 + w.bob + w.air - (w.land > 0 ? 0.12 * std::sin(PI * (1 - w.land)) : 0), w.z);
    turn.set(pitch - 0.08, w.yaw + look, 0);
    cam.fov = 74;
  }
  cam.quaternion.setFromEuler(turn);
}
void Game::aim(double dt) {
  const T::Vector3 indoors = cam.position;
  const double a = vehicle.yaw, sin = std::sin(a), cos = std::cos(a);
  ride.car->position.set(vehicle.x, sea.y, vehicle.z);
  ride.car->rotation.yawFirst = true;
  ride.car->rotation.set(sea.pitch, a, sea.roll);
  ride.car->visible = walker || third || sea.film();
  boats.hull(ride, ride.car->visible ? sea.k : 0);
  cabin.root->visible = !ride.car->visible;
  // Whoever was fished out of the river is not on the pavement.
  Room* const inner = shown();
  avatar.draw(shop                                                                                       ? &outside
              : walker && !inner && !cab && !games->riding() && !(police->scene && police->scene->water) ? &*walker
                                                                                                         : nullptr,
              footThird && !inner, sky.climate.seconds);
  for (auto& [body, person] : lineup) {
    if (options.forward)
      person.remaining = INF, person.run = options.pose > 100, person.progress = std::fmod(sky.climate.seconds * 1.9, 1), person.steps = std::floor(sky.climate.seconds * 1.9);
    body->draw(&person, true, sky.climate.seconds);
  }
  cam.near = cabin.root->visible || (walker && !footThird) ? 0.09 : walker ? 0.2 : 0.35;
  // On the water it stays level while the boat bounces.
  const double range = 6.5 + chase * 5 + sea.k * 2.1, base = sea.sailing() ? WATER + (sea.y - WATER) * 0.35 + sea.k * 0.35 : sea.y;
  cam.position.set(vehicle.x + range * std::sin(a + look), 2.45 + chase * 1.35 + base, vehicle.z + range * std::cos(a + look));
  T::Euler turn;
  turn.yawFirst = true;
  double roll = 0;
  if (shake > 0.004) {
    cam.position.x += std::sin(seconds * 71) * 0.11 * shake;
    cam.position.y += std::sin(seconds * 93) * 0.08 * shake;
    roll = std::sin(seconds * 57) * 0.02 * shake;
  }
  double dip = 0;
  // Duck under the arches.
  if (sea.sailing())
    for (const Bridge& b : bridges) {
      const double roof = WATER + 1.3 + std::max(0., std::abs(cam.position.z - b.z) - 13) * 0.3;
      if (cam.position.y <= roof) continue;
      dip += std::min(0.16, (cam.position.y - roof) * 0.1);
      cam.position.y = roof;
    }
  turn.set(pitch - 0.19 - chase * 0.045 + dip, a + look, roll);
  cam.fov = 58 + std::min(10., speed * 0.025);
  if (cabin.root->visible) {
    cabin.root->position = T::Vector3(-laneSign * 0.31, 1.12 + model.eye, 0).applyQuaternion(ride.car->facing()).add(ride.car->position);
    cabin.root->rotation = ride.car->rotation;
    cabin.update(int(util::round(mph())), steer * 0.55);
    cam.position = cabin.root->position;
    if (shake > 0.004) cam.position.y += std::sin(seconds * 93) * 0.03 * shake;
    turn.set(pitch - 0.035 + sea.pitch * std::cos(look), a + look, roll - steer * std::min(0.028, speed * 0.00045) + sea.roll * std::cos(look));
    cam.fov = 74 + std::min(10., speed * 0.025);
  }
  cam.quaternion.setFromEuler(turn);
  if (!walker && third && attending && police->scene) watchTalk();
  if (walker && !inner) arrested() ? watchArrest(dt) : follow(dt);
  if (cab && !inner) {
    const P& c = cab->at;
    cam.position.set(c.x + 6.8 * std::sin(c.yaw), 2.35, c.z + 6.8 * std::cos(c.yaw));
    cam.lookAt({c.x - 4 * std::sin(c.yaw), 1.15, c.z - 4 * std::cos(c.yaw)});
  }
  if (sea.film()) {
    const Fleet::Shot film = Fleet::shot(sea, vehicle);
    cam.position = film.from;
    if (shake > 0.004) cam.position.x += std::sin(seconds * 71) * 0.11 * shake, cam.position.y += std::sin(seconds * 93) * 0.08 * shake;
    cam.lookAt(film.look);
    cam.fov = film.fov;
  }
  if (const double lens = inner ? 0 : games->shot(cam)) cam.fov = lens;
  if (inner) cam.position = indoors; // where a room last had it
  if (auto& v = options.view; v.size() >= 6) {
    cam.position.set(v[0], v[1], v[2]);
    cam.lookAt({v[3], v[4], v[5]});
    if (v.size() > 6) cam.fov = v[6];
  }
  cam.aspect = double(platform::width) / platform::height;
  const bool lit = beams ? *beams : sky.climate.day < 0.43 || sky.climate.fog > 0.45 || sky.climate.rain > 0.45;
  double glare = 620;
  std::vector<P> people;
  if (walker && !inner) people.push_back(walker->at());
  for (Officer* o : police->agents()) people.push_back(o->at());
  for (const P& p : people) {
    // Dip the beams for somebody standing right in front of the car.
    const auto [right, ahead] = relative(vehicle, p);
    if (ahead > 2 && std::abs(right) < ahead * 0.65 + 1) glare = std::min(glare, std::max(45., 8 * std::pow(ahead - 1.5, 1.2)));
  }
  glare *= lampsLeft == 2 ? 1 : lampsLeft == 1 ? 0.55 : 0.03;
  lamp->intensity = lit ? lamp->intensity + (glare - lamp->intensity) * (dt ? 0.12 : 0) : 0;
  water.beam->value.set(vehicle.x, vehicle.z, a, sea.sailing() ? lamp->intensity / 620 : 0);
  lamp->position.set(vehicle.x - 2.45 * sin, 0.72 + sea.y, vehicle.z - 2.45 * cos);
  lamp->direction = T::Vector3{-11.55 * sin, -0.72, -11.55 * cos}.normalize();
  // After dark a torch lights the faces during a talk or an arrest.
  const Person* subject = arrested() && walker                                                     ? static_cast<const Person*>(&*walker)
                          : attending && (walker ? footThird : third) && !police->officers.empty() ? static_cast<const Person*>(police->officers[0].get())
                                                                                                   : nullptr;
  if (lit && subject && !inner) {
    lamp->intensity = 46;
    lamp->position = cam.position;
    lamp->position.y += 0.7;
    lamp->direction = (T::Vector3(subject->x, 1.1, subject->z) - lamp->position).normalize();
  }
  cops->draw(dt, sky.climate.seconds, !inner, here());
  medics->draw(dt, sky.climate.seconds, !inner, sky.climate.day);
}
void Game::warm() {
  T::renderer.warming = true;
  frame(1.0 / 60);
  T::renderer.warming = false;
}
std::shared_ptr<Canvas> Game::postcard() {
  if (desktop.covers()) return nullptr;
  render();
  return T::renderer.read();
}
void Game::render() {
  T::renderer.width = platform::width;
  T::renderer.height = platform::height;
  Room* const inner = shown();
  const bool in = inner && lobby.on < 0;
  if (within && !in) sky.sun.wake();
  within = in;
  if (in) {
    Mood mood;
    mood.day = sky.climate.day, mood.warmth = sky.climate.warm, mood.hour = sky.climate.hour;
    mood.jacket = ledger.jacket;
    if (shop) {
      mood.alarm = heist.alarm() && heist.in(*shop);
      mood.scared = heist.in(*shop) && (heist.busy() || heist.hot() || heist.alarm());
      if (heist.in(*shop) && heist.stage == Heist::bagging) mood.bagging = heist.t / 2.8;
      if (heist.stage == Heist::taking) mood.taking = heist.at, mood.t = heist.t;
    }
    if (police->stage() >= Patrol::Stage::jail) mood.hour = police->jailHour(), mood.served = police->served();
    inner->draw(walker ? *walker : outside, cam, footThird, sky.climate.seconds, pitch, look, mood);
    if (auto& v = options.view; v.size() >= 6) {
      cam.position.set(v[0], v[1], v[2]);
      cam.lookAt({v[3], v[4], v[5]});
      if (v.size() > 6) cam.fov = v[6];
    }
    cam.near = 0.09;
    cam.aspect = double(platform::width) / platform::height;
    cam.updateProjectionMatrix();
    cam.updateMatrixWorld();
    inner->light();
    return cinema.render(&inner->scene);
  }
  cam.updateProjectionMatrix();
  cam.updateMatrixWorld();
  // Below the surface everything fades into green.
  const bool under = cam.position.y < WATER - 0.12;
  sky.dome->visible = !under;
  water.bed->visible = scene.foggy = under;
  if (under) scene.fogColor = T::Color(0.012, 0.135, 0.14).multiplyScalar(water.light->value), scene.fogDensity = 0.088;
  sky.position(scene, cam.position, cabin.root->visible, cam.direction());
  town.update(cam.position, sky.climate.seconds, cinema.saving, sky.climate.hour);
  // City Chase clears the pavements.
  if (cityChase)
    crowd.hide();
  else {
    const Crowd::Siren siren{vehicle, speed / 3.6};
    auto crash = police->crashSite();
    if (!crash)
      if (const auto* v = util::find(rescue->victims, [](auto& v) { return v->stage != Victim::aboard; })) crash = (*v)->car->at();
    crowd.update(cam.position, sky.climate.seconds, walker ? &*walker : nullptr, sky.climate.day * (1 - sky.climate.rain * 0.7), crash ? &*crash : nullptr,
                 pursuing() ? &siren : nullptr, sky.climate.rain);
  }
  cinema.render();
}
