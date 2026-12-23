#include "effects.hpp"
#include "asphalt.hpp"
#include "facade.hpp"
#include "glsl/effects.hpp"
#include "world.hpp"

std::function<void(Drive)> lights(const T::Object3D& car, const T::Vector3& tail, const std::vector<T::Vector3>& jets) {
  Canvas tex(128, 128);
  Paint gradient = Canvas::createRadialGradient(64, 64, 0, 64, 64, 64);
  gradient.addColorStop(0, "#fff");
  gradient.addColorStop(0.23, "#ffffff91");
  gradient.addColorStop(1, "#ffffff00");
  tex.fillStyle = gradient;
  tex.fillRect(0, 0, 128, 128);
  const T::Tex map = T::CanvasTexture(tex, false);
  const T::Mat brake = T::SpriteMaterial({.color = 0xff1022, .map = map, .depthWrite = false, .blending = T::AdditiveBlending}), nitro = T::SpriteMaterial({.color = 0x28beff, .map = map, .depthWrite = false, .blending = T::AdditiveBlending});
  for (int side : {-1, 1}) {
    auto lamp = T::Sprite(brake);
    lamp->position.set(tail.x * side, tail.y, tail.z);
    lamp->scale.set(1.3, 0.56, 1);
    car->add(lamp);
  }
  for (auto& at : jets) {
    auto jet = T::Sprite(nitro);
    jet->position = at;
    jet->scale.set(0.46, 0.52, 1);
    car->add(jet);
  }
  return [=](Drive action) {
    brake->opacity = action == Drive::Brake ? 1 : 0.19;
    nitro->opacity = action == Drive::Boost ? 1 : 0;
  };
}
Pavement asphalt() {
  Pavement p;
  p.material = T::MeshStandardMaterial({.roughness = 0.82});
  const auto stoneMap = T::ref(stones()), wearMap = T::ref(wear()), swellMap = T::ref(swell());
  // The material must not hold on to itself, or it would never be freed.
  Pavement here = p;
  here.material.reset();
  p.material->onBeforeCompile = [=](T::Shader& s) {
    s.uniforms = {{"stoneMap", stoneMap}, {"wearMap", wearMap}, {"swellMap", swellMap}, {"tailLight", here.vehicle}, {"beacon", here.beacon}, {"mirrorMap", here.reflection}, {"mirrorProjection", here.project}, {"rainAmount", here.rain}, {"sunRay", here.sun}, {"roadTint", here.tint}};
    T::patch(s.vertexShader, "#include <project_vertex>", "highwayOffset=uv.x*roadWidth; streetPos=(modelMatrix*vec4(transformed,1.)).xyz;\n#include <project_vertex>");
    // The width in metres is part of the coordinates here, see countryside.cpp.
    s.vertexShader = "const float roadWidth=1.; varying float highwayOffset; varying vec3 streetPos;\n" + s.vertexShader;
    const bool uk = region == Region::uk, us = region == Region::us;
    T::patch(s.fragmentShader, "#include <color_fragment>", T::fillIn(glsl::roadColor, {{"region===\"us\"?\"1.\":\"-1.\"", us ? "1." : "-1."}, {"region===\"uk\"?\"true\":\"false\"", uk ? "true" : "false"}, {"region===\"us\"?\"median\":\"curb\"", us ? "median" : "curb"},
                                                                                {"TILE.stones.toFixed(2)", T::fixed(TILE::stones)}, {"TILE.wear.toFixed(2)", T::fixed(TILE::wear)}, {"TILE.swell.toFixed(2)", T::fixed(TILE::swell)}}));
    T::patch(s.fragmentShader, "#include <normal_fragment_maps>", glsl::roadNormal);
    T::patch(s.fragmentShader, "#include <lights_fragment_end>", T::fillIn(glsl::roadLights, {{"(0.0065 / TILE.stones).toFixed(6)", T::fixed(0.0065 / TILE::stones, 6)}}));
    T::patch(s.fragmentShader, "#include <opaque_fragment>", glsl::roadOpaque);
    s.fragmentShader = "varying float highwayOffset; varying vec3 streetPos;\nuniform vec4 tailLight,beacon; uniform sampler2D mirrorMap,stoneMap,wearMap,swellMap; uniform mat4 mirrorProjection; uniform float rainAmount; uniform vec3 roadTint,sunRay;\n" +
                       lampLight() + s.fragmentShader;
  };
  return p;
}
