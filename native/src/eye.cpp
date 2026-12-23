// Port of eye.js.
#include "eye.hpp"

// The Kingston Eye: a 64 m observation wheel in Eastside Park. It turns once
// every twelve minutes, its 24 glass pods stay level, and after dark the rim
// and the pods light up. The wheel faces west, towards Eden Street.
std::function<void(double)> kingstonEye(T::Scene& scene, double x, double z, const T::Ref<double>& phase, double scale, double minutes, bool hall) {
  auto root = T::Group();
  root->position.set(x, 0, z);
  root->scale.setScalar(scale);
  scene.add(root);
  const double R = 30, HUB = 35.5, PODS = 24;
  auto white = T::MeshStandardMaterial({.color = 0xeef1f3, .metalness = 0.55, .roughness = 0.32});
  auto grey = T::MeshStandardMaterial({.color = 0x8d969c, .metalness = 0.6, .roughness = 0.4});
  auto glass = T::MeshStandardMaterial({.color = 0x9fc4d4, .metalness = 0.3, .roughness = 0.08, .opacity = 0.62, .transparent = true});
  auto floor = T::MeshStandardMaterial({.color = 0x5c6870, .roughness = 0.7});
  auto led = T::MeshBasicMaterial({.color = 0xffffff});
  auto podGlow = T::MeshBasicMaterial({.color = 0xffffff});
  const auto add = [&](const T::Object3D& parent, const T::Geometry& geo, const T::Mat& mat, double px, double py, double pz, bool shadow = true) {
    auto m = T::Mesh(geo, mat);
    m->position.set(px, py, pz);
    m->castShadow = shadow;
    m->receiveShadow = true;
    m->still = parent == root;
    parent->add(m);
    return m;
  };
  // A straight tube between two points.
  auto strut = [&](const T::Object3D& parent, const T::Vector3& a, const T::Vector3& b, double r, const T::Mat& given = {}) {
    const T::Mat& mat = given ? given : white;
    auto d = T::Vector3().subVectors(b, a);
    const auto m = add(parent, T::CylinderGeometry(r, r, d.length(), 10), mat, (a.x + b.x) / 2, (a.y + b.y) / 2, (a.z + b.z) / 2);
    m->quaternion.setFromUnitVectors(T::Vector3(0, 1, 0), d.normalize());
    return m;
  };
  // Two A-frames carry the axle from the east side, leaning in like the real thing.
  auto hub = T::Vector3(0, HUB, 0);
  for (double s : Each{-1, 1}) {
    strut(root, T::Vector3(9, 0, s * 17), T::Vector3(3.2, HUB, s * 0.6), 0.75);
    strut(root, T::Vector3(14, 0, s * 4), T::Vector3(3.2, HUB, s * 0.6), 0.6, grey);
    add(root, T::BoxGeometry(3.4, 1.2, 3.4), floor, 9, 0.6, s * 17);
  }
  for (double y : Each{9, 20}) {
    const double t = y / HUB;
    strut(root, T::Vector3(9 - 5.8 * t, y, 17 * (1 - t) + 0.6 * t), T::Vector3(9 - 5.8 * t, y, -(17 * (1 - t) + 0.6 * t)), 0.35, grey);
  }
  strut(root, T::Vector3(4.6, HUB, 0), T::Vector3(-2.6, HUB, 0), 1.1, grey);
  add(root, T::CylinderGeometry(2.4, 2.4, 2.6, 24).rotateZ(PI / 2), white, 0, HUB, 0);

  auto wheel = T::Group();
  wheel->position.copy(hub);
  root->add(wheel);
  // Two rims a few metres apart, tied together and back to the hub by cables.
  for (double s : Each{-1, 1}) add(wheel, T::TorusGeometry(R, 0.42, 8, 120).rotateY(PI / 2), white, s * 1.5, 0, 0);
  add(wheel, T::TorusGeometry(R + 0.55, 0.12, 6, 160).rotateY(PI / 2), led, 0, 0, 0, false);

  for (double k = 0; k < 48; k++) {
    const double a = (k / 48) * PI * 2;
    auto rim = T::Vector3(util::mod(k, 2) ? 1.5 : -1.5, R * std::sin(a), R * std::cos(a));
    strut(wheel, T::Vector3(util::mod(k, 2) ? 1.2 : -1.2, 0, 0), rim, 0.07, grey)->castShadow = false;
    if (util::mod(k, 2) == 0) strut(wheel, T::Vector3(-1.5, R * std::sin(a), R * std::cos(a)), T::Vector3(1.5, R * std::sin(a), R * std::cos(a)), 0.16, white);
  }
  // The pods: glass capsules with a floor and a white collar, always level.
  const auto capsule = T::CapsuleGeometry(1.55, 4.6, 6, 16).rotateZ(PI / 2);
  const auto collar = T::TorusGeometry(1.62, 0.16, 6, 24).rotateY(PI / 2);
  auto deck = T::BoxGeometry(5.6, 0.18, 2.4);
  auto lamp = T::BoxGeometry(5, 0.08, 0.5);
  std::vector<T::Object3D> pods;
  for (double k = 0; k < PODS; k++) {
    auto pod = T::Group();
    add(pod, capsule, glass, 0, 0, 0, false);
    for (double px : Each{-2.2, 2.2}) add(pod, collar, white, px, 0, 0, false);
    add(pod, deck, floor, 0, -1.05, 0, false);
    add(pod, lamp, podGlow, 0, 1.35, 0, false);
    add(pod, T::BoxGeometry(0.3, 1.4, 0.3), white, 0, 2.2, 0, false);
    root->add(pod);
    pods.push_back(pod);
  }
  // A ticket hall and a queue at the foot of it.
  if (hall) {
    add(root, T::BoxGeometry(40, 0.18, 26), floor, -18, 0.09, 0, false);
    add(root, T::BoxGeometry(10, 4.2, 18), T::MeshStandardMaterial({.color = 0x23323c, .roughness = 0.4}), -36, 2.1, -22);
    add(root, T::BoxGeometry(11, 0.35, 19), white, -36, 4.35, -22);
    for (double k = 0; k < 5; k++) add(root, T::BoxGeometry(0.08, 1, 14), grey, -28 + k * 2.2, 0.5, -4, false);
  }
  const double turn = (PI * 2) / (minutes * 60);

  return [=](double time) {
    const double night = util::most(0, util::least(1, -phase->value * 3 + 0.3));
    const double a = time * turn;
    wheel->rotation.x = a;
    for (size_t k = 0; k < pods.size(); k++) {
      const double b = a + (double(k) / PODS) * PI * 2, r = R + 2.1;
      pods[k]->position.set(0, HUB + r * std::sin(b), r * std::cos(b));
    }
    // Pink and violet after dark, slowly changing; a soft white by day.
    T::Color glow;
    glow.setHSL(util::mod(0.82 + std::sin(time * 0.05) * 0.08 + 1, 1), 0.75, 0.6);
    led->color.setRGB(1, 1, 1).lerp(glow, night).multiplyScalar(0.9 + night * 2.2);
    podGlow->color.setRGB(1, 0.92, 0.78).multiplyScalar(0.7 + night * 2.4);
  };
}
