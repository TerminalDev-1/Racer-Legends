#pragma once
// Port of effects.js: brake lights, nitro flames and the surface of the road.
#include "../engine/graphics.hpp"
#include "gears.hpp"

std::function<void(Drive)> lights(const T::Object3D& car, const T::Vector3& tail, const std::vector<T::Vector3>& jets);
struct Pavement {
  T::Mat material;
  T::Ref<T::Vector4> vehicle = T::ref<T::Vector4>({}), beacon = T::ref<T::Vector4>({});
  T::Ref<T::Tex> reflection = T::ref<T::Tex>({});
  T::Ref<T::Matrix4> project = T::ref<T::Matrix4>({});
  T::Ref<double> rain = T::ref(0.0);
  T::Ref<T::Vector3> sun = T::ref<T::Vector3>({}), tint = T::ref<T::Vector3>({1, 1, 1});
};
Pavement asphalt();
