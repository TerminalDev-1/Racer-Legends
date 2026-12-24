#pragma once
// Port of flight-sky.js: the sky seen from a plane, with a deck of clouds to fly
// through. It draws a scene straight to the window, with its own light curve.
#include "../engine/graphics.hpp"

struct FlightSky {
  FlightSky(const T::Vector3& sun, bool saving);
  void render(T::Scene& scene, T::Camera& camera, double time);

private:
  T::Target frame{1, 1, T::Texture::half, true, 0, true}, deck{1, 1, T::Texture::half};
  T::Ref<T::Tex> weather = T::ref<T::Tex>({}), image = T::ref<T::Tex>({}), depth = T::ref<T::Tex>({}), clouds = T::ref<T::Tex>({});
  T::Ref<double> seconds = T::ref(0.0);
  T::Ref<T::Vector3> solar, eye = T::ref<T::Vector3>({});
  T::Ref<T::Matrix4> basis = T::ref<T::Matrix4>({});
  T::Ref<T::Vector2> lens = T::ref<T::Vector2>({}), clip = T::ref<T::Vector2>({});
  T::Mat fog, finish;
  bool saving;
};
