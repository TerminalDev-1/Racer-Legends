#pragma once
// Port of asphalt.js: three tiles that give a road its relief, each repeating
// without a seam.
#include "../engine/graphics.hpp"

namespace TILE {
constexpr double stones = 2.4, wear = 24, swell = 46;
}
T::Tex stones(int size = 1024, int cells = 250);
T::Tex wear(int size = 1024);
T::Tex swell(int size = 256);
