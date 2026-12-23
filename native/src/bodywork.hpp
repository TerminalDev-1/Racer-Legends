#pragma once
// Port of bodywork.js: car bodies made from a list of cross-sections, smooth
// enough to carry a clear coat.
#include "../engine/graphics.hpp"

struct CarSpec {
  double floor = 0, hub = 0, radius = 0;
  std::vector<double> arches;                // where the wheels are, along z
  std::vector<std::vector<double>> rows;     // z, half width, shoulder, centre height
  std::vector<std::vector<double>> cabin;    // z, sill, roof, half width at the sill, at the roof
  std::vector<double> roof;                  // from, to
  std::vector<std::vector<double>> pillars;  // from, to
  double w = 0, front = 0, back = 0, nose = 0, tail = 0, mirror = 0; // of the traffic
};
// A curve through the points of one column that never overshoots.
struct Curve {
  std::vector<double> x, y, d, m;
  Curve(const std::vector<std::vector<double>>& rows, size_t column);
  double operator()(double v) const;
};
T::Geometry lower(const CarSpec& spec, int detail = 1);
// How high the bonnet or boot lid is at that spot.
double deckAt(const CarSpec& spec, double x, double z);
struct Greenhouse {
  T::Geometry glass, panels;
};
Greenhouse greenhouse(const CarSpec& spec, int detail = 1);
T::Geometry boxAt(double w, double h, double d, double x, double y, double z, double rx = 0, double rz = 0);
T::Geometry tube(double r, double length, double x, double y, double z, int segments = 20, char axis = 'x', double r2 = 0);
T::Geometry merge(const std::vector<T::Geometry>& list);
std::vector<T::Geometry> liners(const CarSpec& spec, double inner);
struct Wheel {
  T::Geometry tire, rim, disc;
};
Wheel wheel(double r, double width, int spokes = 10);
