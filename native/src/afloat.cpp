// Port of the parts of main.js and life.js about the water: through the railing,
// up again as a boat, the river police, and away across the open sea.
#include "game.hpp"

// Faster cars make faster boats, between about 50 and 70 mph.
double Game::knots() const { return (38 + model.top * 0.11) * 0.44704; }
void Game::onWater(Voyage::News what, const Voyage::Event& event) {
  using News = Voyage::News;
  const bool loud = !muted();
  if (what == News::glide) {
    interrupt();
    talk.clear();
    gears.clear();
    motion.reset();
    speed = look = pitch = 0;
    reverse = false;
    phone->hide();
  } else if (what == News::rail) {
    const P out{-event.normal.x, -event.normal.z};
    town.quay.smash(event.at);
    damage.hit(vehicle, {out, {vehicle.x - out.x * 2.3, vehicle.z - out.z * 2.3}}, 4.5);
    showDamage();
    scars.burst({out, event.at}, 17, {0x2f4a44, 0x9aa5a4, ride.paint});
    shake = 0.9;
    if (loud) sound.crash(0.9);
    // Straight through the railing: always a fine, and always the boats.
    known = police->overboard();
    police->afloat = true;
    police->announce("Criminal damage" + police->charge(80, "Criminal damage, railing"));
    report(Newsroom::dive);
    marine.call(60);
  } else if (what == News::splash || what == News::breach) {
    boats.splash(event.at, event.power);
    shake = 0.8;
    if (loud) sound.splash(event.power);
    if (loud && what == News::splash) sound.under(6);
  } else if (what == News::unfold) {
    if (loud) sound.unfold();
  } else if (what == News::boat) {
    keys.clear();
    look = pitch = 0;
    helping = 16;
    hud.say("It floats · Slipways take you back ashore");
  } else if (what == News::afloat) {
    speed = 0;
    nav.reset(), task.reset();
    police->afloat = true;
    boats.splash(event.at, 0.3);
    if (loud) sound.splash(0.35), sound.unfold();
    helping = 16;
    hud.say("Boat mode · Slipways take you back ashore");
  } else if (what == News::land) {
    speed = event.power * 3.6;
    reverse = false;
    gears.clear();
    if (loud) sound.unfold();
    hud.say("Tyres on the ground");
    dripping = true;
  } else if (what == News::hit && event.power > 1.5) {
    shake = std::max(shake, std::min(0.8, event.power / 12));
    if (event.power > 4) {
      damage.hit(vehicle, {event.normal, event.at}, event.power * 0.45);
      showDamage();
      if (loud) sound.crash(std::min(0.8, event.power / 14));
    } else if (loud)
      sound.scrape();
  }
}
// One frame on the water. Spoken orders work like on the road.
void Game::boating(double dt, double forward, double turn) {
  action = Drive::Coast;
  if (sea.film()) {
    sea.update(dt, vehicle, 0, 0, {1});
    boats.at.set(vehicle.x, sea.y, vehicle.z);
    doing = "";
    return;
  }
  if (forward || turn)
    task.reset();
  else if (task) {
    const double now = sea.speed() / 0.44704;
    const bool stopping = task->order.mode == "Stop";
    forward = stopping ? (now > 1.5 ? -1 : 0) : now < (task->order.mph == UNSET ? 400 : task->order.mph) ? 1 : 0;
    if (stopping && !forward) task.reset();
  }
  sea.clock = water.clock->value - dt;
  sea.update(dt, vehicle, forward, turn, {knots() * (marine.hull ? 1 : 0.06), model.go, std::min(1.3, model.grip)}, water.rough->value);
  steer += (turn - steer) * (1 - std::exp(-9 * dt));
  if (sea.sailing()) speed = sea.speed() * 3.6;
  doing = forward > 0 ? "Full ahead" : forward < 0 ? "Astern" : sea.speed() > 1 ? "Drifting" : "Afloat";
}
// Something against the hull: another boat, or a bullet.
void Game::bumped(double closing, const Touch& touch, bool quiet) {
  shake = std::max(shake, std::min(0.7, closing / 10));
  if (closing > 3) {
    damage.hit(vehicle, touch, closing * 0.5);
    showDamage();
  }
  if (!muted() && !quiet && closing > 1.5) sound.crash(std::min(0.6, closing / 14));
}
// The river police, and what they know about this driver.
void Game::boarded(Marine::News what, const Marine::Shove& shove) {
  using News = Marine::News;
  if (what == News::called)
    cops->cue("river", {});
  else if (what == News::chase) {
    if (!muted()) sound.airhorn(marine.boats[0].at());
    cops->cue("boats", {});
    report(Newsroom::boats);
  } else if (what == News::bump) {
    bumped(shove.closing, {shove.normal, shove.at});
    if (shove.closing > 3 && (talked -= 1) < 0) talked = 5, cops->cue("bump", {});
  } else if (what == News::fire) {
    hud.say("They are shooting · Weave or get out of range");
    cops->cue("fire", {});
    report(Newsroom::fire);
  } else if (what == News::dead)
    hud.say("Engine shot out");
  else if (what == News::lost) {
    police->cases.escapes++;
    police->cases.save();
    police->announce("The river police lost you");
    if (heist.response == INF) payoff = heist.settle();
    report(Newsroom::lost, {.sea = true});
    cops->cue("lost", {});
  } else if (what == News::bust) {
    hud.say("Busted on the water");
    report(Newsroom::arrest);
    auto story = known;
    if (story.robbed && heist.loot) story.robbed->amount = heist.loot;
    heist.settle();
    story.seconds = util::round(story.seconds + marine.seconds);
    police->seize("Criminal damage and evading police on the river", story);
  } else
    cops->cue("ashore", {});
}
// Tyres on the road again after the water.
void Game::ashore() {
  dripping = false;
  police->afloat = false;
  if (escape->stage() == WayOut::landing) {
    escape->ashore();
    waiting = P{vehicle.x + (vehicle.x < -100 ? -8 : 8), vehicle.z + 6, 0};
    hud.say("Ashore · A taxi is waiting nearby");
  }
  if (!marine.phase) return;
  auto story = known;
  story.seconds = util::round(story.seconds + marine.seconds);
  marine.stand(Marine::News::ashore);
  police->landed(body(), story);
}
// The boats come after the player, and their rifles.
void Game::riverPolice(double dt) {
  if (sea.mode) police->afloat = true;
  if (sea.film()) return;
  if (const auto shove = marine.update(dt, vehicle, sea.v, knots())) sea.v.x += shove->push.x, sea.v.z += shove->push.z;
  for (size_t i = 0; i < marine.boats.size(); i++) {
    const auto& b = marine.boats[i];
    if (!util::has(marine.shooters(vehicle, sea.v), &b)) continue;
    guns.aim(&b, {b.x - std::sin(b.yaw) * 1.2, WATER + 2, b.z - std::cos(b.yaw) * 1.2}, {vehicle.x, WATER + 1, vehicle.z, sea.v.x, sea.v.z}, RIFLE, dt);
  }
}
// They pulled the car out and left it by the river.
void Game::dryDock() {
  if (!sea.mode) return;
  vehicle = {laneSign * 6.1, util::clamp(util::round((vehicle.z - 60) / 120) * 120 + 60, -2340, 300), 0};
  sea.reset();
  police->afloat = false;
  town.quay.mend();
}
// ---- Across the open sea ---------------------------------------------------------
bool Game::seaNear() const {
  return sea.sailing() && !walker && !escape->busy() && !police->custody() && !fade && (vehicle.z < NORTH + 45 || vehicle.z > RIVER_SOUTH - 45 || vehicle.x < WEST + 30);
}
void Game::cross() {
  std::vector<Tickets::Choice> list;
  for (const World* w : escape->places())
    list.push_back({std::string(w->code) + "     " + w->city + "   ·   By sea", [this, w] {
                      if (!escape->sail(w->key)) return;
                      dim("Open sea", std::string("Crossing to ") + w->city, 2.8, [this] {
                        escape->land(true);
                        elsewhere = true;
                      });
                    }});
  tickets.show("Open sea  /  Cross the water", list, "Stay here");
}
