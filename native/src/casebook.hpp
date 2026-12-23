#pragma once
// Port of casebook.js and docket.js: what the police remember about this
// driver, and every offence no court has dealt with yet.
#include "ledger.hpp"

struct Offences {
  const char *id, *name;
  int weight;
  double fine;
  bool traffic;                   // a judge, no jury and no prison
  std::vector<const char*> match; // in small letters
};
const Offences& offence(const std::string& id);
struct Casebook {
  int stops = 0, alarms = 0, escapes = 0, busts = 0, crashes = 0, trials = 0, acquitted = 0;
  // Hours until the hearing, or nothing. Whoever misses it has a warrant out.
  std::optional<double> hearing;
  bool warrant = false;
  struct Tally {
    int used = 0, worked = 0;
  };
  std::map<std::string, Tally> tactics;
  // A fine on the spot does not take an offence off the list, only a trial does.
  struct Count {
    std::string kind;
    int times = 1;
    std::string detail;
    double paid = 0; // at the roadside
  };
  std::vector<Count> docket;
  void open();
  void save() const;
  bool known(int tickets) const { return tickets || stops || alarms || escapes || busts; }
  void note(const std::string& tactic, bool worked);
  // Drops what keeps failing on this driver while something else is ready.
  std::vector<std::string> sensible(const std::vector<std::string>& options) const;
  // Best success rate first. An untried tactic beats a coin-flip one.
  std::string best(const std::vector<std::string>& options) const;
  std::string results(const std::vector<std::string>& options) const;
  std::string history(int tickets) const; // in words
  // `title` is whatever the police called it when it happened, and `paid` the
  // fine that was taken for it on the spot.
  void add(const std::string& title, const std::string& detail = "", double paid = 0);
  void drop(const std::string& kind, double paid = 0); // an officer took one back
  int weight() const;
  int count() const;
  // From this much on, an officer who looks you up does not let you go.
  bool enough() const { return weight() >= 8; }
  std::vector<Count> charges() const; // the worst of it first
  void clear();
};
std::string nightsIn(int n);
