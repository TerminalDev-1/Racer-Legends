#pragma once
// Port of houses.js: the houses on Kingston's east side. Who owns them is kept
// with the rest of the player's life.
#include "career.hpp"

struct House {
  std::string id, hood, address, street;
  bool big = false, forSale = false, starter = false;
  double price = 0;
  int bedrooms = 0;
  double x = 0, z = 0, v = 0, side = 0;
  Door door;
  int colour = 0;
};
extern std::vector<House> houses;
extern std::string STARTER;
const House* houseById(const std::string& id);
// The front door of where the player lives, seen from `from`.
const Door* homeDoor(const std::vector<Door>& doors, P from, const std::string& home);
std::vector<const House*> housesForSale();
void startHouses();
std::vector<Door> buildHouses(T::Scene& scene, double x, double z, const Plot& plot, const T::Mat& stone, const T::Geometry& roof, const T::Mat& bulb, const T::Geometry& round,
                              const Solid4& solid);
