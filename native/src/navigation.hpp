#pragma once
// Port of navigation.js: the street grids, every place with a name, the speed
// limits, and finding the way.
#include "districts.hpp"
#include "network.hpp"
#include "river.hpp"
#include <map>

constexpr double block = 120, north = -2400;
extern double east, south;
// 0 is the city. Kingston adds its outer district, Hounslow and Hampton Wick.
extern std::vector<Grid> grids;
const Grid* district(double x, double z, double r = 0);
bool parkAt(double x, double z);
extern std::vector<Place> places;
const P* placeOf(const std::string& name);
inline double snap(double n) { return util::round(n / block) * block; }
// The neighbourhoods on Kingston's east side, where houses are for sale.
struct Hood {
  const char* name;
  double west, east, north, south;
  bool big;
};
extern std::vector<Hood> hoods;
const Hood* neighbourhood(double x, double z);
const Hood* hoodBlock(double x, double z);
// Two out of three junctions have traffic lights. The others have stop signs,
// for everybody.
bool stopSigned(double x, double z);
bool inside(double x, double z, double r = 0);
bool road(double x, double z);
// The speed limit where a car is, and what people call that road.
Zone zone(P at);
inline double limitAt(P car) { return zone(car).limit; }
inline double distance(P a, P b) { return std::hypot(b.x - a.x, b.z - a.z); }
inline double bearing(P a, P b) { return std::atan2(a.x - b.x, a.z - b.z); }
inline double angle(double a) { return util::wrap(a); }

struct Route {
  struct Point {
    double x, z, s;
    operator P() const { return {x, z}; }
  };
  std::string name;
  P goal;
  std::vector<P> nodes;
  std::vector<Point> path, bends;
  double length = 0, s = 0, limit = UNSET;
  bool through = false;             // a turn: drive on at the end of it
  bool foot = false, board = false; // for somebody walking, and back to their car
  std::optional<Door> door, shop;   // to go in through, or to park near
  bool turning = false;             // it starts the other way
  double facing = UNSET;            // which way the car stood before that
  size_t index = 1;                 // of the point that comes next, on foot
  P at(double s) const;
};
std::vector<P> streetNodes(P start, P goal);
Route followRoad(const std::string& name, const std::vector<P>& waypoints);
// Join the nearest street, then round the corners of the two-axis route.
Route route(P start, const std::string& name);
// Steers the car along the route. Speeds are in km/h, like everywhere else.
double autopilot(P& car, Route& nav, double speed, double dt);
void startNavigation();
