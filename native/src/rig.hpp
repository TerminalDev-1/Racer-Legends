#pragma once
// Port of rig.js: everything on a car body that is not the body itself.
#include "gears.hpp"
#include "models.hpp"
#include "wreck.hpp"

struct Rig {
  T::Object3D root;
  T::Mat paint, light;
  std::vector<T::Mat> beams;
  std::vector<T::Object3D> wheels;
  double radius = 0.35, top = 0;
  T::Vector3 tail;
  std::vector<T::Vector3> jets, signals;
  // Filled in when somebody drives it.
  std::function<void(Drive)> shine;
  std::function<void(bool on, double time)> beacons; // of the police car
  T::Object3D hazards, bonnet;
  std::function<void(const std::vector<Dent>&)> bend;
  T::Color glow;
};
Rig body(const Model& model);
T::Object3D shade(double w = 3.7, double l = 6);
