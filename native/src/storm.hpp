#pragma once
// Port of storm.js: rain, wind and thunder. Everything that can be heard is
// made here: no recordings, only thousands of small drops and some heavily
// filtered noise.
#include "../engine/graphics.hpp"
#include "../engine/synth.hpp"
#include <optional>

struct Strike {
  double far, bearing;
  int n;
};
// Strikes follow a fixed rhythm for as long as the storm lasts. The flash is
// there at once and the thunder comes as late as it would over that distance.
struct Lightning {
  double flash = 0;
  struct News {
    std::optional<Strike> strike, thunder; // when one hits, and when it is heard
  };
  News update(double dt, double strength);

private:
  double clock = 0, wait = 2.5, age = 9, power = 0;
  int count = 0;
  std::vector<std::pair<double, Strike>> rolling;
};
// What can be seen of it: a jagged channel from the cloud to the ground, with a
// few side branches.
struct Bolts {
  explicit Bolts(T::Scene& scene);
  void strike(const Strike& s, const T::Vector3& from);
  void update(double flash);

private:
  T::Object3D mesh;
  T::Ref<double> glow = T::ref(0.0);
};
struct WeatherSound {
  WeatherSound();
  ~WeatherSound();
  enum class Place { street, cabin, car, indoors }; // cabin is behind the wheel, car is looking at it from outside
  void update(double rain, double storm, double gale, Place place, double metresPerSecond, bool quiet);
  void thunder(const Strike& s, double heading);

private:
  struct Loop {
    std::shared_ptr<synth::Filter> filter;
    std::shared_ptr<synth::Gain> gain;
  };
  Loop loop(const synth::SampleRef& sample, const synth::Ref& to, synth::Filter::Kind kind, double frequency, double q = 0.6);
  std::shared_ptr<synth::Gain> out;
  std::shared_ptr<synth::Filter> walls;
  synth::Ref end;
  Loop sheet, drops, puddles, roof, wash, wind, howl;
  bool dry = true;
};
