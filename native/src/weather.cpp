// Port of weather.js.
#include "weather.hpp"
#include "clouds.hpp"
#include "glsl/clouds.hpp"
#include "glsl/weather.hpp"
#include "greenery.hpp"
#include <cstdio>

static double smooth(double v) { return util::smoothstep(v, 0, 1); }
void Climate::set(const std::string& mode) {
  if (mode == "Day")
    hour = 10;
  else if (mode == "Evening")
    hour = 17.7;
  else if (mode == "Night")
    hour = 23;
  else if (mode == "Dawn")
    hour = 6.2;
  else
    for (int i = 5; i >= 0; i--)
      if (mode == climates[i]) index = i, weatherTime = 0;
}
void Climate::update(double dt) {
  seconds += dt;
  hour = std::fmod(hour + 24 * dt / daySeconds, 24);
  weatherTime += dt;
  while (weatherTime >= weatherSeconds) weatherTime -= weatherSeconds, index = (index + 1) % 6;
  const std::string kind = climates[index];
  const double blend = 1 - std::exp(-dt * 0.36);
  rain += ((kind == "Rain" || kind == "Storm") - rain) * blend;
  storm += ((kind == "Storm") - storm) * blend;
  cover += ((kind == "Sunny" ? 0.21 : kind == "Cloudy" ? 0.68 : 0.95) - cover) * blend;
  fog += ((kind == "Fog") - fog) * blend;
  elevation = std::sin(PI * (hour - 6) / 12);
  day = smooth((elevation + 0.18) / 0.48);
  warm = 1 - smooth(std::abs(elevation - 0.055) / 0.25);
  char text[64];
  std::snprintf(text, sizeof text, "%02d:%02d  \u00b7  %s", int(hour), int(std::fmod(hour, 1) * 60), kind == "Sunny" && day < 0.4 ? "Clear" : kind.c_str());
  label = text;
}
Atmosphere::Atmosphere(T::Scene& scene) : sun(scene), rain(scene) {
  std::vector<uint8_t> grain(256 * 256);
  for (auto& g : grain) g = uint8_t(util::random() * 256);
  auto map = T::DataTexture(std::move(grain), 256, 256, T::Texture::red);
  map->repeatX = map->repeatY = true;
  map->mipmaps = false;
  auto& u = uniforms;
  u.noiseMap->value = map;
  dome = T::Mesh(T::SphereGeometry(1100, 40, 20), T::ShaderMaterial("varying vec3 v;void main(){v=position;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}",
                                                                    T::fillIn(glsl::skyShader, {{"panorama", glsl::panorama}, {"deck.toFixed(1)", T::fixed(deck, 1)}}),
                                                                    {{"time", u.time},
                                                                     {"day", u.day},
                                                                     {"warm", u.warm},
                                                                     {"cover", u.cover},
                                                                     {"mist", u.mist},
                                                                     {"storm", u.storm},
                                                                     {"flash", u.flash},
                                                                     {"disc", u.disc},
                                                                     {"turn", u.turn},
                                                                     {"sunDir", u.sunDir},
                                                                     {"noiseMap", u.noiseMap},
                                                                     {"cloudsBefore", u.cloudsBefore},
                                                                     {"cloudsAfter", u.cloudsAfter},
                                                                     {"slipBefore", u.slipBefore},
                                                                     {"slipAfter", u.slipAfter}},
                                                                    {.side = T::BackSide, .depthWrite = false}));
  dome->renderOrder = 500;
  dome->frustumCulled = false;
  scene.add(dome);
}
void Atmosphere::update(T::Scene& scene, double dt, Ocean& water, Pavement& pavement) {
  climate.update(dt);
  static const T::Color night(0x253553), blue(0xcfe4f7), gold(0xffac76), murk(0.46, 0.5, 0.57), gray(0x9bafc2), moon(0xaec7ff), white(0xfff0d9);
  const auto& [hour, seconds, passed, index, wet, fog, storm, flash, cover, elevation, day, warm, label] = climate;
  auto& u = uniforms;
  u.time->value = seconds;
  u.day->value = day;
  u.warm->value = warm;
  u.cover->value = cover;
  u.mist->value = fog;
  u.storm->value = storm;
  u.flash->value = flash;
  u.phase->value = day * 2 - 1 - warm * 0.34;
  // Kept off the zenith, so shadows reach into the streets, yet high enough
  // through the afternoon to leave part of the road in the sun.
  const T::Vector3 dir = T::Vector3{0.76 * std::cos((hour - 6) * PI / 12), 0.84 * util::sign(elevation) * std::pow(std::abs(elevation), 0.75), -0.48}.normalize();
  u.sunDir->value = dir;
  T::Color haze = T::Color(night)
                      .lerp(blue, day)
                      .lerp(T::Color(gold).multiplyScalar(util::lerp(0.14, 1, util::smoothstep(day, 0, 0.6)) * (1 - 0.45 * cover * (1 - day))), warm)
                      .lerp(gray, day * cover * 0.42)
                      .multiplyScalar(1 - 0.5 * cover * (1 - day));
  haze.lerp(T::Color(haze).multiply(murk), storm);
  scene.fogColor = haze;
  scene.fogDensity = 0.0023 + cover * 0.0011 + fog * 0.017 + wet * 0.003;
  scene.sky = T::Color(0.8, 0.86, 0.96).lerp(gray, cover * 0.44);
  scene.ground = T::Color(0.33, 0.245, 0.19);
  // Sunny days are all contrast: strong light, deep blue shade. Cloud evens it
  // out again.
  scene.ambient = 0.46 + day * (0.14 + 0.48 * cover) + flash * 3.2;
  scene.sunColor = T::Color(moon).lerp(white, day).lerp(gold, warm);
  scene.sunIntensity = (0.5 + 8.3 * day) * (1 - std::max(0.0, cover - 0.1) * 0.86) * (1 - 0.5 * storm);
  scene.environmentIntensity = 0.75 + day * (0.06 + 0.26 * cover);
  pavement.tint->value.set(0.045 + day * 0.77, 0.065 + day * 0.96, 0.13 + day * 1.18);
  pavement.sun->value = dir;
  pavement.material->roughness = 0.77 - wet * 0.45;
  water.light->value = 0.19 + day * 0.81;
  water.horizon->value = haze;
  water.direction->value = dir;
  water.haze->value = scene.fogDensity;
  water.rain->value = wet;
  water.rough->value = std::max(storm, wet * 0.35);
  water.sunlight->value = T::Color(scene.sunColor).multiplyScalar(scene.sunIntensity * util::smoothstep(std::abs(elevation), 0, 0.12));
  gale->value = std::max(0.62 * storm, 0.12 * wet);
  rain.update(seconds, climate, haze, gale->value);
}
void Atmosphere::position(T::Scene& scene, const T::Vector3& camera, bool inside, const T::Vector3& view) {
  dome->position = camera;
  rain.follow(camera, inside);
  sun.follow(scene, camera, uniforms.sunDir->value, view);
}
