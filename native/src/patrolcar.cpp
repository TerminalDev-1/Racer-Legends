// Port of patrolcar.js: the same estate as the ones in traffic, with everything
// rig.js gives the other cars, plus a light bar.
#include "patrolcar.hpp"
#include "interceptor.hpp"
#include "world.hpp"

Rig cruiser() {
  const CarSpec& spec = interceptor;
  auto root = T::Group();
  const Greenhouse cabin = greenhouse(spec, 2);
  const Fittings kit = fittings();
  auto paint = policePaint(T::MeshPhysicalMaterial({.color = 0xffffff, .metalness = 0.2, .roughness = 0.3, .clearcoat = 1, .clearcoatRoughness = 0.06, .side = T::DoubleSide}));
  auto glass = T::MeshPhysicalMaterial({.color = 0x05070b, .metalness = 0.4, .roughness = 0.08, .clearcoat = 1, .clearcoatRoughness = 0.04, .side = T::DoubleSide});
  auto rubber = T::MeshStandardMaterial({.color = 0x17191a, .roughness = 0.91, .side = T::DoubleSide});
  auto dark = T::MeshStandardMaterial({.color = 0x101216, .metalness = 0.2, .roughness = 0.6, .side = T::DoubleSide});
  auto alloy = T::MeshStandardMaterial({.color = 0xb9bec4, .metalness = 0.85, .roughness = 0.28});
  auto light = T::MeshBasicMaterial({.color = 0xff283b});
  auto add = [&](const T::Geometry& g, const T::Mat& m) { root->add(T::Mesh(g, m)); };
  add(lower(spec, 2), paint);
  add(cabin.panels, paint);
  add(cabin.glass, glass);
  add(merge(liners(spec, spec.w - 0.26)), rubber);
  auto trim = kit.dark;
  for (double s : Each{-1, 1}) trim.push_back(boxAt(0.2, 0.12, 0.09, s * (spec.w + 0.06), spec.mirror, spec.cabin[0][0] + 0.52));
  add(merge(trim), dark);
  add(kit.chrome, alloy);
  Rig rig;
  std::vector<T::Geometry> rear;
  for (double s : Each{-1, 1}) {
    auto lit = T::MeshBasicMaterial({.color = T::Color(2.6, 2.5, 2.3)});
    add(boxAt(0.34, 0.075, 0.1, s * (spec.w - 0.31), spec.nose - 0.04, spec.front - 0.04), lit);
    add(merge({boxAt(0.354, 0.022, 0.016, s * 0.614, 0.724, -2.396), boxAt(0.022, 0.096, 0.016, s * 0.778, 0.687, -2.396)}), lit);
    rig.beams.push_back(lit);
    util::append(rear, std::vector{boxAt(0.36, 0.095, 0.04, s * (spec.w - 0.25), spec.tail - 0.02, spec.back + 0.045), boxAt(0.4, 0.024, 0.014, s * 0.617, 0.926, 2.369),
                                 boxAt(0.028, 0.13, 0.014, s * 0.796, 0.86, 2.369), boxAt(0.301, 0.021, 0.012, s * 0.153, 1.571, 1.876)});
  }
  add(merge(rear), light);
  // Four lenses on either side of the roof, two in the grille, two at the back.
  struct Flasher {
    double s;
    T::Mat lens, white;
    T::Color tone;
  };
  std::vector<Flasher> flashers;
  for (double s : Each{-1, 1}) {
    auto lens = T::MeshBasicMaterial(), white = T::MeshBasicMaterial();
    std::vector<T::Geometry> bar;
    for (int j = 1; j <= 3; j++) bar.push_back(boxAt(0.15, 0.084, 0.303, s * (0.09 + 0.159 * j), 1.742, 0.135));
    add(merge(bar), lens);
    add(boxAt(0.15, 0.084, 0.303, s * 0.09, 1.742, 0.135), white);
    add(merge({boxAt(0.144, 0.054, 0.023, s * 0.298, 0.569, -2.414), boxAt(0.186, 0.046, 0.032, s * 0.52, 1.144, 2.111)}), lens);
    flashers.push_back({s, lens, white, T::Color(s == 1 && region != Region::uk ? 0xff1028 : 0x155aff)});
  }
  const Wheel parts = wheel(0.33, 0.233, 12);
  for (double s : Each{-1, 1})
    for (double z : spec.arches) {
      auto assembly = T::Group();
      assembly->position.set(s * (spec.w - 0.13), 0.33, z);
      assembly->add(T::Mesh(parts.tire, rubber));
      assembly->add(T::Mesh(parts.rim, alloy));
      assembly->add(T::Mesh(parts.disc, dark));
      root->add(assembly);
      rig.wheels.push_back(assembly);
    }
  rig.root = root;
  rig.paint = paint;
  rig.light = light;
  rig.radius = 0.33;
  for (auto& row : spec.rows) rig.top = std::max({rig.top, row[2] + 0.06, row[3] + 0.06});
  rig.tail = {spec.w - 0.25, spec.tail, spec.back + 0.07};
  rig.signals = {{spec.w - 0.17, 0.58, spec.front - 0.03}, {spec.w - 0.17, 0.58, spec.back + 0.03}};
  // Two quick flashes on one side, then two on the other.
  rig.beacons = [flashers](bool on, double time) {
    for (auto& f : flashers) {
      const double pulse = util::mod(time * 2.15 + (f.s > 0 ? 0.5 : 0), 1);
      const bool lit = on && (pulse < 0.128 || (pulse > 0.208 && pulse < 0.336));
      f.lens->color = T::Color(f.tone).multiplyScalar(lit ? 14 : 0.49);
      f.white->color = T::Color(0xd3eeff).multiplyScalar(lit ? 14 : 0.49);
    }
  };
  return rig;
}
