#pragma once
// Port of detour.js: a way on foot around parked cars. People keep `room`
// metres off the bodywork and cut corners as tightly as that allows.
#include "collisions.hpp"
#include <functional>

using Ground = std::function<bool(double x, double z)>;
// Metres between a point and the car's side. Negative inside.
double gap(const Body& car, P p);
std::vector<P> detour(P from, P to, const std::vector<const Body*>& cars, const Ground& walkable, double room = 0.24);
