#pragma once
// Port of phone.js and the pages of apps.js: a white phone in the corner of the
// screen, with a map, jobs, money, cars and Ara on it.
#include "../engine/panel.hpp"
#include "ara.hpp"
#include "chart.hpp"
#include "escape.hpp"
#include "gossip.hpp"
#include "hud.hpp"
#include "mode.hpp"
#include "movement.hpp"

struct Newsroom;
struct Broadcast;
struct Phone {
  static constexpr const char *INK = "#14191c", *INK2 = "#4d585f";
  struct Row { // something in a list that can be pressed
    std::string name, detail, price;
    std::function<void()> run;
    bool chosen = false, off = false; // off is what they cannot afford
  };
  // Everything there is to do, the closest place first.
  struct Outing {
    std::string name;
    std::vector<std::string> lines;
    std::vector<int> medals; // 3 for none yet
    double away = 0;
  };
  struct Outings {
    std::string intro;
    std::vector<Outing> list;
  };
  struct Hands {
    std::function<void(const Order&)> act;
    std::function<void(int style)> travel, accept;
    std::function<bool(const std::string& id)> swap;
    std::function<void(const std::string& id, int color)> paint;
    std::function<std::vector<Row>()> scores; // what there is to take, for a criminal
    std::function<std::vector<Row>()> duty;   // for the police: whoever is waiting
    std::function<Outings()> events;
    std::function<bool(const std::string& id)> buy; // a house
    std::function<void()> home;                     // to the one they just picked, from anywhere
  };
  struct View {
    P me;
    const Route* nav = nullptr;
    std::string time, sky;
    std::vector<Mark> cars; // moving about
    std::optional<P> wreck;
  };
  Phone(Ara& ara, Ledger& ledger, const std::vector<Door>& doors, Hands hands);
  bool open = false;
  std::string page = "home";
  Gossip gossip{anthropic ? Gossip::FAST : Gossip::GAP};
  WayOut* stranger = nullptr; // who can get them out of the country
  Newsroom* news = nullptr;
  Broadcast* tv = nullptr; // what is on
  bool headline = false;   // a story nobody has seen
  bool unread = false;     // a text nobody has seen
  bool unseen = false;     // and one of his
  std::string thread;      // the conversation that is open, or the inbox
  void openThread(const std::string& name);
  bool reading(const std::string& name) const;
  bool typing = false; // the keyboard belongs to Ara's text field
  void show(const std::string& page);
  void hide();
  bool chatting() const { return open && page == "nova"; }
  double width() const;
  void draw(double dt, const View& now);

  bool click(double x, double y); // true when it was on the phone
  bool wheel(double x, double y, double by);
  bool key(Key k); // true when it was for the phone
  void type(unsigned letter);

private:
  friend struct Passenger; // who tests it
  Ara& ara;
  Ledger& ledger;
  const std::vector<Door>& doors;
  Hands hands;
  struct Spot {
    double x, y, w, h;
    std::function<void()> run;
  };
  std::vector<Spot> keys, spots, pins; // of the phone, of the page and on the map
  Piece body{10, 10, 60}, head{10, 10, 0}, sheet{10, 10, 0}, map{10, 10, 0}, field{10, 10, 6}, glass{10, 10, 0}, set{10, 10, 24};
  Orb orb;
  double x = 0, y = 0, w = 0, h = 0, em = 14; // of the screen, inside the white edge
  double seconds = 0, drawn = -1, scroll = 0, most = 0, shown = 0;
  std::string text;
  bool places = false; // the list of them is open
  Outings outings;
  int version = 0, last = -1;
  double top() const { return h * (page == "maps" ? 0.126 : 0.135); }
  double tall() const { return h * (page == "maps" ? 1 - 0.126 : 0.815); }
  void talk(); // the microphone button in the chat, on and off
  void select(const std::string& place);
  std::string font(int weight, double size, bool narrow = false) const;
  void press(double x, double y, double w, double h, std::function<void()> run) { spots.push_back({x, y, w, h, std::move(run)}); }
  void button(Canvas& c, double x, double y, double w, double h, double r, int look); // 0 key, 1 main, 2 plate
  double plate(Canvas& c, double right, double middle, const std::string& text, double size);
  double row(Canvas& c, double y, const Row& r, bool receipt = false);
  void home(Canvas& c, const View& now);
  void jobs(Canvas& c);
  void wallet(Canvas& c);
  void homes(Canvas& c);
  void events(Canvas& c);
  void cars(Canvas& c);
  double car(Canvas& c, double top, const Model& m);
  void chat(Canvas& c);
  void texts(Canvas& c);
  void inbox(Canvas& c);
  std::string textKey() const;
  // The news, in headlines.cpp.
  std::string newsKey() const;
  void headlines(Canvas& c);
  void television(double alpha);
  // What somebody said, round everywhere but in the corner it is spoken from.
  void bubble(Canvas& c, double x, double y, double w, double h, double size, bool mine);
  void trip(Canvas& c, const View& now);
  void chart(Canvas& c, const View& now);
};
