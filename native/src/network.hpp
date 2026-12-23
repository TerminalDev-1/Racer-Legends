#pragma once
// Port of network.js: the motorway, its slip roads and Kingston's two bypasses.
#include "../engine/util.hpp"

// Kingston's street grid is wider than the other cities', so everything east of
// it starts SHIFT metres further out.
extern double cityEast, SHIFT;
extern P junction, motorwayEnd, airport;
struct Link {
  double start = 0, end = 0;
  int dir = 0;
  double width = 0;
  std::vector<double> lanes;
  std::vector<P> nodes;
  std::string name; // only the bypasses have one
  P west, east;
  double at(double x) const;
};
// The motorway comes first, then the two slip roads, then any bypasses.
extern std::vector<Link> links;
inline const Link& motorway() { return links[0]; }
inline const Link* bypassesBegin() { return links.data() + 3; }
inline const Link* bypassesEnd() { return links.data() + links.size(); }
bool divided(double x, const Link& edge = motorway());
const Link* segment(double x, double z, double margin = 0);
struct Zone {
  std::string name;
  double limit = 0;
};
Zone roadInfo(double x, double z);
std::vector<P> expressNodes(P start, P goal, const Link& trunk = motorway());
void startNetwork();
