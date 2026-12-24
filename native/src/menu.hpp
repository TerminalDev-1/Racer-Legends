#pragma once
// Port of menu.js: a white slab with a key for each life, over the real city,
// and the loading screen that comes before it.
#include "../engine/panel.hpp"
#include "ledger.hpp"
#include "movement.hpp"

struct Menu {
  enum class Choice { none, resume, play, wipe };
  bool open = false;
  int on = -1; // the life that is being shown
  void show();
  void close();
  void mark(int i);
  // The whole menu works from the keyboard and with the mouse, in CSS pixels.
  Choice key(Key k);
  Choice click(double x, double y);
  bool hover(double x, double y); // true over something that can be pressed
  void draw(double dt);
  // The share of the window the slab covers, counted from the left.
  double taken() const;

private:
  struct Row {
    std::string plate;
    std::vector<std::string> facts;
    double y = 0, h = 0;
  };
  Row rows[5];
  Piece title{520, 90, 30}, deck{500, 500, 40}, legend{300, 40, 24}, dim{64, 1, 0}, black{1, 1, 0};
  double left = 0, top = 0, goY = 0, cut = 0, armed = 0;
  struct Area {
    double x = 0, y = 0, w = 0;
  } fresh, wiper; // the keys for updates and for starting over
  int over = -1;  // the row under the mouse, 5 is the reset key and 6 the one for updates
  double name = 33, gap = 9, tray = 13, pad = 9, text = 15.5, lead = 22, first = 12, last = 15, apart = 10;
  std::vector<std::string> lines;
  void layout();
  Choice pick();
  Choice erase();
};
// One picture while the city is being built.
struct Loading {
  std::string what;
  // The last picture of the city stays behind it, blurred, or nothing does.
  void remember(const Canvas* picture);
  void draw(double seconds, double alpha = 1);

private:
  T::Tex shot;
  Piece page{10, 10, 0}, slab{10, 10, 44}, arrows{10, 10, 0};
  double word = 0;
};
void useSignColors();
