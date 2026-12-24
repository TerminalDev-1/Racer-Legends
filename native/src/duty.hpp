#pragma once
// Port of duty.js: puts a shift with the police on the screen. The people being
// chased and stopped, arrows over their cars, the dashboard map, the target card
// and what is said at the roadside. The rules are in beat.cpp.
#include "beat.hpp"
#include "dialog.hpp"
#include "minimap.hpp"
#include "pedestrian.hpp"
#include "sirens.hpp"
#include "traffic.hpp"

struct Duty {
  struct Hands {
    std::function<P()> car;
    std::function<Walker*()> walker; // the officer on foot, outdoors
    std::function<void()> board;     // back into the car
    std::function<void(const std::string&)> say;
  };
  Duty(T::Scene& scene, const City& town, Traffic& traffic, Ledger& ledger, Sirens& sound, Beat::Setup setup, Hands hands);
  Beat beat;
  Dialog panel;
  void toggle(bool on);
  void toggle() { toggle(!beat.siren); }
  void next();
  // F: whatever is closest to what an officer would do now.
  bool act();
  std::string hint() const;
  bool key(Key k);
  bool hear(const std::string& text);
  bool click(double x, double y);
  void reset();
  // `outdoors` when the street is what they see, `hidden` with the phone open.
  void update(double dt, double time, const Body& car, double mph, double day, bool outdoors, bool hidden, const T::Camera& cam);
  // `cards` are the parts of the screen that are taken. The names over the
  // suspects go under everything else.
  void tags(const T::Camera& cam, double yaw, Spotlight::Panels cards, double gap) const;
  void draw(double dt, double time, double yaw, double gap, double top);
  double wide() const { return radar.right - radar.left; } // of the map
  // The two people at the roadside, for the camera, and the way their car faces.
  std::optional<P> meeting() const;
  bool dealing() const { return panel.open; }

private:
  Hands on;
  Sirens& sound;
  mutable Spotlight marks;
  Minimap map;
  struct Arrow {
    T::Object3D pin, ghost;
  };
  std::vector<Arrow> pins;
  T::Object3D root;
  std::map<int, std::unique_ptr<Pedestrian>> people;
  SuspectRef talking;
  bool busy = false, visible = false;
  double closing = 0;
  size_t said = 0;
  std::vector<Sought> chosen;
  Piece frame{344, 268, 34}, rim{316, 247, 0}, card{330, 60}, needle{34, 34, 2}, bar{330, 6, 0}, siren{160, 42, 12}, other{160, 42, 12};
  Taken keys[2], radar;
  static int colorOf(const Suspect& c);
  void heard(const std::string& what, const SuspectRef& c);
  void speak(const std::string& text);
  void begin(const SuspectRef& c);
  void offer();
  bool choose(int i);
  void cast(double time, bool outdoors);
  std::vector<Sought> pick(P me) const;
};
