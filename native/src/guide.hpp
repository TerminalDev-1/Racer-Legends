#pragma once
// How to play: everything there is to do and to say, on one page.
#include "../engine/panel.hpp"
#include "movement.hpp"

struct Guide {
  bool open = false;
  void toggle(bool on) { open = on, down = 0; }
  void draw(double dt);
  void wheel(double by);
  bool click(double x, double y); // true when it was on the page
  bool key(Key k);                // true when it was for the page

private:
  Piece slab{660, 700}, well{620, 500, 6}, button{620, 41, 12};
  double down = 0, seen = 0, most = 0, shown = 0; // how far it has been scrolled, now and in a moment
  double x = 0, y = 0;
};
