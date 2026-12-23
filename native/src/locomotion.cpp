#include "locomotion.hpp"

// The cycles below follow the sagittal joint angles of real gait: the heel lands
// with the toes up, the knee gives a little as the weight comes on, the leg
// straightens under the body, the heel lifts and the toes push off, then the
// knee folds to carry the foot through. Runners spend part of every step in the
// air. Angles are in radians. Positive hip = thigh forward, positive knee =
// bent, foot = the angle of the sole to the ground, positive with the toes up.
// A smooth closed curve through keyframes, kept as a table so that a frame only
// costs a lookup.
namespace {
constexpr int SAMPLES = 128;
struct Loop {
  float table[SAMPLES + 1];
  Loop(std::initializer_list<std::array<double, 2>> list) {
    const auto* keys = std::data(list);
    const int n = int(list.size());
    auto at = [&](int i) -> std::array<double, 2> {
      const int k = ((i % n) + n) % n;
      return {keys[k][0] + std::floor(double(i) / n), keys[k][1]};
    };
    for (int s = 0; s <= SAMPLES; s++) {
      const double g = double(s) / SAMPLES;
      int i = n - 1;
      for (int k = 0; k < n; k++)
        if (keys[k][0] > g) {
          i = k - 1;
          break;
        }
      const auto [t0, p0] = at(i);
      const auto [t1, p1] = at(i + 1);
      const auto [tb, pb] = at(i - 1);
      const auto [ta, pa] = at(i + 2);
      // Hermite with Catmull-Rom tangents, for uneven spacing.
      const double m0 = (p1 - pb) / (t1 - tb) * (t1 - t0), m1 = (pa - p0) / (ta - t0) * (t1 - t0), u = (g - t0 + (i < 0 ? 1 : 0)) / (t1 - t0), u2 = u * u, u3 = u2 * u;
      table[s] = float((2 * u3 - 3 * u2 + 1) * p0 + (u3 - 2 * u2 + u) * m0 + (-2 * u3 + 3 * u2) * p1 + (u3 - u2) * m1);
    }
  }
  double operator()(double g) const {
    const double x = (g - std::floor(g)) * SAMPLES;
    const int i = std::min(SAMPLES - 1, int(x));
    return table[i] + (table[i + 1] - table[i]) * (x - i);
  }
};
struct Gait {
  double stance;
  Loop hip, knee, foot;
};
const Gait gaits[3] = {
    // walk, run, sprint
    {0.62,
     {{0, 0.42}, {0.1, 0.38}, {0.3, 0.12}, {0.5, -0.22}, {0.6, -0.3}, {0.68, -0.18}, {0.8, 0.2}, {0.9, 0.44}},
     {{0, 0.06}, {0.12, 0.3}, {0.25, 0.16}, {0.4, 0.08}, {0.55, 0.45}, {0.63, 0.75}, {0.72, 1.05}, {0.82, 0.72}, {0.92, 0.16}},
     {{0, 0.28}, {0.07, 0.05}, {0.12, 0}, {0.45, 0}, {0.53, -0.2}, {0.62, -0.62}, {0.7, -0.45}, {0.8, -0.1}, {0.9, 0.16}}},
    {0.36,
     {{0, 0.5}, {0.1, 0.3}, {0.25, -0.05}, {0.36, -0.32}, {0.45, -0.3}, {0.58, 0.05}, {0.75, 0.7}, {0.86, 0.72}, {0.95, 0.58}},
     {{0, 0.4}, {0.1, 0.72}, {0.22, 0.5}, {0.36, 0.32}, {0.48, 1.25}, {0.6, 1.85}, {0.72, 1.5}, {0.84, 0.85}, {0.94, 0.45}},
     {{0, 0.06}, {0.08, 0}, {0.22, -0.05}, {0.32, -0.45}, {0.4, -0.75}, {0.55, -0.55}, {0.75, -0.05}, {0.9, 0.1}}},
    {0.33,
     {{0, 0.6}, {0.1, 0.32}, {0.25, -0.12}, {0.34, -0.42}, {0.44, -0.38}, {0.58, 0.15}, {0.74, 0.95}, {0.85, 0.95}, {0.95, 0.72}},
     {{0, 0.45}, {0.1, 0.7}, {0.22, 0.45}, {0.34, 0.3}, {0.46, 1.5}, {0.58, 2.15}, {0.7, 1.8}, {0.82, 1.0}, {0.93, 0.5}},
     {{0, 0}, {0.08, -0.02}, {0.2, -0.1}, {0.32, -0.55}, {0.4, -0.85}, {0.55, -0.6}, {0.75, -0.1}, {0.9, 0.05}}}};
constexpr double TOE = 0.15, HEEL = 0.05; // from the ankle to the ball of the foot, and back

struct Leg {
  double g = 0, hip = 0, knee = 0, foot = 0, ankle = 0, height = 0;
};
// The ankle turns the sole to `foot` as far as it can. Then how high the hip is
// over the ground with this leg on it, rolled up onto the toes or back onto the
// heel.
double ground(Leg& l, bool booted) {
  l.ankle = util::clamp(l.foot - l.hip + l.knee, booted ? -0.5 : -0.8, booted ? 0.32 : 0.48);
  const double sole = l.hip - l.knee + l.ankle;
  return l.height = THIGH * std::cos(l.hip) + SHIN * std::cos(l.hip - l.knee) + SOLE * std::cos(sole) + (sole < 0 ? TOE * std::sin(-sole) : HEEL * std::sin(sole));
}
}

double locomote(Puppet& rig, const Stride& how) {
  const auto [cycle, go, pace, size, time, seed, booted] = how;
  // How much of each gait: `pace` runs from 0 (walk) through 1 (run) to 2 (sprint).
  const double p = util::clamp(pace, 0, 2);
  const double w = p <= 1 ? 1 - p : 0, r = p <= 1 ? p : 2 - p, s = p <= 1 ? 0 : p - 1;
  const double weights[3] = {w, r, s}, stance = w * gaits[0].stance + r * gaits[1].stance + s * gaits[2].stance;
  auto sample = [&](double g) {
    Leg out;
    for (int i = 0; i < 3; i++) {
      if (weights[i] == 0) continue;
      out.hip += weights[i] * gaits[i].hip(g);
      out.knee += weights[i] * gaits[i].knee(g);
      out.foot += weights[i] * gaits[i].foot(g);
    }
    return out;
  };
  // The right foot lands at the half-way mark of the step count.
  const double gR = cycle / 2 + 0.5, reach = util::clamp(size, 0.7, 1.5);
  // Standing: the weight on one leg, breathing, never quite still.
  const double sway = std::sin(time * 0.42 + seed * 2.3), breath = std::sin(time * 1.9 + seed);
  // How much each leg is the relaxed one, without a jump from one to the other.
  auto ease = [](double x) {
    const double u = util::clamp((x - 0.15) / 0.5, 0, 1);
    return u * u * (3 - 2 * u);
  };
  const double rest = ease(sway) - ease(-sway);
  double height = 0;
  Leg legs[2];
  for (int i = 0; i < 2; i++) {
    const double side = i ? 1 : -1, g = gR + (i ? 0 : 0.5), relaxed = (1 - go) * 0.1 * ease(side * sway);
    const Leg a = sample(g);
    Leg& l = legs[i];
    l.g = g - std::floor(g);
    l.hip = 0.05 + relaxed * 0.4 + go * ((a.hip - 0.05) * reach + 0.02 * (r + s));
    l.knee = 0.095 + relaxed + go * (a.knee - 0.095);
    l.foot = go * a.foot;
    ground(l, booted);
    // A foot on the ground holds the hip up: never through the pavement.
    if (l.g < stance) height = std::max(height, l.height);
  }
  // The weight goes over from one foot to the other in the last part of every
  // step: up on an arc, for a runner through the air, and down onto the foot that
  // lands next. Never in less than a moment, so that a pace between a walk and a
  // run cannot jerk the body up.
  const double span = std::max(0.5 - stance, 0.14), from = 0.5 - span;
  for (const Leg& l : legs) {
    if (l.g < from || l.g >= 0.5) continue;
    auto at = [&](double g) {
      Leg a = sample(g);
      a.hip = 0.05 + go * ((a.hip - 0.05) * reach + 0.02 * (r + s));
      a.knee = 0.095 + go * (a.knee - 0.095);
      a.foot = go * a.foot;
      return ground(a, booted);
    };
    const double t = (l.g - from) / span, start = at(from), end = at(0);
    height = std::max(height, start + (end - start) * t + go * (0.05 * r + 0.075 * s) * std::sin(PI * t));
    break;
  }
  // Pelvis: turns with the leg that swings forward, drops on the side that is off
  // the ground, and the weight moves over the foot that is down.
  const Leg &left = legs[0], &right = legs[1];
  const double twist = go * 0.1 * (right.hip - left.hip), roll = go * (0.055 - 0.02 * (r + s)) * std::sin(2 * PI * right.g) - (1 - go) * 0.03 * rest,
               shift = go * (0.024 - 0.012 * (r + s)) * std::sin(2 * PI * right.g) - (1 - go) * 0.012 * rest;
  rig.hip->rotation.set(0, twist, roll);
  rig.hip->position.x = shift;
  for (int i = 0; i < 2; i++) {
    rig.limbs[i].thigh->rotation.set(legs[i].hip, 0, -roll - shift / (THIGH + SHIN));
    rig.limbs[i].shin->rotation.set(-legs[i].knee, 0, 0);
    rig.limbs[i].foot->rotation.set(legs[i].ankle, 0, 0);
  }
  // The chest turns against the pelvis, leans into the pace and breathes.
  const double lean = go * (-0.06 * w - 0.2 * r - 0.34 * s), bounce = go * (w * -0.018 * std::cos(4 * PI * right.g) + (r + s) * -0.03 * std::cos(4 * PI * (right.g - 0.1)));
  auto& chest = rig.body->rotation;
  chest.set(-0.016 + (1 - go) * 0.009 * breath + lean + bounce, -twist * (1.7 + 0.4 * (r + s)), -roll * 0.8);
  // The head stays level and looks where it is going.
  rig.head->rotation.set(-chest.x * 0.75 + (1 - go) * 0.02 * std::sin(time * 0.31 + seed * 5), -(twist + chest.y) * 0.9, -(chest.z + roll) * 0.9);
  // Arms swing against the legs, a beat behind them. Runners pump them bent.
  for (int i = 0; i < 2; i++) {
    const double side = i ? 1 : -1, swing = -std::cos(2 * PI * (legs[i].g - 0.98)), forward = std::max(0., swing);
    const double shoulder = w * (-0.06 + 0.34 * swing * reach) + r * (-0.25 + 0.62 * swing) + s * (-0.3 + 0.95 * swing),
                 elbow = w * (0.28 + 0.22 * forward) + r * (1.42 + 0.22 * swing) + s * (1.5 + 0.32 * swing);
    rig.limbs[i].arm->rotation.set((1 - go) * (0.02 + 0.015 * breath) + go * shoulder, go * side * (r + s) * 0.22 * forward,
                                   side * (0.095 + go * 0.05 * (r + s) + (1 - go) * 0.008 * breath));
    rig.limbs[i].forearm->rotation.set((1 - go) * (0.18 + 0.04 * side) + go * elbow, 0, 0);
  }
  return height;
}
