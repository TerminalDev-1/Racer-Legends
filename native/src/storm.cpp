#include "storm.hpp"
using namespace synth;
using Kind = Filter::Kind;

Lightning::News Lightning::update(double dt, double strength) {
  constexpr double SOUND = 343;
  News out;
  age += dt;
  if (strength > 0.55 && (clock += dt) >= wait) {
    const int n = ++count;
    const Strike s{util::one<double>({420, 1300, 260, 2100, 700, 1700, 330}, n % 7), n * 2.399, n};
    clock = age = 0;
    wait = util::one<double>({9, 6.5, 12, 7.5, 10.5}, n % 5);
    power = std::min(1., 420 / s.far + 0.25);
    out.strike = s;
    rolling.push_back({s.far / SOUND, s});
  }
  for (auto& [left, s] : rolling)
    if ((left -= dt) <= 0) out.thunder = s;
  std::erase_if(rolling, [](auto& r) { return r.first <= 0; });
  // One stroke hardly ever comes alone: it flickers three times and fades.
  auto beat = [&](double at, double length) { return age < at ? 0 : std::exp(-(age - at) / length); };
  flash = age > 1.2 ? 0 : power * std::min(1., beat(0, 0.045) + 0.75 * beat(0.11, 0.05) + 0.9 * beat(0.2, 0.16));
  return out;
}

// ---- What can be seen of it ---------------------------------------------------
constexpr int MOST = 90;
Bolts::Bolts(T::Scene& scene) {
  std::vector<unsigned> index;
  for (unsigned i = 0; i < MOST; i++)
    for (unsigned k : {0u, 1u, 2u, 2u, 1u, 3u}) index.push_back(i * 4 + k);
  auto shape = T::BufferGeometry(std::vector<double>(MOST * 12), index);
  shape->extra.push_back({"edge", 3, std::vector<float>(MOST * 12)});
  // x: which side of the channel, y: how thick, z: how bright.
  mesh = T::Mesh(shape, T::ShaderMaterial("attribute vec3 edge;varying vec2 at;void main(){at=edge.xz;vec4 p=modelViewMatrix*vec4(position,1.);"
                                          "p.x+=edge.x*edge.y*(1.+.0035*-p.z);gl_Position=projectionMatrix*p;}",
                                          "uniform float glow;varying vec2 at;void main(){float c=1.-abs(at.x);"
                                          "gl_FragColor=vec4(mix(vec3(.5,.6,1.),vec3(1.),smoothstep(.4,.9,c))*(22.*smoothstep(.45,.9,c)+1.6*c*c)*at.y*glow,1.);}",
                                          {{"glow", glow}}, {.side = T::DoubleSide, .transparent = true, .depthWrite = false, .blending = T::AdditiveBlending}));
  mesh->frustumCulled = mesh->visible = false;
  mesh->renderOrder = 501;
  mesh->noReflection = true;
  scene.add(mesh);
}
void Bolts::strike(const Strike& s, const T::Vector3& from) {
  auto& place = mesh->geometry->position;
  auto& edge = mesh->geometry->extra[0].data;
  std::fill(place.begin(), place.end(), 0.f);
  std::fill(edge.begin(), edge.end(), 0.f);
  int k = 0;
  size_t used = 0;
  auto rand = [&] {
    const double v = std::sin((s.n * 37 + k++) * 91.7) * 43758.5453;
    return v - std::floor(v);
  };
  auto line = [&](const T::Vector3& a, const T::Vector3& b, double thick, double bright) {
    if (used >= MOST) return;
    for (size_t i = 0, at = used++ * 12; i < 4; i++, at += 3) {
      const T::Vector3& p = i < 2 ? a : b;
      place[at] = float(p.x), place[at + 1] = float(p.y), place[at + 2] = float(p.z);
      edge[at] = i % 2 ? 1 : -1, edge[at + 1] = float(thick), edge[at + 2] = float(bright);
    }
  };
  // Never so far that the haze of the sky swallows it.
  const double away = std::min(820., s.far), size = away / 420;
  auto crawl = [&](auto& self, T::Vector3 p, double dx, double dy, int steps, double thick, double bright, bool branches) -> void {
    for (int i = 0; i < steps; i++) {
      T::Vector3 q = p;
      q.x += (dx + (rand() - 0.5) * 34) * size;
      q.z += (rand() - 0.5) * 30 * size;
      q.y = std::max(0., q.y - dy * (0.6 + 0.8 * rand()));
      line(p, q, thick, bright);
      if (branches && rand() > 0.62) self(self, q, (rand() - 0.5) * 60, dy * 0.6, 5, thick * 0.5, bright * 0.35, false);
      p = q;
      if (!p.y) break;
    }
  };
  crawl(crawl, {from.x - std::sin(s.bearing) * away, 330, from.z - std::cos(s.bearing) * away}, 0, 17, 34, 1.5 * size, 1, true);
  mesh->geometry->dirty = true;
}
void Bolts::update(double flash) {
  glow->value = flash;
  mesh->visible = flash > 0.02;
}

// ---- What can be heard ----------------------------------------------------------
static SampleRef level(std::shared_ptr<Sample> s) {
  float peak = 0;
  for (auto& side : s->s)
    for (float v : side) peak = std::max(peak, std::abs(v));
  for (auto& side : s->s)
    for (float& v : side) v /= peak;
  return s;
}
// A few seconds of separate drops, each a tiny click with its own pitch.
static SampleRef patter(double seconds, double perSecond, double low, double high, double ring) {
  auto out = std::make_shared<Sample>();
  const size_t length = size_t(RATE * seconds);
  for (auto& s : out->s) s.resize(length);
  for (int i = 0; i < seconds * perSecond; i++) {
    size_t at = size_t(synth::random() * double(length));
    // Mostly faint ones, now and then a fat drop close by.
    double loud = 0.05 + std::pow(synth::random(), 6), phase = synth::random() * 6;
    const double f = low * std::pow(high / low, synth::random()), pan = synth::random(), w = PI * 2 * f / RATE;
    const int ringing = int(RATE * ring * (0.5 + synth::random()));
    const double fade = std::exp(-5. / ringing);
    for (int k = 0; k < ringing; k++) {
      const double v = loud * (0.65 * std::sin(phase) + 0.35 * (synth::random() * 2 - 1));
      out->s[0][at] += float(v * (1 - pan));
      out->s[1][at] += float(v * pan);
      if (++at == length) at = 0;
      phase += w;
      loud *= fade;
    }
  }
  return level(out);
}
// Noise that gets quieter towards the top: wind, spray and thunder.
static SampleRef rumble(double seconds, double depth) {
  auto out = std::make_shared<Sample>();
  const size_t n = size_t(RATE * seconds), seam = size_t(RATE * 0.4);
  for (auto& s : out->s) {
    s.resize(n);
    double v = 0;
    for (float& x : s) x = float(v = v * depth + (synth::random() * 2 - 1));
    // Fade the end into the beginning, so that the loop has no seam.
    for (size_t i = 0; i < seam; i++) s[i] = (s[i] * float(i) + s[n - seam + i] * float(seam - i)) / float(seam);
  }
  return level(out);
}
static const SampleRef& air() {
  static const SampleRef s = rumble(7, 0.9);
  return s;
}
static const SampleRef& deep() {
  static const SampleRef s = rumble(9, 0.995);
  return s;
}
static const SampleRef& white() {
  static const SampleRef s = rumble(5, 0.35);
  return s;
}
WeatherSound::Loop WeatherSound::loop(const SampleRef& sample, const Ref& to, Kind kind, double frequency, double q) {
  Loop l{std::make_shared<Filter>(kind, frequency, q), std::make_shared<Gain>(0)};
  plug(plug(plug(std::make_shared<Player>(sample, true, synth::random() * sample->seconds() * 0.8), l.filter), l.gain), to);
  return l;
}
WeatherSound::WeatherSound() : out(std::make_shared<Gain>(0)), walls(std::make_shared<Filter>(Kind::low, 18000, 0.2)) {
  static const SampleRef pavement = patter(5, 900, 1500, 7500, 0.006), water = patter(6, 55, 380, 1500, 0.035), metal = patter(5, 260, 240, 1100, 0.014);
  // Thunder and rain outside go through the walls. Drops on the roof do not.
  plug(walls, out);
  // A crack right overhead is far louder than the rain, and still must not clip.
  end = plug(plug(plug(out, std::make_shared<Limiter>(-10, 8)), std::make_shared<Gain>(0.5)), std::make_shared<Softener>());
  sheet = loop(white(), walls, Kind::band, 3400, 0.35); // the rain as a whole
  drops = loop(pavement, walls, Kind::high, 700);       // on the pavement
  puddles = loop(water, walls, Kind::low, 2600);        // into standing water
  roof = loop(metal, out, Kind::low, 1900);             // on the car
  wash = loop(white(), out, Kind::band, 1900, 0.5);     // from under the tyres
  wind = loop(air(), walls, Kind::band, 320, 0.9);
  howl = loop(air(), walls, Kind::band, 760, 9);
  std::lock_guard hold(mixer.lock);
  plug(end, mixer.out);
}
WeatherSound::~WeatherSound() {
  std::lock_guard hold(mixer.lock);
  unplug(end, mixer.out);
}
void WeatherSound::thunder(const Strike& s, double heading) {
  std::lock_guard hold(mixer.lock);
  if (walls->inputs.size() > 30) return; // no speakers to hear it with
  const auto [far, bearing, n] = s;
  const double t = mixer.now() + 0.02, near = std::max(0., 1 - far / 900);
  auto pan = std::make_shared<Panner>(0.6 * std::sin(bearing - heading) * -1);
  auto loud = std::make_shared<Gain>(0.55 + 0.75 * near);
  pan->passing = loud->passing = true;
  plug(plug(loud, pan), walls);
  // The roll: echoes from further and further along the channel.
  const double length = 5.5 + far / 2100 * 4.5, hit = near > 0.2 ? 0 : 0.06;
  std::vector<float> curve(160);
  for (size_t i = 1; i + 1 < curve.size(); i++) {
    const double u = double(i) / double(curve.size() - 1);
    double v = std::exp(-u * 3.1) * 0.8;
    for (int k = 0; k < 6; k++) v += (0.85 - k * 0.11) * std::exp(-std::pow((u - (0.03 + k * 0.13 + 0.05 * std::sin(n * 3.1 + k * 5.3))) / 0.045, 2));
    curve[i] = float(v * std::min(1., u / (hit + 0.012)) * std::pow(1 - u, 0.6) * 0.7);
  }
  struct Layer {
    const SampleRef& sample;
    double from, to, level;
  };
  for (const Layer& l : {Layer{deep(), 160 + 260 * near, 70, 1.5}, {air(), 420 + 1500 * near, 130, 0.5 + 0.6 * near}}) {
    auto source = std::make_shared<Player>(l.sample, true, std::fmod(n * 1.7, 4));
    auto filter = std::make_shared<Filter>(Kind::low, l.from);
    auto gain = std::make_shared<Gain>(0), trim = std::make_shared<Gain>(l.level);
    filter->passing = gain->passing = trim->passing = true;
    filter->frequency.set(l.from, t);
    filter->frequency.ramp(l.to, t + length);
    gain->gain.curve(curve, t, length);
    source->from = t, source->until = t + length + 0.1;
    plug(plug(plug(plug(source, filter), gain), trim), loud);
  }
  // Close by it tears before it booms.
  if (near <= 0.2) return;
  for (int k = 0; k < 9; k++) {
    const double at = t + util::one<double>({0, 0.035, 0.06, 0.1, 0.13, 0.19, 0.26, 0.31, 0.42}, k);
    auto source = std::make_shared<Player>(white(), true, std::fmod(n + k * 0.31, 4));
    auto filter = std::make_shared<Filter>(Kind::band, 3800 - k * 260, 0.4);
    auto gain = std::make_shared<Gain>(near * (1.5 - k * 0.12));
    filter->passing = gain->passing = true;
    filter->frequency.set(3800 - k * 260, at);
    filter->frequency.ramp(420, at + 0.3);
    gain->gain.set(near * (1.5 - k * 0.12), at);
    gain->gain.ramp(0.0001, at + 0.28 + k * 0.03);
    source->from = at, source->until = at + 0.7;
    plug(plug(plug(source, filter), gain), loud);
  }
}
void WeatherSound::update(double rain, double storm, double gale, Place place, double speed, bool quiet) {
  std::lock_guard hold(mixer.lock);
  const double t = mixer.now();
  auto set = [&](Param& p, double v, double slow = 0.35) { p.follow(v, t, slow); };
  set(out->gain, quiet ? 0 : 1, 0.08);
  const bool still = rain < 0.01 && gale < 0.01;
  if (still && dry) return;
  dry = still;
  const bool cabin = place == Place::cabin, indoors = place == Place::indoors;
  const double pour = rain * (0.6 + 0.4 * storm), gust = 0.62 + 0.38 * std::sin(t * 0.43) * std::sin(t * 0.17 + 1) + 0.16 * std::sin(t * 1.3);
  set(walls->frequency, indoors ? 420 : cabin ? 950 : 17000, 0.15);
  set(sheet.gain->gain, pour * (indoors ? 0.5 : 0.42));
  set(sheet.filter->frequency, 2600 + 1500 * storm);
  set(drops.gain->gain, pour * 0.5);
  set(puddles.gain->gain, pour * 0.3);
  set(roof.gain->gain, pour * (cabin ? 0.75 : place == Place::car ? 0.22 : 0));
  set(wash.gain->gain, indoors ? 0 : rain * std::min(1., speed / 25) * (cabin ? 0.16 : 0.24), 0.15);
  set(wash.filter->frequency, 1300 + speed * 28, 0.15);
  const double blow = gale * gust + rain * 0.12;
  set(wind.gain->gain, blow * 0.95, 0.5);
  set(wind.filter->frequency, 230 + 420 * gale * gust, 0.5);
  set(howl.gain->gain, gale * std::max(0., gust - 0.45) * 0.9, 0.6);
  set(howl.filter->frequency, 520 + 420 * gust, 0.7);
}
