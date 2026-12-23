#pragma once
// Port of engine.js: a pulse train for the exhaust, a slightly detuned intake
// and filtered road noise.
#include "../engine/synth.hpp"

struct EngineSound {
  EngineSound();
  ~EngineSound();
  // `pitch` sets the note. An electric motor has one gear, less rumble and
  // rises with the speed alone. `distance` is to whoever listens.
  void update(double kmh, bool load, bool quiet, bool microphone, double distance, double pitch, bool electric);

private:
  std::shared_ptr<synth::Gain> master, wind;
  std::shared_ptr<synth::Filter> filter;
  std::shared_ptr<synth::Tone> motors[2];
  int gear = 0;
};
