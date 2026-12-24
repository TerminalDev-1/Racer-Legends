#pragma once
// Port of the money in career.js and the garage in models.js: what a life owns.
#include "mode.hpp"
#include "models.hpp"
#include <vector>

// A saved list of names with something behind each, one per line.
struct Notes {
  std::map<std::string, std::string> all;
  void read(const std::string& text);
  std::string write() const;
  double number(const std::string& name, double other = 0) const;
  std::string text(const std::string& name, const std::string& other = "") const;
  void put(const std::string& name, double value);
  void put(const std::string& name, const std::string& value) { all[name] = value; }
};
struct Ledger {
  double cash = 120;
  bool gift = false;                       // the first car has just been handed over
  int tickets = 0, shifts = 0, job = -1;   // the style of the shop they work at
  std::string region = "uk", drives, home; // home is a house, by its id
  std::vector<std::string> cars;
  std::map<std::string, int> paints;
  std::vector<std::string> computers;
  std::string computer;            // the one on the desk
  std::vector<std::string> houses; // they own
  int jacket = 0;
  std::string stolen; // the kind of car they took off the street last, and its paint
  int stolenColor = 0;
  std::string alias;    // the name on their new passport
  bool gun = false;     // the pistol from their brother
  std::string boarding; // a plane ticket: from and to, like "uk pk"
  struct Duty {
    int tickets = 0, arrests = 0, warnings = 0, complaints = 0, escaped = 0, calls = 0;
  } duty;
  struct Entry {
    std::string title;
    double amount;
  };
  std::vector<Entry> history;
  bool fresh = true; // nothing saved yet

  // The save of a life, not only of the one being played.
  static Ledger of(Mode m);
  // The save of this life, with the cars it starts with.
  void open();
  void save() const;
  void earn(const std::string& title, double amount);
  bool pay(const std::string& title, double amount);
  double ticket(double amount, const std::string& title); // what was really paid
  void accept(int style);
  void cancel();
  void finish(const std::string& role, double wage); // a shift
  bool forgive(const std::string& title);
  const Model& car() const { return modelOf(drives); }
  int color(const std::string& id) const; // of the paint
  void take(const std::string& id);
  void steal(const std::string& kind, int color);
  void next();                // the car after this one
  bool buy(const Model& car); // which is not the same as driving it
  void live(const std::string& house);
  bool buyHouse(const std::string& id); // and move in
  bool buy(const std::string& computer, const std::string& name, double price);
};
