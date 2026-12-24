#pragma once
// The panel for a conversation: who is talking, what they say, a few answers to
// pick from and a field to write another one in. Whoever is being talked to
// owns it while it is open.
#include "../engine/panel.hpp"
#include "movement.hpp"
#include <functional>
#include <utility>

// One more letter at the end of a text, and one less.
void addLetter(std::string& text, unsigned letter, size_t most);
void eraseLetter(std::string& text);

struct Dialog {
  bool open = false;
  bool busy = false; // they are talking, so an answer has to wait
  bool field = true; // with room for an answer in your own words
  std::string name, place, heard, line, typed;
  std::string facts;           // what is on paper about them, under what they say
  int barred = -1, alarm = -1; // the answer that cannot be picked, and the one in red
  std::vector<std::string> chips;
  std::function<void(const std::string&)> answer;
  bool typing = false; // the keyboard belongs to the field
  void close();
  // `bottom` is what stays free under it, and `room` to the right of it.
  void draw(double dt, double bottom, double room);
  double width() const; // on the screen, or 0
  double height() const { return open ? slab.h : 0; }
  bool click(double x, double y); // true when it was on the panel
  bool key(Key k);                // true when it was for the panel
  void type(unsigned letter);

private:
  struct Spot {
    double x, y, w, h;
  };
  std::vector<Spot> spots;
  Spot whole{}, well{};
  Piece slab{436, 200, 40}, write{400, 44, 6};
  double seconds = 0, shown = 0;
  void send();
};
