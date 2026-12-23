#pragma once
// Port of speedway.js: the race circuit in the fields south of town.
#include "plot.hpp"

struct SpeedwayScene {
  static constexpr double GO = 99;
  std::function<void(double)> lights; // how many are red, or GO
};
constexpr double GO = SpeedwayScene::GO;
SpeedwayScene speedwayScene(T::Scene& scene, const Grouper& group, const T::Geometry& round, const T::Ref<double>& clock, const T::Ref<double>& phase, const Solid4& solid);
