#include "microphone.hpp"
#include "../engine/ear.hpp"
#include "../engine/util.hpp"
#include "../platform/platform.hpp"
#include "navigation.hpp"
#include "career.hpp"
#include "world.hpp"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <mutex>
#include <thread>
#include <utility>

Microphone microphone;

void Utterances::finish() {
  std::vector<float> all = std::move(clip);
  const bool valid = voiced >= 6;
  clip.clear(), lead.clear();
  hot = gap = voiced = 0;
  if (valid && emit) emit(std::move(all));
}
void Utterances::feed(const float* block) {
  double sum = 0;
  for (int i = 0; i < BLOCK; i++) sum += double(block[i]) * block[i];
  const double level = std::sqrt(sum / BLOCK);
  if (clip.empty()) {
    lead.insert(lead.end(), block, block + BLOCK);
    if (lead.size() > 15 * size_t(BLOCK)) lead.erase(lead.begin(), lead.begin() + BLOCK);
    hot = level > std::max(0.0026, floor * 2.7) ? hot + 1 : 0;
    if (!hot) floor += 0.06 * (std::min(level, 0.02) - floor);
    if (hot >= 2) {
      clip = std::exchange(lead, {});
      voiced = hot;
      if (started) started();
    }
    return;
  }
  clip.insert(clip.end(), block, block + BLOCK);
  if (level > std::max(0.0018, floor * 1.65))
    gap = 0, voiced++;
  else
    gap++;
  // One-word orders close fast. Longer sentences survive a pause to think.
  if (gap >= (assistant ? 45 : voiced < 35 ? 24 : 34) || clip.size() >= 900 * size_t(BLOCK)) finish();
}

struct Microphone::Inside {
  std::string library, folder;
  // From the thread of the microphone.
  std::mutex door;
  std::vector<float> fresh;
  // The other thread, which listens.
  struct Clip {
    int id;
    std::vector<float> sound;
    std::string hint, text;
  };
  std::thread worker;
  std::mutex lock;
  std::condition_variable news;
  std::deque<Clip> work, ready;
  std::atomic<bool> closing = false, up = false, broken = false;

  Utterances gate;
  std::function<void(const std::string&)> words;
  bool on = false, assistant = false, recording = false;
  int session = 0, pending = 0, blocks = 0;
  double waiting = 0; // until it gives up on hearing anything
  // Everything below 90 Hz is rumble: a filter with two samples of memory.
  double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
  void clean(std::vector<float>& s) {
    static constexpr double w = 2 * PI * 90 / Ear::RATE;
    static const double alpha = std::sin(w) / std::sqrt(2.), c = std::cos(w), a0 = 1 + alpha;
    for (float& v : s) {
      const double x = v, y = ((1 + c) / 2 * (x + x2) - (1 + c) * x1 + 2 * c * y1 - (1 - alpha) * y2) / a0;
      x2 = x1, x1 = x, y2 = y1, y1 = y;
      v = float(y);
    }
  }
  void hear() {
    std::unique_ptr<Ear> ear;
    try {
      ear = std::make_unique<Ear>(platform::function, library, folder, 4);
      up = true;
    } catch (const std::exception& e) {
      std::fprintf(stderr, "Hearing: %s\n", e.what());
      broken = true;
      return;
    }
    while (!closing) {
      Clip clip;
      {
        std::unique_lock hold(lock);
        news.wait(hold, [&] { return closing || !work.empty(); });
        if (closing) return;
        clip = std::move(work.front());
        work.pop_front();
      }
      try {
        clip.text = ear->hear(clip.sound, clip.hint);
      } catch (const std::exception& e) {
        std::fprintf(stderr, "Hearing: %s\n", e.what());
      }
      std::lock_guard hold(lock);
      ready.push_back(std::move(clip));
    }
  }
};
Microphone::Microphone() : in(std::make_unique<Inside>()) {}
std::string Microphone::expected() {
  std::string out = std::string("Ara, ") + world->city + ". Drive to the marina. Get out. Turn left. Boost. Accelerate to 40. Make it rain. Stop";
  for (auto& p : places) out += ". " + p.name;
  for (auto& v : venues) out += ". " + std::string(v.name);
  return out + ".";
}
Microphone::~Microphone() { close(); }
void Microphone::close() {
  if (in->on && !pretend) platform::stopMicrophone();
  {
    std::lock_guard hold(in->lock);
    in->closing = true;
  }
  in->news.notify_one();
  if (in->worker.joinable()) in->worker.join();
}
void Microphone::install(const std::string& library, const std::string& model) { in->library = library, in->folder = model; }
bool Microphone::possible() const { return !in->library.empty() && !in->folder.empty(); }
bool Microphone::on() const { return in->on; }
bool Microphone::asking() const { return in->on && in->assistant; }
void Microphone::listen(std::function<void(const std::string&)> words) { begin(false, std::move(words)); }
void Microphone::ask(std::function<void(const std::string&)> words) { begin(true, std::move(words)); }
void Microphone::pour(const float* samples, int n) {
  std::lock_guard hold(in->door);
  in->fresh.insert(in->fresh.end(), samples, samples + n);
}
void Microphone::begin(bool assistant, std::function<void(const std::string&)> words) {
  if (in->on) end("");
  heard.clear();
  if (!possible()) {
    status = "The listening model is not installed", left = 5;
    return;
  }
  if (!in->worker.joinable()) in->worker = std::thread([this] { in->hear(); });
  in->on = true, in->assistant = assistant, in->words = std::move(words);
  in->recording = false, in->pending = 0, in->blocks = 0, in->session++;
  in->waiting = assistant ? 16 : INF;
  in->x1 = in->x2 = in->y1 = in->y2 = 0;
  in->gate = {};
  in->gate.assistant = assistant;
  in->gate.started = [this] {
    in->recording = true, in->waiting = INF;
    status = "Hearing you…";
  };
  in->gate.emit = [this](std::vector<float> sound) {
    in->recording = false;
    if (in->assistant && in->pending) return;
    if (in->pending >= 2) {
      heard = "Busy · say that again";
      return;
    }
    in->pending++, in->waiting = INF;
    status = "One moment…";
    std::lock_guard hold(in->lock);
    in->work.push_back({in->session, std::move(sound), hint, ""});
    in->news.notify_one();
  };
  status = "Starting…";
  if (!assistant) heard = "Audio stays on this device";
  {
    std::lock_guard hold(in->door);
    in->fresh.clear();
  }
  if (!pretend) platform::startMicrophone([this](const float* samples, int n) { pour(samples, n); });
}
void Microphone::end(const std::string& message) {
  if (in->on && !pretend) platform::stopMicrophone();
  in->on = in->recording = false;
  in->session++;
  level = 0;
  status = message, left = message.empty() ? 0 : 5;
}
void Microphone::stop() { end(""); }
void Microphone::finish() {
  if (!in->on) return;
  if (in->recording) in->gate.finish();
  if (!in->pending) end("");
}
void Microphone::update(double dt, bool deaf) {
  if (!in->on) {
    if (left > 0 && (left -= dt) <= 0) status.clear(), heard.clear();
    return;
  }
  if (in->broken) return end("The listening model does not work");
  if (!pretend) {
    const auto state = platform::microphone();
    if (state == platform::Mic::blocked) return end("Windows blocks the microphone");
    if (state == platform::Mic::missing) return end("No microphone found");
  }
  std::vector<float> now;
  {
    std::lock_guard hold(in->door);
    const size_t n = in->fresh.size() / Utterances::BLOCK * Utterances::BLOCK;
    now.assign(in->fresh.begin(), in->fresh.begin() + long(n));
    in->fresh.erase(in->fresh.begin(), in->fresh.begin() + long(n));
  }
  in->clean(now);
  double peak = 0;
  for (size_t i = 0; i < now.size() && in->on; i += Utterances::BLOCK) {
    in->blocks++;
    if (deaf || (in->assistant && in->pending)) continue;
    in->gate.feed(&now[i]);
    for (size_t k = 0; k < Utterances::BLOCK; k++) peak = std::max(peak, std::fabs(double(now[i + k])));
  }
  if (!now.empty()) level = std::max(std::min(1., peak * 3.5), level * std::exp(-dt * 9));
  const char* ready = in->assistant ? "Listening…" : "Listening";
  if (in->blocks > 5 && in->up && heard == "Audio stays on this device") heard = "Say “take me to the marina”";
  if (in->blocks > 5 && in->up && !in->recording && !in->pending) status = deaf ? "Wait a moment…" : ready;
  if ((in->waiting -= dt) < 0) return end("No speech heard");
  while (in->on) {
    Inside::Clip done;
    {
      std::lock_guard hold(in->lock);
      if (in->ready.empty()) break;
      done = std::move(in->ready.front());
      in->ready.pop_front();
    }
    if (done.id != in->session) continue; // it was switched off since then
    in->pending--;
    // What is said may well switch it off, or start another question.
    const auto words = in->words;
    if (in->assistant) {
      end(done.text.empty() ? "No clear speech" : "");
      if (!done.text.empty()) words(done.text);
      return;
    }
    heard = done.text.empty() ? "No clear speech · say it again" : done.text;
    if (!done.text.empty()) words(done.text);
  }
}
