// Lets Kokoro read a row of sounds and compares it with what the original
// game made of the same row. voice <folder of the game> <row.txt> <answer.f32>
#include "../engine/voice.hpp"
#include "../platform/platform.hpp"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>

static double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

int main(int count, char** list) {
  if (count < 4) return puts("voice <folder of the game> <row.txt> <answer.f32>"), 2;
  const std::string home = list[1];
  double t = now();
  Voice voice(platform::function, home + "/node_modules/onnxruntime-node/bin/napi-v3/win32/x64/onnxruntime.dll",
              home + "/data/models/kokoro/onnx-community/Kokoro-82M-v1.0-ONNX/onnx/model.onnx", home + "/node_modules/kokoro-js/voices", 4);
  printf("opened in %.2f s\n", now() - t);
  std::ifstream row(list[2]);
  std::string who;
  float speed;
  int n;
  row >> who >> speed >> n;
  std::vector<int> sounds(n);
  for (int& s : sounds) row >> s;
  sounds = {sounds.begin() + 1, sounds.end() - 1}; // the silence around it is added again
  std::ifstream file(list[3], std::ios::binary);
  const std::string raw(std::istreambuf_iterator<char>(file), {});
  std::vector<float> want((const float*)raw.data(), (const float*)(raw.data() + raw.size())), got;
  for (int i = 0; i < 5; i++) {
    t = now();
    got = voice.say(sounds, who, speed);
    t = now() - t;
  }
  double apart = 0, power = 0;
  for (size_t i = 0; i < std::min(want.size(), got.size()); i++) apart += std::pow(want[i] - got[i], 2), power += std::pow(want[i], 2);
  const double error = want.size() == got.size() ? std::sqrt(apart / power) : 1;
  double most = 0;
  for (float s : loud(got)) most = std::max<double>(most, std::fabs(s));
  printf("%.2f s of speech in %.2f s, %zu samples where %zu are right, %.4f%% off, loudest %.2f\n", got.size() / 24000., t, got.size(), want.size(), error * 100, most);
  bool refused = false;
  try {
    voice.say(sounds, "nobody", 1);
  } catch (const std::exception& e) {
    refused = true;
  }
  const bool good = error < 0.01 && most <= 0.971 && refused;
  puts(good ? "0 wrong" : "WRONG");
  return !good;
}
