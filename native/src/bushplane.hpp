#pragma once
// Port of bushplane.js: a smuggler's plane with one big engine, a high wing on
// struts, fat tyres and no markings anywhere. Nose towards -z, the wheels stand
// on y = 0.
#include "../engine/graphics.hpp"

struct Bushplane {
  T::Object3D root = T::Group();
  Bushplane();
  // `rate` is 0 standing still, 1 flat out.
  void spin(double dt, double rate);

private:
  T::Object3D prop = T::Group();
  std::vector<T::Object3D> blades;
  T::Ref<double> haze = T::ref(0.0);
};
