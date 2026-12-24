// Port of the part of life.js that happens at a door and behind it: shops to
// work in, cars and computers to buy, and home.
#include "computers.hpp"
#include "fabric.hpp"
#include "game.hpp"
#include "houses.hpp"
#include "world.hpp"
#include <utility>

static std::string price(double n) { return world->money + util::thousands(n); }
std::string Game::doorName(const Door& d) {
  const House* house = houseById(d.house);
  return house ? house->address : venueName(d.style);
}
// Rooms are built the first time somebody walks in.
Room& Game::roomFor(int style) {
  if (style == NEWS) return tv->room();
  const char* kind = style == HOME        ? "home"
                     : style == APPLE     ? "apple"
                     : style == MICROSOFT ? "microsoft"
                     : style == JEWELER   ? "jeweler"
                     : style == DEALER    ? "showroom"
                     : style == BAR       ? "pub"
                     : style == FLATS     ? "flat"
                     : style == COURT     ? "court"
                     : style == HANGAR    ? "hangar"
                     : style == HIDEOUT   ? "hideout"
                                          : "shop";
  auto& made = rooms[kind];
  if (!made) {
    made = style == HOME                          ? apartment(ledger, region == Region::uk, television)
           : style == APPLE || style == MICROSOFT ? techStore(style == APPLE, ledger)
           : style == JEWELER                     ? jeweler()
           : style == DEALER                      ? dealership(ledger)
           : style == BAR                         ? pub()
           : style == FLATS                       ? flat()
           : style == COURT                       ? courtroom()
           : style == HANGAR                      ? hangar()
           : style == HIDEOUT                     ? hideout(*escape)
                                                  : interior();
    made->settle();
  }
  return *made;
}
// Dark for a moment. `then` runs while nobody can see it.
void Game::dim(const std::string& title, const std::string& detail, double seconds, std::function<void()> then, std::function<void()> after) {
  fade = Fade{title, detail, seconds, 0, std::move(then), std::move(after)};
}
void Game::fading(double dt) {
  if (!fade) return;
  if (walker) walker->stop();
  const double before = fade->t;
  fade->t += dt;
  if (before <= 0.95 && fade->t > 0.95 && fade->then) std::exchange(fade->then, nullptr)();
  if (!fade || fade->t <= fade->seconds) return;
  const auto after = std::move(fade->after);
  night = fade->title, subtitle = fade->detail; // while it gets light again
  fade.reset();
  if (after) after();
}
void Game::enter(const Door& target) {
  if (onDuty) return hud.say("Not while you are on duty");
  interrupt();
  const auto step = [this, target] {
    outside = *walker;
    outside.stop();
    shop = target;
    room = &roomFor(target.style);
    room->enter(target, heist.broken(target));
    walker.emplace(room->start.x, room->start.z, room->start.yaw);
    if (!std::isnan(options.stand[0])) walker->x = options.stand[0], walker->z = options.stand[1];
    look = pitch = 0;
    keys.clear();
    closeCard();
    ordering = false;
    if (nav) nav.reset();
  };
  if (const House* h = houseById(target.house)) {
    if (!util::has(ledger.houses, h->id))
      return hud.say(h->forSale ? h->address + " · For sale · " + price(h->price) + " · Buy it in Homes on your phone" : h->address + " · Somebody lives here");
    if (ledger.home != h->id) ledger.live(h->id);
    return dim(h->address, h->hood + " · " + std::to_string(h->bedrooms) + " bedrooms", 1.2, [this, step, h] {
      step();
      if (!muted()) sound.ding();
      hud.say("Home · " + h->address);
    });
  }
  // Twelve floors up, in the cities that still have Bayview Apartments.
  if (target.style == HOME)
    return dim(venueName(HOME), "12th floor", 1.5, [this, step] {
      step();
      if (!muted()) sound.ding();
      hud.say("Home · Apartment 12B");
    });
  step();
  hud.say(venueName(target.style) + (target.style > HOME       ? room->welcome
                                     : target.style == JEWELER ? " · X beside a case"
                                     : criminal                ? std::string(" · F robs the till") + (target.style == BAR ? " or a wallet" : "")
                                                               : " · Approach the counter"));
}
void Game::leave() {
  if (!shop) return;
  heist.interrupt();
  // Step out facing the street.
  outside.yaw = -shop->side * PI / 2;
  closeCard();
  ordering = false;
  progress = 0;
  wanted = -1;
  shop.reset();
  room = nullptr;
  walker = outside;
  look = pitch = 0;
  keys.clear();
  hud.say("Back on the street");
}
// ---- Behind the counter -------------------------------------------------------
void Game::work() {
  if (!shop || paused) return;
  if (heist.closed(*shop)) return hud.say("You robbed this place. Nobody here will work with you");
  if (ledger.job != shop->style) {
    if (ledger.job >= 0) return hud.say("Finish or leave your current job first");
    ledger.accept(shop->style);
  }
  walker->stop();
  ordering = true;
  if (wanted < 0) wanted = int(util::random() * 3);
}
void Game::serve(int item) {
  if (paused || !shop || !ordering || shop->style != ledger.job || item < 0 || item > 2) return;
  if (item != wanted) return hud.say("Check the order and try again");
  const Business& b = businesses[size_t(shop->style)];
  if (++progress < 3) {
    wanted = (wanted + 1 + int(util::random() * 2)) % 3;
    if (!muted()) sound.tone(660, 0.12);
    return hud.say("Order filled");
  }
  ledger.finish(b.role, b.pay);
  ordering = false;
  progress = 0;
  wanted = -1;
  if (!muted()) sound.cash();
  hud.say("Shift complete · +" + price(b.pay));
}
// ---- Cars and computers ---------------------------------------------------------
void Game::closeCard() {
  if (!card) return;
  card.reset();
  if (room) room->refresh();
}
void Game::lookAt(const Chance& c) {
  walker->stop();
  card = Shown{c.car, c.computer, -1};
}
// The button on the card: buy it, or drive it away.
void Game::choose() {
  if (!card || fade) return;
  if (const Computer* pc = card->computer) {
    if (!ledger.buy(pc->id, pc->name, pc->price)) return;
    if (!muted()) sound.cash();
    closeCard();
    return hud.say(pc->name + " · It is on the desk at home");
  }
  const Model& m = *card->car;
  std::string line = "Keys are in it";
  if (!util::has(ledger.cars, m.id)) {
    if (!ledger.buy(m)) return;
    if (card->tint >= 0) ledger.paints[m.id] = card->tint;
    if (!muted()) sound.cash();
    line = "It’s yours";
  }
  ledger.take(m.id);
  // The car waits at the kerb outside, with the engine running.
  const Door door = *shop;
  closeCard();
  dim(m.name, line, 1.7, [this, door] {
    leave();
    vehicle = {door.avenue - door.side * 7.4, door.z, door.side * laneSign > 0 ? PI : 0};
    speed = 0;
    interrupt();
    drive(ledger.drives, ledger.color(ledger.drives));
    seat(false);
    hud.say(model.name + " · " + std::to_string(int(model.top)) + " mph");
  });
}
void Game::tint(int i) {
  if (!card || !card->car) return;
  const Model& m = *card->car;
  if (i < 0 || i >= int(m.colors.size())) return;
  if (util::has(ledger.cars, m.id)) {
    ledger.paints[m.id] = i;
    ledger.save();
    if (ledger.drives == m.id) drive(m.id, ledger.color(m.id));
  } else
    card->tint = i;
  room->paint(m.id, m.colors[size_t(i)].color);
}
// ---- Home -----------------------------------------------------------------------
void Game::sleep() {
  if (!police->units.empty() || heist.hot()) return hud.say("Not with the police after you");
  lieDown(*room, "Good night", [this] {
    sky.climate.hour = 8;
    beams.reset();
    hud.say("Good morning");
  });
}
void Game::lieDown(const Room& where, const std::string& title, std::function<void()> then) {
  if (fade) return;
  walker->stop();
  walker->pose = Pose::asleep;
  walker->bed = where.bed;
  walker->bedYaw = where.bedYaw;
  dim(title, "", 2.9, std::move(then), [this] {
    if (walker) walker->pose = Pose::none;
  });
}
// ---- The F key ------------------------------------------------------------------
void Game::interact() {
  if (paused || fade || heist.busy()) return;
  if (jailed()) {
    const Room& cell = *shown();
    if (cell.spot(*walker)) lieDown(cell, "Lights out", [this] { police->sleepIn(); });
    return;
  }
  if (police->custody() || strangers->open()) return;
  if (!shop && duty && duty->act()) return;
  if (!shop && games->use()) return;
  if (!shop && carNear()) return seat(false), hud.say("In car");
  if (!shop && boardCab()) return;
  if (!shop && seaNear()) return cross();
  if (!walker) return act("Exit");
  if (!shop) {
    if (vanNear()) return climbIn();
    if (terminal->interact(*walker)) return;
    if (const Door* door = doorNear()) {
      if (door->style != FLATS) return enter(*door);
      if (criminal) return crime();
      return hud.say(venueName(FLATS) + " · Residents only");
    }
    const Meet m = met();
    if (m.person) return talkTo(*m.person);
    if (m.car) return breakIn(*m.car);
    if (distance(walker->at(), vehicle) < 3.4) return board();
    return hud.say("Move closer to a door");
  }
  const Chance c = room->spot(*walker);
  // In a mask, every counter is there to be robbed.
  if (c.id == "take" ||
      (criminal && ((c.id == "counter" && !heist.emptied(*shop) && businesses[size_t(shop->style)].till) || (c.id == "case" && !util::has(heist.broken(*shop), c.index)))))
    return crime();
  if (c.id == "counter" && !criminal) return ordering ? void(ordering = false) : work();
  if (conspire(c.id)) return;
  if (c.id == "tv") return hud.say((onTv = room->tv()) ? "TV on · RLN News" : "TV off");
  if (c.id == "wardrobe") {
    ledger.jacket = (ledger.jacket + 1) % int(std::size(jackets));
    ledger.save();
    changeJacket(ledger.jacket);
    return hud.say(std::string("Jacket · ") + jackets[ledger.jacket].name);
  }
  if (c.id == "bed") return sleep();
  if (c.id == "surrender") return surrender();
  if (c.id == "car" || c.id == "product") return card ? closeCard() : lookAt(c);
  if (c.id == "computer") {
    if (const Computer* pc = computerById(ledger.computer)) return useComputer(*pc);
    return hud.say("Your desk · The Apple Store and the Microsoft Store are on Eden Walk");
  }
  if (shop->style < HOME || c.id == "door") return leave();
}
const Door* Game::doorNear() const {
  if (!walker || shop || onDuty) return nullptr;
  const Door* d = nearestShop(town.shops, walker->at());
  return d && distance({d->x, d->z}, walker->at()) < 5 ? d : nullptr;
}
// What F and X do from here.
Game::Keys Game::chances() const {
  if (fade || arrested() || heist.busy() || fleeing || theft || cab || tickets.open) return {};
  if (!shop && !jailed() && duty)
    if (const std::string next = duty->hint(); !next.empty()) return {next, ""};
  if (!shop && !jailed())
    if (const std::string ring = games->hint(); !ring.empty()) return {ring, ""};
  if (!jailed()) {
    if (carNear()) return {"Get in the car", ""};
    if (cabNear()) return {escape->stage() == WayOut::taxi ? "Get in the taxi" : escape->instruction(), "", 'C'};
    if (vanNear()) return {"Get in the van", ""};
  }
  if (!walker) return {seaNear() ? "Cross the open sea" : "", ""};
  if (jailed()) return {shown()->spot(*walker).hint, "Post bail · " + price(police->bail())};
  if (!shop) {
    if (const Door* d = doorNear()) {
      if (const House* h = houseById(d->house))
        return {util::has(ledger.houses, h->id) ? "Go home · " + h->address : h->forSale ? h->address + " · For sale · " + price(h->price) : h->address, ""};
      if (d->style != FLATS) return {"Enter " + doorName(*d), ""};
      if (criminal) return {"Break into " + doorName(*d), ""};
    }
    if (const std::string flight = terminal->spot(&*walker); !flight.empty()) return {flight, ""};
    const Meet m = met();
    return {m.person ? "Talk" : m.car ? "Break into the car" : "", ""};
  }
  if (card || ordering) return {};
  const Chance c = room->spot(*walker);
  if (c.id == "take") return {c.offer + " · " + price(c.value), ""};
  if (shop->style >= HOME) return {c.hint, ""};
  const Business& b = businesses[size_t(shop->style)];
  const bool whole = c.id == "case" && !util::has(heist.broken(*shop), c.index);
  if (criminal) {
    if (c.id == "counter" && b.till && !heist.emptied(*shop)) return {"Rob the register · " + price(b.till), ""};
    return {whole ? "Smash the case · " + price(CASE_VALUE) : "Leave " + b.name, ""};
  }
  if (c.id == "counter" && !heist.closed(*shop)) return {"Work · " + b.role + " · " + price(b.pay), b.till ? "Rob the register" : ""};
  return {"Leave " + b.name, whole ? "Smash the case" : ""};
}
// Somebody who walks away from the counter or the car is done with it.
void Game::indoors(double dt) {
  fading(dt);
  if (!shop || !walker) return;
  const Chance c = room->spot(*walker);
  if (card && (c.car != card->car || c.computer != card->computer)) closeCard();
  if (c.id != "counter") ordering = false;
}
void Game::enact(const Hud::Hit& hit) {
  if (hit.kind == 'b')
    key(Key(hit.index));
  else if (hit.kind == 'F')
    interact();
  else if (hit.kind == 'O')
    leave();
  else if (hit.kind == 'x')
    closeCard();
  else if (hit.kind == 'g')
    choose();
  else if (hit.kind == 'c')
    tint(hit.index);
  else if (hit.kind == 'X')
    crime();
  else if (hit.kind == 'L')
    switching = true;
  else if (hit.kind == 't')
    travel(COURT);
  else if (hit.kind == 'T') {
    hud.dismiss();
    phone->show("texts");
    phone->openThread(hud.texter());
  }
}
void Game::inside(Situation& s) const {
  if (!phone->open) {
    const Keys k = chances();
    s.hint = k.hint, s.deal = k.offer, s.key = k.key;
  }
  s.indoors = shop && shop->style != HANGAR && shop->style != HIDEOUT && !card && !fade && !phone->open && !heist.busy();
  if (ordering && shop) {
    const Business& b = businesses[size_t(shop->style)];
    s.desk = Situation::Desk{b.role + " · " + std::to_string(progress + 1) + "/3 · " + b.items[size_t(wanted)], "What the customer asked for", "", b.items};
  }
  if (!card) return;
  Situation::Card c;
  if (const Model* m = card->car) {
    const bool mine = util::has(ledger.cars, m->id), now = ledger.drives == m->id;
    c.title = m->name, c.kind = m->kind, c.about = m->about, c.mine = mine;
    c.tag = now ? "Driving" : mine ? "Yours" : price(m->price);
    c.bars = {{"Speed", m->top / 302}, {"Power", m->go / 1.6}, {"Grip", m->grip / 1.45}, {"Armour", 0.36 / m->soft}};
    for (auto& p : m->colors) c.colors.push_back(p.color);
    const int color = card->tint >= 0 ? m->colors[size_t(card->tint)].color : ledger.color(m->id);
    for (size_t i = 0; i < c.colors.size(); i++)
      if (c.colors[i] == color) c.chosen = int(i);
    const double needed = m->price - ledger.cash;
    c.can = mine || needed <= 0;
    c.button = now ? "Drive it away" : mine ? "Drive this one" : needed > 0 ? price(needed) + " short · Earn it in Jobs" : "Buy it · " + price(m->price);
  } else {
    const Computer& p = *card->computer;
    const bool mine = util::has(ledger.computers, p.id);
    c.title = p.name, c.kind = p.kind, c.about = p.about, c.mine = mine;
    c.tag = mine ? "Yours" : price(p.price);
    c.note = mine ? "It is on your desk at home. Press F at the desk to use it." : "Delivered to the desk in your house as soon as you pay.";
    const double needed = p.price - ledger.cash;
    c.can = !mine && needed <= 0;
    c.button = mine ? "Owned" : needed > 0 ? price(needed) + " short · Earn it in Jobs" : "Buy it · " + price(p.price);
  }
  s.card = std::move(c);
}
// ---- The desk at home -------------------------------------------------------------
void Game::useComputer(const Computer& pc) {
  if (walker) walker->stop();
  interrupt();
  keys.clear();
  phone->hide();
  desktop.start(pc);
  hud.say(pc.name);
}
void Game::goHome() {
  leave();
  travel(HOME);
}
// ---- Races and jobs -------------------------------------------------------------
void Game::startGames() {
  Activities::Hands h;
  h.say = [this](const std::string& text) { hud.say(text); };
  h.tone = [this](double frequency, double length) {
    if (!muted()) sound.tone(frequency, length);
  };
  h.thud = [this](double force) {
    shake = std::max(shake, force);
    if (!muted()) sound.crash(force);
    if (force > 0.2) speed *= 0.94;
  };
  h.halt = [this] {
    speed = 0;
    interrupt();
    talk.clear();
  };
  h.seat = [this] {
    if (walker) seat(false);
  };
  h.view = [this] { look = pitch = 0; };
  h.repair = [this] {
    damage.repair();
    showDamage();
  };
  // A stolen car is handed in, and your own is waiting.
  h.handOver = [this] {
    ledger.take(ledger.cars[0]);
    drive(ledger.drives, ledger.color(ledger.drives));
    damage.repair();
    showDamage();
    speed = 0;
  };
  h.punch = [this] { punch(); };
  h.place = [this](P at) { place(at); };
  h.onFoot = [this](const Walker& w) {
    if (!walker) seat(true);
    walker = w;
    footThird = true;
    look = pitch = 0;
  };
  h.boost = [this](double seconds) { nitro = seconds; };
  h.me = [this] {
    Events::Player me;
    const P at = walker && !shop ? walker->at() : vehicle;
    me.x = at.x, me.z = at.z, me.yaw = vehicle.yaw;
    me.v = walker || sea.mode ? 0 : speed / 3.6;
    me.driving = !walker && !sea.mode;
    if (ledger.drives == "stolen") me.stolen = ledger.stolen;
    return me;
  };
  h.walker = [this]() -> const Walker* { return walker ? &*walker : nullptr; };
  games = std::make_unique<Activities>(scene, town, ledger, *police, run.get(), std::move(h));
}
void Game::place(P at) {
  if (walker) seat(false);
  vehicle = at;
  speed = steer = slew = recovery = impactTimer = look = pitch = 0;
  motion.reset();
  nav.reset();
  task.reset();
  reverse = false;
  gears.clear();
}
// Whatever is in the way: traffic, police, and the cars in a race.
std::optional<Sweep> Game::blocked(P from, P to, bool lead) const {
  const auto a = traffic.contact(from, to, lead), b = games->contact(from, to);
  return !b || (a && a->fraction <= b->fraction) ? a : b;
}
// Racing is a contact sport: paint and some speed, never a spin or a policeman.
bool Game::rub(Rival* rival, const Touch& touch, double closing) {
  games->events.bump(rival, closing);
  const P ahead = velocity(vehicle.yaw, 1);
  const double square = std::max(0., -(ahead.x * touch.normal.x + ahead.z * touch.normal.z));
  speed = std::max(0., speed - std::min(speed, closing * 3.6 * square * 0.8));
  if (closing < 1.5) return false;
  scars.burst(touch, closing, {ride.paint});
  if (closing > 5) {
    damage.hit(vehicle, touch, closing * 0.35);
    showDamage();
  }
  shake = std::max(shake, std::min(0.5, closing / 18));
  closing > 3 ? sound.crash(std::min(0.6, closing / 18)) : sound.scrape();
  return false;
}
