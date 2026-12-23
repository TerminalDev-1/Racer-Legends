#pragma once
// Port of water.js: the river, from above and from below.
#include "../engine/graphics.hpp"

struct Ocean {
  T::Ref<double> clock = T::ref(0.0), light = T::ref(1.0), rough = T::ref(0.0), rain = T::ref(0.0), haze = T::ref(0.003);
  T::Ref<T::Color> horizon = T::ref<T::Color>({}), sunlight = T::ref<T::Color>({});
  T::Ref<T::Vector3> direction = T::ref<T::Vector3>({}), eye = T::ref<T::Vector3>({});
  T::Ref<T::Tex> mirrorMap = T::ref<T::Tex>({});
  T::Ref<T::Matrix4> mirrorProjection = T::ref<T::Matrix4>({});
  T::Ref<T::Vector4> beam = T::ref<T::Vector4>({});
  T::Ref<T::Vector4> boats[6];
  T::Object3D sea, bed; // the river bed, only seen from below
  explicit Ocean(T::Scene& scene);
};
