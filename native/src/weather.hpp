#pragma once
// Port of weather.js: the sky, the time of day and how it lights the city.
#include "effects.hpp"
#include "rain.hpp"
#include "sunlight.hpp"
#include "water.hpp"

struct SkyUniforms {
  T::Ref<double> time = T::ref(0.0), phase = T::ref(1.0), day = T::ref(1.0), warm = T::ref(0.0), cover = T::ref(0.0), mist = T::ref(0.0), storm = T::ref(0.0), flash = T::ref(0.0),
                 disc = T::ref(1.0), turn = T::ref(1.0);
  T::Ref<T::Vector3> sunDir = T::ref<T::Vector3>({0, 1, 0});
  T::Ref<T::Tex> noiseMap = T::ref<T::Tex>({}), cloudsBefore = T::ref<T::Tex>({}), cloudsAfter = T::ref<T::Tex>({});
  T::Ref<T::Vector2> slipBefore = T::ref<T::Vector2>({}), slipAfter = T::ref<T::Vector2>({});
};
struct Atmosphere {
  Climate climate;
  SkyUniforms uniforms;
  T::Object3D dome;
  explicit Atmosphere(T::Scene& scene);
  void update(T::Scene& scene, double dt, Ocean& water, Pavement& pavement);
  // `inside` a car there is no rain right next to the eye.
  void position(T::Scene& scene, const T::Vector3& camera, bool inside, const T::Vector3& view);

  Sunlight sun;

private:
  Rainfall rain;
};
