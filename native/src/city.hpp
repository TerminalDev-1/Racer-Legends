#pragma once
// Port of city.js: the town, block by block.
#include "career.hpp"
#include "grass.hpp"
#include "houses.hpp"
#include "quarter.hpp"
#include "speedway.hpp"
#include "venues.hpp"
#include "waterfront.hpp"

struct City {
  T::Object3D street;
  std::vector<Door> shops;
  Quay quay;
  T::Mat screen;
  SouthQuarter quarter;
  SpeedwayScene track;
  std::vector<Block4> buildings;
  std::function<bool(double x, double z)> walkable;
  std::function<void(const T::Vector3& camera, double seconds, bool economy, double hour)> update;
};
City city(T::Scene& scene, const T::Mat& pavement, const T::Ref<double>& phase, const T::Ref<T::Vector3>& sunDir, const T::Ref<double>& clock);
