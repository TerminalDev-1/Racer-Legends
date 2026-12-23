#pragma once
// Port of interceptor.js: the police estate, for the player and the traffic.
#include "bodywork.hpp"

extern const CarSpec& interceptor;
T::Mat policePaint(const T::Mat& paint);
struct Fittings {
  std::vector<T::Geometry> dark;
  T::Geometry chrome, rim;
};
Fittings fittings();
// Trims every triangle to a door's outline, so the edges come out straight.
T::Geometry cutDoor(const T::Geometry& geometry, double side, double low, double from, double to);
