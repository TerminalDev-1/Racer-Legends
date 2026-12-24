#pragma once
// Port of voyage.js: the car in and on the water. Straight through the railing,
// down, under, and up again as a boat. Nothing here is random: driving into the
// railing at about 9 mph or more always goes through.
#include "river.hpp"
#include <functional>

constexpr double DRAUGHT = -0.12, // how deep the hull sits in the water
    DEEP = WATER - 3.5,           // where the hull unfolds
    PADDLE = 14;                  // metres down a slipway where the tyres stop touching
// Open water for a boat: not the bank, nothing standing in it, and not the side
// of a slipway.
bool wet(double x, double z, double r = 1.7);
// The closest open water to a point, looking further and further out.
P openWater(double x, double z, double r = 3);

struct Craft {
  double top, go = 1, grip = 1; // the top speed in metres per second
};
struct Voyage {
  enum Mode { none, glide, fall, sink, turning, rising, boat };
  enum class News { glide, rail, splash, unfold, rise, breach, boat, afloat, land, hit };
  struct Event {
    P at, normal;
    double power = 0; // of a splash, how hard they hit something, or how fast they come ashore
  };
  struct Plan : Launch {
    P way{0, 0}, from{0, 0};
    double sense = 1, left = 0; // backwards is -1, and metres to the railing
  };
  explicit Voyage(std::function<void(News, const Event&)> emit = [](auto, auto&) {}) : emit(std::move(emit)) {}
  Mode mode = none;
  double t = 0, k = 0, y = 0, pitch = 0, roll = 0, lift = 0, spin = 0, clock = 0; // `k`: how far the hull is unfolded
  P v{0, 0};                                                                      // metres per second
  Plan plan;
  void reset();
  bool film() const { return mode && mode != boat; } // in the cutscene, where nobody steers
  bool sailing() const { return mode == boat; }
  double speed() const { return std::hypot(v.x, v.z); }
  // Whether a car going this way goes through a railing.
  bool dive(const P& vehicle, double pace, bool reverse = false);
  // Down a slipway, the tyres let go and the hull comes out without a fuss.
  void launchHere(const P& vehicle, double pace);
  // Straight to the boat, for whoever has seen it before.
  void skip(P& vehicle);
  void settle();
  void update(double dt, P& vehicle, double move, double turn, const Craft& craft, double rough = 0);

private:
  std::function<void(News, const Event&)> emit;
  P home{0, 0};
  struct {
    double x, z, y, pitch, roll;
  } start{};
  void next(Mode m) { mode = m, t = 0; }
  void ashore(double dt, const P& vehicle);
  void sail(double dt, P& vehicle, double move, double turn, const Craft& craft, double rough);
  void bounce(P& vehicle, const P& to);
};
