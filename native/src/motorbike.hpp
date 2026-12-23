#pragma once
// Port of motorbike.js: police motorcycles, a big touring bike in the force's
// livery with its rider. Patrol decides where a bike goes, and this draws it.
#include "patrol.hpp"
#include "pedestrian.hpp"

struct Motorbikes {
  explicit Motorbikes(T::Scene& scene, int count = 6);
  // `rider` is the officer of that bike when they are off it on foot.
  void draw(const std::vector<UnitRef>& units, double time, bool show, double dt, const std::function<Officer*(const UnitRef&)>& rider);

private:
  struct Bike {
    T::Object3D root;
    std::vector<T::Object3D> wheels;
    T::Mat blue[2];
    std::unique_ptr<Pedestrian> rider;
    Person sitting;
    double roll = 0, spin = 0, last = UNSET;
  };
  std::vector<Bike> pool;
};
