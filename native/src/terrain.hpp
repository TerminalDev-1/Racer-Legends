#pragma once
// Port of terrain.js: rolling land around the roads, as one real surface. Its
// height is a function of where you are, and it is exactly flat anywhere near a
// road or a town, so no hill can ever end up across the tarmac.
#include "../engine/graphics.hpp"

namespace land {
constexpr double CLEAR = 34, // metres beside a road that stay flat
    RISE = 190;              // how much further out the land takes to reach full height
// Metres from a point to the nearest road, pavement or building plot.
double clearance(double x, double z);
double height(double x, double z);
void terrain(T::Scene& scene);
}
