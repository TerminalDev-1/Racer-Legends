#pragma once
// Port of studio.js: Studio 1 of Racer Legends News. The desk is at -z, cameras
// and crew in the middle, the control room behind glass on the left and the
// weather wall on the right.
#include "newsroom.hpp"
#include "room.hpp"

struct Studio : Room {
  Studio();
  // The picture from one of the studio cameras.
  std::function<T::Camera&(const Newsroom::Slot&)> shot;
  std::function<void(double time, const Newsroom::Slot&)> people;
};
// `wall` is the picture behind the anchors, `air` what is being sent.
std::unique_ptr<Studio> studio(const T::Tex& wall, const T::Tex& air, std::function<const Newsroom::Slot&()> program);
