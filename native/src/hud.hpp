#pragma once
// Everything on the screen while you play, as hud.css lays it out.
#include "chart.hpp"
#include "damage.hpp"

struct Hud {
  struct Dial {
    double level = 0; // how far round the needle is, from 0 to 1
    int number = 0;
    std::string action, unit = "MPH";
  };
  Hud();
  void say(const std::string& message);
  void draw(double dt, P me, const Dial& dial, double limit, const std::string& conditions, const Damage& damage, const Route* nav, const std::vector<Mark>& marks);

private:
  Chart chart;
  Piece ring{200, 200}, needle{8, 90, 8}, cap{140, 140, 14}, sign{64, 64, 24}, wear{52, 89, 30}, purse{200, 60}, notice{400, 40, 30};
  std::string message;
  double left = 0, shown = 0, seconds = 0;
};
