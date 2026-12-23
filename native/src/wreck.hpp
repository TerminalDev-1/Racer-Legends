#pragma once
// Port of wreck.js: bent bodywork, and what a crash leaves on the road.
#include "../engine/graphics.hpp"
#include "damage.hpp"

struct Dentable {
  bool instanced = false, glass = false;
};
T::Mat dentable(const T::Mat& material, Dentable how = {});
// Cuts the player's car fine enough to fold. The result bends it, and it keeps
// every original point, so a repair gives back the exact same car.
std::function<void(const std::vector<Dent>&)> bodyshop(const T::Object3D& car, const std::vector<T::Object3D>& wheels);
// The bodywork ahead of the windscreen, for the view from the driver's seat.
T::Object3D bonnet(const T::Object3D& car, const std::vector<T::Object3D>& wheels, double limit = 1);

// What a crash leaves behind.
struct Aftermath {
  explicit Aftermath(T::Scene& scene);
  // `normal` points from the struck thing to the car.
  void burst(const Touch& touch, double closing, const std::vector<int>& colors);
  void scrape(P at, P normal, int many = 5, double pace = 4);
  // `light` 0 is oil smoke, 1 is steam and dust.
  void puff(const T::Vector3& at, double light, double alpha, double vx = 0, double vz = 0);
  // Rubber from one tyre, between two frames.
  void skid(P from, P to, double strength);
  void update(double dt, double day);
  void clear();

private:
  struct Piece {
    T::Vector3 at, v, turn;
    double spin = 0, size = 0;
    bool rest = true;
  };
  struct Spark {
    T::Vector3 at, v;
    double life = -2;
  };
  struct Puff {
    T::Vector3 at;
    double light = 0, alpha = 0, vx = 0, vz = 0, age = 0, span = 0, turn = 0;
  };
  std::vector<Piece> pieces;
  std::vector<Spark> sparks;
  std::vector<Puff> puffs;
  size_t nextPiece = 0, nextSpark = 0, nextPuff = 0, nextMark = 0;
  bool moving = false;
  T::Object3D litter, spark, smoke, tracks;
  T::Ref<double> daylight = T::ref(1.0);
};
