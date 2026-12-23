#pragma once
// Port of sirens.js: every sound of the police and of anything that gets hit.
// Sirens with Doppler shift and street echo, radio squelch, doors, footsteps,
// tyres and impacts, all of them made up on the spot.
#include "../engine/synth.hpp"
#include "network.hpp"
#include <functional>
#include <optional>

struct Voice { // something with a siren and an engine that can be heard
  P at;
  double speed = 0; // km/h
  bool active = true, siren = false, own = false;
};
struct Sirens {
  Sirens();
  ~Sirens();
  enum class Tune { none, stop, chase };
  // Follows each cruiser: loudness, direction and pitch come from where it is.
  void update(P listener, const std::vector<Voice>& units, double dt, Tune siren, bool quiet, bool duck = false);

  void door(std::optional<P> at = {});
  void step(P at);
  void cuffs();
  void slam();
  void paper();
  void cell();
  void glass();
  void cash();
  void ding();
  void lock();
  // Rings until it is stopped. `where` tells where it hangs, or nothing while
  // standing inside.
  void alarm(std::function<std::optional<P>()> where);
  void stopAlarm();
  void hum(bool on); // of the lamps in a cell
  void radio(bool closing = false);
  void carrier(double seconds); // static under a voice on the radio
  void endCarrier();
  void airhorn(std::optional<P> at = {});
  void burst();
  void splash(double force = 1);
  void under(double seconds = 5);
  void unfold();
  void gunshot(P at);
  void ricochet(P at);
  void gavel();
  void punch(bool hit);
  void scrape();
  void crash(double force = 1);
  void screech(double at = 0);
  void tone(double frequency, double length); // a plain beep of the interface

private:
  using To = std::shared_ptr<synth::Gain>;
  struct Speaker {
    std::shared_ptr<synth::Tone> horn, motor;
    std::shared_ptr<synth::Filter> air;
    To level, idle;
    std::shared_ptr<synth::Panner> pan;
    double clock = 0, away = UNSET;
  };
  struct Burst {
    double at = 0, length, level;
    synth::Filter::Kind kind = synth::Filter::Kind::band;
    double from, until = UNSET, q = 1;
  };
  struct Note {
    double at = 0, length, level, from, until = UNSET;
    synth::WaveRef wave = synth::sine();
  };
  To out, echo;
  synth::Ref end;
  std::vector<Speaker> speakers;
  P ear;
  bool silent = false;
  std::function<std::optional<P>()> ringing;
  double bell = 0;
  To belled, humming;
  std::shared_ptr<synth::Player> air;
  Speaker speaker();
  To place(std::optional<P> at = {}, double reach = 14);
  void noise(const To& to, const Burst& b);
  void pitch(const To& to, const Note& n);
  void ring();
};
