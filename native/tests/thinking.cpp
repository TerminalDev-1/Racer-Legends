// Talks to Ara, an officer and somebody on the street with the real model, and
// lets Ara say something out loud. thinking <folder of the game> [voice.f32]
#include "../platform/platform.hpp"
#include "../src/navigation.hpp"
#include "../src/thinking.hpp"
#include "../src/voices.hpp"
#include "../src/world.hpp"
#include "../engine/synth.hpp"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <thread>

static double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static int wrong = 0;
static void check(bool good, const char* what) {
  if (!good) wrong++, std::printf("  WRONG: %s\n", what);
}
static std::optional<Answer> got;
static std::string soFar;
static int writes = 0;
static double first = 0, began = 0;
static const Answer& wait() {
  while (!got) {
    thinking.update();
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  return *got;
}
static void begin() { got.reset(), soFar.clear(), writes = 0, first = 0, began = now(); }
static auto done = [](const Answer& a) { got = a; };
static auto write = [](const std::string& s) { soFar = s, writes++, first = first ? first : now() - began; };
static std::string show(const Answer& a) {
  std::string out;
  for (auto& c : a.calls) {
    out += c.name + "(";
    for (auto& [k, v] : c.args) out += k + " " + v;
    out += ") ";
  }
  return out + a.say;
}
int main(int argc, char** argv) {
  if (argc < 2) return puts("thinking <folder of the game> [voice.f32]"), 2;
  const std::string home = argv[1];
  double t = now();
  thinking.start(home + "/data/models/LFM3-1.7B-QAD-Q4_0.gguf");
  voices.start(home + "/node_modules/onnxruntime-node/bin/napi-v3/win32/x64/onnxruntime.dll", home + "/data/models/kokoro/onnx-community/Kokoro-82M-v1.0-ONNX/onnx/model.onnx",
               home + "/node_modules/kokoro-js/voices");
  while (!thinking.ready() && thinking.possible()) std::this_thread::sleep_for(std::chrono::milliseconds(5));
  std::printf("awake in %.2f s\n", now() - t);
  const std::string parked = "Kingston upon Thames, United Kingdom, in the Legend R1, parked, 10:26, sunny, £120, no job, no trip",
                    rolling = "Kingston upon Thames, United Kingdom, in the Legend R1, 43 mph, 21:10, clear, £35, job Teller, driving to Marina, 420 m left";
  // What she should do about a request, and how the names of it may start.
  struct Case {
    const char *text, *state, *tool, *value;
  };
  int missed = 0; // it rolls dice, in the original as well, so one of them may go wrong
  for (const Case& c : {Case{"i'm hungry, get me some apples", parked.c_str(), "drive_to", "Fresh Market"}, Case{"can you make it rain a bit", parked.c_str(), "set_sky", "rain"},
                        Case{"my wallet is empty, i need a job that pays well", parked.c_str(), "find_job", "best pay"},
                        Case{"i could use a coffee", rolling.c_str(), "drive_to", "Station Coffee"}, Case{"i need to get out of the car", rolling.c_str(), "car", "get out"},
                        Case{"take me to the pier and make it night", rolling.c_str(), "drive_to", "North Pier"}, Case{"how are you today", parked.c_str(), "", ""}}) {
    begin();
    thinking.nova({c.text, c.state, "", false, {}}, write, done);
    const Answer& a = wait();
    std::printf("%4.1f s, first word %4.1f s, %2d/s  %s -> %s\n", now() - began, first, a.rate, c.text, show(a).c_str());
    check(!a.failed, "no answer");
    if (*c.tool)
      missed += !util::some(a.calls, [&](auto& call) { return call.name == c.tool && call.args.begin()->second == c.value; });
    else
      check(a.calls.empty() && !a.say.empty() && a.say.starts_with(soFar), "no words, or others than were shown");
  }
  check(missed < 2, "too many wrong tools");
  begin();
  thinking.nova({"", "10:26, sunny", "North Bank is looking for a Teller. The shift pays £95 and is 310 m away.", true, {}}, write, done);
  wait();
  std::printf("%4.1f s  %s\n", now() - began, show(*got).c_str());
  check(got->say.find("Teller") != std::string::npos, "the job is not named");
  // A conversation goes on where it was.
  Turns turns{{phrase::nova("my dog is called Biscuit", parked), "Biscuit. Now that is a dog with a plan."}};
  begin();
  thinking.nova({"what's my dog called again", parked, "", false, turns}, write, done);
  wait();
  std::printf("%4.1f s  %s\n", now() - began, show(*got).c_str());
  check(got->say.find("Biscuit") != std::string::npos, "forgot the conversation");
  // Small talk makes room for a question.
  begin();
  bool gone = false;
  thinking.nova({"", parked, "It is raining in town.", true, {}}, {}, [&](const Answer& a) { gone = a.failed; });
  thinking.nova({"thanks", parked, "", false, {}}, write, done);
  wait();
  std::printf("%4.1f s  %s\n", now() - began, show(*got).c_str());
  check(gone && !got->failed, "small talk did not make room");
  // And nobody hears from a question that was stopped.
  bool heard = false;
  thinking.stop(thinking.nova({"tell me a very long story", parked, "", false, {}}, [&](auto&) { heard = true; }, [&](auto&) { heard = true; }));
  begin();
  phrase::Stop stop{"Roadside, at the driver's window. Stopped for: Speeding.",
                    "You were moving pretty quick back there. Everything okay?",
                    "sorry officer, i was late for work",
                    "That was an ordinary answer. Acknowledge it in a few dry words.",
                    {}};
  thinking.officer({stop, {}, false}, done);
  wait();
  std::printf("%4.1f s  officer: %s\n", now() - began, show(*got).c_str());
  check(!heard, "a stopped question was answered");
  check(!got->say.empty() && got->calls.empty(), "the officer said nothing");
  begin();
  stop = {"", "Ever been pulled over before?", "never", "The talk is over.", {"let_go", "give_warning"}};
  thinking.officer({stop, {}, false}, done);
  wait();
  std::printf("%4.1f s  officer: %s\n", now() - began, show(*got).c_str());
  check(!got->calls.empty(), "the officer did not decide");
  begin();
  thinking.tone("Why didn't you stop for us?", "i was so scared, i froze", done);
  wait();
  std::printf("%4.1f s  tone: %s\n", now() - began, show(*got).c_str());
  check(got->say == "panic", "another tone");
  begin();
  thinking.stranger({"Leah, a barista, sarcastic", "moan about the weather", "Kingston upon Thames, 08:30, fog", "leave me alone, idiot", {}}, done);
  wait();
  std::printf("%4.1f s  stranger: %s\n", now() - began, show(*got).c_str());
  check(!got->say.empty(), "she said nothing");
  begin();
  thinking.dispatch({48, 8, {"pit_maneuver", "box_in"}, "pit_maneuver 0 of 2 worked, box_in 1 of 1 worked"}, done);
  wait();
  std::printf("%4.1f s  dispatch: %s\n", now() - began, show(*got).c_str());
  check(!got->calls.empty(), "no tactic");

  // Two sentences, one after the other, and somebody with a badge.
  t = now();
  while (!voices.ready() && now() - t < 20) std::this_thread::sleep_for(std::chrono::milliseconds(20));
  check(voices.ready(), "there is no voice");
  std::vector<float> sound;
  bool over = false, cut = false;
  auto listen = [&](double most, const std::function<bool()>& until) {
    std::vector<float> part(960);
    for (double at = now(), next = at; now() - at < most && !until(); next += 0.01) {
      voices.update(0.01, false);
      synth::mixer.render(part.data(), 480);
      for (int i = 0; i < 480; i++) sound.push_back(part[size_t(i) * 2]);
      std::this_thread::sleep_for(std::chrono::duration<double>(std::max(0., next - now())));
    }
  };
  t = now();
  voices.speak("You're on the way to the Marina. 420 m to go, about 30 seconds.", "nova", {.done = [&] { over = true; }});
  listen(20, [&] { return over; });
  double loudest = 0, power = 0;
  for (float v : sound) loudest = std::max(loudest, double(std::abs(v))), power += v * v;
  std::printf("%4.1f s to say two sentences, loudest %.2f, %.3f on average\n", now() - t, loudest, std::sqrt(power / double(sound.size())));
  check(over && loudest > 0.3 && loudest <= 1.05 && std::sqrt(power / double(sound.size())) > 0.02, "nothing to hear");
  voices.speak("And another thing, this one is quite long and nobody will ever hear the end of it.", "nova", {.done = [&] { cut = true; }});
  listen(1.5, [] { return false; });
  over = false;
  voices.speak("Licence, please.", "officer", {.done = [&] { over = true; }});
  listen(0.2, [] { return false; });
  check(cut, "the police could not interrupt her");
  listen(8, [&] { return over; });
  check(over, "the officer never finished");
  if (argc > 2) std::ofstream(argv[2], std::ios::binary).write((const char*)sound.data(), std::streamsize(sound.size() * 4));
  std::printf("%d wrong\n", wrong);
  return wrong != 0;
}
