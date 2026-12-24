#pragma once
// Port of cinema.js. Light stays linear through the scene passes. Only the
// final full-screen triangle applies the display curve.
#include "mirrors.hpp"
#include "weather.hpp"

struct Cinema {
  Cinema(T::Scene& scene, T::Camera& camera, const T::Object3D& street, Pavement& pavement, const T::Object3D& car, const T::Object3D& cabin, Atmosphere& sky, Ocean& water);
  // `room` is another scene to show instead of the city, such as a shop.
  void render(T::Scene* room = nullptr);
  const T::Tex& last() const { return finished.texture; } // the last frame, without anything on top
  bool saving = false;                                    // the computer cannot keep up
  double cost = 0;                                        // of a frame on the graphics card, in milliseconds
  double sharpest = 1;                                    // what the player allows, from 0.5 to 1

private:
  T::Scene& scene;
  T::Camera& camera;
  T::Object3D street, car, cabin;
  Pavement& pavement;
  Atmosphere& sky;
  Ocean& water;
  LiveStreet live;
  T::Target frame, road, shafts, smoothShafts, finished, corners;
  std::vector<std::shared_ptr<T::Target>> down, up;
  struct Pass {
    T::Mat material;
    T::Ref<T::Tex> src = T::ref<T::Tex>({}), base = T::ref<T::Tex>({});
    T::Ref<T::Vector2> texel = T::ref<T::Vector2>({});
    T::Ref<double> first = T::ref(0.0);
  } shrink, grow, settle, present;
  T::Mat ray, contact, grade;
  T::Ref<T::Vector3> sun = T::ref<T::Vector3>({}), shaftColor = T::ref<T::Vector3>({}), sunTint = T::ref<T::Vector3>({}), air = T::ref<T::Vector3>({}),
                     eye = T::ref<T::Vector3>({}), corner[3];
  T::Ref<T::Vector4> sunAt = T::ref<T::Vector4>({});
  T::Ref<T::Vector2> size = T::ref<T::Vector2>({}), slant = T::ref<T::Vector2>({}), zRange = T::ref<T::Vector2>({});
  T::Ref<T::Matrix4> before = T::ref<T::Matrix4>({});
  T::Ref<double> aspect = T::ref(1.0), murky = T::ref(0.0), exposure = T::ref(1.0), windshield = T::ref(0.0), streak = T::ref(0.0);
  T::Matrix4 earlier;
  std::vector<T::Object3D> hidden;
  double missed = 0, scale = 1, then = 0;
  int frames = 0, slow = 0, fast = 0, ticks = 0;
  unsigned query = 0;
  bool asking = false;
  void hide(bool on);
  void develop(bool room);
  void draw(T::Scene* room);
};
