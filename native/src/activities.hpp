#pragma once
// Port of activities.js: everything you see and touch of the events: the rings
// at the places, the board to pick from, rivals, crates, cones, passengers and
// the panel with the clock. The game asks it who is in the way and whether the
// car is being held on the grid.
#include "../engine/panel.hpp"
#include "city.hpp"
#include "citychase.hpp"
#include "events.hpp"
#include "movement.hpp"
#include "patrol.hpp"
#include "pedestrian.hpp"
#include "rig.hpp"

// A ring of light on the ground with a soft curtain rising from it.
struct Beacon {
  Beacon(T::Scene& scene, int colour, double r, double high);
  // From inside, the curtain would only be a tint over everything.
  void show(double x, double z, double time, double power, const T::Vector3& eye);
  void hide() { root->visible = false; }

private:
  T::Object3D root = T::Group(), curtain;
  double r;
  T::Ref<double> time = T::ref(0.), power[2] = {T::ref(1.), T::ref(1.)};
};
// Two lit posts to drive through.
struct Gateway {
  explicit Gateway(T::Scene& scene);
  void show(const Checkpoint& gate, double half, int colour, double glow);
  void hide() { root->visible = false; }

private:
  T::Object3D root = T::Group(), posts[2];
  T::Mat lit;
};
// Things that go flying: crates full of toasters, and cones.
struct Loose {
  explicit Loose(T::Scene& scene);
  void clear() { flying.clear(); }
  void knock(const Prop& p, bool cone); // what a hit leaves behind
  void draw(double dt, const Run* run);

private:
  T::Object3D crates, planks, toasters, cones;
  struct Piece {
    T::Object3D mesh;
    double rest, down, x, y, z, vx, vy, vz, rx, ry, rz, wx, wy, wz;
  };
  std::vector<Piece> flying;
  double seed = 11;
  double next() { return (seed = std::fmod(seed * 16807, 2147483647)) / 2147483647; }
};
// The road ahead, painted on the tarmac: green to go, red to brake.
struct Arrows {
  struct Spot {
    double x, z, yaw, heat;
  };
  explicit Arrows(T::Scene& scene);
  void clear() { mesh->count = 0; }
  void draw(const std::vector<Spot>& spots);

private:
  T::Object3D mesh;
};

struct Activities {
  struct Hands {
    std::function<void(const std::string&)> say;
    std::function<void(double frequency, double length)> tone;
    std::function<void(double)> thud; // through the wheel
    std::function<void()> halt, seat, view, repair, handOver, punch;
    std::function<void(P)> place;
    std::function<void(const Walker&)> onFoot;
    std::function<void(double seconds)> boost;
    std::function<Events::Player()> me;
    std::function<const Walker*()> walker; // outdoors, or nobody
  };
  Activities(T::Scene& scene, City& town, Ledger& ledger, Patrol& police, CityChase* chase, Hands hands);
  std::unique_ptr<Supplies> supplies; // City Chase has places that help instead
  Events events;
  // The car waits on the grid, behind the board and during a cut.
  bool holding() const;
  bool riding() const { return events.active() && events.run->event->kind == Event::ride; }
  bool reading() const { return board || after; } // something in the middle of the screen
  double tall() const;                            // how much of the top the clock takes up
  std::string hint() const;
  bool use();      // what the hint says
  bool key(Key k); // true when it was for the events
  bool click(double x, double y);
  // Rivals are solid.
  std::optional<Sweep> contact(P from, P to) const;
  Rival* rivalOf(const Body* b);
  // Where the picture is taken from during the ride and the punches: the lens, or 0.
  double shot(T::Camera& cam) const;
  // `away` is somebody in a room, with nothing of this around them.
  void update(double dt, double time, const T::Vector3& eye, bool away);
  void draw(double dt, double room); // everything on the screen
  void reset();

private:
  friend struct Passenger; // who tests it
  T::Scene& scene;
  City& town;
  Ledger& ledger;
  Patrol& police;
  CityChase* chase;
  Hands hands;
  std::vector<std::unique_ptr<Beacon>> rings, aid;
  std::unique_ptr<Beacon> stopAt;
  std::unique_ptr<Gateway> gates[2];
  Loose props;
  Arrows arrows;
  const Events::Node* board = nullptr; // the place whose list is open
  int pick = 0;
  struct Cut { // to black and back
    double t = 0;
    std::function<void()> then;
  };
  std::optional<Cut> cut;
  std::optional<double> after; // how long the result has been there
  struct Plan {
    Route path;
    double left;
  };
  std::optional<Plan> plan; // the road to the next stop
  double planAge = 0;
  struct Rider { // a rival's car, built the first time there is a race
    Rig rig;
    T::Object3D root, tag;
    std::string name;
  };
  std::vector<Rider> grid;
  std::vector<std::unique_ptr<Pedestrian>> fares;
  int waitingAt = -1;
  Person fare;
  double pressed = 0, level = 0; // how far in the punch pad is, and how high the light got
  const Event* last = nullptr;
  std::string big; // three, two, one
  bool green = false;
  double shown = INF;
  double curtain = 0;

  void hear(Events::News what, int n);
  void supply(const Supplies::Supply& s);
  void open(const Events::Node& node);
  void close() { board = nullptr; }
  void choose(int i);
  void begin(const Event& event);
  void ended();
  void dismiss();
  void tidy();
  void dark(std::function<void()> then) { cut = Cut{0, std::move(then)}; }
  void flash(const std::string& text, bool green = false) { big = text, this->green = green, shown = 0; }
  void garage();
  void drawRivals(const T::Vector3& eye);
  void markers(const Events::Player& me, double time, const T::Vector3& eye);
  void lead(const Events::Player& me, double dt);
  void passengers(double time);

  double keysWide = 200;
  Piece menu{580, 400}, clock{430, 80}, keys{200, 34, 20}, count{900, 220, 10}, card{400, 400}, black{1, 1, 0};
  struct Spot {
    double x, y, w, h;
    int what; // which event, or -1 again, -2 carry on
  };
  std::vector<Spot> spots;
  void drawBoard(double middle);
  void drawClock(double middle);
  void drawResult(double middle);
};
