#pragma once
// Port of computer.js: the computer on your desk at home. A desktop in the style
// of the machine you bought, with a browser, notes and a clock. The browser opens
// the city's own sites (homes for sale, the news, your bank) and real pages from
// the internet, which Windows draws over the window of the browser.
#include "../engine/panel.hpp"
#include "computers.hpp"
#include "ledger.hpp"
#include "movement.hpp"
#include "newsroom.hpp"

// Where real pages come from. Without it the browser offers to open them in the
// player's own browser.
struct Internet {
  // Shows a page there, in CSS pixels, or moves the one that is showing.
  std::function<bool(const std::string& url, double x, double y, double w, double h)> show;
  std::function<void()> hide;
  std::function<void(const std::string& url)> outside; // in their own browser
};
extern Internet internet;

// A piece of text that somebody is typing.
struct Writing {
  std::string text;
  size_t at = 0;
  void put(const std::string& more);
  bool key(Key k); // what only needs the text itself: moving, taking away
  void set(const std::string& to) { text = to, at = to.size(); }
};

struct Desktop {
  struct Hands {
    std::function<std::string()> clock;
    std::function<std::vector<Report>()> news;
    std::function<void()> drive, closed; // home, and once it is switched off
  };
  Desktop(Ledger& ledger, Hands hands) : ledger(ledger), hands(std::move(hands)) {}
  bool open = false;
  bool covers() const { return open && started; } // nothing else can be seen
  void start(const Computer& pc);
  void shutDown();
  void draw(double dt);
  bool key(Key k);
  void type(unsigned letter);
  void click(double x, double y);
  void hover(double x, double y);
  void wheel(double by);
  // Something typed in the bar: one of ours, a web address, or a search.
  static std::string address(const std::string& typed);
  const std::string& url() const { return where; }

private:
  friend struct Passenger; // who tests it
  Ledger& ledger;
  Hands hands;
  struct Spot {
    double x, y, w, h;
    std::function<void()> run;
  };
  enum Layer { bar, dock, menu, shell, page, layers };
  std::vector<Spot> spots[layers]; // on the screen, whatever is on top last
  std::pair<int, int> over{-1, -1};
  std::string name;
  bool mac = true, started = false;
  double on = 0, opening = 0, seconds = 0;
  // The window: nothing, notes or the browser.
  enum { none, notes, browser } window = none;
  std::string where;
  std::vector<std::string> history;
  int at = -1;
  // What the keyboard belongs to.
  enum { nobody, bar_, search, paper } field = nobody;
  Writing address_, wanted, note;
  double scroll = 0, most = 0;
  bool follow = false; // keep the caret on the screen
  std::string done;    // the house that was just bought or moved into
  bool moved = false;
  double W = 0, H = 0, wx = 0, wy = 0, ww = 0, wh = 0, px = 0, py = 0, pw = 0, ph = 0, caret[3] = {}; // the window and the page in it
  int version = 0;
  Piece wall{10, 10, 0}, top{10, 10, 0}, tray{10, 10, 12}, list{10, 10, 0}, frame{10, 10, 100}, sheet{10, 10, 0}, bar2{4, 20, 0}, black{8, 8, 0};
  bool lit(Layer l) const { return over.first == l && over.second == int(spots[l].size()); } // the next spot is under the mouse
  void press(Layer l, double x, double y, double w, double h, std::function<void()> run) { spots[l].push_back({x, y, w, h, std::move(run)}); }
  std::vector<std::string> stories; // to see that there is a new one
  void launch(int what, const std::string& url = "");
  void go(const std::string& to, bool push = true);
  void typed();
  Writing* writing();
  bool menuOpen = false;
  void backdrop();
  void bars();
  void windowed();
  void paint(Canvas& c);
  void pageStart(Canvas& c);
  void pageHomes(Canvas& c);
  void pageNotes(Canvas& c);
  double input(Canvas& c, Writing& w, double x, double y, double wide, double size, const std::string& hint, bool mine);
  double link(Canvas& c, double y, const std::string& label, std::function<void()> run);
  struct Row {
    size_t from, to;
  };
  std::vector<Row> rows(Canvas& c, double wide) const;
};
