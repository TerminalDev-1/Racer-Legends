#pragma once
// Port of eye.js: the Kingston Eye.
#include "../engine/graphics.hpp"

// Returns what turns it, given the seconds since the start.
std::function<void(double)> kingstonEye(T::Scene& scene, double x, double z, const T::Ref<double>& phase, double scale = 1, double minutes = 12, bool hall = true);
