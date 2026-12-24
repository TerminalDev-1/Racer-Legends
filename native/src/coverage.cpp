// Port of the parts of life.js that keep the newsroom going: what becomes a
// story, the photo that goes with it and who is watching.
#include "game.hpp"
#include "career.hpp"
#include "microphone.hpp"
#include "voices.hpp"
#include "world.hpp"
#include <utility>

std::string Game::hourNow() const { return sky.climate.label.substr(0, sky.climate.label.find(' ')); }
std::string Game::skyNow() const { return sky.climate.label.substr(sky.climate.label.rfind(' ') + 1); }
void Game::startNews() {
  Broadcast::Info info;
  info.clock = [this] { return hourNow(); };
  info.weather = [this] { return skyNow(); };
  info.forecast = [this] { return std::string(climates[size_t(sky.climate.index + 1) % std::size(climates)]); };
  info.reveal = [this](const T::Vector3& at) { town.update(at, sky.climate.seconds, false, sky.climate.hour); };
  tv = std::make_unique<Broadcast>(news, scene, town.shops, std::move(info));
  town.screen->map = tv->air();
  television = T::MeshBasicMaterial({.map = tv->air()});
  news.emit = [this](Newsroom::News what) {
    if (what == Newsroom::News::story) {
      // A story from the courts is illustrated from the air.
      const Report& s = news.stories[0];
      if (s.kind != "trial" && !s.at) unfiled = {s, s.kind == "dive" ? 0.55 : 0.2};
      phone->headline = true;
    } else if (what == Newsroom::News::over)
      voices.quiet("anchor");
    if (what != Newsroom::News::over && tuned) read();
  };
}
void Game::report(Newsroom::Kind kind, const Newsroom::Facts& facts) { news.report(kind, facts, hourNow()); }
// The line that is on air, out loud, for whoever is listening.
void Game::read() {
  const auto& p = news.program();
  if (!p.says.empty() && !police->scene && !microphone.on()) voices.speak(p.says, "anchor" + std::to_string(p.who));
}
// Where the helicopter looks, and what it sees.
void Game::chased() {
  const std::string car = std::string("Police chase through ") + world->city;
  if (duty && duty->beat.pursuit(200)) return news.follow(car, "car");
  if (shop || police->custody() || shown()) return news.follow("");
  if (marine.phase == Marine::chase) return news.follow(std::string("Car boat flees police on the ") + world->river, "boat");
  if (police->units.empty() || police->phase != Patrol::Phase::chase) return news.follow("");
  walker ? news.follow(std::string("Suspect on the run in ") + world->city, "foot") : news.follow(car, "car");
}
// Pictures for the papers, taken from the frame that was just drawn, and then
// whatever is on television.
void Game::film(double dt) {
  if (unfiled && (unfiled->second -= dt) < 0) {
    tv->photograph(unfiled->first, cinema.last());
    unfiled.reset();
  }
  const bool was = std::exchange(tuned, (phone->open && phone->page == "news") || (shop && (shop->style == NEWS || (shop->style == HOME && onTv))));
  if (tuned && !was)
    read();
  else if (was && !tuned)
    voices.quiet("anchor");
  double rate = tuned ? 15 : 0;
  if (!rate && !shown())
    for (auto& d : town.shops)
      if (d.style == NEWS && distance(here(), {d.x, d.z}) < 260) rate = 8;
  Broadcast::Focus focus;
  const P at = here();
  focus.at = {at.x, walker ? 0 : sea.y, at.z};
  const bool outside = ride.car->visible, inside = cabin.root->visible;
  focus.show = [this, outside, inside](bool on) {
    ride.car->visible = on || outside;
    cabin.root->visible = !on && inside;
    if (walker && !footThird && !shown()) avatar.draw(&*walker, on, sky.climate.seconds);
  };
  tv->update(dt, sky.climate.seconds, rate, focus);
}
