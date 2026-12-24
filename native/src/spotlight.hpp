#pragma once
// Port of spotlight.js: makes a suspect impossible to miss. The car or the
// person glows through walls and traffic, a beam of light stands over them that
// can be seen from streets away, and a tag on the screen says who it is and how
// far. When they are out of the picture the tag waits at the edge and points
// the way.
#include "../engine/panel.hpp"
#include <functional>

constexpr int AMBER = 0xffa51f, RED = 0xff3347;
struct Car;
// One of the people to look for.
struct Sought {
  P at;
  const Car* car = nullptr; // when it is a car
  int color = AMBER;
  bool main = false; // the one being chased
  std::string text;
  double away = 0;
};
// A part of the screen that something else stands on.
struct Taken {
  double left = 0, top = 0, right = 0, bottom = 0;
  bool there() const { return right > left; }
};
struct Spotlight {
  Spotlight(T::Scene& scene, std::function<T::Geometry(const Car&)> shellOf);
  void update(const std::vector<Sought>& found, double time, double day, const T::Vector3& eye);
  // Once the camera is where it is going to be. `yaw` is the way it looks.
  struct Panels {
    Taken radar, talk, dial, street, purse;
    double top = 0; // how far down the middle of the top is taken
  };
  void tags(const std::vector<Sought>& found, const T::Camera& cam, double yaw, const Panels& on);
  void hide();

private:
  struct Mark {
    T::Object3D body, beam, ring;
    T::Ref<T::Color> tone[2];
    T::Ref<double> power[2], time;
    Piece tag{200, 36, 12}, needle{26, 26, 2};
  };
  std::vector<Mark> marks;
  std::function<T::Geometry(const Car&)> shellOf;
  T::Geometry person;
};
