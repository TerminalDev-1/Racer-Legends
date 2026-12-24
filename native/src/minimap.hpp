#pragma once
// Port of minimap.js: the map on an officer's dashboard. The city in three
// dimensions, turned the way the car is heading, with an arrow over everybody
// worth a visit.
#include "../engine/panel.hpp"
#include "city.hpp"
#include "spotlight.hpp"

// An arrow that points straight down, with its tip in the middle of nowhere.
T::Geometry arrow();
struct Minimap {
  explicit Minimap(const City& town);
  struct Pin {
    P at;
    int color;
    std::string text;
    bool on; // the target
  };
  // Onto this part of the screen. `alarm` is how bright its edge flashes.
  void draw(P who, const std::vector<Pin>& list, double time, double alarm, double x, double y, double w, double h);

private:
  T::Scene scene;
  T::Camera cam;
  T::Object3D me;
  struct Mark {
    T::Object3D pin, car;
    T::Mat material;
    Piece label{80, 20, 6};
  };
  std::vector<Mark> marks;
  std::unique_ptr<T::Target> picture;
  double turn = UNSET;
};
