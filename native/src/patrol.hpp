#pragma once
// Port of patrol.js: how the police stop, chase, trick and catch somebody, in a
// car and on foot, and what happens to them after that. Nothing here is random.
// Every fine, stop, tactic and pursuit is certain once its condition is met, and
// nobody under the limit gets stopped.
#include "casebook.hpp"
#include "detour.hpp"
#include "explore.hpp"
#include "facts.hpp"
#include "rules.hpp"
#include <deque>

struct Officer;
using OfficerRef = std::shared_ptr<Officer>;
struct Unit : Car {
  double along = 0, offset = 0, v = UNSET; // along the player's path, beside it, and its real speed
  double hold = UNSET, want = UNSET;       // where a tactic wants it
  double drift = 0, loose = 0, stun = 0, blocked = 0, detour = 0, backing = 0, dodge = 0, swap = 0, health = 1, out = 0;
  bool free = false, driven = false, wrecked = false, left = false; // left: nobody is in it any more
  std::optional<P> turn;                                            // parked across the road here
  // Stopped to give the officers of a wrecked car a lift.
  struct Lift {
    std::vector<OfficerRef> crew;
    double t = 0;
  };
  std::optional<Lift> lift;
  bool lifted = false;
};
using UnitRef = std::shared_ptr<Unit>;
// Somebody's way around parked cars.
struct Way {
  P to;
  double age = 0;
  std::vector<P> points;
};
struct Officer : Person {
  UnitRef unit;
  int side = 1; // -1 on the left of their car
  // After a wreck: running at the player, on the radio, waiting for a lift.
  enum class Stranded { run, radio, wait } stage = Stranded::run;
  double t = 0, hp = 100, late = 0;
  bool down = false;
  std::optional<Way> way;
};
// What comes with an event of the police.
struct News {
  std::optional<P> at;
  std::string text;
  double value = 0;
  bool special = false;
};

// Somebody who was in a crash, see rescue.hpp.
struct Casualty : Person {
  // inside: still in the car. out: next to the door. shaken: until somebody looks
  // after them. care: with a medic. walk, climb and aboard: into the ambulance.
  // up and home: back into their own car.
  enum Stage { inside, out, shaken, care, walk, climb, aboard, up, home, gone } stage = inside;
  bool hurt = false, medicNear = false, helped = false;
};
using CasualtyRef = std::shared_ptr<Casualty>;
// For the police officer who gets to them first.
struct Aid {
  P post, watch;
  std::function<void(Person&, double time)> hands;
};

struct Patrol {
  struct Chase { // for whoever picks the next trick
    int mph, range;
    std::vector<std::string> available;
    std::string results;
  };
  struct Setup {
    bool speedChecks = false, wanted = false, court = false;
    bool arcade = false; // City Chase: being caught ends the run, without cuffs, cell, fines or court
    bool bikes = false;
    double crashDelay = 0;
    std::function<std::vector<Car*>()> traffic = [] { return std::vector<Car*>(); }; // whoever is close
    std::function<bool(P)> nearby = [](P) { return false; };                         // is there a patrol car near this place
    std::function<std::optional<Unit>(P, bool foot)> sighted = [](P, bool) { return std::nullopt; };
    std::function<void(const std::string& what, const News& news)> emit = [](auto&, auto&) {};
    Ground walkable = [](double, double) { return true; };
    std::function<bool()> armed = [] { return false; };
    std::function<std::vector<CasualtyRef>()> victims = [] { return std::vector<CasualtyRef>(); };
    std::function<Aid(const Casualty&)> aid;
    std::function<void(const Chase&, std::function<void(const std::string&)>)> choose; // which trick to try
  };
  Patrol(Ledger& ledger, Setup setup);
  Casebook cases;
  enum class Phase { clear, stop, chase } phase = Phase::clear;
  // From `cuff` on they are under arrest. cuff: hands behind the back. escort:
  // the walk to the cruiser. ride: the screen goes dark. cell: questioning, until
  // discharge() is called. summons and court: only where a judge decides. booked:
  // dark again. jail: the sentence. free: back to the street.
  enum class Stage { none, out, talk, cuff, escort, ride, cell, summons, court, booked, jail, free };
  struct Scene {
    int id = 0; // which one, for whoever is talking
    Stage stage = Stage::out;
    double t = 0, hold = 0, load = 0;
    std::string reason, how;
    bool chased = false, water = false, called = false; // called: they came to the court by themselves
    P at;
    double facing = 0;
    UnitRef car;
    P off;
    std::optional<Way> way;
    double amount = 0;
    int nights = 1;
    std::optional<double> hours; // since eight in the evening, in jail
  };
  std::optional<Scene> scene;
  Stage stage() const { return scene ? scene->stage : Stage::none; }
  bool custody() const { return stage() >= Stage::cuff; }
  // While `lenient` they have other things to do than look for speeders, and
  // while `truce` nothing starts a chase: City Chase's head start. `afloat`: the
  // player is on the river, where there are no speed limits and no cruisers.
  bool lenient = false, truce = false, flat = false, afloat = false;
  double top = 62, catchUp = 0, limit = 0, cooldown = 0;
  int calls = 0, range = 0;
  std::vector<UnitRef> units, props, wrecks;
  std::vector<OfficerRef> officers;
  struct Strip {
    P at;
    double half;
  };
  std::optional<Strip> strip; // spikes across a lane
  struct Plan {
    std::string name;
    double t = 0;
    int stage = 0;
    P at;
  };
  std::optional<Plan> plan;
  std::optional<Crime> robbed;
  double fighting = 0;      // seconds of shooting
  bool ambushed = false;    // they waited for the player at home
  Walker* walker = nullptr; // the player, when on foot

  void reset();
  // What just happened, or nothing. Somebody indoors is `outside` as far as the
  // street is concerned; `robbing` is hiding in the very shop they robbed.
  enum class Indoors { no, yes, robbing };
  std::string update(double dt, const Body& car, double mph, Walker* walker = nullptr, Indoors indoors = Indoors::no);
  void start(const std::string& reason, const std::string& detail, double gap = 34, UnitRef parked = nullptr, int prior = -1);
  void pursue(bool recognised = false);
  void finish();
  void call(int count, double delay);
  std::string violation(const Offence& o);
  std::string collision(const Car* other, double mph, double closing, P at);
  // True when that was the end of the car.
  bool rammed(Car* c, double closing);
  bool known() const { return cases.known(ledger.tickets); }
  bool warrant() const { return cases.warrant; }
  bool court() const { return on.court; }
  double lead() const { return on.wanted ? 230 : 170; } // metres that shake them off
  double speeding() const { return overTotal; }         // seconds over the limit so far
  bool chasing() const { return phase == Phase::chase && !units.empty(); }
  // Where cars hit each other, while anybody still cares.
  std::optional<P> crashSite() const { return wreck ? std::optional(wreck->at) : std::nullopt; }
  std::vector<Car*> streetCars() const;
  std::vector<const Body*> blockers() const; // to walk around
  P post(const Officer& o) const;            // where they stand to talk
  std::vector<UnitRef> cruisers() const;     // without the ones on radar duty
  std::vector<Officer*> agents() const;      // everybody on foot
  std::vector<Officer*> sentries() const;    // next to their radar cars
  std::string instruction() const;
  // The first parked radar car that sees the player leaves its post.
  std::optional<Unit> leavePost(const std::function<bool(P)>& sees);
  void announce(const std::string& text);
  // Walks somebody there, around cars and along walls. True once they are there.
  bool walk(Person& o, std::optional<Way>& way, P target, double dt, double pace);
  bool walk(Officer& o, P target, double dt, double pace) { return walk(o, o.way, target, dt, pace); }
  std::string charge(double amount, const std::string& title, const std::string& detail = "");

  // ---- Heists, the river and guns
  bool alarm(); // true when they know this one already
  void raid(const Crime& crime, bool foot = false, bool recognised = false);
  void ambush(Walker& w, const Door& door);
  struct Story {
    std::optional<Crime> robbed;
    double seconds = 0;
    std::string detail;
  };
  Story overboard();
  void landed(const Body& car, const Story& story);
  void seize(const std::string& detail, const Story& story);
  void provoke() { provoked |= !units.empty(); } // somebody fired at them
  void wound(Officer& o, double power);
  std::vector<Officer*> shooters() const;
  std::string bust();

  // ---- Under arrest
  Facts facts() const;
  // The officer's decision: write_ticket, give_warning or let_go. `forgive` takes
  // the speeding fine back as well.
  std::string decide(const std::string& action, const std::string& reason = "Extra ticket", bool forgive = false);
  void arrest(const std::string& reason);
  void discharge(double amount, int nights = 1); // the interrogation is over
  bool surrender(const std::string& reason, double hour);
  struct Sentence {
    int nights = 0;
    double amount = 0, refund = 0;
    bool free = false;
  };
  void sentenced(const Sentence& s);
  double term() const; // hours from booking until the morning of release
  double jailHour() const;
  int served() const; // mornings seen so far
  double bail() const;
  void sleepIn(); // skips to the next morning
  bool postBail();

private:
  struct Point {
    double x, z, yaw, s;
    operator P() const { return {x, z, yaw}; }
  };
  struct Post {
    UnitRef unit;
    OfficerRef officer;
    P home, stand;
    bool away = false;
  };
  struct Leaving {
    UnitRef unit;
    OfficerRef officer;
    double t;
  };
  struct Pending {
    double t;
    std::string name, detail;
    int prior;
  };
  struct Boarding {
    size_t post;
    int reading;
    double limit, at;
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
  double travel = 0, mph = 0, over = 0, overTotal = 0, slow = 0, far = 0, elapsed = 0, chased = 0, former = 0, easing = 0, next = 0, backup = 0, messageTime = 0, siege = 0,
         slowFoot = 0;
  int ids = 0, scenes = 0, prior = 0, waves = 0, asked = 0;
  bool site = false;     // cruisers follow the street to a shop, not the car
  bool ran = false;      // on foot, at some point
  bool provoked = false; // before that nobody shoots
  bool deciding = false; // on the next trick
  std::string reason, detail, message;
  std::vector<std::string> dodged;
  std::vector<Leaving> leaving;
  std::vector<OfficerRef> stranded, fallen;
  struct Helper { // the second officer, with somebody who got hurt
    OfficerRef officer;
    CasualtyRef victim;
    std::optional<Aid> care;
    double t = 0;
    bool relieved = false;
  };
  std::optional<Helper> helper;
  std::optional<CrashFacts> wreck;
  std::optional<Pending> pending;
  std::optional<Boarding> boarding;
  std::optional<Episode> episode;

  P me() const { return {car.x, car.z, car.yaw}; }
  void tell(const std::string& what, const News& news = {}) { on.emit(what, news); }
  UnitRef cruiser(P at);
  void record();
  void extend(double by);
  void add(double gap, double lane);
  P spot(double s, double lane) const;
  void place(Unit& u, double dt = 0);
  void motor(Unit& u, P goal, double dt);
  const Point* rejoin(P at) const;
  void follow(double dt, double mph);
  void disable(const UnitRef& u);
  void reinforce(double dt);
  void tidy(P player);
  void depart(double dt, P player);
  void release(double delay);
  std::string advance(double dt, Indoors indoors);
  std::string checkSpeed(double dt, double allowed);
  std::string waive(double dt);
  std::string recognise(const Unit& seen);
  std::string enforce(double dt, Indoors indoors);
  std::string escape();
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
  double closest(P p) const;

  // ---- In officers.cpp
  OfficerRef recruit(const UnitRef& u, int side, P at);
  void deploy(const UnitRef& u, int side);
  void spotCrew(Unit& u);
  void board(Unit& u, double dt);
  std::string strand(double dt);
  void approach(const std::string& reason);
  static void face(Person& o, double yaw, double dt);
  void talk(double dt);
  std::string detain(double dt);
  void steer(Officer& o, double dt);
  void drive(Officer* lead);
  void unlock(const std::string& how);
  void onFoot(double dt, Indoors indoors, std::string& event);
  void firefight(double dt, std::string& event);
  bool sees(P a, P b) const;
  void assist(double dt);
  void collect();
  std::string routed();
  void approachShop(const Door& door);
  void regroup();
};
