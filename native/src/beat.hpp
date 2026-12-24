#pragma once
// Port of beat.js: a shift as a police officer. There is always somebody
// speeding nearby and always somebody wanted, and everything they do follows
// from what the player does: stay close with the siren on and they stop.
#include "ledger.hpp"
#include "patrol.hpp"
#include "rules.hpp"

struct Suspect : Car {
  enum class State { cruise, flee, yield, stopped, leave } state = State::cruise;
  std::string kind, name, crime, where, excuse, hidden; // speeding, wanted or check
  int n = 0, prior = 0, over = 0, clocked = 0, zone = 0;
  int look = 0; // which of the six passengers in the wardrobe they are
  bool woman = false, bold = false, fled = false, done = false, uninsured = false, checked = false;
  double kmh = 0, offset = 0, lean = 0, pressure = 0, floor = 0, far = 0, pace = 0, range = 0, heard = 0, bumped = 0, jam = 0, still = 0;
  RoadRules rules;
  Route plan;
  std::optional<Person> driver; // once they have got out
};
using SuspectRef = std::shared_ptr<Suspect>;
struct Verdict {
  bool right;
  double pay;
  std::string why;
};
// Somebody on foot, or in handcuffs.
struct Runaway : Person {
  SuspectRef car;
  double t = 0, turn = 0, lost = 0, line = UNSET;
  std::optional<P> goal;
  std::optional<Way> way;
  bool cuffed = false;
};
struct Beat {
  struct Setup {
    // Moves somebody around obstacles, and says where people can stand.
    std::function<bool(Person&, std::optional<Way>&, P, double dt, double pace)> walk;
    std::function<bool(double x, double z)> walkable = [](double, double) { return true; };
    std::function<std::vector<Car*>()> traffic = [] { return std::vector<Car*>(); };
    // call, target, flee, yield, stopped, door, check, decided, bail, cuffed,
    // arrested, escaped or release
    std::function<void(const std::string&, const SuspectRef&)> emit = [](auto&, auto&) {};
  };
  Beat(Ledger& ledger, Setup setup) : ledger(ledger), on(std::move(setup)) {}
  std::vector<SuspectRef> cars; // everybody we know something about
  SuspectRef stop;              // the one being dealt with at the kerb
  std::optional<Runaway> runner;
  bool siren = false;
  void reset();
  // `walker` is the officer on foot.
  void update(double dt, const Body& car, double mph, double time, const Person* walker = nullptr);
  std::vector<SuspectRef> suspects() const;
  SuspectRef target() const;
  void pick(const SuspectRef& c) { aim = c; }
  SuspectRef next();
  bool urgent() const;                                      // whether the road belongs to the police car
  bool pursuit(double within = 220) const;                  // somebody runs from it
  bool onFoot() const { return runner && !runner->cuffed; } // somebody to run after
  SuspectRef spawn(const std::string& kind, P me);
  void bolt(const SuspectRef& c);
  void rammed(const SuspectRef& c, double closing);
  bool rammed(Car* c, double closing); // false when it is somebody else

  // At the window.
  static P spot(const Suspect& c), window(const Suspect& c);
  bool canTalk(const Person* walker) const;
  std::string check(); // the licence and the record
  // ticket, court, warn or arrest
  std::optional<Verdict> decide(const std::string& action);
  static std::string label(const Suspect& c);
  static Verdict judge(const Suspect& c, const std::string& action);

  // On foot.
  bool canCuff(const Person* walker) const;
  bool cuff(const Person* walker);
  bool canLoad(const Person* walker) const;
  bool load();
  std::string instruction(const Person* walker) const;
  bool settled = false;

private:
  Ledger& ledger;
  Setup on;
  SuspectRef aim;
  std::vector<Car*> flagged; // ordinary traffic that is making way
  Car* held = nullptr;       // the one of them that was stopped; `stop` is what is known about it
  Body car;
  P me;
  double mph = 0, wait = 0, shown = 0;
  std::string message;
  void say(const std::string& text) { message = text, shown = 5; }
  void drive(const SuspectRef& c, double dt, double time, const Person* walker);
  void yield(const SuspectRef& c, bool beaten = false);
  void halted(const SuspectRef& c);
  void flag(double dt, const Person* walker);
  void door(double dt, const Person* walker);
  void foot(double dt, const Person* walker);
  void release(const SuspectRef& c);
  void bail(const SuspectRef& c);
  void cuffAtCar(const SuspectRef& c);
  void finish(const SuspectRef& c);
};
// A drive through town that never leaves it: `n` decides where it turns.
Route wander(P from, int n = 0, int legs = 9);
