#pragma once
// What the police know about somebody, for everybody who asks questions.
#include "districts.hpp"

constexpr double HURT = 10; // m/s at impact from which somebody has to go to hospital
struct Crime {
  std::string name; // of the place that was robbed
  double amount = 0;
  bool burglary = false;
  Door shop;
};
struct CrashFacts {
  P at;
  bool police = false, car = false, hurt = false;
  int impact = 0, mph = 0;
};
struct Facts {
  std::string reason = "Random check", record = "first stop, no tickets";
  std::optional<CrashFacts> crash;
  std::optional<Crime> robbed;
  int mph = 0, limit = 55, seconds = 0;
  bool chased = false, longRun = false, water = false, onFoot = false;
  std::vector<std::string> dodged; // tactics they got around
  // From the rest of the game.
  double hour = 14;
  std::string tone, trip, job;
  std::vector<std::string> places, roles;
  // Worked out by the interview.
  bool seen = false, cell = false;
  std::string tactic;
};
