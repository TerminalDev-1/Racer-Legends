#pragma once
// Port of collisions.js. All dimensions are half extents in metres, including
// the bumpers.
#include "../engine/util.hpp"
#include <optional>

struct Body {
  double x = 0, z = 0, yaw = 0, halfWidth = 1.1, halfLength = 2.43, speed = 0;
  bool police = false;
};
// Positive values are separation on at least one of the four vehicle axes.
double clearance(const Body& a, const Body& b);
P between(P a, P b, double t);
struct Sweep {
  const Body* other;
  double fraction;
  P at;
};
// Even a fast pass between frames, or a rotating rear corner, cannot skip a
// blocker.
std::optional<Sweep> sweep(P from, P to, const std::vector<const Body*>& others, const Body* ignore = nullptr);
struct Touch {
  P normal, at;
};
// Where two cars touch, and the direction that pushes `a` away from `b`.
Touch contact(const Body& a, const Body& b);
struct Motion {
  double vx = 0, vz = 0, spin = 0;
  bool still = false;
};
struct Rebound {
  double closing;
  Motion a, b;
};
// Velocities after a hit, in metres per second. `share` is the part of the
// impulse `a` takes: half against another car, all of it against a kerb.
Rebound rebound(P a, const P* b, P va, P vb, const Touch& hit, double share = 0.5);
inline P velocity(double yaw, double metres) { return {-std::sin(yaw) * metres, -std::cos(yaw) * metres}; }
// Slide after a hit. Tyres dragged sideways take the speed out quickly.
P slide(P car, Motion& motion, double dt);
struct Accident {
  bool severe;
  double closing;
  bool reported;
  double shake, delay;
  const char* label;
};
// `normal` is where the hit came from. Without it, it counts as head-on.
std::optional<Accident> accident(double speed, P vehicle, const Body* other, bool reverse = false, const P* normal = nullptr);
