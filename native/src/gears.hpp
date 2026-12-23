#pragma once
// Port of gears.js. One pedal for braking and reversing, as in most driving
// games: hold S to stop, keep holding (or press again) to back up.
enum class Drive { none, Drive, Brake, Reverse, Coast, Boost };
struct Gears {
  bool reverse = false, fresh = true;
  double held = 0;
  void clear() { *this = Gears(); }
  // `wary` is set while the police want the car to stand still. Holding the
  // brake then only stops the car, and backing up takes a new press.
  Drive step(bool forward, bool back, bool stopped, bool wary, double dt) {
    if (stopped) {
      if (!back) {
        reverse = false;
        fresh = true;
        held = 0;
      } else {
        held += dt;
        if (fresh || (!wary && held > 0.35)) reverse = true;
      }
      if (forward) reverse = false;
    } else if (!reverse) {
      fresh = false;
      held = 0;
    }
    if (reverse) return forward ? Drive::Brake : back ? Drive::Reverse : Drive::Coast;
    return back ? Drive::Brake : forward ? Drive::Drive : Drive::none;
  }
};
