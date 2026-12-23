#pragma once
// Port of rain.js: falling drops and the splashes they make.
#include "../engine/graphics.hpp"
#include "climate.hpp"

struct Rainfall {
  explicit Rainfall(T::Scene& scene);
  void update(double time, const Climate& climate, const T::Color& light, double gale);
  // Drops come no closer than the car's roof while you sit inside it.
  void follow(const T::Vector3& camera, bool inside);

private:
  T::Object3D falling, hitting;
  T::Ref<double> time = T::ref(0.0), amount = T::ref(0.0), hole = T::ref(2.6);
  T::Ref<T::Vector2> wind = T::ref<T::Vector2>({});
  T::Ref<T::Color> light = T::ref<T::Color>({});
  T::Ref<T::Vector3> eye = T::ref<T::Vector3>({});
};
