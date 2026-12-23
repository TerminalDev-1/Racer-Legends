#include "world.hpp"
#include "terminal-floor.hpp"
#include "../engine/util.hpp"
#include "districts.hpp"
#include "mode.hpp"
#include "navigation.hpp"
#include "network.hpp"
#include "river.hpp"

const World worlds[4] = {
    {"uk", "Kingston upon Thames", "UK", "LHR", "M25", "River Thames", "£", "pounds", "Cloudy", 0x164b41, 0xad5d41, 0xd8fa37, 0xe5ebf0,
     {"Market Place", "Kingston Bridge", "Richmond Park", "Canbury Gardens", "High Street"}},
    {"pk", "Lahore", "Pakistan", "LHE", "M2", "River Ravi", "Rs ", "rupees", "Sunny", 0x00684c, 0xb76642, 0x3266ab, 0x415439,
     {"Liberty Market", "Ravi Bridge", "Jilani Park", "Delhi Gate", "Mall Road"}},
    {"in", "Mumbai", "India", "BOM", "Western Express", "Arabian Sea", "₹", "rupees", "Rain", 0x274d98, 0xf5dbac, 0xffb41c, 0xb89c69,
     {"Colaba", "Marine Drive", "Shivaji Park", "Fort", "Bandra"}},
    {"us", "New York", "USA", "JFK", "I-678", "Hudson River", "$", "dollars", "Evening", 0x1b4471, 0x79685b, 0x1c419a, 0x22365c,
     {"Times Square", "Battery Park", "Broadway", "SoHo", "West Street"}},
};
Region region = Region::uk;
const World* world = &worlds[0];
int laneSign = -1;

Region currentWorld() {
  // The career is saved as JSON. Only its top-level "region" matters here.
  std::string key = session.get("racer-world").value_or("");
  if (auto saved = save::get("pacific-career-v1")) {
    size_t at = saved->find("\"region\":\"");
    if (at != std::string::npos) key = saved->substr(at + 10, saved->find('"', at + 10) - at - 10);
  }
  for (int i = 0; i < 4; i++)
    if (key == worlds[i].key) return Region(i);
  return Region::uk;
}
void startWorld(Region r) {
  region = r;
  world = &worlds[int(r)];
  laneSign = r == Region::us ? 1 : -1;
  startDistricts();
  startNetwork();
  startRiver();
  startNavigation();
  startTerminal();
}
double util::random() {
  static uint64_t s = 0x9e3779b97f4a7c15ull;
  s ^= s << 13, s ^= s >> 7, s ^= s << 17;
  return double(s >> 11) / 9007199254740992.0;
}
std::string util::thousands(double n) {
  std::string s = std::to_string((long long)util::round(std::abs(n)));
  for (int i = int(s.size()) - 3; i > 0; i -= 3) s.insert(size_t(i), ",");
  return (n < 0 ? "-" : "") + s;
}
std::string money(double n) { return world->money + util::thousands(n); }
