#pragma once
// Port of damage.js. What crashes have done to the player's car. Dents are
// stored in the car's own frame: where they are, which way the metal was pushed
// and how hard.
#include "collisions.hpp"
#include <map>
#include <string>

struct Dent {
  double x = 0, z = 0, nx = 0, nz = 0, power = 0;
};
constexpr double HALF_WIDTH = 1.1, HALF_LENGTH = 2.43;
// The touch is in the world, `closing` in metres per second.
Dent dentOn(P car, const Touch& touch, double closing);
struct Point3 {
  double x, y, z;
};
// Moves a point of the bodywork, given in the car's frame.
Point3 bend(Point3 p, const std::vector<Dent>& dents);

struct Damage {
  std::vector<Dent> dents;
  double soft = 1; // how easily this car bends
  std::string key;
  // Every car keeps its own dents.
  void load(const std::string& key);
  void save() const;
  Dent hit(P car, const Touch& touch, double closing);
  double total() const;  // 0 is showroom, 1 is scrap
  int condition() const; // what the dashboard shows: 100 is a perfect car, and only that
  // How far the metal is pushed in around the car, from 0 to 1.
  std::map<std::string, double> zones() const;
  double front() const;
  // A bent car is slower and pulls towards the side that was hit.
  double pace() const;
  double pull() const;
  double cost() const;
  void repair();
};
