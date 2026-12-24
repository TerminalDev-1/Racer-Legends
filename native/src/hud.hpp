#pragma once
// Everything on the screen while you play, as hud.css lays it out.
#include "chart.hpp"
#include "damage.hpp"
#include "movement.hpp"
#include "rules.hpp"

// What the life being played wants to show, apart from the driving itself.
struct Situation {
  std::string cash, status; // the number plate with the money, and what comes after it
  RoadRules::Sign ahead = RoadRules::Sign::none;
  double remaining = -1;     // of the time until something happens, or nothing
  std::string alert;         // what the police are up to
  bool relaxed = false;      // nobody minds the speed limit
  bool pursuit = false;      // sirens: the edges of the screen glow
  double over = 0;           // what else is at the top in the middle
  bool quiet = false;        // something is there to be read
  std::string banner, clock; // City Chase, with stars in between
  int heat = 0;              // stars that are lit, 0 for no stars at all
  struct {
    bool ara = false, texts = false, live = false, muted = false; // what the buttons at the top right have to say
  } bar;
  bool mapless = false; // the police have a bigger map elsewhere
  double aside = 0;     // and this is how wide it is
  struct Desk {
    std::string name, says, facts;
    std::vector<std::string> options;
  };
  std::optional<Desk> desk;                              // somebody wants something
  std::vector<std::pair<std::string, std::string>> keys; // help: a key and what it does
  double tips = 1;                                       // how clear those are
  bool paused = false, choices = true;                   // and with something to choose from
  bool walking = false, still = false;                   // on foot, and not going anywhere
  double room = 0;                                       // what the phone takes up on the right, when it is there
  std::string queue;                                     // what the player has asked for next
  std::string said, offer;                               // Ara's last words, and what she offers to do
  double fade = 0;                                       // how far they have come in
  bool thinking = false;
  std::string ears, heard; // what the microphone is doing, and what was understood
  double level = 0;        // how loud it is, from 0 to 1
  double black = 0;        // how dark it is, and what it says in the dark
  std::string night, subtitle;
  std::string hint;     // what F does here
  char key = 'F';       // or another key that does it
  double hurt = 0;      // they have just been hit
  std::string deal;     // and what X does
  std::string place;    // the name of the building they are in
  bool indoors = false; // with a way out
  // A car or a computer that somebody is standing next to.
  struct Card {
    std::string title, kind, tag, about, note, button;
    bool mine = false, can = false;
    std::vector<std::pair<std::string, double>> bars;
    std::vector<int> colors;
    int chosen = -1;
  };
  std::optional<Card> card;
  bool custody = false; // the police decide where they go: no map, no dial
  std::string court;    // the date of a hearing
  bool urgent = false;  // which is now
};
// The sign for the microphone.
void mike(Canvas& c, double x, double y, double size, const std::string& color);
// The colourful ball that stands for Ara.
struct Orb {
  Piece base{36, 36, 8}, swirl{36, 36, 0}, shine{36, 36, 0};
  double turn = 0;
  void spin(double dt, bool thinking) { turn = std::fmod(turn + dt * (thinking ? 4.5 : 0.9), 2 * PI); }
  void draw(double x, double y, double size, double alpha = 1);
};
struct Hud {
  struct Dial {
    double level = 0; // how far round the needle is, from 0 to 1
    int number = 0;
    std::string action, unit = "MPH";
  };
  Hud();
  void say(const std::string& message);
  void note(const std::string& from, const std::string& text); // a letter
  // Somebody has sent a text. Pressing it, a hit of kind T, opens it.
  void toast(const std::string& name, const std::string& text, const char* color);
  const std::string& texter() const { return texted.name; }
  void dismiss() { texted.left = 0; }
  const std::string& saying() const { return message; }
  bool offered(double x, double y) const; // whether that is on Ara's offer
  void draw(double dt, P me, const Dial& dial, double limit, const std::string& conditions, const Damage& damage, const Route* nav, const std::vector<Mark>& marks,
            const Situation& now);
  // The black bars of a film, which come and go.
  void film(double dt, bool on);
  // The option of the desk at this point of the screen, or -1.
  int press(double x, double y) const;
  // Any other button: F, X, O for the way out, t to go to court, L
  // to pick another life, and x, g and c
  // on a card, to close it, to go ahead, and for a colour.
  // The buttons at the top right are of kind b, with the key that does the same.
  struct Hit {
    char kind;
    int index;
  };
  std::optional<Hit> hit(double x, double y) const;
  double under() const { return pushed ? lane.top + pushed : 0; } // what the police say at the top ends here
  // What is taken by the money, the dial with the signs, and the street.
  struct Rest {
    double left = 0, top = 0, right = 0, bottom = 0;
  } money, meter, street;

private:
  Chart chart;
  Orb orb;
  double bars = 0;
  Piece bar{1, 1, 0}, skip{90, 24, 4}, pain{240, 135, 0};
  Piece caption{400, 80}, ears{212, 70}, loud{212, 10, 0};
  Piece ring{200, 200}, needle{8, 90, 8}, cap{140, 140, 14}, sign{64, 64, 24}, lights{64, 70, 24}, wear{52, 89, 30}, purse{200, 60}, notice{400, 40, 30};
  Piece banner{400, 50}, alert{400, 44}, desk{520, 200}, help{600, 40, 20}, red{64, 1, 0}, blue{64, 1, 0}, black{1, 1, 0}, night{600, 84, 10}, pause{360, 166},
      go[2]{{150, 43}, {190, 43}};
  std::string message, last;
  double left = 0, shown = 0, seconds = 0;
  struct Spot {
    double x, y, w, h;
  };
  std::vector<Spot> spots; // of the desk's options
  std::optional<Spot> chancePlace;
  std::vector<std::pair<Spot, Hit>> hits;
  Piece prompt{400, 47}, second{400, 47}, date{300, 40}, letter{340, 120}, way{118, 39}, offer{390, 300}, close{36, 36};
  double over(const Situation& now) const { return now.over > 0 ? now.over : now.banner.empty() ? 0 : banner.h + 14; }
  void counter(double gap, const Situation& now);
  void speech(double top, const Situation& now);
  Piece tools{300, 57};
  double toolbar(double gap, const Situation& now); // how wide it is
  double pushed = 0;                                // what stands in the way of a text
  // Where messages at the top go: between the money and the buttons, or under
  // them in a window that is too narrow for that.
  struct Lane {
    double left = 0, right = 0, top = 0, middle = 0;
    double at(double w) const { return std::max(left, std::min(right - w, middle - w / 2)); }
  } lane;
  double taken = 0; // how wide the money slab is
  std::string sender, words;
  double reading = 0, arrived = 0;
  struct {
    std::string name, text;
    const char* color = "#5a6b80";
    double left = 0, shown = 0;
  } texted;
  Piece slip{420, 70};
  void slipIn(double top, double dt, const Situation& now);
  void letters(double dt, double gap, const Situation& now);
  // `side` is where the things next to the dial begin.
  void report(double gap, double side, const Situation& now);
};
