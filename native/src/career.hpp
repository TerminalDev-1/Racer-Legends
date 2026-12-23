#pragma once
// Port of career.js and chains.js: every shop and what it sells, who has a
// building to themselves, and the player's money.
#include "plot.hpp"

struct Business {
  std::string name, role;
  double pay, till, color;
  std::vector<std::string> items;
  std::string ink, font, sign, band;
  std::vector<std::string> shelves;
  std::string islands, also; // how people say the name out loud
};
extern std::vector<Business> businesses;
constexpr int JEWELER = 8, HOME = 100, DEALER = 101, COURT = 102, NEWS = 103, APPLE = 104, MICROSOFT = 105, FLATS = 110, HIDEOUT = 111, HANGAR = 112;
extern int BAR;
inline bool isChain(int style) { return style > JEWELER && style < HOME; }
extern std::string flats, homeName;
struct Venue {
  int style;
  std::string name;
  double x, z, side;
  std::string also;
};
extern std::vector<Venue> venues;
const Venue* venueAt(double x, double z);
std::string venueName(int style);
int shopStyle(double avenue, double z, double side);
const Door* nearestShop(const std::vector<Door>& shops, P pos, int style = -1);
void startCareer();
