#pragma once
// Port of marine.js: the river police. They come for anybody who goes through a
// railing, every time. Stopping next to them ends in an arrest, 140 metres of
// open water for five seconds ends the chase, like on the road.
#include "gunfire.hpp"
#include "voyage.hpp"

// They carry rifles, but shooting from a bouncing boat is sloppy and slow.
inline constexpr Gunfire::Gun RIFLE{46, 3, 0.4, 3.0, 0.14, Gunfire::police, 6, 50, 1.4};
struct Marine {
  enum class News { called, chase, bump, fire, dead, lost, bust, ashore };
  struct Boat {
    double x, z, yaw, speed, spin = 0, lane = 0, t = 0;
    bool active = true;
    P at() const { return {x, z, yaw}; }
  };
  // The push the player's boat gets from one against it.
  struct Shove {
    P push, normal, at;
    double closing;
  };
  explicit Marine(std::function<void(News, const Shove&)> emit = [](auto, auto&) {}) : emit(std::move(emit)) {}
  enum Phase { idle, called, chase } phase = idle;
  std::vector<Boat> boats, leaving;
  double seconds = 0, range = 0, hull = 100;
  void reset();
  std::vector<Boat> fleet() const;
  void call(double delay = 6);
  // The boats with somebody aiming at the player right now. `v` is how fast the
  // player goes, which is `me` all the same.
  std::vector<const Boat*> shooters(const P& me, const P& v) const;
  // A round through the hull. At nothing left the engine is gone, and that is
  // the end of it.
  void struck(double power);
  // The player is off the water, or under arrest.
  void stand(News reason);
  // `top` is the top speed of the player's boat.
  std::optional<Shove> update(double dt, const P& me, const P& v, double top);
  std::string instruction() const;

private:
  std::function<void(News, const Shove&)> emit;
  double t = 0, hold = 0, far = 0;
  bool warned = false;
  void spawn(const P& me);
  void steer(Boat& b, const P& goal, double want, double dt, const Boat* other);
};
