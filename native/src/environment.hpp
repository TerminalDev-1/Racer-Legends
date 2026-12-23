#pragma once
// Port of environment.js. Lights every surface from the real sky: captures it
// above a street canyon and blurs it for rough materials, again whenever the
// light has changed.
#include "weather.hpp"

// What shiny things indoors reflect: a white room with lamps. Made once.
T::Tex roomLight();

struct Skylight {
  Skylight(T::Scene& scene, const Atmosphere& sky);
  void update(double seconds);

private:
  T::Scene& scene;
  SkyUniforms u;
  T::Scene stage;
  T::Mat ground, walls;
  std::shared_ptr<T::Target> faces[6], levels[2][6][6]; // two takes, so the one in use is never drawn into
  T::Tex raw, blurred[2];
  double last[4] = {-9, 0, 0, 0}, at = -100;
  int take = 0;
};
