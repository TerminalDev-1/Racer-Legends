#pragma once
// Port of casebook.js and docket.js: what the police remember about this
// driver, and every offence no court has dealt with yet.
#include "ledger.hpp"

struct Casebook {
  int stops = 0, escapes = 0, busts = 0, crashes = 0, trials = 0;
  struct Tally {
    int used = 0, worked = 0;
  };
  std::map<std::string, Tally> tactics;
  std::map<std::string, int> docket; // how often, by kind of offence
  void open();
  void save() const;
  bool known(int tickets) const { return tickets || stops || escapes || busts; }
  void note(const std::string& tactic, bool worked);
  // Drops what keeps failing on this driver while something else is ready.
  std::vector<std::string> sensible(const std::vector<std::string>& options) const;
  // Best success rate first. An untried tactic beats a coin-flip one.
  std::string best(const std::vector<std::string>& options) const;
  // `title` is whatever the police called it when it happened.
  void add(const std::string& title);
  void drop(const std::string& kind);
  int weight() const;
  // The court deals with everything at once: how much it costs, and for how
  // many nights somebody goes away.
  double fines() const;
  int nights() const { return std::min(5, 1 + weight() / 8); }
};
std::string nightsIn(int n);
