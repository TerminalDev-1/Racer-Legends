#pragma once
// Port of what every room shares in interior.js: a scene of its own, a camera
// that stays inside the walls, lamps that flash and a bag for the money.
#include "districts.hpp"
#include "pedestrian.hpp"
#include <array>

template <size_t N>
using Rows = std::initializer_list<std::array<double, N>>;
struct Model;
struct Computer;

// What can be done from where the player stands.
struct Chance {
  std::string id, hint, offer; // the hint goes with F, the offer with X
  int index = 0;
  double value = 0, seconds = 0; // of something that can be taken
  std::string name;
  const Model* car = nullptr;
  const Computer* computer = nullptr;
  explicit operator bool() const { return !id.empty(); }
};
// How it looks outside, and what is going on in here.
struct Mood {
  double day = 1, warmth = 0, hour = 12;
  int jacket = 0;
  bool alarm = false, scared = false;
  double bagging = 0; // how full the bag is
  int taking = -1;    // what is being taken, and for how long already
  double t = 0;
  int served = 0; // nights in jail
};
struct Room {
  Room(int background, double sky, double ground, double ambient);
  T::Scene scene;
  std::shared_ptr<Pedestrian> avatar; // the player
  double reflections = 0.45;
  P start{0, 3.15, 0};
  std::string welcome;
  T::Vector3 bed; // where to lie down
  double bedYaw = 0;
  std::function<bool(double, double)> allowed;
  std::function<Chance(const Person&)> spot;
  std::function<void(const Door&, const std::vector<int>& broken)> enter = [](auto&, auto&) {};
  std::function<void(int)> open = [](int) {};
  std::function<void(Walker&, T::Camera&, bool third, double time, double pitch, double look, const Mood&)> draw;
  std::function<bool()> tv = [] { return false; };
  std::function<void()> refresh = [] {};
  std::function<void(const std::string&, int)> paint = [](auto&, int) {};
  // For the police and the court. The interrogation room has "slam". A court has
  // "begin" and "end", "cut" to somebody, "say" and "hush" for who has the word,
  // and the "gavel".
  std::function<void(const std::string& what, const std::string& who)> cue = [](auto&, auto&) {};
  Person* speaker = nullptr; // the officer across the table

  std::shared_ptr<T::Lamp> lamp(int color, double power, double x, double y, double z, double reach, double decay = 2);
  // A sun that casts shadows across the whole room.
  void sun(int color, double power, const T::Vector3& from, double wide, double high, double far, const T::Vector3& to = {});
  // Once everything stands: whatever nobody holds on to is drawn in one go.
  void settle();
  // Before it is drawn.
  void light();

private:
  double wide = 0, high = 0, far = 0;
  T::Matrix4 view;
  bool settled = false;
};
// Puts shapes together that share a material, except those that somebody still
// holds on to and may move.
void gather(T::Node& node);
struct Walls {
  double left, right, back, front;
};
using Tall = std::vector<std::array<double, 4>>; // x, z, half width, half depth
// Follow the player around a room without the camera leaving through a wall, or
// going into a piece of furniture that reaches up to it.
void roomCamera(T::Camera& cam, const Walker& w, bool third, double pitch, double look, const Walls& walls, const Tall& tall = {});
// Red lamps that flash while an alarm rings.
std::function<void(bool on, double time)> strobes(Room& room, const std::vector<T::Vector3>& spots);
// The bag the money goes into.
struct Duffel {
  T::Object3D bag;
  std::vector<T::Object3D> notes;
  explicit Duffel(T::Scene& scene);
  // Bundles hop from the register into the bag one by one, as `fill` runs from
  // 0 to 1.
  void show(bool on, double fill = 0, const T::Vector3& from = {0.9, 0.25, 0}) const;
};
// The avenue as seen through shop windows, out of focus.
T::Tex outdoors();
// Planks of wood with a grain, from courtroom.js.
T::Tex oak(int base, int planks = 1);
// Somebody who turns to look: ease an angle towards another.
void turnTo(double& yaw, double to, double share);
// Every kind of room there is, built the first time somebody walks in.
constexpr double WALLETS[3] = {85, 140, 60}; // in the pub
struct Loot {
  double value, seconds;
  const char* name;
  double x, z;
};
extern const Loot LOOT[6];                 // in a flat
constexpr int CASES = 4, CASE_VALUE = 350; // at the jeweler
using Rooms = std::unique_ptr<Room>;
Rooms interior();
Rooms pub();
Rooms jeweler();
Rooms flat();
struct Ledger;
Rooms dealership(const Ledger& ledger);
Rooms station();
Rooms jail();
Rooms courtroom();
Rooms hangar();
struct WayOut;
Rooms hideout(const WayOut& escape);
Rooms techStore(bool apple, const Ledger& ledger);
Rooms apartment(const Ledger& ledger, bool garden, const T::Mat& television);
