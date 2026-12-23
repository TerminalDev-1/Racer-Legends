#pragma once
// Port of models.js, streetcars.js and the numbers in patrolcar.js: every car
// you can own, borrow or take.
#include "bodywork.hpp"

struct Look {
  std::vector<double> wheel; // radius, width, spokes
  int rim = 0xafa6a8;
  std::string lamps, tail, grille, spoiler;
  int stripe = 0, band = 0; // colours, or 0 for none
  std::string sign;
  std::vector<double> pipes;
  bool closed = false, glassRoof = false, lip = false, scoop = false, flares = false, hood = false, rack = false, spare = false, bull = false, small = false, chrome = false, fin = false, splitter = false;
};
struct Paintwork {
  std::string name;
  int color;
};
struct Model {
  std::string id, name, kind, about;
  double price = 0, top = 0, go = 1, grip = 1, stop = 1, soft = 1, eye = 0, pitch = 1;
  bool electric = false;
  std::vector<Paintwork> colors;
  CarSpec spec;
  Look look;
};
#include "models-data.hpp"
extern const std::vector<Model>& models;
extern std::vector<Model> hired;
extern const Model& patrolcar;
extern Model stolen;
const Model& steal(const std::string& kind, int color);
const Model& modelOf(const std::string& id);
void startModels();
