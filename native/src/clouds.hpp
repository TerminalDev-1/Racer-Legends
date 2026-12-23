#pragma once
// Port of clouds.js. Clouds with real volume: rays march through a layer of air
// between 1.1 and 3.4 km up, and at every step a second march towards the sun
// finds how much light is left. That is far too much work for one frame, so the
// whole sky is painted into a panorama a tile at a time.
#include "../engine/graphics.hpp"

constexpr double deck = 1700;
struct SkyUniforms;
// The block of cloud shapes, for anything else made of cloud.
extern const T::Ref<T::Tex> billows;
struct Clouds {
  explicit Clouds(SkyUniforms& uniforms);
  void paint(double seconds, const T::Vector3& eye);

private:
  struct Sky {
    std::shared_ptr<T::Target> target;
    T::Vector2 drift;
    T::Vector3 sun;
    double cover = -1;
  };
  SkyUniforms& u;
  Sky skies[3];
  int before = 0, after = 1, next = 2, tile = 0, beat = 0;
  double worked = 0;
  bool cut = true;
  T::Mat brush;
  T::Ref<T::Vector3> light = T::ref<T::Vector3>({0, 1, 0});
  T::Ref<T::Vector2> drift = T::ref<T::Vector2>({});
  T::Ref<double> cover = T::ref(0.0), time = T::ref(0.0);
  T::Vector2 wind;
  T::Vector3 glow;
  void begin(double seconds);
  void work(int count);
  void turn();
};
