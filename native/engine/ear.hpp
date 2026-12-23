// Turns speech into words: Whisper, a small neural network that listens.
#pragma once
#include "neural.hpp"
#include <unordered_map>

class Ear {
public:
  static constexpr int RATE = 16000;
  // The folder with the two halves of the model and its words.
  Ear(Neural::Find find, const std::string& library, const std::string& folder, int threads);
  // What somebody said, in at most twenty seconds or so. Empty when it was no
  // clear speech. The hint has names and words that are likely to come up.
  std::string hear(std::span<const float> samples, const std::string& hint);

  // The steps in between, for the tests. A picture of the sound is 80 rows of
  // 3000 columns: how loud each pitch is, a hundred times a second.
  static std::vector<float> picture(std::span<const float> samples);
  std::vector<int64_t> tokens(const std::string& text) const;
  std::string words(std::span<const int64_t> tokens) const;

  double nobody = 0; // how sure it was, the last time, that nobody said anything

private:
  Neural listener, writer;
  std::unordered_map<std::string, int64_t> numbers; // of every piece of a word
  std::vector<std::string> pieces;
  std::unordered_map<std::string, int> joins; // which two pieces belong together, best first
};
