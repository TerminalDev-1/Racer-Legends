#pragma once
// Port of fabric.js: how skin, eyes, hair and clothes look.
#include "../engine/graphics.hpp"

using Talk = T::Ref<double>; // how far the jaw drops right now
struct Skin {
  Talk speak{};
  bool hand = false;
  double rough = 0.5;
};
T::Mat skin(int colour, int hair, const Skin& how = {});
T::Mat eyeball(int iris);
// kind: 0 strands, 1 short and dense, 2 curls, 3 knitted wool, 4 horsehair, 5 a
// scarf, 6 strands from a parting, 7 strands pulled back
T::Mat hairy(int colour, int kind, const Talk& speak = {});
struct Cloth {
  int color = 0x777777, second = 0x15171b, third = 0, pattern = 0, word = -1;
  double rough = 0.88;
  bool yours = false; // the player's jacket, in whatever colour that is
  const char* shape = nullptr;
};
// People who wear the same thing share it.
T::Mat wearing(const std::string& part, const Cloth& look, bool woman = false, double cover = 9);
// The player's jacket. Every room draws its own copy of the player, so they all
// change at once.
struct Jacket {
  const char* name;
  int color;
};
extern const Jacket jackets[6];
void changeJacket(int index);
