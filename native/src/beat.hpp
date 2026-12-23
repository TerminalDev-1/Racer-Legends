#pragma once
// Port of beat.js: a shift as a police officer. There is always somebody
// speeding nearby and always somebody wanted, and everything they do follows
// from what the player does: stay close with the siren on and they stop.
//
// People are not in this version yet, so drivers stay in their cars and the
// talking happens from window to window.
#include "ledger.hpp"
#include "rules.hpp"

struct Suspect : Car {
  enum class State { cruise, flee, yield, stopped, leave } state = State::cruise;
  std::string kind, name, crime, where, excuse, hidden; // speeding, wanted or check
  int n = 0, prior = 0, over = 0, clocked = 0, zone = 0;
  bool bold = false, fled = false, done = false, uninsured = false, checked = false;
  double kmh = 0, offset = 0, lean = 0, pressure = 0, floor = 0, far = 0, pace = 0, range = 0, heard = 0, bumped = 0, jam = 0, still = 0;
  RoadRules rules;
  Route plan;
};
using SuspectRef = std::shared_ptr<Suspect>;
struct Verdict {
  bool right;
  double pay;
  std::string why;
};
struct Beat {
  Beat(Ledger& ledger, std::function<std::vector<Car*>()> traffic) : ledger(ledger), traffic(std::move(traffic)) {}
  std::vector<SuspectRef> cars; // everybody we know something about
  bool siren = false;
  void reset();
  void update(double dt, const Body& car, double mph, double time);
  SuspectRef target() const;
  void pick(const SuspectRef& c) { aim = c; }
  void next();
  // The one waiting at the kerb, once the police car stands behind.
  Suspect* talking() const;
  bool urgent() const; // whether the road belongs to the police car
  bool pursuit() const;
  std::string check(); // the licence and the record
  // ticket, court, warn or arrest
  void decide(const std::string& action);
  void rammed(Suspect& c, double closing);
  bool rammed(Car* c, double closing); // false when it is somebody else
  static std::string label(const Suspect& c);
  static Verdict judge(const Suspect& c, const std::string& action);
  std::string instruction() const;
  std::string facts; // what the computer said

private:
  Ledger& ledger;
  std::function<std::vector<Car*>()> traffic;
  std::vector<Car*> flagged; // ordinary traffic that is making way
  SuspectRef stop, aim;
  Car* held = nullptr; // the ordinary car `stop` was made from
  Body me;
  double mph = 0, wait = 0, shown = 0;
  bool settled = false;
  std::string message;
  void say(const std::string& text) { message = text, shown = 5; }
  std::vector<SuspectRef> suspects() const;
  bool spawn(const std::string& kind);
  void drive(const SuspectRef& c, double dt, double time);
  void bolt(const SuspectRef& c);
  void yield(const SuspectRef& c, bool beaten = false);
  void halted(const SuspectRef& c);
  void flag(double dt);
  void release();
};
