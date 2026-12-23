#pragma once
// Port of heist.js: one robbery from start to finish. Nothing is left to chance:
// the money is what the sign says, the alarm always rings and the police always
// come. The loot only reaches the wallet once they have lost you.
#include "career.hpp"
#include "room.hpp"

struct Heist {
  // What happens, and where. holdup, swing, glass, alarm, lock, open, tipped,
  // reach, taken, cleared and raid.
  enum class News { holdup, swing, glass, alarm, lock, open, tipped, reach, taken, cleared, raid };
  using Emit = std::function<void(News what, const Door& shop)>;
  explicit Heist(Emit emit = [](auto, auto&) {}) : emit(std::move(emit)) {}
  enum Stage { none, picking, bagging, smashing, taking, away } stage = none;
  double loot = 0, t = 0, ringing = 0, response = INF, delay = 0, clock = 0; // response: until the police are on their way
  bool repeat = false, recognized = false;
  int at = -1; // the case that is being smashed or emptied
  struct Item {
    double value, seconds;
    std::string name;
  } item{};
  void reset();
  // The register or the cases were emptied a short while ago.
  bool closed(const Door& shop) const;
  bool emptied(const Door& shop) const;
  std::vector<int> broken(const Door& shop) const;
  bool busy() const { return stage >= picking && stage <= taking; }
  bool alarm() const { return ringing > 0; }
  bool hot() const { return !busy() && (loot > 0 || response < INF); } // until the police have either lost or caught them
  bool in(const Door& d) const { return shop && same(*shop, d); }
  const std::optional<Door>& where() const { return shop; }
  bool raise(const Door& shop); // the money from the register
  bool smash(const Door& shop, int index);
  // Anything else that fits in the bag: a wallet, a television, a safe.
  bool take(const Door& shop, int index, const Item& item);
  bool pick(const Door& shop); // somebody's front door
  // Walking away from the counter before the bag is full still counts.
  void interrupt();
  void dispatch(bool recognized = false);
  void update(double dt);
  double settle(); // away clean, or caught with the bag. What was in it
  std::string instruction() const;

private:
  struct Record {
    double at = INF;
    bool till = false;
    std::vector<int> cases;
  };
  Emit emit;
  std::optional<Door> shop;
  std::map<std::pair<double, double>, Record> robbed;
  double before = 0;
  static bool same(const Door& a, const Door& b) { return a.x == b.x && a.z == b.z; }
  Record& record() { return robbed[{shop->x, shop->z}]; }
  const Record* recent(const Door& d) const;
  void begin(const Door& shop);
  void ring();
};
