#pragma once
// Port of trial.js: a day in court. Every count has evidence, and every piece of
// evidence has exactly one thing wrong with it. Whoever listens and argues that
// point is acquitted on that count, and any other argument is not enough. Nothing
// in here is left to luck.
#include "patrol.hpp"

struct Proof {
  std::string says, gap, hint, argument, rebuttal, doubt, standing, direction;
  struct Weak {
    std::string option, argument, counter;
  };
  std::vector<Weak> weak;
};
struct Trial {
  // What it is about, and what the interrogation added to it.
  struct About {
    std::vector<Casebook::Count> charges;
    double amount = 0;
    int nights = 1;
    std::string record;
    int number = 0; // of the trial
  };
  explicit Trial(const About& about);
  struct Count {
    std::string kind, name, evidence, answer;
    int times;
    double paid;
    const Proof* proof;
    std::vector<std::string> options;
    bool pleaded = false, guilty = false; // pleaded: guilty, by their own words
  };
  std::vector<Count> counts;
  size_t at = 0;
  bool minor;     // only traffic: one judge decides, and nobody goes to prison
  int manner = 0; // a night less for remorse, more for contempt
  Count& count() { return counts[at]; }
  void plead(bool guilty);
  bool argue(const std::string& text);
  struct Exchange {
    std::string defender, prosecutor, judge;
  };
  Exchange exchange() const;
  bool next() { return ++at < counts.size(); }
  void speak(const std::string& tone); // last words: "sorry", "silent" or "insult"
  Patrol::Sentence sentence() const;
  std::string remark() const;

private:
  About about;
  int convicted() const;
};
// Which of the answers on offer somebody meant, said in their own words. Empty
// when it was none of them.
std::string closest(const std::string& said, const std::vector<std::string>& options);
std::string plea(const std::string& said);
std::string mannerOf(const std::string& said);
