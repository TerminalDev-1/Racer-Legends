#pragma once
// Port of world.js. World coordinates are metres. A positive lane sign means
// right-hand traffic.
#include <string>

enum class Region { uk, pk, in, us };
struct World {
  const char *key, *city, *country, *code, *road, *river, *money, *cashName, *sky;
  int paint, stone, police, shirt;
  const char* sights[5];
};
extern const World worlds[4];
extern Region region;
extern const World* world;
extern int laneSign;
// The country in the save, or the one just flown to.
Region currentWorld();
// Everything that depends on the country is laid out again, in the order the
// files need each other. Has to run once before anything else.
void startWorld(Region r);
std::string money(double n);
