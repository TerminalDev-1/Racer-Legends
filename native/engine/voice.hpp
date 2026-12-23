// The voices of everybody in the game: Kokoro, a small neural voice model.
#pragma once
#include "neural.hpp"
#include <map>

class Voice {
public:
  static constexpr int RATE = 24000;
  Voice(Neural::Find find, const std::string& library, const std::string& model, const std::string& voices, int threads);

  // Reads out a row of sounds, numbered as in Kokoro's own list.
  std::vector<float> say(std::span<const int> sounds, const std::string& voice, float speed);
  // The number of a sound, or -1 when Kokoro has no such sound.
  static int sound(uint32_t letter);

private:
  Neural model;
  std::string folder;
  std::map<std::string, std::vector<float>> styles;
};

// Brings a line to the same loudness as every other one, without clipping.
std::vector<float> loud(std::span<const float> samples, double target = 0.2, double ceiling = 0.97, double rate = Voice::RATE);
