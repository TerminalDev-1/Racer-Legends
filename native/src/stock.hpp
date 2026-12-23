#pragma once
// Port of stock.js: what each shop sells, on its shelves and on the two islands
// in the middle. Everything is one of five shapes, placed again when you walk in.
#include "../engine/graphics.hpp"

struct Business;
struct Shelves {
  explicit Shelves(T::Scene& scene);
  void fill(const Business& b);

private:
  enum Shape { box, can, cone, ball, glow };
  T::Object3D sets[5];
  void put(Shape key, int color, double x, double y, double z, double w, double h, double d, double turn = 0, double lean = 0);
};
