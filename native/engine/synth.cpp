#include "synth.hpp"
#include <cstring>

namespace synth {
Mixer mixer;
constexpr int STEP = 16; // how often a moving number is looked up; in between it goes straight

double random() {
  static uint64_t s = 0x9e3779b97f4a7c15;
  s ^= s << 13, s ^= s >> 7, s ^= s << 17;
  return double(s >> 11) / double(1ull << 53);
}
double Param::at(double t) {
  while (!events.empty()) {
    Event& e = events.front();
    if (e.kind == Kind::ramp) {
      if (t < e.t) return value = e.t > since && from ? from * std::pow(e.v / from, std::max(0., t - since) / (e.t - since)) : from;
      value = from = e.v, since = e.t;
    } else {
      if (t < e.t) return value;
      if (!e.on) e.on = true, from = value, since = e.t;
      if (e.kind == Kind::set)
        value = from = e.v;
      else {
        // It goes on until the next thing starts.
        const bool next = events.size() > 1 && t >= events[1].t && events[1].kind != Kind::ramp;
        const double now = next ? events[1].t : t;
        if (e.kind == Kind::follow)
          value = e.v + (from - e.v) * std::exp(-(now - e.t) / e.span);
        else {
          const double x = std::min(1., (now - e.t) / e.span) * double(e.shape.size() - 1);
          const size_t i = std::min(e.shape.size() - 2, size_t(x));
          value = util::lerp(e.shape[i], e.shape[i + 1], x - double(i));
        }
        if (!next) {
          // Close enough, and there is nothing left to work out.
          if (e.kind == Kind::follow ? std::abs(value - e.v) < 1e-7 * (1 + std::abs(e.v)) : now >= e.t + e.span) events.erase(events.begin());
          return value;
        }
        from = value, since = now;
      }
    }
    events.erase(events.begin());
  }
  return value;
}
// Calls back with the value for every sample.
template <class Call>
static void sweep(Param& p, double t, Call call) {
  double a = p.at(t);
  for (int i = 0; i < BLOCK; i += STEP) {
    const double b = p.at(t + double(i + STEP) / RATE), step = (b - a) / STEP;
    for (int k = 0; k < STEP; k++) call(i + k, a + step * k);
    a = b;
  }
}
const Signal& Node::pull(int64_t block) {
  if (done == block) return out;
  done = block;
  const double t = double(block) * BLOCK / RATE;
  out.channels = 0;
  for (auto& n : inputs) {
    const Signal& in = n->pull(block);
    if (!in.channels) continue;
    if (!out.channels) {
      out.channels = in.channels;
      for (int c = 0; c < in.channels; c++) std::memcpy(out.s[c], in.s[c], sizeof out.s[c]);
      continue;
    }
    if (in.channels > out.channels) std::memcpy(out.s[1], out.s[0], sizeof out.s[0]), out.channels = 2;
    for (int c = 0; c < out.channels; c++)
      for (int i = 0; i < BLOCK; i++) out.s[c][i] += in.s[std::min(c, in.channels - 1)][i];
  }
  run(out, t);
  const double end = t + double(BLOCK) / RATE;
  std::erase_if(inputs, [&](const Ref& n) { return n->over(end); });
  return out;
}
void unplug(const Ref& from, const Ref& to) { std::erase(to->inputs, from); }

void Gain::run(Signal& io, double t) {
  sweep(gain, t, [&](int i, double g) {
    for (int c = 0; c < io.channels; c++) io.s[c][i] *= float(g);
  });
}
void Filter::tune(double f) {
  if (f == was) return;
  was = f;
  const double w = 2 * PI * util::clamp(f, 5, RATE * 0.499) / RATE, c = std::cos(w), s = std::sin(w);
  double a0 = 1;
  if (kind == Kind::low || kind == Kind::high) {
    const double alpha = s / (2 * std::pow(10, q / 20)), k = kind == Kind::low ? 1 - c : 1 + c;
    b0 = b2 = k / 2, b1 = kind == Kind::low ? k : -k;
    a0 = 1 + alpha, a1 = -2 * c, a2 = 1 - alpha;
  } else {
    const double alpha = s / (2 * q);
    if (kind == Kind::band) {
      b0 = alpha, b1 = 0, b2 = -alpha;
      a0 = 1 + alpha, a1 = -2 * c, a2 = 1 - alpha;
    } else {
      const double a = std::pow(10, boost / 40);
      b0 = 1 + alpha * a, b1 = -2 * c, b2 = 1 - alpha * a;
      a0 = 1 + alpha / a, a1 = -2 * c, a2 = 1 - alpha / a;
    }
  }
  b0 /= a0, b1 /= a0, b2 /= a0, a1 /= a0, a2 /= a0;
}
void Filter::run(Signal& io, double t) {
  // Let what is still inside ring out.
  if (!io.channels) {
    if (std::abs(y1[0]) + std::abs(y1[1]) + std::abs(y2[0]) + std::abs(y2[1]) < 1e-6) return;
    io.channels = 2;
    std::memset(io.s, 0, sizeof io.s);
  }
  for (int i = 0; i < BLOCK; i += STEP) {
    tune(frequency.at(t + double(i) / RATE));
    for (int c = 0; c < 2; c++) {
      if (c >= io.channels) { // the other ear would hear the same
        x1[1] = x1[0], x2[1] = x2[0], y1[1] = y1[0], y2[1] = y2[0];
        continue;
      }
      for (int k = i; k < i + STEP; k++) {
        const double x = io.s[c][k], y = b0 * x + b1 * x1[c] + b2 * x2[c] - a1 * y1[c] - a2 * y2[c];
        x2[c] = x1[c], x1[c] = x, y2[c] = y1[c], y1[c] = y;
        io.s[c][k] = float(y);
      }
    }
  }
}
void Panner::run(Signal& io, double t) {
  if (!io.channels) return;
  const bool mono = io.channels == 1;
  io.channels = 2;
  double was = 9, l = 1, r = 1;
  sweep(pan, t, [&](int i, double p) {
    if (p != was) {
      was = p;
      const double x = (mono ? (p + 1) / 2 : p <= 0 ? p + 1 : p) * PI / 2;
      l = std::cos(x), r = std::sin(x);
    }
    if (mono) {
      const float v = io.s[0][i];
      io.s[0][i] = float(v * l), io.s[1][i] = float(v * r);
    } else if (was <= 0)
      io.s[0][i] = float(io.s[0][i] + io.s[1][i] * l), io.s[1][i] = float(io.s[1][i] * r);
    else
      io.s[1][i] = float(io.s[1][i] + io.s[0][i] * r), io.s[0][i] = float(io.s[0][i] * l);
  });
}
void Delay::run(Signal& io, double) {
  for (int i = 0; i < BLOCK; i++) {
    for (int c = 0; c < 2; c++) {
      const float in = io.channels ? io.s[std::min(c, io.channels - 1)][i] : 0.f;
      if (c == 0 && io.channels == 1) io.s[1][i] = in; // before it is written over
      const float old = line[c][at];
      line[c][at] = c && io.channels == 1 ? io.s[1][i] : in;
      io.s[c][i] = old;
    }
    at = (at + 1) % line[0].size();
  }
  io.channels = 2;
}
// Straight up to the threshold, bending over the next 30 dB, then flat.
double Limiter::curve(double db) const {
  constexpr double KNEE = 30;
  if (db <= threshold) return db;
  const double x = db - threshold;
  if (x < KNEE) return db + (1 / ratio - 1) * x * x / (2 * KNEE);
  return threshold + KNEE + (1 / ratio - 1) * KNEE / 2 + (x - KNEE) / ratio;
}
void Limiter::run(Signal& io, double) {
  static const double ATTACK = std::exp(-1 / (0.003 * RATE)), RELEASE = std::exp(-1 / (0.25 * RATE));
  // What it takes away at full volume it partly gives back to everything.
  const double makeup = std::pow(10, -curve(0) * 0.3 / 20);
  double gain = 1;
  for (int i = 0; i < BLOCK; i++) {
    float in[2] = {};
    if (io.channels) in[0] = io.s[0][i], in[1] = io.s[io.channels - 1][i];
    const double peak = std::max(std::abs(in[0]), std::abs(in[1])), db = peak > 1e-5 ? 20 * std::log10(peak) : -100, want = curve(db) - db;
    held = want + (held - want) * (want < held ? ATTACK : RELEASE);
    if (i % 4 == 0) gain = std::pow(10, held / 20) * makeup;
    // It listens six milliseconds ahead.
    for (int c = 0; c < 2; c++) io.s[c][i] = float(line[c][at] * gain), line[c][at] = in[c];
    at = (at + 1) % 288;
  }
  io.channels = 2;
}
void Softener::run(Signal& io, double) {
  for (int c = 0; c < io.channels; c++)
    for (float& v : io.s[c]) v = float(std::tanh(util::clamp(v, -1, 1) * 2) / 1.05);
}

Wave::Wave(const std::vector<double>& partials) : most(int(partials.size())) {
  static const std::vector<float> round = [] {
    std::vector<float> s(SIZE);
    for (int i = 0; i < SIZE; i++) s[size_t(i)] = float(std::sin(2 * PI * i / SIZE));
    return s;
  }();
  double peak = 0;
  for (int n = most; n >= 1; n /= 2) {
    std::vector<float> table(SIZE + 1);
    for (int k = 1; k <= n; k++)
      if (const float v = float(partials[size_t(k - 1)]))
        for (int i = 0; i < SIZE; i++) table[size_t(i)] += v * round[size_t(i * k % SIZE)];
    if (!peak)
      for (float v : table) peak = std::max(peak, double(std::abs(v)));
    for (float& v : table) v = float(v / peak);
    table[SIZE] = table[0];
    tables.push_back(std::move(table));
  }
}
double Wave::at(double phase, double frequency) const {
  size_t k = 0;
  for (int n = most; n * frequency > RATE / 2. && k + 1 < tables.size(); n /= 2) k++;
  const double x = phase * SIZE;
  const size_t i = size_t(x);
  return tables[k][i] + (tables[k][i + 1] - tables[k][i]) * (x - double(i));
}
static WaveRef shape(double (*level)(int)) {
  std::vector<double> p;
  for (int n = 1; n <= 512; n++) p.push_back(level(n));
  return std::make_shared<const Wave>(p);
}
const WaveRef& sine() {
  static const WaveRef w = std::make_shared<const Wave>(std::vector<double>{1});
  return w;
}
const WaveRef& square() {
  static const WaveRef w = shape([](int n) { return n % 2 ? 1. / n : 0; });
  return w;
}
const WaveRef& sawtooth() {
  static const WaveRef w = shape([](int n) { return (n % 2 ? 1. : -1.) / n; });
  return w;
}
const WaveRef& triangle() {
  static const WaveRef w = shape([](int n) { return n % 2 ? (n % 4 == 1 ? 1. : -1.) / n / n : 0; });
  return w;
}
void Tone::run(Signal& io, double t) {
  const int a = int(util::clamp(std::ceil((from - t) * RATE), 0, BLOCK)), b = int(util::clamp(std::ceil((until - t) * RATE), 0, BLOCK));
  if (a >= b) return;
  io.channels = 1;
  sweep(frequency, t, [&](int i, double f) {
    if (i < a || i >= b) return void(io.s[0][i] = 0);
    io.s[0][i] = float(wave->at(phase, f));
    phase += f / RATE;
    phase -= std::floor(phase);
  });
}
Player::Player(SampleRef what, bool loop, double offset) : sample(std::move(what)), loop(loop), at(size_t(offset * RATE) % sample->s[0].size()) {}
void Player::run(Signal& io, double t) {
  const int a = int(util::clamp(std::ceil((from - t) * RATE), 0, BLOCK)), b = int(util::clamp(std::ceil((until - t) * RATE), 0, BLOCK));
  if (a >= b) return;
  const size_t n = sample->s[0].size();
  io.channels = sample->s[1].empty() ? 1 : 2;
  for (int i = 0; i < BLOCK; i++) {
    const bool on = i >= a && i < b && at < n;
    for (int c = 0; c < io.channels; c++) io.s[c][i] = on ? sample->s[c][at] : 0;
    if (on && ++at == n && loop) at = 0;
  }
}
SampleRef hiss() {
  static const SampleRef noise = [] {
    auto s = std::make_shared<Sample>();
    s->s[0].resize(RATE * 2);
    for (float& v : s->s[0]) v = float(random() * 2 - 1);
    return s;
  }();
  return noise;
}
void Mixer::render(float* to, int frames) {
  for (int i = 0; i < frames; i++) {
    if (!left) {
      std::lock_guard hold(lock);
      last = out->pull(block++);
      left = BLOCK;
    }
    const int k = BLOCK - left--;
    for (int c = 0; c < 2; c++) to[i * 2 + c] = last.channels ? float(util::clamp(last.s[std::min(c, last.channels - 1)][k], -1, 1)) : 0;
  }
}
}
