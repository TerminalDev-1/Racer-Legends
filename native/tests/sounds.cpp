// Plays every sound into a file without speakers, and measures how loud each
// part of it is, so that it can be compared with the browser version.
//   sounds.exe folder
#include "../src/engine.hpp"
#include "../src/sirens.hpp"
#include "../src/storm.hpp"
#include <chrono>
#include <cstdio>
#include <functional>

static std::vector<float> listen(double seconds, const std::function<void(double)>& each = {}) {
  std::vector<float> all;
  constexpr int FRAME = synth::RATE / 60;
  for (int i = 0; i < seconds * 60; i++) {
    if (each) each(i / 60.);
    all.resize(all.size() + FRAME * 2);
    synth::mixer.render(&all[all.size() - FRAME * 2], FRAME);
  }
  return all;
}
static int wrong = 0;
static void save(const std::string& folder, const std::string& name, const std::vector<float>& s) {
  double sum = 0, peak = 0;
  bool broken = false;
  int cut = 0; // samples that hit the ceiling: a few in a gunshot are fine
  for (float v : s) sum += v * v, peak = std::max(peak, double(std::abs(v))), broken |= !std::isfinite(v), cut += std::abs(v) >= 1;
  const double loud = std::sqrt(sum / double(s.size()));
  const bool bad = broken || loud < 1e-5 || cut > 20;
  wrong += bad;
  std::printf("%-12s loudness %.4f  peak %.3f%s\n", name.c_str(), loud, peak, bad ? "  WRONG" : "");
  if (FILE* f = std::fopen((folder + "/" + name + ".wav").c_str(), "wb")) {
    auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    const uint32_t size = uint32_t(s.size() * 2);
    std::fwrite("RIFF", 4, 1, f), u32(36 + size), std::fwrite("WAVEfmt ", 8, 1, f), u32(16), u16(1), u16(2), u32(synth::RATE), u32(synth::RATE * 4), u16(4), u16(16);
    std::fwrite("data", 4, 1, f), u32(size);
    for (float v : s) u16(uint16_t(int16_t(v * 32767)));
    std::fclose(f);
  }
}
int main(int argc, char** argv) {
  const std::string to = argc > 1 ? argv[1] : ".";
  const P me{0, 0, 0}, near{4, -6, 0};
  {
    EngineSound e;
    save(to, "idle", listen(3, [&](double) { e.update(0, false, false, false, 0, 1, false); }));
    save(to, "engine", listen(8, [&](double t) { e.update(t * 40, true, false, false, 0, 1, false); }));
    save(to, "electric", listen(5, [&](double t) { e.update(t * 40, true, false, false, 0, 2.1, true); }));
  }
  {
    WeatherSound w;
    save(to, "rain", listen(4, [&](double) { w.update(1, 0, 0.12, WeatherSound::Place::car, 0, false); }));
    save(to, "storm", listen(6, [&](double) { w.update(1, 1, 0.62, WeatherSound::Place::car, 20, false); }));
    w.thunder({260, 1, 2}, 0);
    save(to, "thunder", listen(6, [&](double) { w.update(0, 1, 0, WeatherSound::Place::car, 0, false); }));
  }
  {
    Sirens s;
    auto play = [&](const char* name, double seconds, auto start) {
      listen(0.5, [&](double) { s.update(me, {}, 1 / 60., Sirens::Tune::none, false); });
      start();
      save(to, name, listen(seconds, [&](double) { s.update(me, {}, 1 / 60., Sirens::Tune::none, false); }));
    };
    play("door", 0.4, [&] { s.door(near); });
    play("step", 0.2, [&] { s.step(near); });
    play("cuffs", 1.2, [&] { s.cuffs(); });
    play("slam", 0.7, [&] { s.slam(); });
    play("paper", 0.6, [&] { s.paper(); });
    play("cell", 1.6, [&] { s.cell(); });
    play("glass", 1, [&] { s.glass(); });
    play("register", 3, [&] { s.cash(); });
    play("ding", 1.6, [&] { s.ding(); });
    play("lock", 3.4, [&] { s.lock(); });
    play("radio", 0.4, [&] { s.radio(); });
    play("airhorn", 0.8, [&] { s.airhorn(near); });
    play("burst", 2, [&] { s.burst(); });
    play("splash", 2.6, [&] { s.splash(); });
    play("under", 5, [&] { s.under(); });
    play("unfold", 2.2, [&] { s.unfold(); });
    play("gunshot", 0.7, [&] { s.gunshot(near); });
    play("ricochet", 0.4, [&] { s.ricochet(near); });
    play("gavel", 1, [&] { s.gavel(); });
    play("punch", 0.4, [&] { s.punch(true); });
    play("scrape", 0.7, [&] { s.scrape(); });
    play("crash", 1.2, [&] { s.crash(); });
    // One car comes past from behind.
    const auto begin = std::chrono::steady_clock::now();
    save(to, "siren", listen(8, [&](double t) { s.update(me, {{{5, 100 - t * 25, 0}, 90}, {{-5, 130 - t * 25, 0}, 90}}, 1 / 60., Sirens::Tune::chase, false); }));
    const double cost = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count() / 8;
    std::printf("two sirens take %.1f%% of one processor core\n", cost * 100);
    s.alarm([&] { return std::optional<P>(near); });
    play("alarm", 2, [] {});
    s.stopAlarm();
    // Everything that was only played once has gone away again.
    listen(6);
  }
  if (!synth::mixer.out->inputs.empty()) std::puts("something is still plugged in  WRONG"), wrong++;
  std::printf("%d wrong\n", wrong);
  return wrong > 0;
}
