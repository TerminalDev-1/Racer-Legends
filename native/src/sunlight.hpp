#pragma once
// Port of sunlight.js. Shadows from the sun in three layers: a very sharp one
// for faces, hands and wheels right around the player, one for the street and a
// wide one for the rest of the city. The shaders fade from one into the next.
#include "../engine/graphics.hpp"

struct Sunlight {
  explicit Sunlight(T::Scene& scene);
  void wake(); // after another scene has used the shadows
  // `dir` points at the sun, or at the moon once it has set. `view` is where
  // the camera looks, because the sharpest layer is small.
  void follow(T::Scene& scene, const T::Vector3& camera, const T::Vector3& dir, const T::Vector3& view);

private:
  int turn = 0;
};
