#pragma once
// Port of computers.js: what the Apple Store and the Microsoft Store sell. Names
// are set in plain type and nothing copies a logo or a wallpaper; see
// THIRD_PARTY_NOTICES.md.
#include "../engine/graphics.hpp"

struct Computer {
  std::string id;
  bool apple; // or from the Microsoft Store, which decides the desktop it starts
  std::string name, kind;
  double price;
  enum { laptop, tablet, allinone, tower } form;
  int color;
  std::string about;
};
extern const std::vector<Computer> computers;
const Computer* computerById(const std::string& id);
// The picture on a screen that is switched on: soft hills of colour.
T::Mat wallpaper(bool apple);
// A model of it, about life size, standing on its base at y = 0. Laptops are
// open, facing +z. `floor` is what stands on the ground beside the table.
struct Device {
  T::Object3D root, floor;
};
Device deviceMesh(const Computer& product);
