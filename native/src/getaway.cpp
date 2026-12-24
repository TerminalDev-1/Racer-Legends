// Port of the parts of life.js and main.js about leaving the country: the van in
// the alley, the cab, the plane nobody knows about, your brother's place, the
// shooting outside, and the ordinary flights from the airport.
#include "directions.hpp"
#include "flight.hpp"
#include "game.hpp"
#include "river.hpp"
#include "terminal-floor.hpp"
#include "voices.hpp"
#include "world.hpp"
#include <utility>

constexpr Gunfire::Gun COP_GUN{34, 3, 0.24, 1.9, 0.14, Gunfire::police, 14}, MY_GUN{42, 1, 0.22, 0.28, 0.02, Gunfire::player, 36};
constexpr double NEAR = 12; // metres to a cab that is about to leave
bool Game::flown = false;
static int cabPaint() {
  const Model* m = util::find(hired, [](auto& c) { return c.id == "taxi"; });
  return m && !m->colors.empty() ? m->colors[0].color : 0xf0b020;
}

void Game::startGetaway() {
  gaps = alleys(town.shops, town.buildings);
  const auto park = [&](PlayerCar& car, const char* kind, int color) {
    car.set(kind, color);
    car.car->visible = false;
  };
  park(van, "van", 0x3a3f45);
  park(taxi, "taxi", cabPaint());
  cabbie.pose = Pose::waiting;
  sidekick.pose = Pose::seated, sidekick.lift = -0.13;
  escape = std::make_unique<WayOut>(ledger, [this](WayOut::News what, const std::string& text) { fled(what, text); });
  guns.emit = [this](Gunfire::News what, const T::Vector3& at) {
    const P p{at.x, at.z};
    if (what == Gunfire::News::shot) {
      tracers.flash(at);
      if (!muted()) sound.gunshot(p);
    } else if (what == Gunfire::News::hit) {
      tracers.sparks(at);
      if (!muted()) sound.ricochet(p);
    } else if (what == Gunfire::News::wall)
      tracers.sparks(at);
    else if (police->afloat)
      tracers.plop({at.x, WATER + 0.1, at.z});
  };
  terminal = std::make_unique<Terminal>(
      scene, ledger, tickets, [this] { return !police->units.empty() || heist.hot() || police->custody(); }, [this](const std::string& text) { hud.say(text); });
  arrive();
}
// Fresh off a plane or a boat.
void Game::arrive() {
  if (std::exchange(flown, false)) {
    if (const Place* p = util::find(places, [](auto& a) { return a.name == "Airport"; })) vehicle = {p->at.x, p->at.z, region == Region::uk ? PI : PI / 2};
    seat(true);
    walker->x = gateAt - 3, walker->z = aisle, walker->yaw = PI / 2;
    return hud.say(std::string("Welcome to ") + world->city + "  ·  Walk straight out to your car");
  }
  if (escape->stage() == WayOut::landing) {
    // By sea: close to the shore, right in front of a slipway.
    const Slip& s = slips[0];
    vehicle = {s.x + s.out * 28, s.z, s.out < 0 ? -PI / 2 : PI / 2};
    sea.settle();
    return hud.say(std::string("Arrived in ") + world->city + " · Take the slipway ashore");
  }
  if (escape->stage() != WayOut::taxi) return;
  seat(true);
  waiting = P{walker->x + 4.5, walker->z - 6, 0};
  hud.say(std::string("Arrived in ") + world->city + " · Your brother’s taxi is waiting");
}
// The menu is gone and the day begins. Somebody in a mask has a cab coming.
void Game::begin() {
  paused = false;
  if (criminal) spawnPickup();
  if (ledger.gift) hud.say("A gift: your new " + model.name + "  ·  C for your cars"), ledger.gift = false;
  if (escape->stage() == WayOut::landing || escape->stage() == WayOut::taxi) report(Newsroom::abroad);
}
bool Game::spawnPickup() { return !escape->busy() && !shown() && !police->custody() && escape->callPickup(); }
const Alley* Game::closestAlley() const {
  const Alley* best = nullptr;
  for (auto& a : gaps)
    if (!best || distance(a.mouth(), here()) < distance(best->mouth(), here())) best = &a;
  return best;
}
void Game::fled(WayOut::News what, const std::string& text) {
  using News = WayOut::News;
  switch (what) {
    case News::text:
      if (text.empty() || phone->reading(STRANGER)) break;
      phone->unseen = true;
      if (phone->open && phone->page == "texts") break;
      phone->unread = true;
      hud.say(text);
      if (!muted()) sound.ding();
      break;
    case News::van:
      hud.say("The van is here · F to get in");
      break;
    case News::pickup: {
      // It pulls up right alongside, from 32 metres ahead, so it is in view.
      const P me = here();
      const double fx = -std::sin(me.yaw), fz = -std::cos(me.yaw), rx = std::cos(me.yaw), rz = -std::sin(me.yaw), side = -laneSign * 3.4;
      const P end{me.x + rx * side + fx * 2.5, me.z + rz * side + fz * 2.5, me.yaw + PI};
      pickup = Pickup{{end.x + fx * 32, end.z + fz * 32}, end};
      hud.say("Pickup cab pulling up right next to you");
      break;
    }
    case News::ready:
      if (!shown() && !police->custody() && !fade && pickup) {
        if (!walker) seat(true);
        walker->yaw = bearing(walker->at(), pickup->end);
      }
      hud.say("The cab is here · Sprint to it · C to jump in (50s)");
      break;
    case News::missed:
      pickup.reset();
      hud.say("You missed the cab · It drove off");
      break;
    case News::guide:
      if (const Alley* a = closestAlley()) {
        pinned = *a;
        hud.say("Nearest alley marked on Maps · Tap Alley to walk there");
      }
      break;
    case News::identity:
      if (!muted()) sound.paper();
      hud.say("New identity · " + text);
      break;
    case News::gun:
      if (!muted()) sound.cuffs();
      hud.say("Pistol taken · Space or Click to shoot");
      break;
    case News::stage:
      if (escape->stage() != WayOut::alley) pinned.reset();
      break;
  }
}
// Deep enough that somebody who stops a few steps early still counts as inside.
P Game::alleySpot(const Alley& a) { return {a.front - a.side * 14.5, a.z}; }
void Game::guideAlley() {
  const Alley* a = pinned ? &*pinned : closestAlley();
  if (!a) return hud.say("No alley nearby");
  pinned = Alley(*a);
  leave();
  interrupt();
  if (!walker) seat(true);
  auto plan = footpath(walker->at(), "Alley", [this](double x, double z) { return allowed(x, z); }, alleySpot(*pinned));
  if (!plan) return hud.say("Alley marked on Maps · Walk inside");
  setTrip(std::move(*plan));
  walker->startSteps = walker->steps;
  walker->start({.run = true});
  hud.say("Heading into the alley");
}
// ---- From here to the hangar ------------------------------------------------------------
bool Game::cabNear() const {
  const P me = walker ? walker->at() : vehicle;
  if (shown() || cab) return false;
  return (escape->stage() == WayOut::pickup && escape->ready() && pickup && distance(me, pickup->end) < NEAR) ||
         (escape->stage() == WayOut::taxi && waiting && distance(me, *waiting) < NEAR);
}
bool Game::vanNear() const {
  return walker && !shown() && escape->stage() == WayOut::coming && escape->ready() && escape->spot && distance(walker->at(), vanAt(*escape->spot, escape->van).at) < 6;
}
// The car that is waiting outside, as long as they have not caught up.
bool Game::carNear() const { return walker && police->ambushed && !shop && !police->scene && distance(walker->at(), vehicle) < 16; }
bool Game::boardCab() {
  if (paused || fade || heist.busy() || police->custody() || !cabNear()) return false;
  interrupt();
  if (escape->stage() == WayOut::pickup) return hail(), true;
  escape->ride();
  dim("Taxi", "Heading to your brother’s place", 2.4, [this] {
    escape->arrived();
    waiting.reset();
    if (!walker) seat(true);
    hide();
  });
  return true;
}
void Game::hail() {
  const P from = pickup->end;
  const double away = from.z > -180 ? from.z - 180 : from.z + 180;
  auto nodes = streetNodes({from.x, from.z}, {snap(from.x) + 120, snap(away)});
  if (nodes.size() < 2) nodes = {{from.x, from.z}, {from.x, away}};
  if (!walker) seat(true);
  walker->stop();
  walker->hidden = true;
  cab = Cab{followRoad("Undisclosed hangar", nodes), 0, 3, from};
  hud.say("In the cab · Driving to the undisclosed hangar · Space to skip");
}
void Game::dropOff() {
  if (!cab || std::exchange(cab->done, true)) return;
  dim("Undisclosed location", "The hangar", 1.5, [this] {
    cab.reset(), pickup.reset();
    walker->hidden = false;
    goUnder();
  });
}
void Game::goUnder() {
  escape->board();
  Door d;
  d.style = HANGAR, d.x = walker->x, d.z = walker->z, d.side = 1;
  enter(d);
}
void Game::climbIn() {
  interrupt();
  dim("Undisclosed location", "Keep your head down", 2.2, [this] { goUnder(); });
}
// Your brother lives behind the door with the most road in front of it.
void Game::hide() {
  const auto ahead = [](const Door& d) { return d.side * laneSign > 0 ? SOUTH - d.z : d.z - NORTH; };
  const Door* best = nullptr;
  for (auto& d : town.shops)
    if (d.style == FLATS && (!best || ahead(d) > ahead(*best))) best = &d;
  Door door = best ? *best : town.shops[0];
  walker->x = door.x + door.side * 1.4, walker->z = door.z, walker->yaw = -door.side * PI / 2;
  door.style = HIDEOUT;
  enter(door);
}
// Whatever is asked for in the hangar or the hideout. False when it is neither.
bool Game::conspire(const std::string& what) {
  const auto talk = [this](const std::string& who, const std::string& name, const std::string& line) {
    Person* man = room->speaker;
    man->talking = true;
    hud.say(name + ": “" + line + "”");
    voices.speak(line, who, {.done = [man] { man->talking = false; }});
  };
  if (what == "smuggler") {
    room->cue("talked", {});
    talk("smuggler", "Smuggler", "Plane's fuelled and ready for " + escape->city() + ". Step up to the plane or press F again to get in the passenger seat.");
  } else if (what == "fly")
    pickCountry();
  else if (what == "brother") {
    talk("brother", "Big bro",
         "You made it! Whole world's watching you on TV. I got you a new passport and a piece on the table. Grab both. I think they traced the cab, so I left a car running "
         "outside. "
         "Jump in and lose them.");
    escape->briefed();
  } else if (what == "passport")
    escape->passport();
  else if (what == "pistol")
    escape->pistol();
  else if (what == "door" && shop->style == HIDEOUT) {
    if (!escape->renamed || !escape->gun) return hud.say("Take the passport and the gun first"), true;
    const Door door = *shop;
    escape->go();
    leave();
    // A car is waiting at the kerb, facing the same way the police come from behind.
    vehicle = {door.avenue - door.side * 7.4, door.z, door.side * laneSign > 0 ? PI : 0};
    speed = 0;
    damage.repair();
    showDamage();
    police->ambush(*walker, door);
    hud.say("The car is running · F to jump in");
  } else
    return false;
  return true;
}
void Game::pickCountry() {
  if (!escape->city().empty() && escape->to != world->key) return takeOff();
  std::vector<Tickets::Choice> list;
  for (const World* w : escape->places())
    list.push_back({std::string(w->code) + "     " + w->city, [this, w] {
                      escape->to = w->key;
                      takeOff();
                    }});
  tickets.show("Migrate  /  Where are we flying?", list, "Cancel");
}
void Game::takeOff() {
  walker->stop();
  escape->fly();
  reel = std::make_unique<Passage>(cabPaint(), cinema.saving);
  filmed = 0;
  secret = true;
}
// ---- In the air --------------------------------------------------------------------------
// True while there is nothing else to see.
bool Game::flying(double dt) {
  if (!reel && !(terminal && terminal->boarded)) return false;
  phone->hide();
  keys.clear();
  screenSize();
  company(dt);
  listen(dt, true);
  if (reel) {
    filmed += dt;
    auto* passage = secret ? static_cast<Passage*>(reel.get()) : nullptr;
    if (passage && !passage->spoke && Passage::shot(filmed).first == 2) {
      passage->spoke = passage->pilot.talking = true;
      voices.speak("Stay low when we touch down. Your brother has a taxi waiting for you.", "smuggler", {.done = [this] {
                     if (reel && secret) static_cast<Passage*>(reel.get())->pilot.talking = false;
                   }});
    }
    const bool over = reel->frame(filmed);
    if (secret)
      hud.film(dt, true);
    else
      ribbon.draw(reel->caption, screen.h * 0.07);
    if (over) touchDown();
    return true;
  }
  advance(dt);
  const bool aboard = terminal->board(dt, *walker, sky.climate.seconds);
  if (aboard) {
    reel = std::make_unique<Airliner>(*terminal->flights.destination(), cinema.saving);
    filmed = 0, secret = false;
    return true;
  }
  aim(dt);
  render();
  ribbon.draw(terminal->ribbon, screen.h * 0.07);
  return true;
}
void Game::skipFilm() {
  if (reel && secret) touchDown();
}
// The next city is in another country, and that one still has to be built.
void Game::touchDown() {
  reel.reset();
  voices.quiet("smuggler");
  if (secret)
    escape->land(false);
  else
    terminal->flights.land(), flown = true;
  elsewhere = true;
}
// ---- Every frame ---------------------------------------------------------------------------
void Game::getaway(double dt) {
  const double time = sky.climate.seconds;
  const bool outdoors = !shown();
  if (!onDuty && !cityChase) {
    const P me = here();
    escape->update(dt, outdoors && walker ? &me : nullptr, !police->units.empty() || heist.hot() || marine.phase, closestAlley());
  }
  van.car->visible = outdoors && escape->stage() == WayOut::coming && escape->spot;
  if (van.car->visible) {
    const Van v = vanAt(*escape->spot, escape->van);
    van.car->position.set(v.at.x, 0, v.at.z);
    van.car->rotation.y = v.at.yaw;
    van.roll(v.speed * dt * (v.reversing ? -1 : 1), 0);
  }
  // Somebody is already in the passenger seat of the cab that picks them up.
  bool passenger = false;
  const auto ride = [&](P at) {
    const double sin = std::sin(at.yaw), cos = std::cos(at.yaw);
    sidekick.x = at.x + cos * 0.42 - sin * 0.1, sidekick.z = at.z - sin * 0.42 - cos * 0.1, sidekick.yaw = at.yaw;
    passenger = true;
  };
  const auto drive = [&](P at, double speed, bool blinking) {
    taxi.car->visible = true;
    taxi.car->position.set(at.x, 0, at.z);
    taxi.car->rotation.y = at.yaw;
    taxi.roll(speed * dt, 0);
    if (taxi.rig->hazards) taxi.rig->hazards->visible = blinking;
  };
  taxi.car->visible = false;
  bool driver = false;
  if (cab && outdoors) {
    cab->speed = std::min(18., cab->speed + 7 * dt);
    cab->s = std::min(cab->plan.length, cab->s + cab->speed * dt);
    P at = cab->plan.at(cab->s);
    at.yaw = cab->at.yaw;
    if (distance(at, cab->at) > 0.01) at.yaw += angle(std::atan2(cab->at.x - at.x, cab->at.z - at.z) - at.yaw) * std::min(1., dt * 8);
    cab->at = at;
    walker->x = at.x, walker->z = at.z, walker->yaw = at.yaw;
    drive(at, cab->speed, false);
    ride(at);
    if (cab->s >= std::min(cab->plan.length, 195.)) dropOff();
  } else if (escape->stage() == WayOut::pickup && pickup && outdoors) {
    constexpr double ARRIVAL = 2.6;
    const double u = util::clamp(escape->van / ARRIVAL, 0, 1), e = 1 - std::pow(1 - u, 2.4);
    const P at{util::lerp(pickup->start.x, pickup->end.x, e), util::lerp(pickup->start.z, pickup->end.z, e), pickup->end.yaw};
    drive(at, u < 1 ? 32 * 2.4 * std::pow(1 - u, 1.4) / ARRIVAL : 0, std::sin(time * 9) > 0);
    ride(at);
  } else if (escape->stage() == WayOut::taxi && outdoors) {
    const P me = here();
    if (!waiting) waiting = P{me.x + 5, me.z - 2, 0};
    drive(*waiting, 0, std::sin(time * 7) > 0);
    cabbie.x = waiting->x + std::cos(waiting->yaw) * 1.75, cabbie.z = waiting->z - std::sin(waiting->yaw) * 1.75;
    cabbie.yaw = std::atan2(cabbie.x - me.x, cabbie.z - me.z);
    driver = true;
  }
  contactLook.draw(passenger ? &sidekick : nullptr, passenger, time);
  cabbieLook.draw(driver ? &cabbie : nullptr, driver, time);
  terminal->update(outdoors && walker ? walker->at() : vehicle, dt, time);
}
// ---- Shooting -------------------------------------------------------------------------------
bool Game::shoot() {
  if (!ledger.gun || paused || !walker || shown() || cab || police->custody() || fade || escape->arriving() || cooling > 0 || tickets.open) return false;
  Walker& w = *walker;
  cooling = MY_GUN.pause;
  police->provoke();
  aiming = 0.85;
  const double fx = -std::sin(w.yaw), fz = -std::cos(w.yaw);
  const Officer* best = nullptr;
  double least = INF;
  for (auto& o : police->officers) {
    if (o->down) continue;
    const double dx = o->x - w.x, dz = o->z - w.z, d = std::hypot(dx, dz);
    if (d > MY_GUN.range || d < 0.5) continue;
    const double facing = (dx * fx + dz * fz) / d;
    if (facing < 0.35 && d > 16) continue;
    if (const double score = d * (1.4 - std::max(0., facing)); score < least) best = o.get(), least = score;
  }
  const P to = best ? P{best->x, best->z} : P{w.x + fx * 35, w.z + fz * 35};
  const double yaw = std::atan2(w.x - to.x, w.z - to.z);
  w.aim = to;
  guns.fire({w.x - std::sin(yaw) * 0.45, 1.42, w.z - std::cos(yaw) * 0.45}, {to.x, best ? 1.3 : 1.35, to.z}, MY_GUN);
  if (police->fighting > 0 && police->fighting < 1.2) cops->cue("shots", {}), report(Newsroom::shootout);
  return true;
}
void Game::gunfight(double dt) {
  cooling = std::max(0., cooling - dt), aiming = std::max(0., aiming - dt), hurt = std::max(0., hurt - dt);
  Walker* const w = walker && !shown() ? &*walker : nullptr;
  std::vector<Gunfire::Target> targets;
  riverPolice(dt);
  if (sea.sailing())
    targets.push_back({vehicle.x, vehicle.z, 1.7, Gunfire::player, [this](const Gunfire::Strike& s) {
                         marine.struck(s.power);
                         bumped(3.2, {{s.nx, s.nz}, {s.x, s.z}}, true);
                       }});
  if (w && police->fighting > 0) {
    for (const Officer* o : police->shooters()) guns.aim(o, {o->x, 1.45, o->z}, {w->x, 1.3, w->z}, COP_GUN, dt);
    targets.push_back({w->x, w->z, 0.65, Gunfire::player, [this](const Gunfire::Strike& s) {
                         health = std::max(0., health - s.power);
                         hurt = 0.35;
                         if (health <= 0) health = 100, police->bust();
                       }});
  } else
    health = std::min(100., health + 10 * dt);
  for (auto& o : police->officers)
    if (!o->down) targets.push_back({o->x, o->z, 0.65, Gunfire::police, [this, o](const Gunfire::Strike& s) { police->wound(*o, s.power); }});
  guns.update(dt, targets, [this](double x, double z) { return !sea.mode && !town.walkable(x, z) && !road(x, z); });
  tracers.update(dt, guns.bullets, !shown());
  if (walker) {
    walker->armed = ledger.gun && !shown() && !cab && !police->custody();
    if (aiming <= 0) walker->aim.reset();
  }
}
