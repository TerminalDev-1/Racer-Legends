#pragma once
// Port of mirrors.js: what the street around you looks like from all sides,
// drawn one side per frame. Paint, glass and every window reflect it.
#include "../engine/graphics.hpp"

void mirrorUniforms(T::Uniforms& u);
struct Polish {
  double gain = 1, coat = 1;
  bool flakes = false;
};
// Gives a car material the live reflection in place of the blurred sky light.
T::Mat polish(const T::Mat& material, Polish how = {});
struct LiveStreet {
  LiveStreet();
  // Call this every frame. One side is drawn every `pause` frames.
  void capture(T::Scene& scene, const T::Vector3& at, int pause);

private:
  struct Eye {
    T::Tex texture;
    std::shared_ptr<T::Target> sides[6];
    T::Vector3 position;
  } eyes[3];
  int live = 0, side = 0, wait = 0;
  bool ready = false;
  void show(int past, int next);
  void draw(T::Scene& scene, Eye& eye, int side);
};
