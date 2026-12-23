#pragma once
// Port of nova-server.js: the language model behind Ara, the police and
// everybody on the street. It thinks on a thread of its own, one question at a
// time, and the answers come back in update(), between two frames.
#include "minds.hpp"
#include <functional>
#include <memory>

struct Answer {
  std::vector<Call> calls;
  std::string say;
  int rate = 0;       // pieces of words per second
  bool failed = true; // no model, too busy, or it took too long
  bool leave = false; // the person walks off
};
using Turns = std::vector<std::pair<std::string, std::string>>; // what was asked, and the reply
class Thinking {
public:
  using Write = std::function<void(const std::string& soFar)>;
  using Done = std::function<void(const Answer&)>;
  Thinking();
  ~Thinking();
  void close(); // before the program ends
  // Opens the model in the background and reads Ara's instructions. The first
  // time that takes a while, so what was read is kept next to the model.
  void start(const std::string& model);
  bool possible() const; // there is a model and a processor for it
  bool ready() const;    // and it is awake

  // All of these return a number to stop them with.
  struct Question {
    std::string text, state, fact; // with a fact she words an answer the game already knows
    bool tell = false;             // she is the one who starts talking
    Turns turns;
  };
  int nova(Question q, Write write, Done done);
  struct Officer : phrase::Stop {
    Turns turns;
    bool ahead = false; // only read the conversation so far, while there is time
  };
  int officer(Officer q, Done done); // the first call is the decision, if there were options
  // How an answer was meant: panic, mistake, calm, joking or rude.
  int tone(std::string asked, std::string said, Done done);
  struct Stranger {
    std::string who, why, now, said;
    Turns turns;
  };
  int stranger(Stranger q, Done done);
  struct Chase {
    int mph, range;
    std::vector<std::string> available;
    std::string results;
  };
  int dispatch(Chase q, Done done);
  void stop(int question); // nobody wants to know any more
  void forget();           // all of them: the city they were asked in is gone
  void update();

private:
  struct Inside;
  std::unique_ptr<Inside> in;
};
extern Thinking thinking;
