#pragma once
// Port of landmarks.js: stop signs, speed limits, the workshop and what stands
// over the first shopping street of each city.
#include "plot.hpp"

void signs(T::Scene& scene);
void limits(T::Scene& scene);
void garage(T::Scene& scene, const Plot& lot, const T::Mat& bulb);
// Returns what the clock of Big Ben needs: the camera, the hour and whether to
// save effort. Nothing elsewhere.
std::function<void(const T::Vector3&, double, bool)> skyline(T::Scene& scene, const Grouper& group, const T::Geometry& round, const T::Ref<double>& phase);
