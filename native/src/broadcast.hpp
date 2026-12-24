#pragma once
// Port of broadcast.js. Puts the programme together: studio cameras, the
// helicopter, photos, the lower third and the ticker. One picture goes to the
// big screen on the RLN building, the TV at home, the studio monitors and the
// phone.
#include "../engine/panel.hpp"
#include "districts.hpp"
#include "studio.hpp"

struct Broadcast {
  struct Info {
    std::function<std::string()> clock, weather, forecast;
    std::function<void(const T::Vector3&)> reveal; // the part of the city around a camera
  };
  struct Focus { // whoever the helicopter follows
    T::Vector3 at;
    std::function<void(bool)> show;
  };
  Broadcast(Newsroom& news, T::Scene& city, const std::vector<Door>& doors, Info info);
  const T::Tex& air() const { return sent.texture; }
  Studio& room();
  // The photo that goes with a story, or nothing.
  const Canvas* picture(const Report& story) const;
  // Keeps the frame the game has just drawn.
  void photograph(const Report& story, const T::Tex& frame);
  // `rate` is how many pictures a second somebody needs, 0 for none.
  void update(double dt, double time, double rate, const Focus& focus);
  int photos = 0; // taken so far

private:
  Newsroom& news;
  T::Scene& city;
  Info info;
  T::Target sent, wall, raw;
  std::unique_ptr<Studio> built;
  struct Photo {
    std::unique_ptr<T::Target> target;
    std::shared_ptr<Canvas> copy;
  };
  std::map<std::string, Photo> album; // by story
  std::map<std::string, P> places;
  T::Camera chopper;
  T::Cascade shade; // the studio has shadows of its own
  double wait = 0, swing = 0.6;
  bool first = true;
  Piece title{960, 104, 0}, strip{10, 44, 0}, clock{118, 44, 0}, bug{92, 42, 0}, badge{84, 38, 0}, sky{190, 38, 0}, card{270, 250, 0}, word{350, 198, 0}, logos{1536, 448, 0},
      plain{8, 8, 0};
  const T::Target* photo(const Report& s) const;
  void shoot(T::Scene& what, T::Camera& eye);
  // Part of a picture, as large as it takes to cover a box. A `gain` applies the
  // display curve to light straight from the camera.
  void cover(const T::Target* to, const T::Tex& picture, double x, double y, double w, double h, double zoom = 1, double px = 0.5, double gain = 0) const;
  void backdrop(const T::Target* to, double x, double y, double w, double h, double time) const;
  void fill(double x, double y, double w, double h, const char* color, double alpha = 1);
  void backwall(const Newsroom::Slot& p, double time);
  void compose(const Newsroom::Slot& p, double time);
  void lower(const Newsroom::Slot& p, double time);
};
