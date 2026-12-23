#pragma once
// Port of voices.js and voice-server.js: everybody who talks, each with a voice
// of their own, and who may interrupt whom. Kokoro makes the sound on a thread
// of its own. Without it, lines still take as long as saying them would.
#include <functional>
#include <memory>
#include <string>
#include <vector>

class Voices {
public:
  Voices();
  ~Voices();
  void close(); // waits for whatever is still being made, before the program ends
  // The folder of the game's libraries and voices, and the model.
  void start(const std::string& library, const std::string& model, const std::string& voices);
  struct Line {
    bool more = false;                           // goes on with the line that is being spoken
    int variant = 0;                             // picks a voice from a crowd, so one person keeps theirs
    std::function<void(double seconds)> started; // with a guess of how long it takes
    std::function<void()> done;                  // when it has been spoken, or would have been
  };
  void speak(const std::string& text, const std::string& who, Line line);
  void speak(const std::string& text, const std::string& who = "nova") { speak(text, who, Line()); }
  // Switches one of them off in the middle of a sentence.
  void quiet(const std::string& who);
  void forget(); // everything at once, without telling anybody
  bool ready() const;
  bool busy() const;    // somebody is talking
  double heard() const; // seconds since somebody was, for the microphone
  void update(double dt, bool muted);

private:
  struct Inside;
  std::unique_ptr<Inside> in;
};
extern Voices voices;
// Words read out the way a person would say them.
std::string aloud(const std::string& text);
// A line in sentences, so the first one can play while the next is made.
std::vector<std::string> sentences(const std::string& text);
