#pragma once
// Port of rescue.js: what happens to people after a crash. Whoever was in the
// other car gets out and deals with it in their own way, an ambulance comes, and
// its two medics treat them. Nothing is left to chance: every hard crash brings
// them.
#include "navigation.hpp"
#include "patrol.hpp"
#include "traffic.hpp"

struct Victim : Casualty {
  Car* car = nullptr;
  int id = 0;
  double t = 0, cared = 0, busy = 0, going = 0, facing = UNSET;
  int side = 0, act = 0, leg = 0;
  bool settled = false, claimed = false;
  struct Act {
    enum Kind { inspect, rant, film, phone } kind;
    P at, face;
    double time;
    std::optional<std::pair<P, P>> pace; // up and down between these two
  };
  std::optional<std::vector<Act>> acts;
  P from;
  std::optional<Way> way;
};
struct Medic : Person {
  int side = 1;
  double spent = 0, late = 0;
  std::optional<P> goal;
  std::optional<Way> way;
};
struct Ambulance : Car {
  enum Stage { coming, there, leaving, reversing } stage = coming;
  Route path;
  double goal = 0, over = 0, want = 0, t = 0, doors = 0, still = 0; // goal: metres to the crash. over: beside its line
  bool siren = true, opening = false;
};
// The way to a crash and on from there. In town it comes out of a side street
// and leaves by one, so nobody sees it appear.
std::optional<Route> approach(P at, double yaw = 0);

struct Rescue {
  struct Player {
    Body car;
    const Person* walker = nullptr;
    bool still = false;
  };
  struct Setup {
    std::function<bool(Person& who, std::optional<Way>& way, P target, double dt, double pace)> walk; // true on arrival
    std::function<std::vector<const Body*>()> cars;                                                   // everything with wheels nearby
    std::function<Player()> player;
    Ground walkable = [](double, double) { return true; };
    // door, ambulance, rant, film and examine. `power` is how hard it was.
    std::function<void(const std::string& what, P at, double power)> emit = [](auto&, P, double) {};
  };
  explicit Rescue(Setup setup) : on(std::move(setup)) {}
  std::vector<std::shared_ptr<Victim>> victims;
  std::vector<std::shared_ptr<Medic>> medics;
  std::optional<Ambulance> van;
  bool grounded = false; // no ambulance, for a test
  void reset();
  // Somebody hurt or shaken with nobody looking after them yet.
  std::vector<CasualtyRef> waiting() const;
  // Everyone on the road, for the traffic to stop for.
  std::vector<P> people() const;
  // `car` is the other car, if there was one.
  void crash(Car* car, double closing);
  Aid firstAid(const Casualty& v) const;
  void update(double dt);

private:
  struct Check { // a look at the player as well
    double closing, t = 0, late = 0;
  };
  Setup on;
  std::shared_ptr<Victim> patient;
  std::optional<Check> check;
  double called = 0;
  int ids = 0;
  void discharge(Victim& v);
  bool free(const Victim& v, P p, double room = 0.45) const;
  int side(const Victim& v) const;
  std::vector<Victim::Act> scenes(const Victim& v) const;
  void getOut(Victim& v, double dt);
  void cope(Victim& v, double dt);
  void goHome(Victim& v, double dt);
  void dispatch(P at);
  P pose(double s, double over) const;
  void put();
  double clear(double over, double far, const std::vector<Body>& blocks) const;
  void drive(double dt);
  void crew(double dt);
  void idle(Medic& m, double dt);
  static void face(Person& o, double yaw, double dt);
  bool reachPost(Medic& m, P post, double dt, double pace);
  P bedside(P at, double side) const;
  static void hands(Person& m, const Person& v, double time);
  void treat(Victim& v, Medic& a, Medic& b, double dt);
  void help(Victim& v, Medic& a, Medic& b, double dt);
  bool examine(Medic& m, double dt);
};
