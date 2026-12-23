#pragma once
// Port of pullover.js: runs a conversation with the police, at the window or in
// the interrogation room. It shows it, speaks it, listens, and asks the language
// model for the officer's words.
#include "../engine/story.hpp"
#include "dialog.hpp"
#include "interview.hpp"
#include "patrol.hpp"
#include "thinking.hpp"

struct Pullover {
  // What else the player hears: strike, paper, radio and radioOff.
  Pullover(Patrol& police, Dialog& panel, std::function<Facts()> facts, std::function<void(const std::string&)> cue);
  void begin(); // with whoever has just got to the window, or sat down
  void close();
  bool open() const; // somebody is talking
  // Counts game time, so pausing the game also pauses the officer.
  void tick(double dt);
  // Speech goes to the officer, apart from a few short orders. False when it was
  // not for them.
  bool hear(const std::string& text);
  void answer(const std::string& said);
  bool speaking = false; // the officer, at this moment

private:
  Patrol& police;
  Dialog& panel;
  std::function<Facts()> facts;
  std::function<void(const std::string&)> cue;
  int scene = 0; // which one of the police this is about
  std::optional<Interview> talk;
  Story story;
  Turns turns;
  std::string asked, queued, tone;
  double quiet = 0;
  int spoken = 0;       // lines so far
  bool waiting = false; // for the driver to answer
  // A question to the model that must not take too long.
  struct Patience {
    int question;
    double left;
    std::function<void()> give;
  };
  std::vector<std::shared_ptr<Patience>> patience;
  Answered<Answer> think(std::function<int(Thinking::Done)> ask, double seconds = 7);
  Answered<bool> say(std::string text, std::string who = "officer");
  Turns memory() const;
  void listen();
  Story greet();
  Story reply(std::string said);
  void settle(const std::string& action, const std::string& why, bool forgive);
};
