#pragma once
// Port of greenery.js: trees and palms, and the wind in them.
#include "../engine/graphics.hpp"
#include "plot.hpp"

// How hard a storm is shaking the trees, from 0 to 1.
extern const T::Ref<double> gale;
struct Plant {
  T::Geometry trunk, geometry;
  T::Mat material;
};

Plant crown(const Random& random, const T::Ref<double>& clock, const T::Ref<double>& phase);
Plant palm(const Random& random, const T::Ref<double>& clock);
