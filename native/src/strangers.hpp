#pragma once
// Port of strangers.js: people who come up to the player on foot and talk. Every
// so often somebody walking past has a reason to stop: they are lost, like the
// jacket, saw the car, heard about the police. They walk over, say it, and then
// it is a real conversation: the player answers by voice, by typing or with a
// button, and the language model answers in character. Without it they answer
// from street.cpp. Walk off, say goodbye or turn nasty, and they go back to
// their route.
#include "crowd.hpp"
#include "dialog.hpp"
#include "explore.hpp"
#include "street.hpp"
#include "thinking.hpp"
#include <set>

struct Strangers {
  Strangers(Crowd& crowd, std::function<Around()> facts, std::function<bool(const Walker&)> free);
  Dialog panel;
  bool open() const { return bool(talk); }
  // Somebody the player stopped with F gets a conversation too.
  void start(const Crowd::Passer& who, const std::string& opener);
  void close();
  // Where whoever is talking to the player stands, for the camera.
  std::optional<P> meeting() const;
  // Everything said out loud goes to whoever is talking to the player.
  bool hear(const std::string& text);
  void tick(double dt, Walker* w);
  void soon() { wait = 0; } // for tests: send somebody over now

private:
  friend struct Passenger;
  Crowd& crowd;
  std::function<Around()> facts;
  std::function<bool(const Walker&)> free;
  struct Talk { // the conversation going on now
    Crowd::Passer who;
    Persona me;
    std::string why, reason, queued;
    Turns turns;
    int turn = 0, question = 0;
    bool busy = true, leaving = false;
    double quiet = 0;
  };
  std::shared_ptr<Talk> talk;
  struct Coming { // somebody on the way over
    Crowd::Passer who;
    const Reason* plan;
  };
  std::optional<Coming> coming;
  double wait;       // seconds until somebody might come over
  std::set<int> met; // nobody comes over twice

  static std::string now(const Around& c);
  void begin(const Crowd::Passer& who, const std::string& opener, const std::string& why, const std::string& reason, std::vector<std::string> choices);
  void voice(const std::string& text, std::function<void()> then);
  void ready();
  void answer(const std::string& said);
  void respond(const std::string& said, const Retort& out);
  void part(const std::string& text);
};
