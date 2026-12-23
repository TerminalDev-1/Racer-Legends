#include "voices.hpp"
#include "../engine/pattern.hpp"
#include "../engine/synth.hpp"
#include "../engine/voice.hpp"
#include "../platform/platform.hpp"
#include "pronounce.hpp"
#include <atomic>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <optional>
#include <thread>
#include <utility>

Voices voices;
struct Cast {
  std::vector<const char*> kokoro;
  double speed = 1, volume = 1;
};
static const std::map<std::string, Cast> casts{
    {"nova", {{"af_heart"}, 1.02}},
    {"officer", {{"bm_george"}}},
    {"judge", {{"bm_fable"}, 0.92}},
    {"clerk", {{"bf_isabella"}, 1.08}},
    {"guard", {{"am_fenrir"}, 0.95}},
    {"driver", {{"am_puck"}, 1.06}},
    {"stoppedMan", {{"am_michael", "am_puck", "bm_daniel", "am_fenrir", "bm_george", "am_echo", "bm_lewis", "am_liam"}, 1.04}},
    {"stoppedWoman", {{"bf_emma", "af_bella", "af_nicole", "bf_isabella", "af_sarah", "bf_alice", "af_kore", "bf_lily"}, 1.04}},
    {"medic", {{"af_sarah"}, 1.02}},
    {"anchor0", {{"bm_fable"}, 1.04, 0.75}},
    {"anchor1", {{"bf_emma"}, 1.04, 0.75}},
    {"anchor2", {{"am_echo"}, 1.06, 0.75}},
    {"dispatch", {{"af_nicole"}, 1.08}},
    {"smuggler", {{"am_onyx"}, 0.94}},
    {"brother", {{"am_michael"}, 1.02}},
};
std::string aloud(const std::string& text) {
  using namespace pattern;
  return replaceAll(replaceAll(replaceAll(replaceAll(text, " · ", ", "), "(\\d) m\\b", "$1 meters"), " km\\b", " kilometers"), " mph\\b", " miles an hour");
}
std::vector<std::string> sentences(const std::string& text) {
  std::vector<std::string> out;
  std::string part;
  for (size_t i = 0; i <= text.size(); i++) {
    const bool end = i == text.size();
    if (!end && !(text[i] == ' ' && (part.ends_with(".") || part.ends_with("!") || part.ends_with("?") || part.ends_with("…")))) {
      if (text[i] != ' ' || !part.empty()) part += text[i];
      continue;
    }
    if (part.empty()) continue;
    // Short bits ride along with the sentence next to them.
    if (!out.empty() && (out.back().size() < 14 || part.size() < 14))
      out.back() += " " + part;
    else
      out.push_back(part);
    part.clear();
  }
  return out;
}
// Twice as many samples, without the hiss of simply drawing lines between them.
static synth::SampleRef doubled(const std::vector<float>& in) {
  constexpr int REACH = 16;
  static const auto taps = [] {
    std::array<float, 2 * REACH> t{};
    double sum = 0;
    for (int i = 0; i < 2 * REACH; i++) {
      const double x = i - REACH + 0.5, w = 0.5 + 0.5 * std::cos(PI * x / REACH);
      sum += t[size_t(i)] = float(std::sin(PI * x) / (PI * x) * w);
    }
    for (float& v : t) v /= float(sum);
    return t;
  }();
  auto out = std::make_shared<synth::Sample>();
  auto& s = out->s[0];
  const int n = int(in.size());
  s.resize(size_t(n) * 2);
  for (int i = 0; i < n; i++) {
    s[size_t(i) * 2] = in[size_t(i)];
    float v = 0;
    for (int k = std::max(0, REACH - 1 - i); k < std::min(2 * REACH, n - i + REACH - 1); k++) v += taps[size_t(k)] * in[size_t(i + k - REACH + 1)];
    s[size_t(i) * 2 + 1] = v;
  }
  return out;
}

struct Voices::Inside {
  struct Clip {
    std::string text, voice;
    float speed;
    synth::SampleRef sound;
    std::atomic<int> state = 0; // 1 is ready, 2 went wrong, 3 is not needed any more
  };
  struct Spoken {
    std::vector<std::shared_ptr<Clip>> clips;
    size_t at = 0;
    double volume = 1, length = 0, patience = 0;
    Line line;
    bool begun = false;
  };
  struct Silent { // nobody can be heard, but the time passes
    double left;
    std::function<void()> done;
  };
  std::thread worker;
  std::mutex lock;
  std::condition_variable news;
  std::deque<std::shared_ptr<Clip>> work;
  std::atomic<bool> closing = false, up = false;
  std::string library, model, folder;

  std::deque<Spoken> queue;
  std::vector<Silent> silent;
  std::string holder;
  std::shared_ptr<synth::Player> player;
  std::shared_ptr<synth::Gain> gain;
  double playing = 0, since = 100;
  bool muted = false;

  void make() {
    std::unique_ptr<::Voice> voice;
    try {
      voice = std::make_unique<::Voice>(platform::function, library, model, folder, 3);
      up = true;
    } catch (const std::exception& e) {
      std::fprintf(stderr, "Voices: %s\n", e.what());
      return;
    }
    while (!closing) {
      std::shared_ptr<Clip> clip;
      {
        std::unique_lock hold(lock);
        news.wait(hold, [&] { return closing || !work.empty(); });
        if (closing) return;
        clip = work.front();
        work.pop_front();
      }
      if (clip->state) continue;
      try {
        clip->sound = doubled(loud(voice->say(sounds(clip->text, clip->voice[0] == 'b'), clip->voice, clip->speed)));
        clip->state = clip->sound->s[0].empty() ? 2 : 1;
      } catch (const std::exception& e) {
        std::fprintf(stderr, "Voices: %s\n", e.what());
        clip->state = 2;
      }
    }
  }
  void silence() {
    if (!gain) return;
    std::lock_guard hold(synth::mixer.lock);
    unplug(gain, synth::mixer.out);
    gain.reset(), player.reset();
  }
  void cancel(bool tell = true) {
    silence();
    auto all = std::exchange(queue, {});
    for (auto& s : all) {
      for (auto& c : s.clips) c->state = 3;
      if (tell && s.line.done) silent.push_back(Silent{0, s.line.done});
    }
  }
};
Voices::Voices() : in(std::make_unique<Inside>()) {}
Voices::~Voices() { close(); }
void Voices::close() {
  forget();
  {
    std::lock_guard hold(in->lock);
    in->closing = true;
  }
  in->news.notify_one();
  if (in->worker.joinable()) in->worker.join();
}
void Voices::start(const std::string& library, const std::string& model, const std::string& folder) {
  if (library.empty() || model.empty() || folder.empty() || in->worker.joinable()) return;
  in->library = library, in->model = model, in->folder = folder;
  in->worker = std::thread([this] { in->make(); });
}
bool Voices::ready() const { return in->up; }
bool Voices::busy() const { return !in->queue.empty(); }
double Voices::heard() const { return in->since; }
void Voices::speak(const std::string& text, const std::string& who, Line line) {
  const double length = 0.9 + double(text.size()) * 0.062;
  auto silent = [&] {
    if (line.started) line.started(length);
    in->silent.push_back({length, line.done});
  };
  if (in->muted || !in->up) return silent();
  const bool talking = busy(), waiting = in->queue.size() > 1;
  std::string& holder = in->holder;
  // The police talk over Ara. Ara waits until they are done.
  if (who == "nova") {
    if (!holder.empty() && holder != "nova" && talking) return silent();
    if (waiting && !line.more) in->cancel();
  } else if (who.starts_with("anchor")) {
    // The TV is never louder than somebody who is really there.
    if (!holder.starts_with("anchor") && talking) return silent();
    if (holder.starts_with("anchor")) in->cancel();
  } else if (holder.starts_with("anchor") || holder == "nova" || who == "officer" || who == "clerk" || who.starts_with("stopped"))
    in->cancel();
  holder = who;
  const auto found = casts.find(who);
  const Cast& cast = found == casts.end() ? casts.at("nova") : found->second;
  Inside::Spoken s;
  s.volume = cast.volume;
  s.length = length;
  s.patience = 9 + double(text.size()) * 0.14;
  s.line = std::move(line);
  std::lock_guard hold(in->lock);
  for (auto& part : sentences(aloud(text))) {
    auto clip = std::make_shared<Inside::Clip>();
    clip->text = part;
    clip->voice = cast.kokoro[size_t(std::abs(s.line.variant)) % cast.kokoro.size()];
    clip->speed = float(cast.speed);
    in->work.push_back(clip);
    s.clips.push_back(clip);
  }
  in->queue.push_back(std::move(s));
  in->news.notify_one();
}
void Voices::quiet(const std::string& who) {
  if (in->holder.starts_with(who)) in->cancel();
}
void Voices::forget() {
  in->cancel(false);
  in->silent.clear();
}
void Voices::update(double dt, bool muted) {
  in->muted = muted;
  in->since += dt;
  for (auto& s : in->silent) s.left -= dt;
  std::vector<std::function<void()>> over;
  std::erase_if(in->silent, [&](auto& s) {
    if (s.left > 0) return false;
    if (s.done) over.push_back(s.done);
    return true;
  });
  if (!in->queue.empty()) {
    auto& s = in->queue.front();
    if (in->player) {
      in->since = 0;
      {
        std::lock_guard hold(synth::mixer.lock);
        in->gain->gain = muted ? 0 : s.volume;
      }
      if ((in->playing -= dt) <= 0) in->silence(), s.at++;
    } else if (s.at >= s.clips.size() || (s.patience -= dt) < 0 || s.clips[s.at]->state == 2) {
      for (auto& c : s.clips) c->state = 3;
      if (s.line.done) over.push_back(s.line.done);
      in->queue.pop_front();
    } else if (s.clips[s.at]->state == 1) {
      const auto sound = s.clips[s.at]->sound;
      if (!std::exchange(s.begun, true) && s.line.started) s.line.started(s.length);
      in->playing = sound->seconds() + 0.05;
      s.patience = 9;
      in->player = std::make_shared<synth::Player>(sound, false);
      in->gain = std::make_shared<synth::Gain>(muted ? 0 : s.volume);
      std::lock_guard hold(synth::mixer.lock);
      in->player->from = synth::mixer.now();
      synth::plug(synth::plug(in->player, in->gain), synth::mixer.out);
    }
  }
  for (auto& done : over) done();
}
