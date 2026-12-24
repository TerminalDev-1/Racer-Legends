#pragma once
// Port of ambulance.js: the ambulance, the two medics and the people they look
// after. Rescue decides what happens, this draws it.
#include "pedestrian.hpp"
#include "rescue.hpp"

struct Paramedics {
  Paramedics(T::Scene& scene, const Rescue& rescue);
  void draw(double dt, double time, bool outdoors, double day);

private:
  struct Lamp {
    int side, order; // when it flashes; 0 are the white ones
    T::Mat light;
  };
  struct Face { // whoever is hurt keeps the same one until they are gone
    std::unique_ptr<Pedestrian> look;
    int who = -1;
    bool police = false;
  };
  const Rescue& rescue;
  T::Object3D scene, van, ward, bag;
  std::vector<T::Object3D> wheels;
  std::pair<int, T::Object3D> doors[2];
  std::vector<Lamp> blues;
  T::Mat fronts, tails, hazards;
  std::vector<Face> people;
  std::unique_ptr<Pedestrian> medics[2];
  struct Down { // the bag, on the ground next to a patient
    P at;
    bool on = false;
  } spot;
  double spin = 0;
  int rehearsal = 20;
  void build();
  void drive(const Ambulance& v, double dt, double time, double day);
};
