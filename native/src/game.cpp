#include "game.hpp"
#include "../platform/platform.hpp"
#include "greenery.hpp"
#include "navigation.hpp"
#include "world.hpp"

Options options;
static const char* const MUTED = "racer-muted";
static bool muted() { return local.get(MUTED).has_value(); }
constexpr double PATROL = 58; // metres in which a police car on its round sees something

Game::Game() {
  cabin->visible = false;
  scene.add(cabin);
  lamp->color = T::Color(0xffefca);
  lamp->distance = 65;
  lamp->angle = 0.56;
  lamp->penumbra = 0.62;
  lamp->decay = 1.2;
  scene.lamps.push_back(lamp);
  sky.climate.set(options.sky.empty() ? world->sky : options.sky);
  if (!options.time.empty()) sky.climate.set(options.time);
  ledger.open();
  Patrol::Setup setup;
  setup.speedChecks = setup.court = !onDuty && !cityChase;
  setup.wanted = criminal || cityChase;
  setup.arcade = cityChase;
  setup.crashDelay = 60;
  setup.traffic = [this] { return traffic.nearby(); };
  setup.nearby = [this](P p) { return util::some(traffic.cars, [&](auto& c) { return c.police && std::hypot(c.x - p.x, c.z - p.z) < PATROL; }); };
  setup.sighted = [this](P me) { return sighted(me); };
  setup.emit = [this](const std::string& what) { heard(what); };
  police = std::make_unique<Patrol>(ledger, setup);
  police->lenient = onDuty;
  if (cityChase) run = std::make_unique<CityChase>(*police);
  if (onDuty) beat = std::make_unique<Beat>(ledger, [this] { return traffic.nearby(); });
  if (!std::isnan(options.at[0])) vehicle = {options.at[0], options.at[1], options.at[2]};
  if (options.car.empty())
    drive(ledger.drives, ledger.color(ledger.drives));
  else
    drive(options.car, -1);
  advance(0);
}
Body Game::body() const { return {vehicle.x, vehicle.z, vehicle.yaw, 1.1, 2.43, speed / 3.6 * (reverse ? -1 : 1)}; }
void Game::drive(const std::string& id, int color) {
  model = modelOf(id);
  if (model.colors.empty()) model = modelOf("legend"); // nothing has been stolen yet
  ride.set(model.id, color < 0 ? model.colors[0].color : color);
  damage.soft = model.soft;
  if (!options.testing()) damage.load(model.id);
  homes.clear();
  showDamage();
}
void Game::restart() {
  recovery = impactTimer = shake = slew = black = speed = steer = look = pitch = 0;
  motion.reset();
  reverse = false;
  gears.clear();
  keys.clear();
  damage.repair();
  showDamage();
  scars.clear();
  rules.reset();
  traffic.recover();
  if (beat) beat->reset();
  police->reset();
  if (run) run->restart();
  vehicle = {120 + laneSign * 2.2, 60, 0};
  hud.say(run ? "City Chase · Run" : "Back at the start");
}
void Game::key(Key k) {
  if (k == Key::P) {
    paused = !paused;
    keys.clear();
    return;
  }
  if (k == Key::M) {
    const bool quiet = !muted();
    quiet ? local.set(MUTED, "yes") : local.remove(MUTED);
    return hud.say(quiet ? "Muted" : "Sound on");
  }
  if (k == Key::R) {
    paused = false;
    return restart();
  }
  if (paused || police->custody()) return;
  const bool talking = beat && beat->talking();
  if (talking && k >= Key::D1 && k <= Key::D5) {
    if (k == Key::D1)
      beat->check();
    else
      beat->decide(k == Key::D2 ? "ticket" : k == Key::D3 ? "court" : k == Key::D4 ? "warn" : "arrest");
  } else if (beat && k == Key::Q)
    beat->siren = !beat->siren, hud.say(beat->siren ? "Siren on" : "Siren off");
  else if (beat && k == Key::Z)
    beat->next();
  else if (k == Key::H)
    helping = helping > 0 ? 0 : 16;
  else if (k == Key::G && !onDuty) {
    if (speed > 0.2 || motion || police->chasing() || !police->units.empty()) return hud.say("Stop somewhere quiet to change cars");
    if (ledger.cars.size() < 2) return hud.say("This is your only car");
    ledger.next();
    drive(ledger.drives, ledger.color(ledger.drives));
    hud.say(model.name + " · " + std::to_string(int(model.top)) + " mph");
  }
}
void Game::click(double x, double y) {
  if (const int i = hud.press(x, y); i >= 0) key(Key(int(Key::D1) + i));
}
void Game::turn(double dx, double dy) {
  look = util::wrap(look - dx * 0.0045);
  pitch = util::clamp(pitch - dy * 0.003, -0.25, 0.3);
  dragged = true;
}
void Game::advance(double dt) {
  const auto news = lightning.update(dt, sky.climate.storm);
  sky.climate.flash = lightning.flash;
  if (news.strike) bolts.strike(*news.strike, cam.position);
  bolts.update(lightning.flash);
  if (news.thunder) {
    weather.thunder(*news.thunder, vehicle.yaw + look);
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
// Whoever sees the player: a police car on its round or parked with a radar. It
// leaves its round to give chase.
std::optional<Unit> Game::sighted(P me) {
  auto near = [&](P c) { return distance(c, me) < 34 && relative(me, c).ahead < 1.5; };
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
void Game::heard(const std::string& what) {
  const std::optional<P> unit = police->units.empty() ? std::nullopt : std::optional(police->units[0]->at());
  if (what == "siren" || what == "chase") sound.airhorn(unit);
  if (what == "wrecked" || what == "pit") sound.crash();
  if (what == "flat") sound.burst();
  if (what == "arrest") sound.cuffs();
  if (what == "free") sound.cell();
  if (what != "siren" && what != "clear" && what != "arrest" && what != "free" && what != "pit") transmit();
  if (what == "pit") {
    // A cruiser hits the rear corner: the car slews round and loses its speed.
    speed *= 0.2;
    slew = 3.4;
    shake = 1;
  } else if (what == "arrest") {
    night = nightsIn(police->nights) + " in a cell";
    keys.clear();
    speed = 0;
  } else if (what == "free") {
    sky.climate.hour = 8;
  }
  if (!run) return;
  if (const std::string text = run->hear(what); !text.empty()) {
    police->announce(text);
    hud.say(text);
  }
}
// Dispatch presses the button, says something and lets go of it.
void Game::transmit() {
  if (onAir <= 0) sound.radio(), sound.carrier(12);
  onAir = 1.8;
}
void Game::listen(double dt, bool quiet) {
  quiet |= away || muted();
  if (onAir > 0 && (onAir -= dt) <= 0) sound.endCarrier(), sound.radio(true);
  motor.update(speed, action == Drive::Drive || action == Drive::Boost, quiet, 0, model.pitch, model.electric);
  std::vector<Voice> units;
  if (beat && beat->siren) units.push_back({vehicle, speed, true, true, true});
  for (auto& u : police->units) units.push_back({u->at(), u->speed * 3.6, u->active});
  const auto tune = police->units.empty() || police->stage != Patrol::Stage::none ? Sirens::Tune::none
                    : police->phase == Patrol::Phase::chase                       ? Sirens::Tune::chase
                    : police->phase == Patrol::Phase::stop                        ? Sirens::Tune::stop
                                                                                  : Sirens::Tune::none;
  P ear = vehicle;
  ear.yaw += look;
  sound.update(ear, units, dt, tune, quiet, police->custody());
  weather.update(sky.climate.rain, sky.climate.storm, gale->value, WeatherSound::Place::car, speed / 3.6, quiet);
}
void Game::streets(double dt) {
  std::string event;
  const double time = sky.climate.seconds;
  if (!onDuty && !police->custody() && !cityChase && !criminal && police->stage == Patrol::Stage::none)
    for (auto& o : rules.update(dt, {vehicle.x, vehicle.z, vehicle.yaw + (reverse ? PI : 0)}, reverse ? 0 : mph(), time)) event = police->violation(o);
  else
    rules.update(dt, vehicle, 0, time);
  if (run) {
    const bool over = run->stage == CityChase::Stage::over;
    if (const auto said = run->update(dt); !said.empty()) police->announce(said), event = said;
    // Every run starts in a whole car.
    if (over && run->stage != CityChase::Stage::over) {
      damage.repair();
      showDamage();
    }
  }
  if (const auto said = police->update(dt, body(), mph()); !said.empty()) event = said;
  if (beat) beat->update(dt, body(), mph(), time);
  // Whoever was hit waits there until the police are done.
  if (!police->units.empty())
    for (Car* c : traffic.nearby())
      if (c->stalled > 0 && police->phase == Patrol::Phase::stop) c->stalled = std::max(c->stalled, 5.);
  auto units = police->streetCars();
  if (beat)
    for (auto& c : beat->cars) units.push_back(c.get());
  const double curve = reverse ? 0 : steer * 0.19 * std::min(1.12, model.grip) / (1 + std::pow(speed / (38 * model.grip), 2));
  const Lead lead{vehicle, speed / 3.6, curve};
  traffic.update(dt, time, body(), sky.climate.day, units, pursuing() ? &lead : nullptr, [&](Car& c) {
    if (!pursuing() && !motion && !impactTimer && police->stage == Patrol::Stage::none) impact(&c, contact(body(), c));
  });
  if (!event.empty()) hud.say(event);
}
void Game::frame(double dt) {
  lobby.hide();
  ride.car->visible = true;
  water.clock->value += dt;
  seconds += dt;
  helping = std::max(0., helping - dt);
  advance(dt);
  recovery = std::max(0., recovery - dt);
  impactTimer = std::max(0., impactTimer - dt);
  shake *= std::exp(-3.2 * dt);
  if (ride.rig->hazards) ride.rig->hazards->visible = impactTimer > 0 && std::sin(seconds * 9) > 0;
  move(dt);
  streets(dt);
  wearAndTear(dt);
  // An arrest happens in the dark.
  const bool dark = police->stage == Patrol::Stage::ride;
  black = util::clamp(black + (dark ? dt * 1.4 : -dt * 0.9), 0, 1);
  ride.roll(speed * dt / 3.6 * (reverse ? -1 : 1), steer);
  ride.rig->shine(action);
  ride.rig->light->color = T::Color(action == Drive::Brake ? 0xffabb0 : 0xff2034).multiplyScalar(action == Drive::Brake ? 6 : 2.2);
  if (ride.rig->beacons) ride.rig->beacons(beat && beat->siren, sky.climate.seconds);
  pavement.vehicle->value.set(vehicle.x, vehicle.z, vehicle.yaw, action == Drive::Brake ? 2.6 : 0.64);
  // Blue light on the road around the nearest police car.
  const Unit* unit = police->units.empty() ? nullptr : police->units[0].get();
  const P at = beat && beat->siren ? vehicle : unit ? unit->at() : P{};
  pavement.beacon->value.set(at.x, at.z, sky.climate.seconds, unit || (beat && beat->siren) ? 1.7 : 0);
  chase += (((unit && police->stage != Patrol::Stage::talk) || pursuing() ? 1 : 0) - chase) * (1 - std::exp(-2.1 * dt));
  if (dragged)
    dragged = false;
  else if (speed > 12)
    look *= std::exp(-1.6 * dt), pitch *= std::exp(-1.6 * dt);
  aim(dt);
  render();
  dashboard(dt);
  listen(dt, false);
}
void Game::still(double dt) {
  listen(0, true);
  aim(0);
  render();
  dashboard(dt);
}
static void measure() {
  screen.scale = platform::density;
  screen.w = platform::width / screen.scale;
  screen.h = platform::height / screen.scale;
}
void Game::hall(double dt, Menu& menu) {
  measure();
  motor.update(0, false, true, 0, 1, false);
  sound.update(vehicle, {}, dt, Sirens::Tune::none, true);
  weather.update(sky.climate.rain, sky.climate.storm, gale->value, WeatherSound::Place::car, 0, away || muted());
  water.clock->value += dt;
  ride.car->visible = false;
  traffic.hide();
  if (lobby.on != menu.on) lobby.show(menu.on);
  advance(dt);
  cam.aspect = double(platform::width) / platform::height;
  lobby.shot(cam, dt, menu.taken());
  render();
  menu.draw(dt);
}
Situation Game::situation() {
  Situation s;
  s.cash = world->money + util::thousands(ledger.cash);
  if (beat)
    s.status = std::to_string(ledger.duty.arrests) + (ledger.duty.arrests == 1 ? " arrest" : " arrests");
  else if (!cityChase)
    s.status = criminal ? "Wanted" : ledger.tickets ? std::to_string(ledger.tickets) + (ledger.tickets == 1 ? " ticket" : " tickets") : "Clean record";
  s.ahead = rules.sign;
  s.relaxed = police->lenient;
  if (cityChase || criminal) s.ahead = RoadRules::Sign::none;
  s.alert = beat ? beat->instruction() : police->instruction();
  s.pursuit = !police->units.empty() || (beat && beat->siren);
  if (run) {
    std::tie(s.banner, s.clock) = run->banner();
    s.heat = run->stars() ? run->heat : 0;
  }
  if (beat) {
    if (const auto t = beat->target()) {
      std::string where = zone(t->at()).name;
      if (!where.empty()) where[0] = char(std::toupper(where[0]));
      s.target = Situation::Target{
          Beat::label(*t), where + " · " + std::to_string(int(util::round(t->range / 10)) * 10) + " m", bearing(vehicle, t->at()) - vehicle.yaw, t->pressure, t->kind == "wanted",
          beat->siren};
    } else
      s.target = Situation::Target{"No calls", "Dispatch is quiet", 0, 0, false, beat->siren};
    if (const Suspect* c = beat->talking()) {
      s.desk = Situation::Desk{c->name, c->excuse, beat->facts, {"Check records", "Write a ticket", "Send to court", "Give a warning", "Arrest"}};
      s.target.reset();
    }
  }
  if (police->custody()) s.night = night;
  s.black = black;
  s.paused = paused;
  if (helping > 0 || paused) {
    s.keys = {{"W A S D", "Drive"}, {"R", "Restart"}, {"P", paused ? "Resume" : "Pause"}, {"M", !muted() ? "Mute" : "Sound"}, {"Esc", "Menu"}};
    if (!onDuty && ledger.cars.size() > 1) s.keys.insert(s.keys.begin() + 2, {"G", "Next car"});
  }
  if (s.desk || !s.night.empty()) s.keys.clear();
  return s;
}
void Game::dashboard(double dt) {
  if (options.plain) return;
  measure();
  std::vector<Mark> marks;
  if (beat) {
    const auto aim = beat->target();
    for (auto& c : beat->cars)
      if (!c->done) marks.push_back({c->x, c->z, c == aim ? Mark::goal : Mark::event, c == aim});
  } else
    for (auto& u : police->units) marks.push_back({u->x, u->z, Mark::police, true});
  hud.draw(dt, vehicle, {std::min(1., speed / (model.top * KM)), int(util::round(mph())), doing}, limitAt(vehicle), std::string(world->city) + "\n" + sky.climate.label, damage,
           nullptr, marks, situation());
}
// Which way the kerb pushes back: towards wherever there still is road.
static Touch kerb(P car) {
  double nx = 0, nz = 0;
  for (int i = 0; i < 24; i++) {
    const double a = i * PI / 12;
    if (!road(car.x + std::cos(a) * 0.9, car.z + std::sin(a) * 0.9)) continue;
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
  if (other && other->suspect && beat && util::some(beat->cars, [&](auto& c) { return c.get() == other && c->state <= Suspect::State::yield && !c->done; })) {
    speed = std::min(speed, std::max({along(theirs.x, theirs.z), along(hit.a.vx, hit.a.vz), 0.}) * 3.6);
    if (hit.closing < 2.5) return false;
    const Dent dent = dentOn(other->at(), {{-touch.normal.x, -touch.normal.z}, touch.at}, hit.closing);
    if (!other->dent || dent.power > other->dent->power) other->dent = dent;
    scars.burst(touch, hit.closing, {Traffic::paintOf(*other)});
    shake = std::max(shake, std::min(0.3, hit.closing / 30));
    sound.crash(std::min(0.6, hit.closing / 18));
    beat->rammed(other, hit.closing);
    return true;
  }
  const double slip = std::abs(ahead.x * touch.normal.z - ahead.z * touch.normal.x);
  speed = std::min(speed, std::max(11., speed * slip));
  return false;
}
// True when it was a real crash, and not just a brush along something. Without
// `other` it was the edge of the road.
bool Game::impact(Car* other, const Touch& touch) {
  const int way = reverse ? -1 : 1;
  const P going = motion ? P{motion->vx, motion->vz} : velocity(vehicle.yaw, speed / 3.6 * way), theirs = other ? velocity(other->yaw, other->speed) : P{0, 0};
  const P where = other ? other->at() : P{};
  const Rebound hit = rebound(vehicle, other ? &where : nullptr, going, theirs, touch, other ? 0.5 : 1);
  const double closing = hit.closing, pace = mph();
  if (pursuing()) return nudge(other, touch, hit, theirs);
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
      if (!impactTimer) hud.say(other ? "Traffic · Lane blocked" : "Road edge · S to reverse");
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
    if (beat) beat->rammed(other, closing);
    return true;
  }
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
  hud.say(wrecked ? "Cruiser wrecked" : std::string(result ? result->label : "Collision") + (other ? other->police ? " · Police car" : " · Traffic" : " · Road edge"));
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
  if (const auto hit = traffic.contact(vehicle, to)) {
    if (road(hit->at.x, hit->at.z)) vehicle = hit->at;
    impact(Traffic::carOf(hit->other), contact(body(), *hit->other));
  } else if (!road(to.x, to.z)) {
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
  if (total > 0.3 && damage.front() > 0.5 && smoking <= 0) {
    const bool bad = total > 0.7;
    const double s = std::sin(vehicle.yaw), c = std::cos(vehicle.yaw), x = (util::random() - 0.5) * 0.7;
    smoking = bad ? 0.09 : 0.2;
    scars.puff({vehicle.x + x * c - 1.6 * s, 0.85, vehicle.z - x * s - 1.6 * c}, bad ? 0.12 : 0.85, bad ? 0.42 : 0.2);
  }
  scars.update(dt, sky.climate.day);
}
void Game::move(double dt) {
  auto [forward, turn, pressed] = keys.sample();
  if (options.forward) forward = 1;
  double wheel = options.turn ? options.turn : turn;
  const Drive pedal = gears.step(forward > 0, forward < 0, speed == 0, false, dt);
  // A spin that a cruiser has started runs out by itself.
  if (slew) {
    P rotated = vehicle;
    rotated.yaw += slew * dt;
    if (!traffic.contact(vehicle, rotated))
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
  if (motion || recovery > 0) {
    speed = 0;
    action = Drive::Coast;
    doing = "Impact";
    if (motion) skidding(dt);
    return;
  }
  const bool back = pedal == Drive::Reverse;
  const Drive input = back || pedal == Drive::none ? Drive::Coast : pedal;
  if (speed == 0) reverse = back;
  if (reverse && input == Drive::Drive)
    speed = std::max(0., speed - 35 * dt), action = Drive::Brake;
  else if (reverse && back)
    speed = std::min(22., speed + 11 * dt), action = Drive::Reverse;
  else {
    action = input;
    doing = input == Drive::Coast && speed == 0 ? "Parked" : "";
    speed = util::clamp(speed + dt * (input == Drive::Brake ? -35 * model.stop : input == Drive::Drive ? 18 * model.go : -7), 0, model.top * KM);
  }
  if (doing != "Parked" || action != Drive::Coast || speed) doing = nameOf(action);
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
    if (const auto hit = traffic.contact(vehicle, to, hot)) {
      if (road(hit->at.x, hit->at.z)) vehicle = hit->at;
      Car* other = Traffic::carOf(hit->other);
      const Touch touch = contact(body(), *other);
      if (impact(other, touch))
        doing = "Impact";
      else if (speed) {
        // Slide off along the side of it.
        const double face = std::atan2(-touch.normal.x, -touch.normal.z), side = angle(vehicle.yaw - face) < 0 ? -1 : 1;
        P off{vehicle.x + touch.normal.x * 0.04, vehicle.z + touch.normal.z * 0.04, vehicle.yaw};
        off.yaw += angle(face + side * PI / 2 - vehicle.yaw) * std::min(1., dt * (hot ? 9 : 5));
        if (road(off.x, off.z) && !traffic.contact(vehicle, off, hot)) vehicle = off;
      }
      break;
    }
    if (road(to.x, to.z)) {
      vehicle = to;
      continue;
    }
    const Touch edge = kerb(vehicle);
    if (impact(nullptr, edge))
      doing = "Impact";
    else if (speed) {
      // Along the kerb, and the kerb turns the wheels with it.
      const double face = std::atan2(-edge.normal.x, -edge.normal.z) + (reverse ? PI : 0), side = angle(vehicle.yaw - face) < 0 ? -1 : 1, run = face + side * PI / 2,
                   step = std::abs(delta) * (reverse ? -1 : 1);
      const P along{vehicle.x - std::sin(run) * step + edge.normal.x * 0.02, vehicle.z - std::cos(run) * step + edge.normal.z * 0.02,
                    vehicle.yaw + angle(run - vehicle.yaw) * std::min(1., dt * (hot ? 9 : 4))};
      if (road(along.x, along.z) && !traffic.contact(vehicle, along, hot)) vehicle = along;
    } else
      doing = "Parked";
    break;
  }
}
void Game::aim(double dt) {
  const double a = vehicle.yaw, sin = std::sin(a), cos = std::cos(a);
  ride.car->position.set(vehicle.x, 0, vehicle.z);
  ride.car->rotation.set(0, a, 0);
  const double range = 6.5 + chase * 5;
  cam.position.set(vehicle.x + range * std::sin(a + look), 2.45 + chase * 1.35, vehicle.z + range * std::cos(a + look));
  T::Euler turn;
  turn.yawFirst = true;
  double roll = 0;
  if (shake > 0.004) {
    cam.position.x += std::sin(seconds * 71) * 0.11 * shake;
    cam.position.y += std::sin(seconds * 93) * 0.08 * shake;
    roll = std::sin(seconds * 57) * 0.02 * shake;
  }
  turn.set(pitch - 0.19 - chase * 0.045, a + look, roll);
  cam.quaternion.setFromEuler(turn);
  cam.fov = 58 + std::min(10., speed * 0.025);
  if (auto& v = options.view; v.size() >= 6) {
    cam.position.set(v[0], v[1], v[2]);
    cam.lookAt({v[3], v[4], v[5]});
    if (v.size() > 6) cam.fov = v[6];
  }
  cam.aspect = double(platform::width) / platform::height;
  const bool beams = sky.climate.day < 0.43 || sky.climate.fog > 0.45 || sky.climate.rain > 0.45;
  const double glare = lampsLeft == 2 ? 1 : lampsLeft == 1 ? 0.55 : 0.03;
  lamp->intensity = beams ? lamp->intensity + (620 * glare - lamp->intensity) * (dt ? 0.12 : 0) : 0;
  lamp->position.set(vehicle.x - 2.45 * sin, 0.72, vehicle.z - 2.45 * cos);
  lamp->direction = T::Vector3{-11.55 * sin, -0.72, -11.55 * cos}.normalize();
}
void Game::render() {
  cam.near = 0.35;
  cam.updateProjectionMatrix();
  cam.updateMatrixWorld();
  water.bed->visible = false;
  sky.position(scene, cam.position, false, cam.direction());
  town.update(cam.position, sky.climate.seconds, cinema.saving, sky.climate.hour);
  T::renderer.width = platform::width;
  T::renderer.height = platform::height;
  cinema.render();
}
