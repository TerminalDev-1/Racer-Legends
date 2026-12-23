#pragma once
// Port of clock-tower.js: Big Ben, with a clock that shows the time in the game.
#include "../engine/graphics.hpp"

std::function<void(const T::Vector3&, double, bool)> clockTower(T::Scene& scene, const T::Ref<double>& phase);
