#pragma once
// Port of umbrella.js: umbrellas for everybody on the pavement when it rains, one
// batch for the canopies and one for the sticks, whoever is underneath.
#include "../engine/graphics.hpp"

struct Umbrellas {
  Umbrellas(const T::Object3D& scene, int room);
  void start() { count = 0; }
  // Over the right shoulder of somebody who stands at p.
  void add(P p, double floor, double tall, double id);
  void done();

private:
  T::Object3D cloth, stick;
  int room, count = 0;
};
