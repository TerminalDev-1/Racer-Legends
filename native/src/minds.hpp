#pragma once
// Port of minds.js: what each character knows, how they are asked something,
// and what makes a good answer. The language model reads all of it first.
#include <map>
#include <string>
#include <vector>

struct Tool {
  enum Kind { choice, number, text };
  struct Param {
    std::string name;
    Kind kind;
    std::vector<std::string> options;
  };
  std::string name;
  std::vector<Param> params;
};
struct Mind {
  std::string name, system, rest; // what it is told, and the tools and examples after that
  std::vector<Tool> tools;
  std::string prefix() const { return "<|im_start|>system\n" + system + rest; }
};
const Mind& mindOf(const std::string& name);

namespace phrase {
// With a fact from the game, Ara only finds the words for it.
std::string nova(const std::string& text, const std::string& now, const std::string& fact = "");
// Ara starts the conversation herself.
std::string tell(const std::string& now, const std::string& fact);
struct Stop {
  std::string open; // starts a new case, and stays empty for the rest of the talk
  std::string asked, said, note;
  std::vector<std::string> options;
};
std::string officer(const Stop& s);
std::string listener(const std::string& asked, const std::string& said);
// `said` is empty when they speak first.
std::string stranger(const std::string& who, const std::string& why, const std::string& now, const std::string& said);
std::string dispatch(int mph, int range, const std::vector<std::string>& available, const std::string& results);
}
struct Call {
  std::string name;
  std::map<std::string, std::string> args;
};
// Only calls to tools that exist, with values that are allowed.
struct Parsed {
  std::vector<Call> calls;
  std::string say;
};
Parsed parse(const Mind& mind, const std::string& output);
// Ara's words while they are still being written: everything up to the last
// finished word, and never more than three sentences.
std::string spoken(const std::string& raw, bool done = false);
int sentencesIn(const std::string& text);
// Every number and every place she mentions has to come from the game.
bool grounded(const std::string& say, const std::string& source);
// "Ask: ..." is a conversation starter. This is the question in it.
std::string question(const std::string& fact);
bool answers(const std::string& say, const std::string& fact, bool tell = false);
// The place on the map that is named in a text, or nothing.
std::string spotIn(const std::string& text);
