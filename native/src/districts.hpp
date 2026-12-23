#pragma once
// Port of districts.js: the South Quarter, six rows of blocks below the old edge
// of town, in every country, with a race circuit in the fields beyond it. This
// knows where everything stands; quarter and speedway draw it.
#include "../engine/util.hpp"
#include <optional>
#include <unordered_map>

extern double EDGE,  // where the city used to end
    SOUTH;
struct LocalNames {
  const char *docks, *market, *bus, *hospital, *police, *scrap, *fair, *coaster, *fire, *stadium, *lake, *speedway, *ship;
};
extern const LocalNames* names;
std::string streetName(bool vertical, double i, double z);

struct Quarter {
  std::string kind;
  double x, z;
  bool stops;
  P stop;
  std::string name;
};
extern std::vector<Quarter> quarter;
const Quarter& blockOf(const std::string& kind);
// The kind of block with its middle there, or nothing.
std::string quarterAt(double x, double z);
extern std::vector<P> lakes;
struct Door {
  double avenue = 0, x = 0, z = 0, side = 0;
  int style = 0;
  std::string house = "";
};
struct Place {
  std::string name;
  P at;
};
extern std::vector<Place> newPlaces;

// Blocks you can drive into. `gates` open onto the streets around the block,
// `solid` is whatever stands in the way, in metres from the middle, and `h`
// counts how many containers are piled up. The meshes come from the same lists.
constexpr double HALF = 46;
struct Gate {
  char side;
  double at;
};
struct Solid {
  double u, v, w, l, h = 0;
};
struct Yard {
  std::string kind;
  std::vector<Gate> gates;
  std::vector<Solid> solid;
  double x = 0, z = 0;
};
extern std::vector<Yard> yards;
const Yard* yardAt(double x, double z, double r = 0.9);

constexpr double TRACK = 7.5, // half the tarmac
    VERGE = 12;               // how far a car can stray before the barrier
struct Circuit {
  struct Node {
    double x, z, s;
  };
  struct Near {
    double d, s, side;
  };
  std::vector<Node> nodes;
  double length = 0, step = 0;
  P at(double s) const;
  // How sharp it is there, as one over the radius. Positive to the left.
  double bend(double s) const;
  // The closest point of the centre line, within a cell or so of it.
  std::optional<Near> nearest(double x, double z) const;
  std::unordered_map<long long, std::vector<int>> cells;
};
extern Circuit circuit;
struct Area {
  double west, east, north, south;
};
extern Area paddock, estate;
bool speedway(double x, double z, double r = 0);
bool onEstate(double x, double z, double r = 0);
std::vector<P> wayOut(double x, double z);
void startDistricts();
