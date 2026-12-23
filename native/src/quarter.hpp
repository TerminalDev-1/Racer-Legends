#pragma once
// Port of quarter.js: the docks, the scrapyard, the bus station, the police,
// the market, the funfair and the roller coaster.
#include "plot.hpp"

struct SouthQuarter {
  struct Tester {
    P at; // where the player stands
    std::function<void(double level, double hit)> set;
  } tester;
  struct Train {
    std::shared_ptr<bool> done;
    std::function<void()> board;
    std::function<void(T::Camera&)> ride;
  } train;
  std::function<void(const T::Vector3& camera, double seconds)> update;
};
SouthQuarter southQuarter(T::Scene& scene, const Grouper& group, const T::Geometry& round, const T::Ref<double>& phase, const Solid4& solid);
