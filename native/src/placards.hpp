#pragma once
// Port of placards.js. Anthropic mode: everybody near you has something to say
// about it, in a speech bubble over their (removed, for safety) face. Each person
// always says the same thing, so walking past somebody twice reads the same.
#include "crowd.hpp"

struct Piece;
const char* tagFor(int id);
struct Placards {
  void draw(const std::map<int, Crowd::Actor*>& cast, const T::Camera& camera);

private:
  std::map<std::string, std::shared_ptr<Piece>> pieces;
};
