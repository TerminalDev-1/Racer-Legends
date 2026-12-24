#pragma once
// Port of terminal.js and the rest of travel.js: Terminal 1, where tickets to
// the three other countries are sold, and the plane that leaves with you.
#include "../engine/panel.hpp"
#include "ledger.hpp"
#include "movement.hpp"
#include "pedestrian.hpp"
#include "world.hpp"
#include <array>
#include <functional>

// A list of places to go to, in a panel of its own. Keys 1 to 9 or a click.
struct Tickets {
  struct Choice {
    std::string text;
    std::function<void()> run;
  };
  std::string title, leave;
  std::vector<Choice> choices;
  bool can = true, open = false;
  void show(const std::string& title, std::vector<Choice> choices, const std::string& leave, bool can = true);
  void draw(double room);
  bool key(Key k);
  bool click(double x, double y);

private:
  Piece slab{480, 300}, sheet{1, 1, 0};
  std::vector<std::array<double, 4>> spots;
};
// The number plate at the bottom that tells passengers where to go.
struct Ribbon {
  void draw(const std::string& text, double up);

private:
  Piece plate{600, 60};
};
struct Departures {
  static constexpr double FARE = 50;
  Ledger& ledger;
  const World* destination() const; // of the ticket in their pocket
  bool buy(const World& to, bool wanted);
  bool land();
};
struct Terminal {
  Terminal(T::Scene& scene, Ledger& ledger, Tickets& tickets, std::function<bool()> wanted, std::function<void(const std::string&)> say);
  // What can be done from there.
  std::string spot(const Walker* w) const;
  bool interact(Walker& w);
  void update(P me, double dt, double time);
  // True once they are through the gate, on their way.
  bool board(double dt, Walker& w, double time);
  bool boarded = false;
  std::string ribbon;
  Departures flights;

private:
  T::Object3D hall = T::Group();
  std::vector<std::unique_ptr<Pedestrian>> people;
  Tickets& tickets;
  std::function<bool()> wanted;
  std::function<void(const std::string&)> say;
  double boarding = 0;
  void choose();
  void passengers(double time);
};
