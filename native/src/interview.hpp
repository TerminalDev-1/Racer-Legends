#pragma once
// Port of interview.js: a police interview as a real conversation. A list of
// questions, answers that get checked against what the game knows, follow-ups,
// and a limit to how much the officer will take. The language model writes the
// reactions. Everything that decides the outcome happens here, so it is always
// fair and never random.
#include "facts.hpp"
#include <deque>
#include <functional>

// What somebody said, and how it came across.
struct Reply {
  std::string said, low; // as it was said, and without capitals
  bool silent = false, threat = false, rude = false, curse = false, panic = false, mistake = false, unsure = false, truth = false, sorry = false, polite = false, lawyer = false,
       refuse = false, asks = false, yes = false, no = false;
  bool has(const char* p) const;
  // The words alone do not settle how the driver means it.
  bool unclear() const;
};
Reply read(const std::string& raw);
std::optional<int> spokenNumber(const std::string& said);

enum class Sense { plain, vague, admit, truth, lie, odd, confess, deny };
struct Judgement {
  Sense sense = Sense::plain;
  std::string line, follow;
};
struct Question {
  std::function<std::string(const Facts&)> ask, press, soft; // soft: for somebody who is shaken
  std::function<std::vector<std::string>(const Facts&)> chips;
  std::function<Judgement(const Reply&, const Facts&)> judge;
  bool lookup = false; // the officer checks the answer on the computer
};
const Question& questionOn(const std::string& topic);

struct Interview {
  enum class Place { road, cell };
  Interview(Facts facts, Place place = Place::road);
  Facts facts;
  Place place;
  int strikes = 0, lies = 0, curses = 0, refusals = 0, count = 0, pressed = 0, insults = 0, honesty = 0, sincere = 0;
  bool apologised = false, confessed = false, denied = false;
  std::string topic;
  std::vector<std::string> asked;
  std::deque<std::string> plan;
  struct Beat {
    Reply a;
    std::string mood = "plain", line, ending, next, evidence, note;
    std::vector<std::string> lines; // what an officer says without the model
    bool lookup = false, again = false;
  };
  std::string summary() const; // the model reads this at the start of every case
  std::string open();
  std::vector<std::string> chips() const;
  // Take an answer and work out how the officer responds to it. `tone` is what
  // the language model heard in it. It can only speak for the driver.
  Beat hear(const std::string& raw, const std::string& tone = "");
  // The driver is scared, or sorry, or made a mistake, and has been straight
  // about it. That changes how the officer asks and how the talk ends.
  bool gentle() const { return sincere > 0 && !lies && !insults; }
  static std::string fallback(const Beat& beat);
  // At the end of the talk at the window.
  std::vector<std::string> options() const;
  bool forgives() const; // an honest mistake costs nothing at all
  std::string kindly() const;
  std::string charge() const;
  // At the end of the one in the cell.
  int sentence(bool quick = false) const;
  std::string summons() const;
  struct Bill {
    double amount;
    int nights;
    std::string say;
  };
  Bill verdict() const;

private:
  bool mercy() const;
  std::string next();
  void follow(Beat& beat, const Judgement& result);
  void settle(Beat& beat);
  std::string note(const Beat& beat) const;
};

std::string comeback(const std::string& said, int count, bool threat = false);
// A small model makes its point first and then rambles. Keep the point.
std::string brief(const std::string& line, int sentences = 1);
// Anything the model writes has to pass this before it is spoken.
bool fits(const std::string& line, const std::string& mood, const std::string& said = "", bool chased = false);
// A closing line has to match what actually happens.
bool closes(const std::string& action, const std::string& line);

namespace endings {
std::string arrest(const std::string& why, bool onFoot);
std::string decide(const std::string& action);
std::string rights();
extern const char *crash, *lawyer, *counsel, *courtStrikes, *cellStrikes;
}
