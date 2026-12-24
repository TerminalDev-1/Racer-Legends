#pragma once
// Port of alley.js and escape.js. Getting out of the country: by boat across the
// open sea, or with somebody who texts you from a number you do not know. Both
// end at your older brother's place, with a new name and a gun.
#include "districts.hpp"
#include "ledger.hpp"
#include "navigation.hpp"
#include "plot.hpp"
#include "world.hpp"
#include <functional>

// A gap between two buildings that runs from the pavement into the middle of a
// block, wide enough for a van. `side` is the way its mouth faces, `front` the x
// of the house fronts.
struct Alley {
  double avenue, side, z, front, wide;
  P mouth() const { return {front, z}; }
  // Metres in from the house fronts, or -1 when not in it.
  double depth(const P& p) const;
};
std::vector<Alley> alleys(const std::vector<Door>& shops, const std::vector<Block4>& buildings);
struct Van {
  P at;
  double speed = 0;
  bool reversing = false;
};
// Where the van is `t` seconds after it was called: along the avenue, past the
// mouth of the alley, and then in, backwards.
Van vanAt(const Alley& alley, double t);
constexpr double VAN = 9.9; // seconds until it stands still

constexpr const char* STRANGER = "Unknown number";
constexpr const char* BROTHER = "Big bro";
struct WayOut {
  // nobody has written yet, "want to migrate?", pick a country, find an alley, the
  // van or the cab is on its way, at the plane, in the air, on the open sea, close
  // to the shore, the taxi waits, on the way to the brother, at his place, passport
  // and gun on the table, car at the door, they lost you.
  enum Stage { none, asked, where, alley, coming, pickup, hangar, flight, sea, landing, taxi, riding, brother, papers, armed, away };
  enum class News { text, van, pickup, ready, missed, guide, identity, gun, stage };
  struct Note {
    std::string from, text; // `from` is empty for the player's own
  };
  struct Answer {
    std::string id, text;
  };
  WayOut(Ledger& ledger, std::function<void(News, const std::string&)> emit);
  Stage stage() const { return now; }
  std::vector<Note> log;
  std::string to, from; // countries
  int trips = 0;
  double van = -1; // seconds since it was called
  std::optional<Alley> spot;
  bool renamed = false, gun = false;
  std::vector<const World*> places() const;
  std::string city() const;
  // Already on the way out, or just arrived: no second way out at the same time.
  bool busy() const { return (now >= coming && now <= armed); }
  // From the taxi to the shootout, the police at home no longer matter.
  bool arriving() const { return now >= landing && now <= papers; }
  // Texts.
  std::string typing() const { return queue.empty() ? "" : queue[0].from; }
  std::vector<Answer> replies() const; // what can be sent back right now
  bool send(const std::string& id);
  void note(const std::string& from, const std::string& text);
  bool callPickup();
  void tempt();
  // `walker` is the player on foot and outdoors.
  void update(double dt, const P* walker, bool hunted, const Alley* closest);
  double pickupLeft() const;
  bool ready() const;
  std::string instruction() const;
  // The way out.
  void abort();
  void board();
  void fly();
  bool sail(const std::string& country);
  void land(bool bySea);
  void ashore() { step(landing, taxi); }
  void ride() { step(taxi, riding); }
  void arrived() { step(riding, brother); }
  void briefed() { step(brother, papers); }
  void passport();
  void pistol();
  void go();
  void settled();
  void text(const std::string& from, const std::string& text, double wait = -1);

private:
  struct Typing {
    std::string from, text;
    double left;
  };
  Ledger& ledger;
  std::function<void(News, const std::string&)> emit;
  Stage now = none;
  std::vector<Typing> queue; // texts that are still being typed
  double clock = 0, deep = -1;
  bool told = false, warned = false;
  void become(Stage next);
  void step(Stage from, Stage next) {
    if (now == from) become(next);
  }
  void save() const;
};
