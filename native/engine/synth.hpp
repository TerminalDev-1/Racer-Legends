#pragma once
// Makes sound out of nothing: tones, noise, filters and echoes that are plugged
// into each other like cables. There are no recordings anywhere in the game.
//
// The speakers ask for sound from a thread of their own, so whoever changes
// something here holds the mixer's lock.
#include "util.hpp"
#include <memory>
#include <mutex>

namespace synth {
constexpr int RATE = 48000, BLOCK = 128;
// A number that can move over time, on the clock of the mixer.
struct Param {
  Param(double v = 0) : value(v) {}
  void operator=(double v) { events.clear(), value = v; }
  void set(double v, double t) { events.push_back({Kind::set, v, t}); }
  void ramp(double v, double t) { events.push_back({Kind::ramp, v, t}); } // arrives at that time, exponentially
  // Starts then, and never quite arrives. While nobody listens the clock stands
  // still, and only the last wish counts.
  void follow(double v, double t, double slow) {
    if (!events.empty() && events.back().kind == Kind::follow && events.back().t >= t) events.pop_back();
    events.push_back({Kind::follow, v, t, slow});
  }
  void curve(std::vector<float> shape, double t, double length) { events.push_back({Kind::curve, 0, t, length, std::move(shape)}); }
  double at(double t);

private:
  enum class Kind { set, ramp, follow, curve };
  struct Event {
    Kind kind;
    double v, t, span = 0;
    std::vector<float> shape = {};
    bool on = false;
  };
  double value, from = 0, since = 0;
  std::vector<Event> events;
};
struct Signal {
  int channels = 1; // 0 is silence
  float s[2][BLOCK];
};
struct Node;
using Ref = std::shared_ptr<Node>;
struct Node {
  virtual ~Node() = default;
  std::vector<Ref> inputs;
  // Something that is only played once goes away when it is over.
  bool passing = false;
  virtual bool over(double) const { return passing && inputs.empty(); }
  const Signal& pull(int64_t block);

protected:
  virtual void run(Signal& io, double t) = 0; // the sum of the inputs, to be changed
private:
  int64_t done = -1;
  Signal out;
};
// Plugs `from` into `to`, and returns `to`.
template <class N>
const std::shared_ptr<N>& plug(const Ref& from, const std::shared_ptr<N>& to) {
  to->inputs.push_back(from);
  return to;
}
void unplug(const Ref& from, const Ref& to);

struct Gain : Node {
  Param gain;
  explicit Gain(double v = 1) : gain(v) {}
  void run(Signal& io, double t) override;
};
struct Filter : Node {
  enum class Kind { low, high, band, peak } kind;
  Param frequency;
  double q, boost;
  Filter(Kind kind, double frequency, double q = 1, double boost = 0) : kind(kind), frequency(frequency), q(q), boost(boost) {}
  void run(Signal& io, double t) override;

private:
  double x1[2] = {}, x2[2] = {}, y1[2] = {}, y2[2] = {}, was = -1, b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
  void tune(double f);
};
struct Panner : Node { // -1 is left, 1 is right
  Param pan;
  explicit Panner(double v = 0) : pan(v) {}
  void run(Signal& io, double t) override;
};
struct Delay : Node {
  explicit Delay(double seconds) : line{std::vector<float>(size_t(seconds * RATE)), std::vector<float>(size_t(seconds * RATE))} {}
  void run(Signal& io, double t) override;

private:
  std::vector<float> line[2];
  size_t at = 0;
};
// Turns loud parts down, so that a crash next to a siren does not crackle.
struct Limiter : Node {
  double threshold, ratio;
  Limiter(double threshold, double ratio) : threshold(threshold), ratio(ratio) {}
  void run(Signal& io, double t) override;

private:
  double curve(double db) const;
  double held = 0; // how much it turns down right now, in dB
  float line[2][288] = {};
  int at = 0;
};
struct Softener : Node { // rounds off whatever is too loud
  void run(Signal& io, double t) override;
};
// One round of a tone, without the overtones that are too high to play.
struct Wave {
  explicit Wave(const std::vector<double>& partials); // how loud each overtone is, from 1
  double at(double phase, double frequency) const;

private:
  static constexpr int SIZE = 2048;
  std::vector<std::vector<float>> tables; // each with half the overtones of the one before
  int most;
};
using WaveRef = std::shared_ptr<const Wave>;
const WaveRef &sine(), &square(), &sawtooth(), &triangle();
struct Source : Node {
  double from = -1, until = INF;
  bool over(double t) const override { return t >= until; }
};
struct Tone : Source {
  WaveRef wave;
  Param frequency;
  Tone(WaveRef wave, double frequency) : wave(std::move(wave)), frequency(frequency) {}
  void run(Signal& io, double t) override;

private:
  double phase = 0;
};
struct Sample {
  std::vector<float> s[2]; // the second one is empty in mono
  double seconds() const { return double(s[0].size()) / RATE; }
};
using SampleRef = std::shared_ptr<const Sample>;
struct Player : Source {
  SampleRef sample;
  bool loop;
  size_t at;
  Player(SampleRef sample, bool loop, double offset = 0);
  void run(Signal& io, double t) override;
};
// A row of random numbers of its own, so that sound never changes what the
// rest of the game does.
double random();
SampleRef hiss(); // two seconds of white noise

// Everything ends up here.
struct Mixer {
  std::mutex lock;
  std::shared_ptr<Gain> out = std::make_shared<Gain>();
  double now() const { return double(block) * BLOCK / RATE; }
  void render(float* to, int frames); // pairs of left and right
private:
  int64_t block = 0;
  int left = 0; // of the block that was started
  Signal last;
};
extern Mixer mixer;
}
