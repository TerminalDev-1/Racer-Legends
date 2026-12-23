// The floor plan in travel.js.
#include "terminal-floor.hpp"
#include "network.hpp"
#include "world.hpp"

double entrance = 0, aisle = 0, desk = 0, gateAt = 0;
void startTerminal() {
  entrance = airport.x + 8;
  aisle = region == Region::uk ? airport.z : laneSign * 4.4;
  desk = entrance + 12;
  gateAt = entrance + 28;
}
bool terminalFloor(double x, double z) {
  const double side = z - aisle, depth = x - entrance;
  if (depth < 0) return std::abs(z - (region == Region::uk ? aisle : 0)) < 12;
  if (depth > 31 || std::abs(side) > 10) return false;
  if (depth < 1 && std::abs(side) > 3) return false;
  if (std::abs(x - desk) < 2.4 && side < -1.4 && side > -4.7) return false;
  return !(depth > 17 && depth < 26 && std::abs(side) > 5);
}
