#pragma once
// Port of gossip.js. Texts from people in town, about one thing: Anthropic's
// December 2026 AI research safeguards. The first arrives a few seconds into the
// game, the rest every minute or two.
#include "../engine/util.hpp"
#include <functional>
#include <map>
#include <string>
#include <vector>

struct Gossip {
  struct Text {
    std::string from, text; // `from` is empty for the player's own
    int at = 0;             // the order of every text ever
  };
  struct Contact {
    const char *name, *color;
  };
  struct Comeback {
    const char *id, *text;
    std::vector<const char*> back;
  };
  struct Row {
    std::string name;
    const Text* last;
    bool unread;
    const char* color;
  };
  // Seconds between two conversations, and the same in Anthropic mode.
  static constexpr double GAP[2] = {75, 150}, FAST[2] = {18, 32};
  static const std::vector<Contact> contacts;
  static const std::vector<Comeback> replies;
  static const char* colorOf(const std::string& name);
  explicit Gossip(const double (&gap)[2]);
  std::function<void(const std::string& name, const std::string& text)> heard = [](auto&, auto&) {}; // somebody wrote
  std::function<double()> random = util::random;
  std::map<std::string, std::vector<Text>> threads;
  int edits = 0; // goes up whenever there is something new to see
  void update(double dt);
  // Your answer, and theirs a moment later.
  bool reply(const std::string& name, const std::string& id);
  void read(const std::string& name);
  // Conversations, most recent first.
  std::vector<Row> inbox() const;
  std::string typing() const { return !queue.empty() && queue[0].wait < 1.2 ? queue[0].name : ""; }
  bool idle() const { return queue.empty(); }

private:
  struct Waiting {
    std::string name, text;
    double wait;
  };
  const double* gap;
  std::map<std::string, bool> unread;
  std::vector<Waiting> queue;
  size_t next = 0;
  double t = 0, due = 4;
  int stamp = 0;
  void start();
  void save() const;
  void post(const std::string& name, const std::string& from, const std::string& text);
};
