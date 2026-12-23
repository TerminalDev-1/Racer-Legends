// The voices of everybody in the game: Kokoro, a small neural voice model.
// ONNX Runtime does the sums, the same engine the original game installs. It
// is opened while the game runs, so without it the game is only silent.
#pragma once
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <vector>

class Voice {
public:
  static constexpr int RATE = 24000;
  // `find` gives a function out of a program library. Throws a
  // std::runtime_error with the reason when something is missing.
  using Find = void* (*)(const std::string& library, const char* name);
  Voice(Find find, const std::string& library, const std::string& model, const std::string& voices, int threads);
  ~Voice();
  Voice(const Voice&) = delete;
  Voice& operator=(const Voice&) = delete;

  // Reads out a row of sounds, numbered as in Kokoro's own list.
  std::vector<float> say(std::span<const int> sounds, const std::string& voice, float speed);
  // The number of a sound, or -1 when Kokoro has no such sound.
  static int sound(uint32_t letter);

private:
  template <int INDEX, class... Values>
  void call(Values... values);
  void check(void* status);
  const void* const* api = nullptr;
  void *world = nullptr, *settings = nullptr, *session = nullptr, *memory = nullptr;
  std::string folder;
  std::map<std::string, std::vector<float>> styles;
};

// Brings a line to the same loudness as every other one, without clipping.
std::vector<float> loud(std::span<const float> samples, double target = 0.2, double ceiling = 0.97, double rate = Voice::RATE);
