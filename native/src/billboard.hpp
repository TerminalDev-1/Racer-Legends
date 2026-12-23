#pragma once
// Port of billboard.js.
#include "../engine/graphics.hpp"

int roastExtra(double x, double z);
// `x`, `z` is the middle of the roof edge it stands on and `y` the roof, in the
// space of `parent`: the city block it belongs to, so it hides when that does.
T::Object3D roastBoard(const T::Object3D& parent, double x, double y, double z, int which = 0, double yaw = -0.38);
