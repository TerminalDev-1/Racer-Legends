#pragma once
// Port of cops.js: puts the police into the scene. Officers, spikes, sirens,
// the radio, the talk at the window, the cell and the court. Patrol decides what
// happens, this shows and plays it.
#include "hearing.hpp"
#include "motorbike.hpp"
#include "pullover.hpp"
#include "room.hpp"
#include "sirens.hpp"

struct Cops {
  struct Hands {
    std::function<Room&()> courtroom;
    std::function<void()> arrest; // out of the car and into handcuffs
    std::function<void()> seated; // in front of somebody at a table
    std::function<void(P)> jailed;
    std::function<void(double hour)> freed;
    std::function<void()> storm, spin;
    std::function<void(double)> shake;
    std::function<Facts()> facts; // the police add theirs to it
  };
  Cops(T::Scene& scene, Patrol& police, Sirens& sound, Hands hands);
  void cue(const std::string& what, const News& news);
  // `at` is where the player is.
  void update(double dt);
  void draw(double dt, double time, bool outdoors, P at);
  void reset();
  // What somebody said to the microphone. False when it was not for them.
  bool hear(const std::string& text) { return trial.hear(text) || talk.hear(text); }
  // Where the player sits or stands: the interrogation room, the court or a cell.
  Room* room() const;
  bool talking() const { return talk.open(); }
  Dialog panel;
  Hearing trial;
  // The screen goes dark with these words on it.
  bool dark = false, sudden = false;
  std::string title, detail;

  T::Object3D spikes; // across a lane

private:
  Patrol& police;
  Sirens& sound;
  Hands hands;
  Pullover talk;
  std::vector<std::unique_ptr<Pedestrian>> officers, sentries;
  Motorbikes bikes;
  T::Mat warn;
  std::optional<P> shown;
  double shownFor = 0;
  std::unique_ptr<Room> station_, block;
  int seated = 0; // the scene that is about to begin
  std::map<std::string, size_t> turn;
  std::shared_ptr<bool> alive = std::make_shared<bool>(true), rights = std::make_shared<bool>(false);
  void transmit(const std::string& key);
  void blackout(const std::string& title, const std::string& detail);
  void leaveRoom();
  Person* officer() const;
};
