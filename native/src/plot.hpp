#pragma once
// A piece of the city, usually one block. Everything in it that shares a shape
// and a material is drawn in one go. In city.js this is the function `group`.
#include "../engine/graphics.hpp"
#include "districts.hpp"

struct Plot {
  struct Work {
    struct Batch {
      T::Mat m;
      T::Geometry geo;
      std::vector<float> items; // as an instanced mesh keeps them
    };
    std::vector<Batch> batches;
    size_t last = 0;
    // The openings in the pavement of a yard; nothing stands there.
    std::vector<Gate> gates;
    bool clearing = false;
  };
  std::shared_ptr<Work> work = std::make_shared<Work>();
  T::Object3D root;
  T::Mat bulb;
  // Colours are written 0xrrggbb. Without a material it is masonry, and
  // without a shape it is a box.
  void box(double color, double u, double y, double v, double w, double h, double l, const T::Mat& m = {}, const T::Geometry& geo = {}, double rotation = 0) const;
  void tree(double u, double v, double ground = 0) const;
  void bush(double u, double v, double size, double ground = -0.09) const;
  void palmTree(double u, double v) const;
  // Planters, bins, hydrants and post boxes between the trees.
  void furniture(double side, double k) const;
  void lamp(double u, double v, double side) const;
  void house(double u, double v, double h) const;
  void finish() const;
};
// What every plot is built from.
struct Stock {
  T::Mat walls, stone, bulb;
  T::Geometry cube, round, roof, trunk, crown, palmTrunk, frond;
  T::Mat leaves, fronds;
  std::vector<T::Object3D> chunks;
};
extern Stock stock;
struct Grouper {
  T::Scene* scene;
  // One called "tall" can be seen from the other side of town.
  Plot operator()(double x, double z, const std::string& name = "", const std::vector<Gate>& gates = {}) const;
};
// Reusable enamel signs, lit like the rest of the street.
T::Object3D board(const T::Object3D& parent, const std::string& text, double x, double y, double z, double width, double height, double yaw, const std::string& color = "#16488b", const std::string& ink = "white");
inline T::Object3D board(T::Scene& scene, const std::string& text, double x, double y, double z, double width, double height, double yaw, const std::string& color = "#16488b", const std::string& ink = "white") {
  return board(scene.root, text, x, y, z, width, height, yaw, color, ink);
}
// The one generator that the whole city is laid out with.
using Random = std::function<double()>;
double cityRandom();
void seedCity(double seed);
using Solid4 = std::function<void(double x, double z, double w, double l)>;
// Where people cannot walk, in half sizes.
struct Block4 {
  double x, z, w, l;
};
struct Door {
  double avenue = 0, x = 0, z = 0, side = 0;
  int style = 0;
  std::string house = "";
};
