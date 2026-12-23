#include "umbrella.hpp"

static T::Geometry canopy() {
  // Eight panels that sag between the ribs, curved down at the edge.
  constexpr unsigned RIBS = 8, AROUND = 48, RINGS = 6;
  std::vector<double> position;
  std::vector<unsigned> index;
  for (unsigned r = 0; r <= RINGS; r++)
    for (unsigned a = 0; a <= AROUND; a++) {
      const double t = double(r) / RINGS, angle = double(a) / AROUND * PI * 2, between = std::abs(std::sin(angle * RIBS / 2)),
                   out = 0.53 * std::sin(t * PI / 2.25) * (1 - 0.055 * between * t * t);
      util::append(position, Each{std::cos(angle) * out, 0.2 * std::cos(t * 1.42) - 0.022 * between * t, std::sin(angle) * out});
    }
  for (unsigned r = 0; r < RINGS; r++)
    for (unsigned a = 0; a < AROUND; a++) {
      const unsigned i = r * (AROUND + 1) + a, j = i + AROUND + 1;
      util::append(index, std::initializer_list<unsigned>{i, i + 1, j, i + 1, j + 1, j});
    }
  return T::BufferGeometry(position, index).computeVertexNormals();
}
Umbrellas::Umbrellas(const T::Object3D& scene, int most) : room(most) {
  cloth = T::InstancedMesh(canopy(), T::MeshStandardMaterial({.roughness = 0.55, .side = T::DoubleSide}), room);
  stick =
      T::InstancedMesh(T::CylinderGeometry(0.0055, 0.0055, 0.86, 8).translate(0, -0.2, 0), T::MeshStandardMaterial({.color = 0x24262a, .metalness = 0.6, .roughness = 0.4}), room);
  for (auto& m : {cloth, stick}) {
    m->castShadow = true;
    m->frustumCulled = m->visible = false;
    m->noReflection = true;
    scene->add(m);
  }
  cloth->receiveShadow = true;
}
void Umbrellas::add(P p, double floor, double tall, double id) {
  static const T::Color colours[] = {0x14161a, 0x14161a, 0x1c2b45, 0x3a1a22, 0x23262c, 0x7d1f28, 0x2b4a3c, 0xb9a98a};
  if (count >= room) return;
  const double c = std::cos(p.yaw), s = std::sin(p.yaw), x = 0.17 * tall, z = -0.27 * tall;
  T::Euler turn{0.1, p.yaw, 0, true};
  const T::Matrix4 m = T::Matrix4().compose({p.x + c * x + s * z, floor + 1.93 * tall, p.z - s * x + c * z}, T::Quaternion().setFromEuler(turn), {1, 1, 1});
  cloth->setMatrixAt(count, m);
  stick->setMatrixAt(count, m);
  cloth->setColorAt(count++, colours[size_t(std::abs(util::round(id))) % 8]);
}
void Umbrellas::done() {
  for (auto& m : {cloth, stick}) m->count = count, m->visible = count > 0;
}
