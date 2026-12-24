#pragma once
// Port of traffic.js and clearway.js: everybody else on the road, the traffic
// lights, and how they make way for the police.
#include "bodywork.hpp"
#include "damage.hpp"
#include "navigation.hpp"
#include <memory>
#include <optional>

struct Car : Body {
  int id = -1;
  bool vertical = true, active = false; // lights flashing
  int dir = 1;
  double lane = 0, s = 0, lo = 0, hi = 0;
  const Link* edge = nullptr; // a road that is not part of the grid
  // After a crash: sliding, standing still with the hazards on, and steering
  // back into the lane.
  std::optional<Motion> motion;
  double stalled = 0, lawful = UNSET;
  struct Stray {
    double left, x, z, yaw;
  };
  std::optional<Stray> stray;
  std::optional<Dent> dent;
  std::optional<P> previous, shy;
  bool waved = false, halt = false, away = false, empty = false, suspect = false;
  double pull = 0, pitch = 0, before = UNSET, spin = 0, tilt = 0, side = 0;
  bool bike = false;     // drawn by motorbike.cpp
  bool medical = false;  // and by ambulance.cpp
  double door = 0;       // how far the rear door on the pavement side is open
  double ajar = 0;       // and the driver's
  bool passing = false;  // going around the player, who is parked in its lane
  double round = 0;      // how far over it is for that, up to 1
  double room = 0;       // and how many metres that is, towards the middle of the street
  bool cleared = false;  // off the streets for a race
  bool taken = false;    // somebody drives around in it
  double unbothered = 0; // seconds without being stopped again
  P at() const { return {x, z, yaw}; }
  void move(P p) {
    x = p.x, z = p.z;
    if (!std::isnan(p.yaw)) yaw = p.yaw;
  }
};
// A point given in a car's own frame: metres to its right and behind it.
P beside(P car, double right, double back);
// The reverse: how far right of and ahead of a car a point lies.
struct Seen {
  double right, ahead;
};
Seen relative(P car, P p);

enum class Light { green, amber, red };
Light signal(double time, bool vertical);
std::vector<Car> fleet();
// Knocks a car out of its lane.
void knock(Car& c, const Motion& motion, const Dent& dent);
// `lead` is a police car on its way somewhere, with its steering in radians per
// metre as `curve`.
struct Lead {
  P at;
  double speed, curve;
};
// `urgent` are those who come through with a siren on, and `people` are in the
// road, the player on foot among them.
void advanceTraffic(std::vector<Car>& cars, double dt, double time, const Body& player, const std::vector<P>& urgent, const std::vector<P>& people = {}, bool parked = true,
                    const std::optional<P>& kerb = {}, bool turning = false);
void settle(std::vector<Car>& cars);
void clearway(std::vector<Car>& cars, const Lead* lead, double dt);
// The co-driver with a hand on the wheel: the same steering if the road is
// clear, a little more or less if it is not, and a lower speed if there is no
// way around.
struct Hand {
  double steer, kmh;
};
Hand guard(P car, double kmh, double steer, const std::vector<const Body*>& solid, const std::vector<const Body*>& soft, double grip);

struct Traffic {
  explicit Traffic(T::Scene& scene);
  std::vector<Car> cars;
  std::vector<Car*> visible;
  bool parked = true;    // whether the player lets them drive around
  bool closed = false;   // the streets, for a race
  bool turning = false;  // or wants them to wait, to turn round
  std::optional<P> kerb; // where the player is about to pull in
  // `units` are the police and whoever else is not part of the traffic.
  // `hit` is called for somebody who drives into the player. The first of the
  // `people` is the player when they are on foot, and the streets fill up around
  // them. `rushing` is an ambulance with its siren on.
  void update(double dt, double time, const Body& player, double day, const std::vector<Car*>& units, const Lead* lead, const std::function<void(Car&)>& hit,
              const std::vector<P>& people = {}, bool onFoot = false, const std::optional<P>& rushing = {});
  std::vector<Car*> nearby() const;
  std::optional<Sweep> contact(P from, P to, bool lead = false) const;
  static int paintOf(const Car& c);
  static std::string kindOf(const Car& c);
  // The bodywork of such a car, to draw something around it.
  T::Geometry shellOf(const Car& c) const { return looks.at(kindOf(c)).shell; }
  std::vector<const Body*> solid() const, soft() const;
  void hide(); // behind the menu
  // Everybody that `contact` can find is a car.
  static Car* carOf(const Body* b) { return static_cast<Car*>(const_cast<Body*>(b)); }
  void recover(); // everybody back to normal, for a restart

private:
  struct Look {
    const CarSpec* spec;
    T::Geometry shell;
    T::Object3D body, glass, dark;
    // One door, cut out of the very bodywork it hangs on: what is left of the
    // car behind it, and its outside, inside and window.
    T::Object3D hole, leaf, lining, pane;
  };
  std::map<std::string, Look> looks;
  T::Object3D metal, policeHubs, shadow, tires, hubs, bulbs, poles, lenses;
  std::vector<T::Object3D> meshes;
  T::Object3D copies(T::Scene& scene, const T::Geometry& g, const T::Mat& m, int capacity, bool dents, bool casts);
  void lights(P pos, double time);
};
