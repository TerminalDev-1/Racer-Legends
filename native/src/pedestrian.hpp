#pragma once
// Port of pedestrian.js: a person who can walk, talk and do everything else.
#include "explore.hpp"
#include "people.hpp"

struct Pedestrian {
  // `outfit` is a name from the wardrobe; the player when it is empty. `keen`
  // above 1 saves detail: the person looks that many times further away than they
  // are. 0 is for pictures taken with another camera than the game's: always full
  // detail.
  Pedestrian(const T::Object3D& scene, const std::string& outfit = "", double keen = 1);
  Pedestrian(const T::Object3D& scene, const Who& who, double keen = 1, const std::string& outfit = "somebody");
  ~Pedestrian();
  Pedestrian(const Pedestrian&) = delete;
  // Where they are at this moment, and what they do. Nobody hides them.
  void draw(Person* w, bool show, double time);
  Puppet rig; // the head joint is for something worn over it, like a bike helmet

private:
  T::Object3D scene;
  Who who;
  bool police, booted;
  std::unique_ptr<Figure> look;
  T::Object3D cup, bag, bandage, shade, mobile, pistol, meter;
  std::vector<T::Object3D> joints;
  std::vector<T::Quaternion> shown;
  Pose posed = Pose::none;
  double easing = 0, clock = 0, height = 0;
  double talk = 0;                    // how far the talking hand is up, eased in and out
  double go = 0, pace = 0, cycle = 0; // how far into moving and how fast, see draw
  double seed;
  void grab(Limb& l, const T::Vector3& at, T::Vector3 pole = {0.5, -1, 0.35});
};
