// The voices of the game say things to the microphone, over a little noise, and
// what comes out has to mean the same. hearing <folder of the game> [folder for the sounds]
#include "../engine/ear.hpp"
#include "../engine/voice.hpp"
#include "../platform/platform.hpp"
#include "../src/intent.hpp"
#include "../src/microphone.hpp"
#include "../src/pronounce.hpp"
#include "../src/career.hpp"
#include "../src/world.hpp"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <random>
#include <thread>

static double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
// From 24 to 16 kHz: a soft low filter, then every one and a half samples.
static std::vector<float> slower(const std::vector<float>& in) {
  std::vector<float> out;
  for (double at = 0; at < double(in.size()); at += 1.5) {
    double v = 0, sum = 0;
    for (int i = std::max(0, int(at) - 24); i < std::min(int(in.size()), int(at) + 25); i++) {
      const double x = (i - at) * 0.6, w = (x ? std::sin(PI * x) / (PI * x) : 1) * (0.5 + 0.5 * std::cos(PI * (i - at) / 25));
      v += in[size_t(i)] * w, sum += w;
    }
    out.push_back(float(v / sum));
  }
  return out;
}
static std::string bare(const std::string& s) {
  std::string out;
  for (char c : s)
    if (std::isalnum(uint8_t(c)) || c == ' ') out += char(std::tolower(uint8_t(c)));
  return out;
}
static void save(const std::string& file, const std::vector<float>& s) { std::ofstream(file, std::ios::binary).write((const char*)s.data(), long(s.size() * 4)); }

int main(int count, char** list) {
  if (count < 2) return puts("hearing <folder of the game> [folder for the sounds]"), 2;
  const std::string home = list[1], library = home + "/node_modules/onnxruntime-node/bin/napi-v3/win32/x64/onnxruntime.dll", model = home + "/data/models/whisper-base.en";
  startWorld(Region::uk);
  startCareer();
  const std::string hint = Microphone::expected();
  int checks = 0, wrong = 0;
  try {
    double t = now();
    Ear ear(platform::function, library, model, 4);
    printf("opened in %.2f s\n", now() - t);
    Voice voice(platform::function, library, home + "/data/models/kokoro/onnx-community/Kokoro-82M-v1.0-ONNX/onnx/model.onnx", home + "/node_modules/kokoro-js/voices", 4);
    if (count > 2) { // for the original to look at
      std::ofstream out(std::string(list[2]) + "/hints.txt");
      for (const std::string& s : {" " + hint, std::string(" Ara, Lahore. It's 26,000 rupees; don't stop at \"Greggs\"?! 1,234 m (2 km) away -- OK...")}) {
        out << s << "\n";
        for (int64_t n : ear.tokens(s)) out << n << " ";
        out << "\n";
      }
    }
    const char *lines[] = {"Take me to the marina.",
                           "Turn left.",
                           "Stop.",
                           "Get out of the car.",
                           "Make it rain.",
                           "Find me a job.",
                           "Accelerate to forty miles per hour.",
                           "Drive to the airport.",
                           "Turn right, then stop.",
                           "What can I do in this city?",
                           "How far is it?",
                           "Walk ten steps.",
                           "Boost!",
                           "Make it night.",
                           "Take me to Eden Walk, bro.",
                           "Drive to the Crown Jewelers.",
                           "What's the best paid job?"},
               *who[] = {"af_heart", "bm_george", "am_michael", "bf_emma"};
    std::mt19937 dice(7);
    std::normal_distribution<float> hiss(0, 0.0008f);
    double thinking = 0;
    int n = 0;
    std::string heard;
    microphone.pretend = true;
    microphone.install(library, model);
    microphone.hint = hint;
    microphone.listen([&](const std::string& text) { heard = text; });
    for (const char* line : lines) {
      const char* v = who[n++ % 4];
      std::vector<float> sound = slower(voice.say(sounds(line, v[0] == 'b'), v, 1)), noisy(size_t(Ear::RATE) / 2, 0);
      for (float s : sound) noisy.push_back(s * 0.25f);
      noisy.resize(noisy.size() + size_t(Ear::RATE));
      for (float& s : noisy) s += hiss(dice);
      if (count > 2) save(std::string(list[2]) + "/" + std::to_string(n) + ".f32", noisy);
      heard.clear();
      microphone.heard.clear();
      microphone.pour(noisy.data(), int(noisy.size()));
      t = now();
      while (microphone.heard.empty() && now() - t < 20) {
        microphone.update(0.01, false);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
      }
      if (n > 1) thinking += now() - t;
      const auto want = speechOrder(line), got = speechOrder(heard);
      const bool same =
          bare(heard) == bare(line) || (want && got && want->mode == got->mode && want->side == got->side && want->destination == got->destination && want->count == got->count &&
                                        want->actions.size() == got->actions.size() && (want->mph == got->mph || (std::isnan(want->mph) && std::isnan(got->mph))));
      checks++, wrong += !same;
      printf("  %s %-40s %-40s %.2f s\n", same ? "ok   " : "WRONG", line, heard.c_str(), now() - t);
    }
    // Nothing but noise is not an order: hiss, a rumbling engine, a hum, a fan
    // that comes and goes, and knocks on the desk. Neither is Ara herself.
    for (int kind = 0; kind < 10; kind++) {
      std::vector<float> noise(size_t(Ear::RATE) * (kind % 2 ? 2 : 4));
      float low = 0;
      for (size_t i = 0; i < noise.size(); i++) {
        const float h = hiss(dice), at = float(i) / Ear::RATE;
        low += (h - low) * 0.05f;
        const int k = kind / 2;
        noise[i] = k == 0   ? h * 4
                   : k == 1 ? low * 60
                   : k == 2 ? h + 0.02f * std::sin(at * 880)
                   : k == 3 ? h * 6 * (1 + std::sin(at * 5))
                            : h + 40 * h * std::exp(-30 * std::fmod(at, 0.7f));
      }
      const std::string words = ear.hear(noise, hint);
      checks++, wrong += !words.empty();
      printf("  %s noise is nothing: %.2f \"%s\"\n", words.empty() ? "ok   " : "WRONG", ear.nobody, words.c_str());
    }
    for (const char* v : who) {
      ear.hear(slower(voice.say(sounds("Stop.", v[0] == 'b'), v, 1)), hint);
      printf("  \"Stop\" by %s: %.2f\n", v, ear.nobody);
    }
    heard.clear();
    const auto self = slower(voice.say(sounds("Turn left and stop at the lights.", false), "af_heart", 1));
    microphone.pour(self.data(), int(self.size()));
    for (int i = 0; i < 200; i++) microphone.update(0.01, true), std::this_thread::sleep_for(std::chrono::milliseconds(5));
    checks++, wrong += !heard.empty();
    printf("  %s does not listen while the game talks\n", heard.empty() ? "ok   " : "WRONG");
    microphone.stop();
    checks++, wrong += microphone.on();
    printf("%d checks, %d wrong, %.2f s to understand a sentence\n", checks, wrong, thinking / (n - 1));
  } catch (const std::exception& e) {
    return printf("WRONG %s\n", e.what()), 1;
  }
  return wrong > 0;
}
