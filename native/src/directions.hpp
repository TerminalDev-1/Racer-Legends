#pragma once
// Port of directions.js and footpath.js: the next turn, stop sign or parking
// spot, ways on foot, and orders that have to wait for one another.
#include "commands.hpp"
#include "explore.hpp"
#include "navigation.hpp"
#include "plot.hpp"
#include <functional>

std::optional<Route> nearby(P car, const Order& request, const std::vector<Block4>& buildings, double speed = 0);
// Around the car, the houses and the water.
std::optional<Route> footpath(P from, const std::string& name, const std::function<bool(double, double)>& allowed, std::optional<P> goal = std::nullopt);
bool followFootpath(Walker& w, Route& nav, double dt); // true once there

std::string describe(const Order& action);
struct Conversation {
  std::vector<Order> queue;
  std::optional<Order> question; // that the game has asked
  std::string last;              // the place "there" means
  void clear();
  // Works out what an order means right now, so "there" can use a destination
  // that is still in the queue.
  Order contextual(Order action);
  std::optional<Order> next();
  std::optional<Order> resolve(Order action, bool busy);
};
