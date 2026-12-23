#pragma once
// Port of main.js: one life in the city, from the moment it is built until
// another one is picked.
#include "asphalt.hpp"
#include "beat.hpp"
#include "car.hpp"
#include "cinema.hpp"
#include "city.hpp"
#include "citychase.hpp"
#include "clouds.hpp"
#include "engine.hpp"
#include "environment.hpp"
#include "hud.hpp"
#include "lobby.hpp"
#include "menu.hpp"
#include "sirens.hpp"
#include "storm.hpp"
#include "world.hpp"
#include "wreck.hpp"

constexpr double KM = 1.609344;
// What the command line can ask for, for tests and pictures.
struct Options {
  std::string shot, region, sky, time, car, life, saves;
  std::vector<double> view; // where the camera is, where it looks and the lens
  double at[3] = {UNSET, 0, 0};
  int w = 1440, h = 810, from = 0, every = 0, frames = 0, bench = 0, menu = -1, again = 0; // how often to build the city again
  std::vector<std::pair<int, Key>> presses;                                                // which key goes down in which frame
  bool forward = false, plain = false;                                                     // without the dashboard
  double turn = 0;
  bool testing() const { return !shot.empty() || bench; } // leaves the saves alone
};
extern Options options;

struct Game {
  Game();
  void frame(double dt);
  void still(double dt);            // paused: the same picture again
  void hall(double dt, Menu& menu); // behind the menu
  void key(Key k);                  // for everything but driving
  void click(double x, double y);
  void turn(double dx, double dy); // of the camera
  MovementKeys keys;
  bool paused = false, away = false; // away: somebody is looking at another window
  Cinema& film() { return cinema; }

private:
  T::Scene scene;
  T::Camera cam;
  Atmosphere sky{scene};
  Lightning lightning;
  Bolts bolts{scene};
  Clouds clouds{sky.uniforms};
  Skylight relight{scene, sky};
  PlayerCar ride{scene};
  Pavement pavement = asphalt();
  City town = city(scene, pavement.material, sky.uniforms.phase, sky.uniforms.sunDir, sky.uniforms.time);
  Ocean water{scene};
  T::Object3D cabin = T::Group();
  std::shared_ptr<T::Lamp> lamp = std::make_shared<T::Lamp>();
  Cinema cinema{scene, cam, town.street, pavement, ride.car, cabin, sky, water};
  Lobby lobby{scene, sky, lamp, pavement.beacon};
  Ledger ledger;
  Traffic traffic{scene};
  RoadRules rules;
  std::unique_ptr<Patrol> police;
  std::unique_ptr<CityChase> run; // only in City Chase
  std::unique_ptr<Beat> beat;     // only on duty

  P vehicle{120 + laneSign * 2.2, 60, 0};
  Model model;
  Gears gears;
  double speed = 0, steer = 0, look = 0, pitch = 0, chase = 0; // km/h
  bool reverse = false, dragged = false;
  Drive action = Drive::none;
  std::string doing = "Parked"; // what the dial says
  Damage damage;
  Aftermath scars{scene};
  Hud hud;
  EngineSound motor;
  Sirens sound;
  WeatherSound weather;
  double onAir = 0; // seconds until the radio goes quiet again
  int lampsLeft = 2;
  std::map<const T::Node*, T::Vector3> homes; // of the indicators
  std::optional<Motion> motion;               // sliding after a crash, out of control
  double recovery = 0, impactTimer = 0, shake = 0, slew = 0, smoking = 0, seconds = 0, black = 0, helping = 16;
  std::string night;

  double mph() const { return speed / KM; }
  Body body() const;
  // On duty with the siren on: the road belongs to the police car.
  bool pursuing() const { return beat && beat->urgent(); }
  void drive(const std::string& id, int color);
  void restart();
  void advance(double dt);
  void showDamage();
  void listen(double dt, bool quiet); // to all of it
  void transmit();
  void streets(double dt);             // everybody else
  void heard(const std::string& what); // from the police
  std::optional<Unit> sighted(P me);
  bool yieldAtJunction(P from, P to) const;
  bool impact(Car* other, const Touch& touch);
  bool nudge(Car* other, const Touch& touch, const Rebound& hit, P theirs);
  void skidding(double dt);
  void wearAndTear(double dt);
  void move(double dt);
  void aim(double dt);
  void render();
  void dashboard(double dt);
  Situation situation();
};
