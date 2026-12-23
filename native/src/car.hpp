#pragma once
// Port of car.js.
#include "rig.hpp"
#include <map>

Rig forge(const std::string& id);
// The player's car. `car` stays the same object whichever model is inside it,
// so nothing else has to know when it changes.
struct PlayerCar {
  T::Object3D car = T::Group();
  Rig* rig = nullptr;
  int paint = 0;
  explicit PlayerCar(T::Scene& scene);
  Rig& set(const std::string& id, int color);
  void roll(double distance, double steering);

private:
  std::map<std::string, Rig> built;
};
