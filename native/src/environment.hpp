#pragma once
// Port of environment.js. Lights every surface from the real sky: captures it
// above a street canyon and blurs it for rough materials, again whenever the
// light has changed.
#include "weather.hpp"

struct Skylight {
  Skylight(T::Scene& scene, const Atmosphere& sky);
  void update(double seconds);

private:
  T::Scene& scene;
  SkyUniforms u;
  T::Scene stage;
  T::Mat ground, walls, blur;
  std::shared_ptr<T::Target> faces[6], levels[2][6][6]; // two takes, so the one in use is never drawn into
  T::Tex raw, blurred[2];
  T::Ref<T::Tex> source = T::ref<T::Tex>({});
  T::Ref<double> side = T::ref(0.0), rough = T::ref(0.0);
  double last[4] = {-9, 0, 0, 0}, at = -100;
  int take = 0;
};
