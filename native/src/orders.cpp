// The part of main.js and life.js that carries out what somebody asks for, by
// key, on the phone or out loud: driving to places, walking there, and orders
// that wait for one another.
#include "game.hpp"
#include "houses.hpp"
#include "terminal-floor.hpp"
#include "world.hpp"
#include <utility>

constexpr double REACH = 3.4;
static std::string whole(double n) { return std::to_string(int(util::round(n))); }

// Along the kerb on the local traffic side, straight before stopping.
static Route shopRoute(P car, const Door& to) {
  const P curb{to.avenue - to.side * 7.55, to.z};
  const double way = to.side * laneSign;
  const P turn{to.avenue, snap(to.z - way * 60)};
  std::vector<P> nodes = std::abs(car.x - to.avenue) < 8 && (to.z - car.z) * way >= 0 ? std::vector<P>{car} : streetNodes(car, turn);
  const P from = nodes.back();
  const double side = util::sign(from.z - curb.z);
  if (std::abs(from.z - curb.z) > 24) nodes.push_back({to.avenue + side * laneSign * 2.2, curb.z + side * 19});
  if (std::abs(from.z - curb.z) > 12) nodes.push_back({curb.x, curb.z - way * 6});
  nodes.push_back(curb);
  const House* house = houseById(to.house);
  Route plan = followRoad(house ? house->address : venueName(to.style), nodes);
  plan.shop = to;
  return plan;
}
void Game::interrupt() {
  nav.reset();
  task.reset();
  leaving = false;
  if (walker) walker->stop();
}
void Game::setTrip(Route plan) {
  nav = std::make_shared<Route>(std::move(plan));
  held = backing = patience = creep = 0;
  look = pitch = 0;
  task.reset();
  reverse = false;
  gears.clear();
}
bool Game::hunted() const { return heist.hot() || (police->chasing() && !police->scene); }
void Game::act(const Order& next) {
  static const std::vector<std::string> always{"Pause", "Resume", "Restart", "Quiet", "Sound", "Help", "Close", "First", "Third", "Hide"},
      whilePaused{"Stop", "Clear", "Cancel", "Restart", "Pause", "Resume", "Help", "Close", "Phone", "Hide", "Ara", "Cars", "QueueStatus", "UndoQueue", "ClearQueue"};
  static const std::vector<std::string> inCell{"Walk", "Run", "Back", "Steps", "Stop", "Left", "Right", "Around", "Up", "Down", "Center", "Turn"};
  if (police->custody() && !util::has(always, next.mode) && !(jailed() && util::has(inCell, next.mode))) return hud.say("In custody");
  if (paused && !util::has(whilePaused, next.mode)) return hud.say("Paused · say resume");
  const bool busy = nav || (walker && walker->remaining) || leaving || (task && !task->reported);
  if (next.mode == "Replace" && !paused) interrupt();
  const auto action = talk.resolve(next, busy);
  if (!action) return;
  if (action->mode == "Queued") return hud.say("Queued · " + describe(talk.queue.back()));
  if (action->mode == "Phone" && walker && !nav) {
    Order o("Ask");
    o.topic = "destination", o.travel = "walk";
    talk.question = o;
  }
  execute(*action, next.mode == "Sequence" || next.mode == "Then" || next.mode == "Replace");
}
void Game::execute(std::optional<Order> action, bool chain) {
  // These are over at once, so whatever waits behind them can go ahead.
  static const std::vector<std::string> immediate{"Horn", "Lights", "Dark",   "Day",   "Dawn",  "Evening",     "Night",      "Rain",       "Sunny",      "Cloudy",
                                                  "Fog",  "Storm",  "First",  "Third", "Quiet", "Sound",       "Left",       "Right",      "Forward",    "Up",
                                                  "Down", "Around", "Center", "Car",   "Sea",   "SpeedStatus", "TripStatus", "Conditions", "QueueStatus"};
  while (action) {
    const Order now = *action;
    perform(now);
    if (!chain || paused || !util::has(immediate, now.mode)) return;
    action = talk.next();
  }
}
void Game::proceed() { execute(talk.next(), true); }
void Game::perform(Order next) {
  const std::string mode = next.mode;
  auto is = [&](std::initializer_list<const char*> list) { return util::some(list, [&](const char* m) { return mode == m; }); };
  auto say = [&](const std::string& text) { hud.say(text); };
  if (shop && is({"Navigate", "Enter", "Restart", "Park", "Landmark"})) leave();
  if (mode == "QueueStatus") return say(talk.queue.empty() ? "Nothing queued" : "Next · " + describe(talk.queue[0]) + " (" + std::to_string(talk.queue.size()) + " queued)");
  if (mode == "SpeedStatus") return say(whole(mph()) + " mph");
  if (mode == "UndoQueue") {
    if (talk.queue.empty()) return say("Nothing queued");
    const Order gone = talk.queue.back();
    talk.queue.pop_back();
    return say("Removed · " + describe(gone));
  }
  if (mode == "ClearQueue") return talk.clear(), say("Queue cleared");
  if (mode == "Skip") {
    if (talk.queue.empty()) return say("Nothing queued");
    if (paused) return say("Paused · say resume");
    interrupt();
    return proceed();
  }
  if (mode == "Unconfirmed") return say("Say accelerate to a speed");
  if (mode == "Adjust") {
    Order o("Target");
    o.mph = util::clamp(util::round(mph()) + next.delta, 0, model.top);
    return perform(o);
  }
  if (mode == "Ask" && next.topic == "speed") {
    talk.question = next;
    return say("How fast? Say a number up to " + whole(model.top) + " mph");
  }
  if (is({"Stop", "Clear", "Exit", "Drive", "Target", "Hold", "Boost", "Cancel"}) && !(mode == "Target" && next.mph > 0)) nav.reset();
  if (is({"Phone", "Hide", "Ara", "Cars", "News"})) {
    if (mode == "Hide")
      phone->hide();
    else
      phone->show(mode == "Ara" ? "nova" : mode == "Cars" ? "cars" : mode == "News" ? "news" : "home");
    keys.clear();
    if (!nav && !leaving && !(walker && walker->remaining) && !talk.queue.empty())
      proceed();
    else if (mode == "Hide" && !nav)
      say(walker ? "On foot" : third ? "Chase camera" : "Driver's seat");
    return;
  }
  if (mode == "Cancel") return act("Stop");
  if (mode == "Clear") {
    task.reset();
    leaving = false;
    if (walker) walker->stop();
    return;
  }
  if (is({"Help", "Close"})) return guide.toggle(mode == "Help" && !guide.open);
  if (mode == "Restart") return restart();
  if (is({"Pause", "Resume"})) {
    paused = mode == "Pause";
    if (walker && walker->manual) walker->stop();
    keys.clear();
    return say(paused ? "Paused · say resume" : "Exploring");
  }
  if (paused) {
    if (mode == "Stop") {
      speed = 0;
      task.reset();
      if (walker) walker->stop();
      leaving = false;
    }
    return say("Paused · say resume");
  }
  if (mode == "TripStatus") {
    if (!nav) return say(talk.last.empty() ? "No active route" : "Last destination · " + talk.last);
    return say((nav->foot ? "Walking to " : "Driving to ") + nav->name + " · " + whole(std::ceil(nav->length - nav->s)) + " m left");
  }
  if (mode == "Conditions") return say(sky.climate.label);
  if (mode == "Ask" && next.topic == "destination") {
    phone->show("maps");
    talk.question = next;
    return say("Where to? Say garage, marina or city center");
  }
  if (mode == "Ask" || (mode == "Park" && next.side.empty())) {
    talk.question = mode == "Ask" ? Order("Turn") : next;
    return say(mode == "Ask" ? "Turn left or right?" : "Park on the left or right?");
  }
  if (nav && nav->foot && is({"Walk", "Run", "Steps", "Back", "Turn", "Enter", "Left", "Right", "Around", "Forward"})) {
    nav.reset();
    walker->stop();
  }
  if (mode == "Navigate" && (next.travel == "walk" || next.travel == "run" || (next.travel == "auto" && walker))) {
    if (!walker) {
      talk.queue.insert(talk.queue.begin(), next);
      return perform("Exit");
    }
    walker->stop();
    nav.reset();
    talk.last = next.destination;
    phone->show("maps");
    auto plan = footpath(
        walker->at(), next.destination, [this](double x, double z) { return allowed(x, z); },
        region == Region::uk && next.destination == "Airport" ? std::optional(P{desk, aisle}) : std::nullopt); // straight to the tickets
    if (!plan) {
      say("Already near " + next.destination + " or path blocked");
      return talk.clear();
    }
    nav = std::make_shared<Route>(std::move(*plan));
    walker->startSteps = walker->steps;
    walker->start({.run = next.travel == "run"});
    look = pitch = 0;
    return say((walker->run ? "Running to " : "Walking to ") + nav->name);
  }
  if (mode == "Turn" && walker) {
    perform(next.side == "right" ? "Right" : "Left");
    return proceed();
  }
  if (sea.mode && is({"Navigate", "Landmark", "Park", "Turn"})) return talk.clear(), say("Take a slipway ashore first");
  if (is({"Navigate", "Landmark", "Park", "Turn"})) {
    const auto plan = mode == "Navigate" ? std::optional(route(vehicle, next.destination)) : nearby(vehicle, next, town.buildings, speed);
    if (!plan) {
      talk.clear();
      if (mode == "Park") talk.question = next;
      return say(mode == "Park" ? "No space there · Try the other side" : mode == "Turn" ? "No turn there · Try the other direction" : "No stop sign ahead");
    }
    if (walker && hunted() && distance(walker->at(), vehicle) > REACH) {
      talk.queue.insert(talk.queue.begin(), next);
      return perform("Enter");
    }
    if (walker) seat(false);
    if (mode == "Navigate") talk.last = next.destination;
    leaving = false;
    keys.clear();
    setTrip(*plan);
    if (mode == "Navigate") phone->show("maps");
    return say((mode == "Navigate" ? "Driving to " : "") + nav->name + (!talk.queue.empty() && talk.queue[0].mode == "Exit" ? " · then get out" : ""));
  }
  if (mode == "Target" && nav && !nav->foot && next.mph > 0) {
    nav->limit = next.mph * KM / 3.6;
    return say("Route speed · " + whole(next.mph) + " mph");
  }
  if (mode == "Exit") {
    if (walker) {
      walker->stop();
      say("Already on foot");
      return proceed();
    }
    if (sea.mode) return say("You are on the water · Slipways go ashore");
    if (const auto on = slipAt(vehicle.x, vehicle.z); on && on->along > 0) return say("Drive up to the street first");
    if (motion || recovery > 0) return;
    if (speed > 0.01) {
      leaving = true;
      task = Task{"Stop"};
      return say("Stopping to get out");
    }
    seat(true);
    say("On foot");
    return proceed();
  }
  if (mode == "Enter") {
    // With the police behind you, the car is a sprint away.
    if (walker && hunted() && distance(walker->at(), vehicle) > REACH) {
      if (nav && nav->board) return;
      auto plan = footpath(walker->at(), "your car", [this](double x, double z) { return allowed(x, z); }, vehicle);
      if (!plan) return say("No clear path to the car");
      plan->board = true;
      nav = std::make_shared<Route>(std::move(*plan));
      walker->start({.sprint = true});
      return say("Sprinting to your car");
    }
    if (walker) {
      const bool wanted = hunted();
      if (wanted && !muted()) sound.door();
      seat(false);
      say(wanted ? "In car · Drive" : "In car");
    } else
      leaving = false, say("In car");
    return proceed();
  }
  if (is({"Quiet", "Sound"})) {
    mute(mode == "Quiet");
    return say(mode == "Quiet" ? "Muted" : "Sound on");
  }
  if (mode == "Horn") {
    if (!muted()) sound.tone(365, 0.65), sound.tone(453, 0.65);
    return say("Horn");
  }
  if (is({"Day", "Night", "Evening", "Dawn", "Rain", "Fog", "Storm", "Sunny", "Cloudy"})) {
    sky.climate.set(mode);
    beams.reset();
    return say(mode == "Evening" ? "Sunset" : mode == "Storm" ? "Thunderstorm" : mode);
  }
  if (is({"Lights", "Dark"})) {
    beams = mode == "Lights";
    return say(*beams ? "Headlights on" : "Headlights off");
  }
  if (is({"First", "Third"})) {
    (walker ? footThird : third) = mode == "Third";
    look = pitch = 0;
    return say(walker ? footThird ? "Follow camera" : "First person" : third ? "Outside view" : "Driver's seat");
  }
  if (is({"Left", "Right", "Around", "Forward", "Up", "Down", "Center", "Car", "Sea"})) {
    double a = walker ? walker->yaw : vehicle.yaw + look;
    if (is({"Left", "Right"})) a += (mode == "Left" ? 1 : -1) * (next.degrees ? next.degrees : 90) * PI / 180;
    if (mode == "Around") a += PI;
    if (mode == "Forward") a = vehicle.yaw;
    if (mode == "Sea") a = PI / 2;
    if (mode == "Car" && walker) a = std::atan2(walker->x - vehicle.x, walker->z - vehicle.z);
    pitch = mode == "Up" ? 0.44 : mode == "Down" ? -0.64 : mode == "Car" && walker ? -0.32 : 0;
    if (walker)
      walker->yaw = a, look = 0;
    else
      look = a - vehicle.yaw;
    return say(mode == "Car" ? "Car in view" : "Looking " + util::lower(mode));
  }
  if (is({"Steps", "Walk", "Back", "Run"})) {
    if (!walker) {
      talk.queue.insert(talk.queue.begin(), next);
      return perform("Exit");
    }
    // Set off in the direction the camera is looking.
    walker->yaw += look;
    look = 0;
    walker->startSteps = walker->steps;
    const std::string way = mode == "Back" ? "back" : next.direction;
    walker->start({.count = next.count ? next.count : INF,
                   .offset = way == "back"    ? PI
                             : way == "left"  ? PI / 2
                             : way == "right" ? -PI / 2
                                              : 0,
                   .run = mode == "Run" || next.run,
                   .sprint = hurried()});
    return say(next.count ? "Moving " + whole(next.count) + " steps" : walker->sprint ? "Sprinting" : walker->run ? "Running" : "Walking");
  }
  if (walker) {
    if (mode == "Stop") {
      walker->stop();
      say("Standing");
      return proceed();
    }
    if (is({"Drive", "Boost"})) return perform(mode == "Drive" ? "Walk" : "Run");
    talk.clear();
    return say("Say get in to drive");
  }
  if (!is({"Drive", "Boost", "Target", "Stop", "Hold"})) return;
  if (is({"Drive", "Boost", "Target"})) look = pitch = 0;
  if (mode == "Hold" || (next.down && next.mph * KM > speed)) next = "Target", next.mph = mph();
  leaving = false;
  task = Task{next};
  say(next.mode == "Target" ? "Target " + whole(next.mph) + " mph" : mode == "Stop" ? "Stopping" : mode == "Boost" ? "Full acceleration" : "Driving");
}
// ---- Trips ----------------------------------------------------------------------
void Game::walkTo(const Door& door) {
  const P there{door.x + door.side * 1.3, door.z};
  const House* house = houseById(door.house);
  const std::string name = house ? house->address : venueName(door.style);
  walker->stop();
  auto plan = footpath(walker->at(), name, [this](double x, double z) { return allowed(x, z); }, there);
  if (!plan) return hud.say(distance(walker->at(), there) < 3 ? "Press F to enter" : "No clear path to the door");
  plan->door = door;
  setTrip(std::move(*plan));
  walker->startSteps = walker->steps;
  walker->start({.run = true});
  hud.say("On foot · " + name);
}
void Game::travel(int style, std::optional<P> close) {
  if (onDuty) return hud.say("Not while you are on duty");
  if (paused) return hud.say("Resume to travel");
  if (fade) return;
  if (police->afloat) return hud.say("Take a slipway ashore first");
  if (shop && shop->style == style) return hud.say(style == HOME ? "You are home" : style > HOME ? "You are inside" : "Walk up to the counter");
  leave();
  interrupt();
  talk.clear();
  keys.clear();
  const auto open = util::filter(town.shops, [](auto& s) { return s.house.empty(); });
  const Door* to = style == HOME ? homeDoor(town.shops, close ? *close : here(), ledger.home) : nearestShop(open, close ? *close : here(), style);
  if (!to) return hud.say("No open location");
  if (walker || (distance(vehicle, {to->x, to->z}) < 34 && speed < 0.2)) {
    if (!walker) seat(true);
    return walkTo(*to);
  }
  setTrip(shopRoute(vehicle, *to));
  hud.say("Driving to " + nav->name);
}
void Game::accept(int style, std::optional<P> close) {
  if (onDuty) return hud.say("You already have a job · You are on duty");
  ledger.accept(style);
  progress = 0, wanted = -1;
  ordering = false;
  travel(style, close);
}
bool Game::swap(const std::string& id) {
  if (id == ledger.drives) return true;
  const char* no = onDuty                                                                                            ? "The station only hands out this one"
                   : police->afloat                                                                                  ? "Drive ashore first"
                   : police->chasing() || !police->units.empty() || marine.phase || heist.hot() || police->custody() ? "Not with the police after you"
                   : shop                                                                                            ? "Step outside first"
                   : speed > 0.2 || motion || police->scene                                                          ? "Stop the car first"
                                                                                                                     : nullptr;
  if (no) return hud.say(no), false;
  ledger.take(id);
  interrupt();
  speed = 0;
  drive(id, ledger.color(id));
  hud.say(model.name + " · brought round for you");
  return true;
}
Ara::Hands Game::hands() {
  Ara::Hands h;
  h.status = [this] {
    Ara::Status s;
    s.trip = nav;
    s.at = here();
    s.indoors = shop.has_value();
    s.room = !shop ? "" : shop->style == HOME ? "home" : venueName(shop->style);
    s.walking = walker.has_value(), s.afloat = !walker && sea.mode;
    s.paused = paused || cab || (shop && shop->style >= HIDEOUT); // no job offers on the run
    s.calm = police->units.empty() && !police->scene && !(duty && (duty->dealing() || duty->beat.urgent())) && !motion && !away;
    s.mph = int(util::round(mph()));
    s.hour = sky.climate.hour;
    s.sky = sky.climate.label;
    s.notice = hud.saying();
    return s;
  };
  h.act = [this](const Order& o) { act(o); };
  h.travel = [this](int style, std::optional<P> near) { travel(style, near); };
  h.accept = [this](int style, std::optional<P> near) { accept(style, near); };
  h.open = [this](const std::string& page) { page.empty() ? phone->hide() : phone->show(page); };
  h.watched = [this] { return phone->chatting(); };
  h.car = [this]() -> const Model& { return model; };
  h.enter = [this] { phone->hide(), interact(); };
  h.leave = [this] { phone->hide(), leave(); };
  h.next = [this] {
    phone->hide();
    if (duty) duty->next();
  };
  h.loaded = [this] { return heist.hot() || police->robbed; };
  return h;
}
Phone::Hands Game::buttons() {
  Phone::Hands h;
  h.act = [this](const Order& o) { act(o); };
  h.travel = [this](int style) { travel(style); };
  h.accept = [this](int style) { accept(style); };
  h.swap = [this](const std::string& id) { return swap(id); };
  h.paint = [this](const std::string& id, int color) {
    ledger.paints[id] = color;
    ledger.save();
    if (id == ledger.drives) drive(id, ledger.color(id));
  };
  h.scores = [this] { return scores(); };
  h.buy = [this](const std::string& id) {
    if (onDuty) return hud.say("Not while you are on duty"), false;
    if (!ledger.buyHouse(id)) return hud.say("Not enough money for that one"), false;
    hud.say("Bought · " + houseById(id)->address);
    return true;
  };
  h.home = [this] { goHome(); };
  h.events = [this] {
    Phone::Outings all;
    const P me = here();
    if (games->supplies) {
      all.intro = "Five places in the south help you get away. Each one needs a while before it works again.";
      for (auto& s : games->supplies->list)
        all.list.push_back({s.name, {s.title + (s.wait > 0 ? " · Ready in " + std::to_string(int(std::ceil(s.wait))) + " s" : "")}, {}, distance({s.x, s.z}, me)});
    } else {
      const auto& events = games->events;
      const auto medals = events.medals();
      all.intro = std::to_string(medals.won[0] + medals.won[1] + medals.won[2]) + " of " + std::to_string(medals.of) + " medals. Park on the ring at a place and press F.";
      for (auto& n : events.nodes) {
        Phone::Outing o{n.name, {}, {}, distance(n, me)};
        for (auto* e : n.list) {
          o.lines.push_back(e->title);
          if (e->kind == Event::ride) continue;
          const auto it = events.best.find(e->id);
          o.medals.push_back(it == events.best.end() ? 3 : it->second.medal);
        }
        all.list.push_back(std::move(o));
      }
    }
    std::stable_sort(all.list.begin(), all.list.end(), [](auto& a, auto& b) { return a.away < b.away; });
    return all;
  };
  h.duty = [this] {
    std::vector<Phone::Row> list;
    for (auto& c : duty->beat.suspects())
      list.push_back(
          {Beat::label(*c), std::to_string(int(util::round(c->range / 10)) * 10) + " m", "Go", [this, c] { duty->beat.pick(c), phone->hide(); }, c == duty->beat.target()});
    return list;
  };
  return h;
}
// The car follows the route. It yields to whoever is in the way, and goes on
// with the same trip once the road is clear.
void Game::chauffeur(double dt) {
  const double before = speed, limit = nav->limit, progress = nav->s;
  const P was = vehicle;
  traffic.parked = backing > 0;
  if (std::isnan(nav->facing)) nav->facing = vehicle.yaw;
  if (nav->shop && nav->length - nav->s < 45) traffic.kerb = nav->goal;
  // No room to turn round here: a few metres further on there is.
  // With somebody right in front of the car, a few metres back.
  if (creep) {
    const double way = util::sign(creep), by = way * std::min(std::abs(creep), 3.5 * dt);
    const P to{vehicle.x - std::sin(vehicle.yaw) * by, vehicle.z - std::cos(vehicle.yaw) * by, vehicle.yaw};
    speed = 3.5 * 3.6;
    creep = std::abs(creep) - std::abs(by) < 1e-6 ? 0 : creep - by;
    action = way > 0 ? Drive::Drive : Drive::Reverse;
    doing = way > 0 ? "GPS" : "Reverse";
    if (!road(to.x, to.z) || traffic.contact(was, to))
      creep = way > 0 ? -7 : 0, speed = 0, backing = way > 0 ? 0 : 6;
    else {
      vehicle = to;
      if (!creep) speed = 0, setTrip(nav->shop ? shopRoute(vehicle, *nav->shop) : route(vehicle, nav->name));
    }
    return;
  }
  // Look before pulling out: for whoever is driving around the car, and before
  // turning round also for everybody who is about to come past.
  if (progress == 0 && speed == 0 && patience < 70) {
    const P next = nav->at(3);
    const bool round = nav->turning = std::abs(angle(std::atan2(vehicle.x - next.x, vehicle.z - next.z) - vehicle.yaw)) > 1.2;
    const bool wait = util::some(traffic.visible, [&](const Car* c) {
      const Seen at = relative(vehicle, c->at());
      if (c->stalled > 0 || c->motion || std::abs(at.right) > 6) return false;
      const Seen we = relative(c->at(), vehicle);
      if (c->passing) return we.ahead > -7 && we.ahead < 14;
      const double same = std::cos(c->yaw - vehicle.yaw);
      if (patience > 40) return false;
      return same > 0.7 ? round && std::abs(at.right) < 4.5 && at.ahead > (patience > 5 ? -7.5 : -32) && at.ahead < 6.5
                        : same < -0.7 && std::abs(at.right) < 3 && at.ahead > -6 && at.ahead < 32;
    });
    if (wait) {
      patience += dt;
      traffic.turning = nav->turning && patience > 5;
      traffic.parked = !traffic.turning;
      doing = "Yield";
      action = Drive::Coast;
      return;
    }
  }
  traffic.turning = nav->turning && progress < 14 && backing <= 0;
  // Nose to nose with somebody who cannot go anywhere either: back a little, so
  // that they can drive around.
  if (backing > 0) {
    backing -= dt;
    speed = 0;
    nav->s = std::max(0., progress - 2 * dt);
    P to = nav->at(nav->s);
    to.yaw = was.yaw;
    // Straight again, once it is back where it stood.
    if (nav->s == 0 && !std::isnan(nav->facing)) to.yaw += util::clamp(angle(nav->facing - was.yaw), -1.6 * dt, 1.6 * dt);
    if (traffic.contact(was, to))
      nav->s = progress;
    else
      vehicle = to;
    action = nav->s < progress ? Drive::Reverse : Drive::Coast;
    doing = nav->s < progress ? "Reverse" : "Yield";
    return;
  }
  if (!police->units.empty()) nav->limit = 0;
  // Red lights and stop signs count for Ara as well, unless you are running.
  const double room = hunted() ? INF : rules.foresee(vehicle, mph(), sky.climate.seconds);
  if (room < INF) nav->limit = std::min(std::isnan(nav->limit) ? limitAt(vehicle) * 0.443 : nav->limit, room < 0.3 ? 0 : std::sqrt(8 * room));
  speed = autopilot(vehicle, *nav, speed, dt);
  auto touching = [&] {
    const auto hit = traffic.contact(was, vehicle, pursuing());
    // Driving away from somebody who stands against the car is fine.
    return hit && clearance({vehicle.x, vehicle.z, vehicle.yaw}, *hit->other) <= clearance({was.x, was.z, was.yaw}, *hit->other);
  };
  // Stopping just before a junction is not driving onto it.
  const double left = nav->length - nav->s;
  const bool stopping = !nav->through && std::max(std::abs(nav->goal.x - snap(nav->goal.x)), std::abs(nav->goal.z - snap(nav->goal.z))) > 10 && left < 5;
  const bool blocked = (!pursuing() && !stopping && yieldAtJunction(was, vehicle)) || touching();
  if (blocked) vehicle = was, nav->s = progress, speed = 0;
  held = blocked && police->units.empty() ? held + dt : 0;
  if (held > 4) {
    held = patience = 0;
    if (nav->s == 0 && nav->turning && (nav->shop || util::some(places, [&](auto& p) { return p.name == nav->name; })))
      vehicle.yaw = util::round(nav->facing / (PI / 2)) * PI / 2, creep = 9; // straight along the street
    else
      backing = 9;
  }
  nav->limit = limit;
  steer = util::clamp(angle(vehicle.yaw - was.yaw) / std::max(dt, 0.001), -1, 1);
  action = before > speed ? Drive::Brake : speed ? Drive::Drive : Drive::Coast;
  doing = blocked || (!speed && room < 2) ? "Yield" : before > speed ? "Brake" : "GPS";
  // Somebody has parked in the way of the last few metres: this is close enough.
  if (held > (nav->shop ? 1.5 : 3) && !nav->through && left < 18) nav->s = nav->length, held = 0;
  if (nav->s < nav->length) return;
  const Trip done = std::exchange(nav, nullptr);
  if (done->through) {
    steer = 0;
    Order o("Target");
    o.mph = done->limit * 3.6 / KM;
    task = Task{o};
    hud.say("Turn complete");
  } else {
    hud.say(done->name.starts_with("Parking") ? "Parked" + done->name.substr(7) : "Arrived · " + done->name);
    doing = "Parked";
    if (!muted()) sound.tone(660, 0.3);
  }
  if (done->name == "Big Ben" && police->units.empty() && talk.queue.empty()) {
    phone->hide();
    gaze = P{util::wrap(std::atan2(vehicle.x - 90, vehicle.z + 30) - vehicle.yaw), third ? 0.9 : 0.8};
  }
  if (done->name == "Airport") {
    phone->hide();
    hud.say("Terminal 1  ·  F to exit, walk straight to Tickets");
  }
  if (done->shop) {
    seat(true);
    walkTo(*done->shop);
  } else
    proceed();
  if (done->name == "Garage" && !nav && !(walker && walker->remaining)) {
    phone->hide();
    if (walker)
      walker->yaw = -PI / 2, pitch = 0.09;
    else
      look = -PI / 2 - vehicle.yaw;
    hud.say(walker ? "Garage · On foot" : "Parked at garage");
  }
}
// Drives as somebody asked for, such as "accelerate to ninety".
void Game::obey(double dt) {
  task->elapsed += dt;
  const Paced step = stepVoice(speed, task->order, task->elapsed, dt * (task->order.mode == "Stop" ? model.stop : model.go), limitAt(vehicle));
  const double was = speed;
  speed = std::min(step.speed, model.top * KM);
  doing = step.action;
  action = speed < was ? Drive::Brake : doing == "Boost" ? Drive::Boost : speed ? Drive::Drive : Drive::Coast;
  // Whatever is next follows a short burst, not a run to top speed.
  if (task->order.mode == "Boost" && task->elapsed >= 1.5 && !talk.queue.empty()) {
    Order o("Target");
    o.mph = mph();
    task = Task{o, 0, true};
    proceed();
  } else if (speed == 0 && leaving) {
    seat(true);
    hud.say("On foot");
    if (!walker->remaining) proceed();
  } else if (doing == "Stopped") {
    task.reset();
    hud.say("Parked · say get out");
    proceed();
  } else if (doing == "Cruise" && !task->reported) {
    task->reported = true;
    hud.say("Cruising at " + whole(mph()) + " mph");
    proceed();
  }
}
