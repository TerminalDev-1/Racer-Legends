#pragma once
// Port of wardrobe.js: who everybody is and what they wear.
#include "fabric.hpp"
#include <optional>

struct Garment {
  std::string part;
  Cloth look{};
  explicit operator bool() const { return !part.empty(); }
};
enum class Carry { nothing, cup, phone, bag };
struct Who {
  std::string face, hair;
  bool woman = false;
  int skin = 0xc48f68, hairColour = 0x17110d, iris = 0x4a2c18;
  Garment top, legs, shoes, hat{};
  int browColour = -1; // like the hair, unless it says something else
  bool beard = false;
  int beardColour = -1;
  std::optional<Cloth> hood{}, vest{}, belt{}, apron{}, pack{}, gloves{};
  bool radio = false, stethoscope = false, headset = false, chain = false, earrings = false, blank = false;
  int glasses = 0, headphones = 0;
  Carry carry = Carry::nothing;
  int bag = 0;
  double tall = 1;
};
// Whoever happens to walk by.
extern std::vector<Who> passers;
constexpr int MASK = 0xe2d7c4;
// The clothes that go with a name. Where there are several, `which` picks one.
const Who& dressed(const std::string& name, int which = 0);
int castOf(const std::string& name);
// Again after every change of life or country.
void startWardrobe();
