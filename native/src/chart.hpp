#pragma once
// Port of chart.js: the little map in the corner, turned the way you are
// heading, with the name of the street underneath.
#include "../engine/panel.hpp"
#include "navigation.hpp"

struct Mark {
  double x, z;
  enum Kind { event, home, police, goal, car } kind; // car: where the player left theirs
  bool keep = false;                                 // waits at the edge instead of leaving the map
};
struct Chart {
  explicit Chart(const char* tint) : tint(tint) {}
  // Draws the panel in the bottom left corner, `gap` away from both sides.
  void draw(P me, double now, const Route* nav, const std::vector<Mark>& marks, const std::string& room, double gap, bool map = true);
  std::pair<double, double> size() const { return {panel.w, panel.h}; }

private:
  const char* tint;
  Piece panel{212, 200}, view{196, 145, 0}, rim{196, 145, 0};
  std::string name;
  double last = -1, turn = UNSET;
  int beat = 0;
  void map(Canvas& c, double w, P me, double now, const Route* nav, const std::vector<Mark>& marks);
};
