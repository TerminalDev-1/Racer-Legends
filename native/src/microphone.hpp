#pragma once
// Port of microphone.js, voice-input.js, the listening half of speech.js and
// whisper-server.js: waits until somebody says something, and has it turned
// into words on a thread of its own. The sound never leaves this program.
#include <functional>
#include <memory>
#include <string>
#include <vector>

// Cuts what the microphone hears into sentences. Blocks are 20 ms long. It
// keeps the soft start of a word, and once somebody speaks it takes less to go
// on than it took to begin.
struct Utterances {
  static constexpr int BLOCK = 320; // at 16 kHz
  bool assistant = false;           // Ara waits longer for the end of a question
  std::function<void()> started;
  std::function<void(std::vector<float>)> emit;
  void feed(const float* block);
  void finish();

private:
  std::vector<float> lead, clip;
  double floor = 0.001;
  int hot = 0, gap = 0, voiced = 0;
};

class Microphone {
public:
  Microphone();
  ~Microphone();
  void close(); // before the program ends
  // The folder of the game's libraries, and the one of the listening model.
  void install(const std::string& library, const std::string& model);
  bool possible() const;         // whether both of them are there
  std::string hint;              // names that are likely to come up
  static std::string expected(); // the ones of this country

  // Everything somebody says until it is switched off, or one question for Ara.
  void listen(std::function<void(const std::string&)> words);
  void ask(std::function<void(const std::string&)> words);
  void finish(); // that was all: do not wait for the silence
  void stop();
  bool on() const;     // in either of the two ways
  bool asking() const; // the question for Ara
  // `deaf` while the game itself is talking, so Ara never answers herself.
  void update(double dt, bool deaf);

  std::string status, heard; // what goes on, and the last thing that was understood
  double level = 0;          // from 0 to 1
  double left = 0;           // how long the last status stays when it is off
  // Sound from somewhere else, for the tests.
  void pour(const float* samples, int n);
  bool pretend = false;

private:
  struct Inside;
  std::unique_ptr<Inside> in;
  void begin(bool assistant, std::function<void(const std::string&)> words);
  void end(const std::string& message);
};
extern Microphone microphone;
