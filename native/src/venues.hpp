#pragma once
// Port of venues.js: the dealership, the court, the news station and the two
// big stores.
#include "career.hpp"

struct Civic {
  std::vector<Door> doors;
  std::vector<Block4> solid;
  T::Mat screen; // the live picture on the news station
  std::function<void(const T::Vector3& camera)> update;
};
Civic civic(T::Scene& scene, const Grouper& group, const T::Geometry& round);
