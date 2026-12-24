#pragma once
// What the interface is made of, from shell.css: white moulded plastic. A slab
// is a thick panel with a side you can see. A key stands on a slab. A well is
// sunk into it, and a plate holds money.
#include "graphics.hpp"

struct BoxShadow {
  bool inset;
  double x, y, blur, spread;
  const char* color;
};
// One CSS box: a background with round corners, shadows around and inside it.
void box(Canvas& c, double x, double y, double w, double h, double r, const Paint& background, const std::vector<BoxShadow>& shadows = {});
extern const std::vector<BoxShadow> slabLift, slabSmall, keyLift, keyDown, wellSink, alarmLift;
// The colours of the road signs in this country, and of its number plates.
struct SignColors {
  const char *sign, *lit, *deep, *plate, *plateLight, *plateDeep;
};
extern SignColors signs;
Paint platePaint(double y, double h);
std::vector<BoxShadow> plateLift();
std::vector<BoxShadow> mainLift();
// The cap of a key, with its name on it. Returns how wide it is.
double keycap(Canvas& c, double x, double y, const std::string& name, bool colored = false);
// Breaks a text into lines that fit.
std::vector<std::string> wrapText(Canvas& c, const std::string& text, double width);
Paint vertical(double y, double h, const std::vector<std::pair<double, const char*>>& stops);
Paint slabPaint(double y, double h);

// A piece of the interface with a picture of its own. It is only drawn again
// when what it shows has changed. Sizes are in CSS pixels, and `edge` leaves
// room for shadows.
struct Piece {
  Piece(double w, double h, double edge = 36) : w(w), h(h), edge(edge) {}
  double w, h, edge;
  // Runs `paint` when `key` differs from last time, or the screen has.
  void draw(const std::string& key, const std::function<void(Canvas&)>& paint);
  // Puts it on the screen. `turn` goes around the point (px, py) of the piece.
  void show(double x, double y, double alpha = 1, double turn = 0, double px = 0, double py = 0) const;
  // The same picture over a box of any size.
  void stretch(double x, double y, double w, double h, double alpha = 1) const;

private:
  void put(double x, double y, double w, double h, double alpha, double turn, double px, double py) const;
  T::Tex picture;
  std::string shown;
  double drawn = 0;
};
// Any other picture, with round corners.
void showPicture(const T::Tex& picture, double x, double y, double w, double h, double radius, double alpha = 1);
// How many real pixels a CSS pixel has, and the size of the screen in CSS pixels.
struct Screen {
  double scale = 1, w = 1280, h = 720;
  const T::Target* target = nullptr; // something else to draw on than the window
};
extern Screen screen;
