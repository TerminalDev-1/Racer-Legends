#pragma once
// Port of events.js: things to do at the places on the map. Races, time trials,
// taxi fares, deliveries, stolen-to-order cars, night cargo and blue-light runs.
// Every life gets its own list at every place. This is only the rules;
// activities draws it and the game drives the car.
//
// Nothing here is left to chance. The same start always gives the same rivals,
// the same passengers and the same targets, and every target is worked out from
// the road and from the car you turn up in, so a slow car is never hopeless.
#include "collisions.hpp"
#include "ledger.hpp"
#include "navigation.hpp"
#include <memory>

inline constexpr const char* MEDALS[] = {"gold", "silver", "bronze"};

// ---- Roads to race on --------------------------------------------------------
// Even samples along a path with how sharply it bends at each of them.
struct Survey {
  struct Spot {
    double x, z, s, k = 0, yaw = 0;
    operator P() const { return {x, z, yaw}; }
  };
  std::vector<Spot> spots;
  double step = 0, length = 0;
  bool loop = false;
  const Spot& pick(double i) const;
};
Survey survey(const std::function<P(double)>& at, double length, bool loop = false);
// How fast a car can be at every sample: as quick as the bend allows, and slow
// enough to make the next one. Metres and seconds throughout.
struct Perf {
  double top = 60, grip = 15, go = 7.5, stop = 9;
};
struct Pacing {
  std::vector<double> v;
  double time = 0;
};
Pacing pace(const Survey& road, const Perf& car);
// One road through a list of junctions, the way the satnav would drive it.
Route through(P start, const std::vector<P>& stops, const std::string& name = "Course");

// ---- What there is to do -----------------------------------------------------
struct Checkpoint {
  double x = 0, z = 0, yaw = UNSET, r = 9;
  bool stop = false, line = false; // to stand still at, or the finish
  std::string label, say;
  operator P() const { return {x, z, yaw}; }
};
struct Stop {
  double x = 0, z = 0;
  std::string name;
  operator P() const { return {x, z}; }
};
struct Fare {
  Stop from, to;
  std::string who;
};
struct Event {
  // Two of them are for when you are on foot: strike and ride.
  enum Kind { race, trial, fare, drops, order, cargo, blue, smash, slalom, strike, ride } kind = race;
  std::string where, id, title, line;
  std::array<int, 3> pay{140, 100, 70};
  std::vector<Stop> stops;
  std::vector<Fare> fares;
  std::vector<P> street;
  int laps = 1, rivals = 0, price = 0;
};
struct Prop { // a crate or a cone
  double x, z;
  int i;
  bool down = false;
  double vx = 0, vz = 0;
};
struct Rival : Body {
  int index = 0;
  std::string name, ride;
  int tint = 0;
  double skill = 1, s = 0, lane = 0, want = 0, done = 0, stun = 0, was = UNSET;
  int finish = 0;
  std::vector<double> plan;
};
struct Run {
  enum Stage { going, count, find, strike, ride, over } stage = going;
  const Event* event = nullptr;
  Perf perf;
  double time = 0, t = 0, dt = 0, left = UNSET, total = 0, origin = 0, s = 0, lane = UNSET, v = 0, off = 0, room = 5;
  int gate = 0, hits = 0, bumps = 0, place = 0, lap = 1, laps = 1, crossed = 0, score = 0;
  std::vector<Checkpoint> gates;
  std::vector<Prop> props;
  std::vector<Rival> rivals;
  std::vector<double> targets, plan, swings;
  std::optional<P> grid; // where the car waits for the start
  std::shared_ptr<const Survey> road;
  std::string wants, word, note;
  struct Result {
    int medal = 3; // 3 for none
    int pay = 0;
    bool improved = false, record = false, won = false;
    double time = 0;
    int place = 0;
    std::string reason;
  } result;
  const Checkpoint* next(int more = 0) const { return size_t(gate + more) < gates.size() ? &gates[size_t(gate + more)] : nullptr; }
};
struct Events {
  enum class News { begin, count, go, prop, found, tipoff, gate, finish, clear };
  struct Record {
    int runs = 0, medal = 3, place = 0, score = 0;
    double time = 0;
  };
  // The ring on the ground at a place, with everything on offer there.
  struct Node {
    std::string name;
    double x, z;
    std::vector<const Event*> list;
    operator P() const { return {x, z}; }
  };
  // Whoever takes part. `stolen` is the kind of car that they have taken.
  struct Player {
    double x = 0, z = 0, yaw = 0, v = 0; // metres per second
    bool driving = true;
    std::string stolen;
    bool chased = false, busted = false;
    operator P() const { return {x, z, yaw}; }
  };
  // `number` is the count, the prop or the gate that this is about.
  using Emit = std::function<void(News what, int number)>;
  Events(Mode mode, std::function<Perf()> car, Emit emit);
  std::vector<Event> list;
  std::vector<Node> nodes;
  std::map<std::string, Record> best;
  std::unique_ptr<Run> run;

  void save() const;
  struct Medals {
    int won[3] = {}, of = 0;
  };
  Medals medals() const;
  const Node* near(P p, double r) const;
  // The streets are cleared for these, and nobody minds the speed.
  bool closed() const { return run && run->event->kind <= Event::trial && run->stage != Run::over; }
  bool active() const { return run && run->stage != Run::over; }
  void begin(const Event& event, P me);
  void update(double dt, const Player& me);
  // The player's lane and speed, so that rivals see them coming.
  void sense(const Player& me);
  // Another car was hit, or a wall: racers shrug, passengers do not.
  void bump(Rival* rival, double closing);
  // One swing of the hammer, or -1. The light runs up and down once every 1.1 s.
  double swing();
  double light() const;
  void finish(int forced = -1);
  void fail(const std::string& reason);
  void quit();

private:
  std::function<Perf()> car;
  Emit emit;
  void course(const Event& event);
  void seat(Rival& r) const;
  void follow(const Player& me);
  void drive(Rival& r, double dt);
};
// ---- What the screen says ------------------------------------------------------
std::string stopwatch(double t); // 1:02.3
std::string ordinal(int n);
std::string headline(const Run& run);
std::string reward(const Event& event);
std::string goalOf(const Event& event);

// ---- City Chase: help on the way ------------------------------------------------
// Five places that do you one favour each and then need a while to get ready.
struct Supplies {
  enum Effect { repair, stun, heat, boost, lose };
  struct Supply {
    std::string name;
    Effect effect;
    std::string title;
    int colour;
    double x = 0, z = 0, wait = 0;
  };
  static constexpr double REST = 90;
  std::vector<Supply> list;
  Supplies();
  void restart();
  // The one that has just been picked up.
  const Supply* update(double dt, P me, bool open);
};
