#pragma once
// Port of waterfront.js: both banks of the river and what stands along them.
#include "plot.hpp"
#include "river.hpp"

// Four metres of railing, or of the stone parapet of a bridge.
struct Panel {
  double x, z, turn;
  T::Object3D mesh;
  int i;
  T::Matrix4 matrix;
  bool stone, broken;
};
struct Quay {
  std::shared_ptr<std::vector<Panel>> panels;
  std::vector<Panel*> smash(P hit, double reach = 3.4) const;
  void mend(const P* from = nullptr, double far = 260) const;
  bool broken(double z, double x) const;
};
Quay waterfront(T::Scene& scene, const Grouper& group, const Random& random, const T::Object3D& street, const T::Mat& stone, const T::Geometry& round);
