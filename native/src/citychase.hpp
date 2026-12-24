#pragma once
// Port of citychase.js: the police come for you the moment you set off, and
// keep coming. Every half minute you stay free the heat goes up a level: more
// cars, faster cars, and dispatch tries harder. Lose them and you get a breather
// before they find you again; get caught and the run is over.
#include "patrol.hpp"

std::string clockText(double seconds);
struct Record {
  double best = 0;
  int runs = 0;
  static Record of(Mode m);
  void save() const;
};
struct CityChase {
  static constexpr int HEAT = 6; // the top level
  enum class Stage { ready, chase, cool, over } stage = Stage::ready;
  int heat = 1, escapes = 0, wrecks = 0;
  double time = 0;
  Record record = Record::of(mode);
  explicit CityChase(Patrol& police) : police(police) { restart(); }
  void restart();
  // What the police report: "lost", "bust" or "wrecked".
  std::string hear(const std::string& name);
  std::string update(double dt, bool free = true);
  // The top of the screen: some words, the stars, and some more words.
  std::pair<std::string, std::string> banner() const;
  void cooler() { chased = std::max(0., chased - 45), heat = std::max(1, heat - 1); }
  bool stars() const { return stage == Stage::chase || stage == Stage::cool; }

private:
  Patrol& police;
  double t = 0, chased = 0;
  std::string go();
};
