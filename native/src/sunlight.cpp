#include "sunlight.hpp"

constexpr double CLOSE = 11, STREET = 46, WIDE = 235; // half the width of each layer, in metres
static const double halves[3] = {CLOSE, STREET, WIDE}, reach[3] = {120, 120, 420}, ends[3] = {260, 260, 900};
Sunlight::Sunlight(T::Scene& scene) {
  scene.shadows = true;
  wake();
}
void Sunlight::wake() {
  turn = 0;
  for (int i = 0; i < 3; i++) {
    auto& c = T::renderer.cascades[i];
    c.normalBias = util::one({0.007, 0.027, 0.16}, i);
    c.bias = util::one({-0.00006, -0.00015, -0.0004}, i);
    c.radius = util::one({2.2, 1.5, 1.1}, i);
    c.projection.makeOrthographic(-halves[i], halves[i], halves[i], -halves[i], 1, ends[i]);
  }
}
void Sunlight::follow(T::Scene& scene, const T::Vector3& camera, const T::Vector3& dir, const T::Vector3& view) {
  T::Vector3 toward = T::Vector3(dir).multiplyScalar(dir.y < 0 ? -1 : 1);
  toward.y = std::max(0.15, toward.y);
  toward.normalize();
  scene.sunDirection = toward;
  const T::Matrix4 grid = T::Matrix4().lookAt(toward, {}, {0, 1, 0}), inverse = T::Matrix4(grid).invert();
  if (T::renderer.warming) turn = 0;
  const double ahead[3] = {5.5, 12, 0};
  for (int i = 0; i < 3; i++) {
    auto& c = T::renderer.cascades[i];
    // The wide layer is far away, so a few times a second is plenty.
    c.needsUpdate = i < 2 || turn++ % 5 == 0;
    if (!c.needsUpdate) continue;
    // Moves in whole texels, so edges hold still while driving.
    const double texel = 2 * halves[i] / 2048;
    T::Vector3 at = T::Vector3{camera.x + view.x * ahead[i], 0, camera.z + view.z * ahead[i]}.applyMatrix4(inverse);
    at.x = util::round(at.x / texel) * texel;
    at.y = util::round(at.y / texel) * texel;
    at.applyMatrix4(grid);
    c.view = T::Matrix4(grid).setPosition(at + toward * reach[i]).invert();
  }
}
