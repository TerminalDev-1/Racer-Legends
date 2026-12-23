#include "sirens.hpp"
#include "traffic.hpp"
using namespace synth;
using Kind = Filter::Kind;

Sirens::Sirens() : out(std::make_shared<Gain>(0)), echo(std::make_shared<Gain>(0.11)) {
  end = plug(plug(out, std::make_shared<Limiter>(-14, 6)), std::make_shared<Gain>(0.72));
  // Two late, softer copies stand in for sound bouncing between buildings.
  for (auto [time, side] : {std::pair{0.17, -0.6}, {0.29, 0.6}})
    plug(plug(plug(plug(echo, std::make_shared<Delay>(time)), std::make_shared<Filter>(Kind::low, 3400)), std::make_shared<Panner>(side)), out);
  std::lock_guard hold(mixer.lock);
  plug(end, mixer.out);
}
Sirens::~Sirens() {
  std::lock_guard hold(mixer.lock);
  unplug(end, mixer.out);
}
// A cruiser's speaker: an electronic siren drives a horn with a square wave,
// and the horn rounds it off into a clean, piercing tone. Odd harmonics falling
// away fast, with a trace of the even ones, sound like it.
Sirens::Speaker Sirens::speaker() {
  static const WaveRef horn = [] {
    std::vector<double> p;
    for (int n = 1; n < 14; n++) p.push_back((n % 2 ? 1 : 0.06) / std::pow(n, 1.55));
    return std::make_shared<const synth::Wave>(p);
  }();
  Speaker s;
  s.horn = std::make_shared<Tone>(horn, 440);
  s.air = std::make_shared<Filter>(Kind::low, 350, 0.5);
  s.level = std::make_shared<Gain>(0);
  s.pan = std::make_shared<Panner>();
  plug(plug(plug(plug(s.horn, std::make_shared<Filter>(Kind::high, 420)), std::make_shared<Filter>(Kind::peak, 2100, 0.8, 3.5)), s.air), s.level);
  plug(plug(s.level, s.pan), out);
  plug(s.level, echo);
  // The engine underneath, only audible up close.
  s.motor = std::make_shared<Tone>(triangle(), 40);
  s.idle = std::make_shared<Gain>(0);
  plug(plug(plug(s.motor, std::make_shared<Filter>(Kind::low, 180)), s.idle), s.pan);
  s.clock = synth::random() * 4;
  return s;
}
// Siren patterns, as pitch over time in Hz, the way an electronic siren sweeps
// them: a slow wail that rises a little faster than it falls, a quick yelp up
// and down, and the rapid piercer for the last few metres.
static double sweep(double p, double up) {
  p -= std::floor(p);
  const double x = p < up ? p / up : 1 - (p - up) / (1 - up);
  return x * x * (3 - 2 * x);
}
static double wail(double t) { return 680 + 880 * sweep(t / 4.2, 0.46); }
static double yelp(double t) { return 700 + 860 * sweep(t * 3.1, 0.5); }
static double phaser(double t) { return 760 + 760 * sweep(t * 11, 0.75); }

void Sirens::update(P listener, const std::vector<Siren>& units, double dt, Tune siren, bool quiet, bool duck) {
  std::unique_lock hold(mixer.lock);
  ear = listener;
  const double t = mixer.now();
  silent = quiet;
  out->gain.follow(quiet ? 0 : duck ? 0.42 : 1, t, 0.06);
  while (speakers.size() < std::min<size_t>(3, units.size())) speakers.push_back(speaker());
  int loud = 0;
  for (size_t i = 0; i < speakers.size(); i++) {
    Speaker& s = speakers[i];
    if (i >= units.size()) {
      s.level->gain.follow(0, t, 0.12);
      s.idle->gain.follow(0, t, 0.12);
      s.away = UNSET;
      continue;
    }
    const Siren& u = units[i];
    const bool on = u.active && (siren != Tune::none || u.siren) && loud++ < 3;
    const auto [right, ahead] = relative(listener, u.at);
    const double away = std::hypot(right, ahead), closing = std::isnan(s.away) || !dt ? 0 : (s.away - away) / dt;
    s.away = away;
    s.clock += dt;
    // Wail from afar, yelp when close, and never two cars in step.
    const bool close = siren == Tune::chase && away < 32;
    const double note = close ? (i % 2 ? phaser(s.clock) : yelp(s.clock)) : i % 2 ? yelp(s.clock) : wail(s.clock), shift = 343 / (343 - util::clamp(closing, -60, 60));
    s.horn->frequency.follow(note * shift, t, 0.012);
    s.air->frequency.follow(2600 + 9000 / (1 + away / 30), t, 0.1);
    // From the driver's seat it comes through the roof, so it is not as loud.
    s.level->gain.follow(on ? (u.own ? 0.055 : 0.105) / (1 + std::pow(away / 34, 1.5)) : 0, t, on ? 0.05 : 0.22);
    s.pan->pan.follow(util::clamp(right / std::max(7., away), -0.85, 0.85), t, 0.08);
    s.motor->frequency.follow(34 + u.speed * 2.1, t, 0.1);
    s.idle->gain.follow(u.own ? 0 : 0.05 / (1 + std::pow(away / 9, 2)), t, 0.1);
  }
  hold.unlock();
  if (ringing && !quiet && t >= bell) bell = t + 1, ring();
}

// ---- One-off sounds -----------------------------------------------------------
Sirens::To Sirens::place(std::optional<P> at, double reach) {
  auto gain = std::make_shared<Gain>();
  auto pan = std::make_shared<Panner>();
  gain->passing = pan->passing = true;
  if (at) {
    const auto [right, ahead] = relative(ear, *at);
    const double away = std::hypot(right, ahead);
    gain->gain = 1 / (1 + std::pow(away / reach, 2));
    pan->pan = util::clamp(right / std::max(4., away), -0.9, 0.9);
  }
  // Kept back until it has something to play: nothing in it means it is over.
  std::lock_guard hold(mixer.lock);
  plug(gain, pan);
  // Without speakers the clock stands still, and nothing would ever end.
  if (out->inputs.size() < 60) plug(pan, out);
  return gain;
}
void Sirens::noise(const To& to, const Burst& b) {
  std::lock_guard hold(mixer.lock);
  const double t = mixer.now() + b.at, end = t + b.length;
  auto source = std::make_shared<Player>(hiss(), b.length > 0.95, synth::random());
  auto filter = std::make_shared<Filter>(b.kind, b.from, b.q);
  auto gain = std::make_shared<Gain>(b.level);
  source->from = t, source->until = end;
  filter->passing = gain->passing = true;
  filter->frequency.set(b.from, t);
  filter->frequency.ramp(util::orElse(b.until, b.from), end);
  gain->gain.set(b.level, t);
  gain->gain.ramp(0.0001, end);
  plug(plug(plug(source, filter), gain), to);
}
void Sirens::pitch(const To& to, const Note& n) {
  std::lock_guard hold(mixer.lock);
  const double t = mixer.now() + n.at, end = t + n.length;
  auto source = std::make_shared<Tone>(n.wave, n.from);
  auto gain = std::make_shared<Gain>(n.level);
  source->from = t, source->until = end;
  gain->passing = true;
  source->frequency.set(n.from, t);
  source->frequency.ramp(util::orElse(n.until, n.from), end);
  gain->gain.set(n.level, t);
  gain->gain.ramp(0.0001, end);
  plug(plug(source, gain), to);
}
void Sirens::door(std::optional<P> at) {
  const auto to = place(at);
  noise(to, {.length = 0.05, .level = 0.5, .from = 2600, .until = 1500, .q = 2});
  pitch(to, {.at = 0.02, .length = 0.17, .level = 0.85, .from = 130, .until = 52});
  noise(to, {.at = 0.02, .length = 0.12, .level = 0.5, .kind = Kind::low, .from = 700, .until = 160});
}
void Sirens::step(P at) {
  const auto to = place(at, 7);
  noise(to, {.length = 0.07, .level = 0.75, .kind = Kind::low, .from = 900, .until = 260});
  pitch(to, {.length = 0.05, .level = 0.35, .from = 110, .until = 62});
}
// Two ratchets, left wrist and right.
void Sirens::cuffs() {
  const auto to = place();
  for (double start : {0., 0.62}) {
    for (int i = 0; i < 9; i++) noise(to, {.at = start + i * 0.028, .length = 0.02, .level = 0.75, .from = 5200. - i * 120, .until = 3800, .q = 5});
    pitch(to, {.at = start + 0.27, .length = 0.09, .level = 0.28, .from = 2900, .until = 2100, .wave = triangle()});
    noise(to, {.at = start + 0.27, .length = 0.07, .level = 0.9, .from = 4200, .until = 2000, .q = 3});
  }
}
void Sirens::slam() {
  const auto to = place();
  pitch(to, {.length = 0.26, .level = 1, .from = 150, .until = 44});
  noise(to, {.length = 0.12, .level = 0.9, .kind = Kind::low, .from = 2600, .until = 200});
  for (double f : {612, 1480, 2310}) pitch(to, {.at = 0.01, .length = 0.5, .level = 0.07, .from = f, .until = f * 0.985});
}
void Sirens::paper() {
  const auto to = place();
  for (double at : {0., 0.16, 0.3}) noise(to, {.at = at, .length = 0.14, .level = 0.08, .kind = Kind::high, .from = 2400, .until = 5200, .q = 0.6});
}
// A heavy steel door with a long tail.
void Sirens::cell() {
  const auto to = place();
  pitch(to, {.length = 0.5, .level = 0.9, .from = 96, .until = 38});
  noise(to, {.length = 0.22, .level = 0.7, .kind = Kind::low, .from = 1800, .until = 160});
  for (double f : {233, 377, 540}) pitch(to, {.at = 0.02, .length = 1.4, .level = 0.09, .from = f, .until = f * 0.97});
  noise(to, {.at = 0.42, .length = 0.05, .level = 0.5, .from = 3400, .until = 1900, .q = 4});
}
// Display glass: the hit, the burst, and pieces raining on marble.
void Sirens::glass() {
  const auto to = place();
  pitch(to, {.length = 0.09, .level = 0.55, .from = 210, .until = 70});
  noise(to, {.length = 0.16, .level = 0.85, .kind = Kind::high, .from = 2600, .until = 5200, .q = 0.7});
  for (int i = 0; i < 16; i++)
    pitch(to, {.at = 0.05 + i * 0.034 + ((i * 7) % 5) * 0.011,
               .length = 0.12 + ((i * 3) % 4) * 0.05,
               .level = 0.1,
               .from = 2300. + ((i * 977) % 3600),
               .until = 2200. + ((i * 977) % 3400),
               .wave = triangle()});
  noise(to, {.at = 0.1, .length = 0.7, .level = 0.14, .kind = Kind::high, .from = 5200, .until = 7800});
}
// A drawer springing open, and bundles landing in a bag.
void Sirens::cash() {
  const auto to = place();
  for (auto [at, f] : {std::pair{0., 1865.}, {0.09, 2489.}}) pitch(to, {.at = at, .length = 0.5, .level = 0.2, .from = f, .until = f * 0.998, .wave = triangle()});
  noise(to, {.at = 0.02, .length = 0.08, .level = 0.5, .from = 1900, .until = 900, .q = 1.4});
  pitch(to, {.at = 0.1, .length = 0.1, .level = 0.4, .from = 150, .until = 70});
  for (int i = 0; i < 9; i++) noise(to, {.at = 0.5 + i * 0.24, .length = 0.09, .level = 0.3, .kind = Kind::low, .from = 1500, .until = 400});
}
// The lift bell in the apartment building.
void Sirens::ding() {
  const auto to = place();
  for (auto [at, f] : {std::pair{0., 1319.}, {0.32, 1047.}}) pitch(to, {.at = at, .length = 1.1, .level = 0.2, .from = f});
}
// Small metal clicks, then the one that matters.
void Sirens::lock() {
  const auto to = place();
  for (int i = 0; i < 9; i++) noise(to, {.at = 0.2 + i * 0.31 + (i % 3) * 0.05, .length = 0.018, .level = 0.35, .from = 5200, .until = 2600, .q = 5});
  noise(to, {.at = 3.05, .length = 0.07, .level = 0.8, .from = 1900, .until = 500, .q = 2});
}
void Sirens::alarm(std::function<std::optional<P>()> where) {
  ringing = std::move(where);
  bell = 0;
}
void Sirens::stopAlarm() {
  ringing = nullptr;
  if (!belled) return;
  std::lock_guard hold(mixer.lock);
  belled->gain.follow(0, mixer.now(), 0.05);
  belled.reset();
}
void Sirens::ring() {
  const auto to = belled = place(ringing(), 26);
  {
    std::lock_guard hold(mixer.lock);
    plug(to, echo);
  }
  for (int i = 0; i < 4; i++) {
    pitch(to, {.at = i * 0.25, .length = 0.13, .level = 0.13, .from = 2350, .wave = square()});
    pitch(to, {.at = i * 0.25 + 0.125, .length = 0.12, .level = 0.13, .from = 1880, .wave = square()});
  }
}
void Sirens::hum(bool on) {
  if (on == bool(humming)) return;
  if (on) {
    humming = place();
    std::lock_guard hold(mixer.lock);
    humming->gain = 0;
    humming->gain.follow(1, mixer.now(), 0.8);
    for (auto [f, level] : {std::pair{120., 0.012}, {240., 0.005}, {361., 0.003}}) {
      auto gain = std::make_shared<Gain>(level);
      gain->passing = true;
      plug(plug(std::make_shared<Tone>(triangle(), f), gain), humming);
    }
    return;
  }
  std::lock_guard hold(mixer.lock);
  const double t = mixer.now();
  humming->gain.follow(0, t, 0.2);
  for (auto& gain : humming->inputs)
    for (auto& tone : gain->inputs) static_cast<Source&>(*tone).until = t + 1.5;
  humming.reset();
}
// Squelch opening or closing around a radio message.
void Sirens::radio(bool closing) {
  const auto to = place();
  to->gain = 1.2;
  if (!closing) pitch(to, {.length = 0.07, .level = 0.22, .from = 1180, .wave = square()});
  noise(to, {.at = closing ? 0 : 0.06, .length = closing ? 0.2 : 0.13, .level = 0.4, .from = 2100, .until = 1500, .q = 0.8});
}
void Sirens::carrier(double seconds) {
  endCarrier();
  const auto to = place();
  std::lock_guard hold(mixer.lock);
  to->gain = 1.2;
  air = std::make_shared<Player>(hiss(), true);
  air->until = mixer.now() + seconds;
  auto band = std::make_shared<Filter>(Kind::band, 1900, 0.7);
  auto gain = std::make_shared<Gain>(0.02);
  band->passing = gain->passing = true;
  plug(plug(plug(air, band), gain), to);
}
void Sirens::endCarrier() {
  if (!air) return;
  std::lock_guard hold(mixer.lock);
  air->until = 0;
  air.reset();
}
void Sirens::airhorn(std::optional<P> at) {
  const auto to = place(at, 30);
  {
    std::lock_guard hold(mixer.lock);
    plug(to, echo);
  }
  for (double beat : {0., 0.24})
    for (double f : {311, 392, 466}) pitch(to, {.at = beat, .length = 0.2, .level = 0.34, .from = f, .until = f * 0.97, .wave = sawtooth()});
}
void Sirens::burst() {
  const auto to = place();
  for (double at : {0., 0.06, 0.13, 0.17}) {
    noise(to, {.at = at, .length = 0.11, .level = 0.8, .kind = Kind::low, .from = 3800, .until = 300});
    pitch(to, {.at = at, .length = 0.12, .level = 0.7, .from = 170, .until = 45});
  }
  noise(to, {.at = 0.2, .length = 1.5, .level = 0.28, .from = 3200, .until = 900, .q = 1.5});
}
// Two tonnes into the river, and the water coming back down.
void Sirens::splash(double force) {
  const auto to = place();
  pitch(to, {.length = 0.5, .level = 0.5 * force, .from = 92, .until = 30});
  noise(to, {.length = 0.9, .level = 0.75 * force, .kind = Kind::low, .from = 3800, .until = 260});
  noise(to, {.at = 0.16, .length = 2.3, .level = 0.36 * force, .from = 2600, .until = 800, .q = 0.6});
  noise(to, {.at = 0.5, .length = 1.8, .level = 0.16 * force, .from = 5200, .until = 2600, .q = 0.8});
}
// Under the surface: a low rumble and air on its way up.
void Sirens::under(double seconds) {
  const auto to = place();
  noise(to, {.length = seconds, .level = 0.4, .kind = Kind::low, .from = 210, .until = 130});
  for (int i = 0; i < seconds * 9; i++) {
    const double f = 260 + 420 * synth::random();
    pitch(to, {.at = i / 9. + synth::random() * 0.08, .length = 0.09, .level = 0.045, .from = f, .until = f * 1.9});
  }
}
// The hull comes out: motors, then four latches.
void Sirens::unfold() {
  const auto to = place();
  pitch(to, {.length = 1.9, .level = 0.05, .from = 120, .until = 310, .wave = sawtooth()});
  pitch(to, {.length = 1.9, .level = 0.06, .from = 244, .until = 620});
  for (double at : {0.75, 1.15, 1.5, 1.95}) {
    pitch(to, {.at = at, .length = 0.12, .level = 0.3, .from = 170, .until = 60});
    noise(to, {.at = at, .length = 0.07, .level = 0.2, .from = 1900, .until = 900, .q = 3});
  }
}
// A rifle in the open: the crack, the thump and the street after it.
void Sirens::gunshot(P at) {
  const auto to = place(at, 40);
  noise(to, {.length = 0.05, .level = 1, .kind = Kind::high, .from = 2400, .until = 900});
  pitch(to, {.length = 0.14, .level = 0.8, .from = 190, .until = 44});
  noise(to, {.at = 0.02, .length = 0.42, .level = 0.34, .kind = Kind::low, .from = 2200, .until = 220});
}
void Sirens::ricochet(P at) {
  const auto to = place(at, 12);
  noise(to, {.length = 0.06, .level = 0.6, .from = 3200, .until = 1700, .q = 4});
  pitch(to, {.length = 0.24, .level = 0.12, .from = 2600, .until = 900, .wave = triangle()});
}
// Wood on wood, twice.
void Sirens::gavel() {
  const auto to = place();
  for (double at : {0., 0.28}) {
    pitch(to, {.at = at, .length = 0.1, .level = 0.9, .from = 420, .until = 140, .wave = triangle()});
    noise(to, {.at = at, .length = 0.06, .level = 0.7, .from = 1700, .until = 700, .q = 1.6});
    noise(to, {.at = at + 0.03, .length = 0.5, .level = 0.07, .kind = Kind::low, .from = 900, .until = 300});
  }
}
// A fist through the air, and the thud when it lands.
void Sirens::punch(bool hit) {
  const auto to = place();
  noise(to, {.length = 0.16, .level = 0.22, .from = 900, .until = 2600, .q = 0.7});
  if (!hit) return;
  pitch(to, {.at = 0.03, .length = 0.12, .level = 0.85, .from = 140, .until = 60});
  noise(to, {.at = 0.03, .length = 0.07, .level = 0.6, .kind = Kind::low, .from = 1800, .until = 300});
}
void Sirens::scrape() {
  const auto to = place();
  noise(to, {.length = 0.5, .level = 0.3, .from = 2600, .until = 1500, .q = 9});
  noise(to, {.length = 0.45, .level = 0.2, .from = 900, .until = 500, .q = 4});
}
void Sirens::crash(double force) {
  const auto to = place();
  pitch(to, {.length = 0.32, .level = 0.3 + 0.5 * force, .from = 120, .until = 34});
  noise(to, {.length = 0.28 + 0.2 * force, .level = 0.25 + 0.45 * force, .kind = Kind::low, .from = 5200, .until = 240});
  noise(to, {.at = 0.04, .length = 0.5, .level = 0.22, .from = 4200, .until = 2400, .q = 7});
  screech(0.12);
}
void Sirens::screech(double at) {
  const auto to = place();
  for (double f : {880, 1130}) pitch(to, {.at = at, .length = 0.85, .level = 0.11, .from = f, .until = f * 0.72, .wave = sawtooth()});
  noise(to, {.at = at, .length = 0.9, .level = 0.3, .from = 1500, .until = 950, .q = 6});
}
void Sirens::tone(double frequency, double length) {
  if (silent) return;
  auto to = std::make_shared<Gain>();
  to->passing = true;
  pitch(to, {.length = length, .level = 0.085, .from = frequency});
  std::lock_guard hold(mixer.lock);
  if (mixer.out->inputs.size() < 60) plug(to, mixer.out);
}
