#pragma once
// Port of cabin.js: the view from the driver's seat.
#include "../engine/canvas.hpp"
#include "../engine/graphics.hpp"

struct Cabin {
  explicit Cabin(const T::Object3D& scene);
  T::Object3D root;
  // The car's own bonnet, in its place in front of the driver. `eye` is how high
  // the driver sits.
  void fit(const T::Object3D& bonnet, double eye);
  void update(int speed, double bend);

private:
  T::Object3D bonnet, wheel;
  Canvas panel{768, 256};
  T::Tex dial;
  int last = -1;
};
