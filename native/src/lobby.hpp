#pragma once
// Port of lobby.js: the picture behind the menu. Every life has its own corner
// of town, its own time of day and its own weather.
#include "car.hpp"
#include "ledger.hpp"
#include "weather.hpp"

struct Lobby {
  // `lamp` is the headlight of the player's car, which has nothing to do while
  // the menu is up. `blue` is the light of the police on the wet road.
  Lobby(T::Scene& scene, Atmosphere& sky, std::shared_ptr<T::Lamp> lamp, T::Ref<T::Vector4> blue) : scene(scene), sky(sky), lamp(std::move(lamp)), blue(std::move(blue)) {}
  int on = -1;
  void show(int life);
  void hide();
  // `taken` is the share of the window, from the left, that the menu covers.
  void shot(T::Camera& cam, double dt, double taken);

private:
  struct Parked {
    Rig rig;
    T::Object3D root;
  };
  T::Scene& scene;
  Atmosphere& sky;
  std::shared_ptr<T::Lamp> lamp;
  T::Ref<T::Vector4> blue;
  std::map<std::string, Parked> cars;
  std::vector<Parked> cruisers;
  Parked* car = nullptr;
  std::optional<Climate> before; // the sky as the game left it
  double time = 0;
  Parked park(const std::string& id);
  void clear();
};
