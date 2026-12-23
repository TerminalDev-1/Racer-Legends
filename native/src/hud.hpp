#pragma once
// Everything on the screen while you play, as hud.css lays it out.
#include "chart.hpp"
#include "damage.hpp"
#include "rules.hpp"

// What the life being played wants to show, apart from the driving itself.
struct Situation {
  std::string cash, status; // the number plate with the money, and what comes after it
  RoadRules::Sign ahead = RoadRules::Sign::none;
  std::string alert;         // what the police are up to
  bool relaxed = false;      // nobody minds the speed limit
  bool pursuit = false;      // sirens: the edges of the screen glow
  std::string banner, clock; // City Chase, with stars in between
  int heat = 0;              // stars that are lit, 0 for no stars at all
  struct Target {
    std::string what, where;
    double turn = 0, push = 0; // where to look for them, and how close they are to giving up
    bool red = false, siren = false;
  };
  std::optional<Target> target; // for the police
  struct Desk {
    std::string name, says, facts;
    std::vector<std::string> options;
  };
  std::optional<Desk> desk;                              // somebody has been pulled over
  std::vector<std::pair<std::string, std::string>> keys; // help: a key and what it does
  bool paused = false;
  bool walking = false, still = false; // on foot, and not going anywhere
  double black = 0;                    // how dark it is, and what it says in the dark
  std::string night;
};
struct Hud {
  struct Dial {
    double level = 0; // how far round the needle is, from 0 to 1
    int number = 0;
    std::string action, unit = "MPH";
  };
  Hud();
  void say(const std::string& message);
  void draw(double dt, P me, const Dial& dial, double limit, const std::string& conditions, const Damage& damage, const Route* nav, const std::vector<Mark>& marks,
            const Situation& now);
  // The option of the desk at this point of the screen, or -1.
  int press(double x, double y) const;

private:
  Chart chart;
  Piece ring{200, 200}, needle{8, 90, 8}, cap{140, 140, 14}, sign{64, 64, 24}, lights{64, 70, 24}, wear{52, 89, 30}, purse{200, 60}, notice{400, 40, 30};
  Piece banner{400, 50}, alert{400, 44}, target{250, 150}, desk{520, 200}, help{600, 40, 20}, red{64, 1, 0}, blue{64, 1, 0}, black{1, 1, 0}, night{600, 60, 10}, pause{300, 90};
  std::string message, last;
  double left = 0, shown = 0, seconds = 0;
  struct Spot {
    double x, y, w, h;
  };
  std::vector<Spot> spots; // of the desk's options
  // `side` is where the things next to the dial begin.
  void report(double gap, double side, const Situation& now);
};
