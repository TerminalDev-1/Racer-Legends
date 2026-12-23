#pragma once
// Port of explore.js: somebody on foot, and everything a body can be told to do.
#include "../engine/graphics.hpp"
#include <functional>
#include <memory>
#include <optional>

constexpr double STEP = 0.74;
// A standing jump clears about 55 cm and lasts about 0.6 s.
constexpr double JUMP = 3.8, GRAVITY = 13;

enum class Pose {
  none,
  table,
  seated,
  ride,
  surrender,
  shut,
  cuffed,
  cuffing,
  escort,
  guide,
  radar,
  bagging,
  smash,
  rant,
  film,
  phone,
  waiting,
  lift,
  push,
  punch,
  asleep,
  down,
  propped,
  dizzy,
  limp,
  inspect,
  still,
  kneel,
  hurt
};
// Where somebody else can take hold of them.
struct Grips {
  T::Vector3 wrists[2], elbow, head;
};
// Where a person is and what they are doing, for whoever draws them.
struct Person {
  double x = 0, z = 0, yaw = 0, offset = 0;
  double steps = 0, progress = 0, remaining = 0;
  bool run = false, sprint = false, dash = false;
  double stride = UNSET;
  Pose pose = Pose::none;
  bool talking = false, arrested = false, armed = false, collapsed = false, bandage = false, umbrella = false, hidden = false;
  double fall = 1, rise = 0; // over backwards, and up again
  double swing = 0, lean = 0, point = 0, look = 0, lift = 0, duck = 0;
  double air = 0, vy = 0, airTime = 0, land = 0; // off the ground, and what is left of the landing in the knees
  T::Vector3 bed;                                // where the asleep lie
  double bedYaw = 0;
  std::optional<P> aim;
  std::optional<T::Vector3> reach[2]; // spots the hands have to be at
  const Person* hold = nullptr;       // whoever they have in their hands
  std::shared_ptr<Grips> marks;
  P at() const { return {x, z, yaw}; }
};
// Keep spoken step counts in the same units regardless of the pace.
struct Pace {
  double rate, stride;
};
Pace gait(const Person& w);

struct Walker : Person {
  double startSteps = 0, bob = 0, held = 0; // seconds since they set off
  bool manual = false, jog = false;
  Walker() = default;
  Walker(double x, double z, double angle);
  // Off both feet. A sprinter goes a little higher.
  bool jump(double power = 1);
  // Gravity, every frame. True on the frame the feet touch down.
  bool fallen(double dt);
  void stop();
  struct Start {
    double count = INF;
    double offset = 0; // PI is backwards, PI / 2 to the left
    bool run = false, sprint = false, manual = false;
  };
  void start(const Start& how);
  // Reversing or switching between W and Up preserves the current stride.
  void steer(double move);
  enum class Event { none, blocked, standing };
  Event update(double dt, const std::function<bool(double, double)>& allowed);
};
