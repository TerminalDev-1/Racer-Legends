#pragma once
// Port of intent.js, copilot.js and speech.js: requests that are common enough
// to answer without thinking, and what Ara says on a trip.
#include "career.hpp"
#include "commands.hpp"
#include "navigation.hpp"
#include <memory>

// Predictable requests, turned into the name of something the phone can do.
std::string shortcut(const std::string& text);
// "I wish it was raining", "make it look like a storm", "let it be night".
std::string skyWish(const std::string& text);
// One weather and one time of day at most, from the same sentence.
std::vector<std::string> wishes(const std::string& text);
// Two wishes in one sentence, such as weather plus a place, need the model.
bool compound(const std::string& text);

std::string meters(double distance);
std::string duration(double seconds);
// Where somebody wants to go: a place on the map, or a door by its name.
struct Wanted {
  std::optional<Order> order;
  std::string tool;
};
std::optional<Wanted> routeRequest(const std::string& text);

// What was said without the small words around it, and as an order.
std::string normalizedSpeech(const std::string& raw);
std::optional<Order> speechOrder(const std::string& raw);

using Trip = std::shared_ptr<Route>;
// Ara rides along on every trip, however it was started. Updates read the live
// route, so a trip that was cancelled cannot leave a stale message behind.
struct TripReporter {
  struct State {
    Trip trip;
    bool walking = false, paused = false, indoors = false, police = false;
  };
  std::function<void(const std::string&)> report;
  std::function<void(const Route&)> scout; // for work near the destination
  void tick(const State& now, double dt);

private:
  Trip trip;
  double half = 0, time = 0;
  bool door = false, stopped = false, scouted = false, near = false, halfway = false;
};
