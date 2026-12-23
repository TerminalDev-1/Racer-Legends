#pragma once
// Port of patrol.js: how the police stop, chase, trick and catch a driver.
// Nothing here is random. Every fine, stop, tactic and pursuit is certain once
// its condition is met, and nobody under the limit gets stopped.
//
// People are not in this version yet, so officers stay in their cars: they talk
// from the window, and an arrest happens behind a black screen.
#include "casebook.hpp"
#include "rules.hpp"
#include <deque>

struct Unit : Car {
  double along = 0, offset = 0, v = UNSET; // along the player's path, beside it, and its real speed
  double hold = UNSET, want = UNSET;       // where a tactic wants it
  double drift = 0, loose = 0, stun = 0, blocked = 0, detour = 0, dodge = 0, swap = 0, health = 1, t = 0;
  bool free = false, driven = false, wrecked = false;
  std::optional<P> turn; // parked across the road here
};
using UnitRef = std::shared_ptr<Unit>;

struct Patrol {
  struct Setup {
    bool speedChecks = false, wanted = false, arcade = false, court = false;
    double crashDelay = 0;
    std::function<std::vector<Car*>()> traffic;        // whoever is close
    std::function<bool(P)> nearby;                     // is there a patrol car near this place
    std::function<std::optional<Unit>(P)> sighted;     // the police car that sees the player
    std::function<void(const std::string& what)> emit; // chase, bust, lost, wrecked, ...
  };
  Patrol(Ledger& ledger, Setup setup);
  Casebook cases;
  enum class Phase { clear, stop, chase } phase = Phase::clear;
  enum class Stage { none, out, talk, ride, free } stage = Stage::none;
  // While `lenient` they have other things to do than look for speeders, and
  // while `truce` nothing starts a chase: City Chase's head start.
  bool lenient = false, truce = false, flat = false;
  double top = 62, catchUp = 0, limit = 0, cooldown = 0;
  int calls = 0, range = 0;
  std::vector<UnitRef> units, props, wrecks;
  struct Strip {
    P at;
    double half;
  };
  std::optional<Strip> strip; // spikes across a lane

  void reset();
  // What just happened, or nothing.
  std::string update(double dt, const Body& car, double mph);
  void start(const std::string& reason, const std::string& detail, double gap = 34, UnitRef parked = nullptr);
  void pursue();
  void finish();
  void call(int count, double delay);
  std::string violation(const Offence& o);
  std::string collision(const Car* other, double mph, double closing, P at);
  // True when that was the end of the car.
  bool rammed(Car* c, double closing);
  bool custody() const { return stage == Stage::ride || stage == Stage::free; }
  bool known() const { return cases.known(ledger.tickets); }
  double lead() const { return on.wanted ? 230 : 170; } // metres that shake them off
  double speeding() const { return overTotal; }         // seconds over the limit so far
  bool chasing() const { return phase == Phase::chase && !units.empty(); }
  // Where cars hit each other, while anybody still cares.
  std::optional<P> crashSite() const { return wreck ? std::optional(wreck->at) : std::nullopt; }
  std::vector<Car*> streetCars() const;
  std::string instruction() const;
  // The first parked radar car that sees the player leaves its post.
  std::optional<Unit> leavePost(const std::function<bool(P)>& sees);
  void announce(const std::string& text);
  int nights = 0; // of the last sentence

private:
  struct Point {
    double x, z, yaw, s;
    operator P() const { return {x, z, yaw}; }
  };
  struct Post {
    UnitRef unit;
    P home;
    bool away = false;
  };
  struct Leaving {
    UnitRef unit;
    double t;
  };
  struct Plan {
    std::string name;
    double t = 0;
    int stage = 0;
    P at;
  };
  struct Wreck {
    P at;
    bool police, car;
    int impact;
  };
  struct Pending {
    double t;
    std::string name, detail;
  };
  struct Boarding {
    size_t post;
    int reading;
    double limit, at, t;
    bool repeat;
  };
  struct Episode {
    bool repeat, responded, fined;
  };
  Ledger& ledger;
  Setup on;
  Body car;
  std::vector<Post> posts;
  std::deque<Point> trail;
  double travel = 0, mph = 0, over = 0, overTotal = 0, slow = 0, far = 0, elapsed = 0, chased = 0, former = 0, easing = 0, next = 0, backup = 0, messageTime = 0, sceneTime = 0;
  int ids = 0;
  std::string reason, detail, message;
  std::vector<Leaving> leaving;
  std::optional<Plan> plan;
  std::optional<Wreck> wreck;
  std::optional<Pending> pending;
  std::optional<Boarding> boarding;
  std::optional<Episode> episode;
  P scene;
  bool sceneChased = false;

  UnitRef cruiser(P at);
  void record();
  void add(double gap, double lane);
  P spot(double s, double lane) const;
  void place(Unit& u, double dt = 0);
  void motor(Unit& u, P goal, double dt);
  const Point* rejoin(const Unit& u) const;
  void follow(double dt);
  void disable(const UnitRef& u);
  void reinforce(double dt);
  void tidy();
  void depart(double dt);
  void release(double delay);
  std::string advance(double dt);
  std::string checkSpeed(double dt, double allowed);
  std::string waive();
  std::string recognise(Unit seen);
  std::string enforce(double dt);
  std::string talk(double dt);
  std::string detain(double dt);
  std::string escape();
  std::string bust();
  std::string charge(double amount, const std::string& title);
  struct Ahead {
    P at;
    double center;
  };
  std::optional<Ahead> ahead(double from, double to) const;
  double reach() const { return std::max(95., mph * 0.44704 * 4); }
  std::vector<std::string> options() const;
  void tactics(double dt);
  void launch(const std::string& name);
  void settle(bool worked, bool cancelled = false);
};
