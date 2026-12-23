#pragma once
// Port of locomotion.js: how people walk, run and sprint.
#include "../engine/graphics.hpp"

constexpr double THIGH = 0.43, SHIN = 0.417, SOLE = 0.099; // from the ankle down to the ground
struct Limb {
  double s = 1; // -1 left, 1 right
  T::Object3D thigh, shin, foot, arm, forearm, hand, cuff;
};
// The joints of one body.
struct Puppet {
  T::Object3D root, hip, body, head;
  Limb limbs[2];
};
struct Stride {
  double cycle = 0, go = 1, pace = 0, size = 1, time = 0, seed = 0;
  bool booted = false;
};
// Pose the joints for one moment of walking or running, blended with standing
// still by `go` (0 standing, 1 on the move). `cycle` counts steps, two to a full
// cycle. `size` scales the stride to the distance covered per step. Returns the
// height of the hip above the ground.
double locomote(Puppet& rig, const Stride& how);
