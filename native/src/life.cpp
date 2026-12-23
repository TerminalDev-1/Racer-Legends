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
  const char* kind = style == HOME        ? "home"
                     : style == APPLE     ? "apple"
                     : style == MICROSOFT ? "microsoft"
                     : style == JEWELER   ? "jeweler"
                     : style == DEALER    ? "showroom"
                     : style == BAR       ? "pub"
                     : style == FLATS     ? "flat"
                     : style == COURT     ? "court"
                                          : "shop";
  auto& made = rooms[kind];
  if (!made) {
    if (!television) television = T::MeshBasicMaterial({.color = 0x9fb6cc});
    made = style == HOME                          ? apartment(ledger, region == Region::uk, television)
           : style == APPLE || style == MICROSOFT ? techStore(style == APPLE, ledger)
           : style == JEWELER                     ? jeweler()
           : style == DEALER                      ? dealership(ledger)
           : style == BAR                         ? pub()
           : style == FLATS                       ? flat()
           : style == COURT                       ? courtroom()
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
    room->enter(target, {});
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
  hud.say(venueName(target.style) + (target.style > HOME ? room->welcome : criminal ? "" : target.style == JEWELER ? " · Mind the glass" : " · Approach the counter"));
}
void Game::leave() {
  if (!shop) return;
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
  if (!police->units.empty()) return hud.say("Not with the police after you");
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
  if (paused || fade) return;
  if (jailed()) {
    const Room& cell = *shown();
    if (cell.spot(*walker)) lieDown(cell, "Lights out", [this] { police->sleepIn(); });
    return;
  }
  if (police->custody()) return;
  if (!walker) return act("Exit");
  if (!shop) {
    if (const Door* door = doorNear()) {
      if (door->style != FLATS) return enter(*door);
      return hud.say(venueName(FLATS) + " · Residents only");
    }
    return board();
  }
  const Chance c = room->spot(*walker);
  if (c.id == "counter" && !criminal) return ordering ? void(ordering = false) : work();
  if (c.id == "tv") return hud.say(room->tv() ? "TV on" : "TV off");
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
    if (const Computer* pc = computerById(ledger.computer)) return hud.say(pc->name);
    return hud.say("Your desk · The Apple Store and the Microsoft Store are on Eden Walk");
  }
  if (shop->style < HOME || c.id == "door") return leave();
}
const Door* Game::doorNear() const {
  if (!walker || shop || onDuty || cityChase) return nullptr;
  const Door* d = nearestShop(town.shops, walker->at());
  return d && distance({d->x, d->z}, walker->at()) < 5 ? d : nullptr;
}
// What F does from here.
std::string Game::hint() const {
  if (fade || !walker || arrested()) return "";
  if (jailed()) return shown()->spot(*walker).hint;
  if (!shop) {
    const Door* d = doorNear();
    if (!d) return "";
    if (const House* h = houseById(d->house))
      return util::has(ledger.houses, h->id) ? "Go home · " + h->address : h->forSale ? h->address + " · For sale · " + price(h->price) : h->address;
    return d->style == FLATS ? "" : "Enter " + doorName(*d);
  }
  if (card || ordering) return "";
  const Chance c = room->spot(*walker);
  if (shop->style >= HOME) return c.hint;
  const Business& b = businesses[size_t(shop->style)];
  return c.id == "counter" && !criminal ? "Work · " + b.role + " · " + price(b.pay) : "Leave " + b.name;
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
  if (hit.kind == 'F')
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
    bail();
  else if (hit.kind == 't')
    travel(COURT);
}
void Game::inside(Situation& s) const {
  s.hint = phone->open ? "" : hint();
  if (jailed() && !fade && !phone->open) s.deal = "Post bail · " + price(police->bail());
  s.indoors = shop && !card && !fade && !phone->open;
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
