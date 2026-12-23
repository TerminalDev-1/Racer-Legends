#pragma once
// Port of companion.js: when Ara speaks up by herself, and about what. Nothing
// is random. She reacts to what just happened, and otherwise goes through the
// subjects that fit, the one she has not mentioned for the longest time first.
#include "intent.hpp"
#include "ledger.hpp"
#include <set>

struct Job : Business {
  int style = 0;
  double meters = 0;
};
std::string hiring(const Job& job);

struct Idea {
  std::string key, fact; // what is true in the game
  // What Ara can do about it: something the phone can do, or a job to take.
  std::string label, go, place;
  std::optional<Job> job;
};
struct Companion {
  struct Scene {
    double hour = 0, mph = 0, clean = 0, cash = 0, home = 0, jeweler = 0;
    std::string sky, trip;
    bool parked = false, driving = false, indoors = false, robbed = false;
    int tickets = 0;
    const Model *car = nullptr, *next = nullptr; // the best one there is money for
    Zone zone;
    std::optional<Job> shop;       // coming up
    const Business* job = nullptr; // the shift that was taken
    std::vector<Job> jobs;         // the closest first
    std::vector<std::pair<std::string, double>> places;
  };
  // Somebody said something, so the silence starts over.
  void heard() { quiet = 0; }
  bool tick(double dt, bool free, const std::vector<Ledger::Entry>& history, double mph);
  std::optional<Idea> next(const Scene& s);
  // The model was busy, so try again in a moment.
  void retry(const Idea& idea);

private:
  std::vector<Idea> ideas(const Scene& s) const;
  std::map<std::string, double> told;
  std::set<std::string> seen;
  double clock = 0, quiet = 22, record = 0, milestone = 100;
  std::string news, last;
  std::vector<Ledger::Entry> before;
  bool started = false;
};
