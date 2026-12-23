#pragma once
// Port of rules.js: red lights, stop signs and which side to drive on.
// Everything here is measured, and the same thing always has the same result.
#include "traffic.hpp"

// The junction in front of a car on a street in town.
struct Junction {
  double x, z;
  bool vertical;
  int dir;
  double until; // metres to its middle
  bool stop;
  double right; // of the middle of the road, seen from the driver's seat
  bool same(const Junction& o) const { return x == o.x && z == o.z && vertical == o.vertical && dir == o.dir; }
};
std::optional<Junction> ahead(P car);
struct Offence {
  std::string title, detail;
  double fine;
};
struct RoadRules {
  enum class Sign { none, stop, green, amber, red } sign = Sign::none; // what is coming up, for the dashboard
  void reset() { *this = RoadRules(); }
  // Every offence that was completed in this frame.
  std::vector<Offence> update(double dt, P car, double mph, double time);
  // How many metres a careful driver still has before waiting at a line, or
  // INF when the way is free.
  double room(P car, double mph, double time);
  double foresee(P car, double mph, double time); // and for a careful driver

private:
  enum Kind { sign_, light, wrong };
  struct Entered {
    Kind kind;
    P car;
    Junction at;
    bool stopped;
  };
  std::optional<Junction> junction, cleared; // the approach being watched
  double slowest = INF, astray = 0;
  std::optional<Entered> entered; // past the line, and what was wrong with that
  static Offence offence(Kind kind, P at);
};
