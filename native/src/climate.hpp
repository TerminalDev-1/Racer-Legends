#pragma once
// The clock and the weather, from weather.js.
#include <string>

struct Climate {
  double hour = 10, seconds = 0, weatherTime = 0;
  int index = 0; // of the list below
  double rain = 0, fog = 0, storm = 0;
  double flash = 0; // of lightning, set by storm.cpp
  double cover = 0.21, elevation = 0, day = 1, warm = 0;
  std::string label;
  void set(const std::string& mode);
  void update(double dt);
};
inline const char* const climates[] = {"Sunny", "Cloudy", "Rain", "Storm", "Fog", "Cloudy"};
// A minute on the clock takes three seconds, so a whole day is 72 minutes.
constexpr double daySeconds = 24 * 60 * 3, weatherSeconds = 90;
