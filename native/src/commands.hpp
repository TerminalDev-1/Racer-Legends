#pragma once
// Port of commands.js and the phrases of explore.js: everything the game
// understands without having to think about it.
#include "../engine/util.hpp"
#include <optional>

constexpr double KM = 1.609344;
constexpr double MAX_MPH = 302, MAX_SPEED = MAX_MPH * KM;

// Something the player wants. The keyboard, the phone, a typed or spoken
// sentence and Ara all end up as one of these.
struct Order {
  std::string mode;
  std::string side, destination, travel, topic, direction;
  double mph = UNSET, delta = 0, count = 0, degrees = 0;
  bool down = false, run = false, building = false;
  std::vector<Order> actions; // of a Sequence, or the one inside Then and Replace
  Order() = default;
  Order(const char* mode) : mode(mode) {}
  Order(std::string mode) : mode(std::move(mode)) {}
};
std::optional<Order> command(const std::string& spoken);

// The car at a spoken speed. Plain "drive" follows `limit`, the sign on the
// road the car is on. Speeds are in km/h.
struct Paced {
  double speed;
  const char* action;
};
Paced stepVoice(double speed, const Order& order, double elapsed, double dt, double limit = 55);
