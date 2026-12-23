#pragma once
// Port of summons.js. A ticket is not the end of it: the court sends a date.
// Whoever turns up gets a hearing, and whoever does not has a warrant out, and
// then every police car that sees them gives chase.
#include "patrol.hpp"

struct Summons {
  static constexpr double NOTICE = 2, // hours on the clock between the ticket and the hearing
      DOORS = 2;                      // hours the court waits for somebody
  explicit Summons(Patrol& police) : police(police) {}
  std::optional<double> due() const { return police.cases.hearing; } // in how many hours
  bool open() const { return due() && *due() <= 0; }
  bool warrant() const { return police.cases.warrant; }
  std::vector<std::string> charges() const; // what they have to answer for, in words
  // `hours` is how much time has passed on the clock since the last call.
  // Returns "summoned", "called" or "warrant" when that has just happened.
  std::string update(double hours);

private:
  Patrol& police;
  void clear();
};
