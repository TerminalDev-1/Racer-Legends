#include "engine.hpp"
using namespace synth;

constexpr double RATIOS[] = {1, 0.503};
EngineSound::EngineSound() : master(std::make_shared<Gain>(0)), wind(std::make_shared<Gain>(0)), filter(std::make_shared<Filter>(Filter::Kind::low, 580, 0.55)) {
  static const WaveRef exhaust = std::make_shared<const Wave>(std::vector<double>{1, 0.63, 0.34, 0.55, 0.18, 0.27, 0.14, 0.08, 0.05}),
                       intake = std::make_shared<const Wave>(std::vector<double>{0.72, 0.35, 0.74, 0.15, 0.38, 0.1, 0.14, 0.08, 0.08, 0.04, 0.06});
  for (int i = 0; i < 2; i++) {
    motors[i] = std::make_shared<Tone>(i ? intake : exhaust, 58 * RATIOS[i]);
    plug(plug(motors[i], std::make_shared<Gain>(i ? 0.38 : 0.64)), filter);
  }
  plug(plug(std::make_shared<Player>(hiss(), true), wind), filter);
  plug(filter, master);
  std::lock_guard hold(mixer.lock);
  plug(master, mixer.out);
}
EngineSound::~EngineSound() {
  std::lock_guard hold(mixer.lock);
  unplug(master, mixer.out);
}
void EngineSound::update(double speed, bool load, bool quiet, bool microphone, double distance, double pitch, bool electric) {
  constexpr double gears[] = {62, 106, 163, 227, 302, 390, 487};
  while (gear < 6 && speed > gears[gear]) gear++;
  while (gear > 0 && speed < gears[gear - 1] * 0.86) gear--;
  std::lock_guard hold(mixer.lock);
  const double t = mixer.now(), rpm = pitch * (electric ? 300 + speed * 13 : 880 + speed / gears[gear] * 6300 + std::sin(t * 9) * 16 + std::sin(t * 17) * 11);
  for (int i = 0; i < 2; i++) motors[i]->frequency.follow(rpm / 15 * RATIOS[i], t, 0.065);
  filter->frequency.follow(580 + rpm * 0.185 + (load ? 680 : 0), t, 0.1);
  wind->gain.follow(0.038 + speed * 0.00048, t, 0.08);
  const double level = (load ? 0.32 : speed ? 0.225 : 0.146) * (electric ? (speed ? 0.5 : 0.28) : 1) * (microphone ? 0.68 : 1) / (1 + distance * 0.24);
  master->gain.follow(quiet ? 0 : level, t, 0.032);
}
