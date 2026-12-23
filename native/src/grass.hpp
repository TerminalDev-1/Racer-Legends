#pragma once
// Port of grass.js: blades of grass around the camera.
#include "plot.hpp"
#include <optional>

struct Lawn {
  double x, z, w, l, y;
  std::optional<P> pond; // the middle of the lake it surrounds
};
// Returns what moves the patch along with the camera.
std::function<void(const T::Vector3&, bool)> grass(T::Scene& scene, const std::vector<Lawn>& lawns, const T::Ref<double>& clock);
