// Port of computers.js.
#include "computers.hpp"

const std::vector<Computer> computers{
    {"macbook-air", true, "MacBook Air", "13-inch laptop", 190, Computer::laptop, 0xd9dadd,
     "Thin, silent and good for a whole day away from the plug. Browses, writes and keeps up with the news."},
    {"macbook-pro", true, "MacBook Pro", "14-inch laptop", 330, Computer::laptop, 0x45474b, "The bright screen and the fast chip, for when the work is heavy. Space black."},
    {"imac", true, "iMac", "24-inch all-in-one", 260, Computer::allinone, 0x86aecd, "A big screen with the computer behind it, on a slim stand. Lives on your desk at home."},
    {"surface-pro", false, "Surface Pro", "13-inch 2-in-1", 170, Computer::tablet, 0xc8cbcf,
     "A tablet with a kickstand and a keyboard cover, so it turns into a laptop when you need one."},
    {"surface-laptop", false, "Surface Laptop", "13.8-inch laptop", 220, Computer::laptop, 0xa69684,
     "A touchscreen laptop in a soft metal finish. Windows, the browser and a battery that lasts."},
    {"gaming-pc", false, "Windows Gaming PC", "Tower and 27-inch screen", 420, Computer::tower, 0x1c1f23,
     "A glass-sided tower with fans that glow, a 27-inch screen and a mechanical keyboard."}};
const Computer* computerById(const std::string& id) {
  return util::find(computers, [&](auto& c) { return c.id == id; });
}
T::Mat wallpaper(bool apple) {
  static T::Mat made[2];
  T::Mat& m = made[apple];
  if (m) return m;
  Canvas p(512, 320);
  Paint sky = Canvas::createLinearGradient(0, 0, 512, 320);
  sky.addColorStop(0, apple ? "#2b1c5e" : "#082a6b");
  sky.addColorStop(apple ? 0.45 : 0.55, apple ? "#a5469d" : "#1c6fd1");
  sky.addColorStop(1, apple ? "#f29a59" : "#7fd0ff");
  p.fillStyle = sky;
  p.fillRect(0, 0, 512, 320);
  for (int k = 0; k < 4; k++) {
    const auto n = [](int v) { return std::to_string(v); };
    p.fillStyle = apple ? "rgba(255," + n(190 - k * 30) + "," + n(150 - k * 20) + "," + T::fixed(0.16 + k * 0.08) + ")"
                        : "rgba(" + n(120 + k * 30) + "," + n(200 + k * 12) + ",255," + T::fixed(0.14 + k * 0.07) + ")";
    p.beginPath();
    p.moveTo(0, 320);
    for (int x = 0; x <= 512; x += 16) p.lineTo(x, 200 + k * 28 - std::sin(x / (70. + k * 25) + k) * 30);
    p.lineTo(512, 320);
    p.fill();
  }
  return m = T::MeshBasicMaterial({.color = T::Color(1.15, 1.15, 1.15), .map = T::CanvasTexture(p)});
}
Device deviceMesh(const Computer& product) {
  Device made{T::Group(), {}};
  const T::Object3D& g = made.root;
  const auto body = T::MeshStandardMaterial({.color = product.color, .metalness = 0.75, .roughness = 0.32});
  const auto black = T::MeshStandardMaterial({.color = 0x0d0e10, .roughness = 0.3});
  const auto keys = T::MeshStandardMaterial({.color = 0x1b1c1f, .roughness = 0.8});
  const auto screen = wallpaper(product.apple);
  const auto add = [&](const T::Geometry& geo, const T::Mat& mat, double x, double y, double z, const T::Object3D& parent = {}) {
    const auto m = T::Mesh(geo, mat);
    m->position.set(x, y, z);
    m->castShadow = true;
    m->receiveShadow = true;
    (parent ? parent : g)->add(m);
    return m;
  };
  const auto slab = [&](double w, double h, double d, double r = 0.006) { return T::RoundedBoxGeometry(w, h, d, 3, r); };
  if (product.form == Computer::laptop || product.form == Computer::tablet) {
    const auto tablet = product.form == Computer::tablet;
    const auto w = tablet ? 0.29 : product.id == "macbook-pro" ? 0.31 : 0.3;
    const auto d = tablet ? 0.21 : 0.215;
    // The base with its keyboard, then the lid tilted back on its hinge.
    add(slab(w, 0.012, d), tablet ? keys : body, 0, 0.006, 0);
    add(T::BoxGeometry(w * 0.86, 0.002, d * 0.42), keys, 0, 0.0125, -d * 0.12);
    add(T::BoxGeometry(w * 0.36, 0.002, d * 0.26), T::MeshStandardMaterial({.color = product.color, .metalness = 0.4, .roughness = 0.5}), 0, 0.0125, d * 0.3);
    const auto lid = T::Group();
    lid->position.set(0, 0.012, -d / 2);
    lid->rotation.x = tablet ? -0.32 : -0.28;
    g->add(lid);
    add(slab(w, d * (tablet ? 1 : 0.96), 0.008), body, 0, d * 0.48, -0.002, lid);
    add(T::PlaneGeometry(w * 0.93, d * 0.86), black, 0, d * 0.48, 0.0025, lid);
    add(T::PlaneGeometry(w * 0.88, d * 0.8), screen, 0, d * 0.48, 0.0028, lid);
    if (tablet) add(T::BoxGeometry(w * 0.9, 0.006, 0.16), body, 0, 0.08, -d / 2 - 0.07)->rotation.x = 1.0;
  } else if (product.form == Computer::allinone) {
    // A thin coloured screen on a bent stand, with a white bezel.
    add(slab(0.17, 0.008, 0.15), body, 0, 0.004, -0.03);
    add(T::BoxGeometry(0.15, 0.3, 0.008), body, 0, 0.16, -0.08)->rotation.x = -0.18;
    add(slab(0.55, 0.075, 0.012), body, 0, 0.29, -0.035);
    add(slab(0.55, 0.32, 0.011), T::MeshStandardMaterial({.color = 0xf2f2f0, .roughness = 0.4}), 0, 0.48, -0.035);
    add(T::PlaneGeometry(0.51, 0.29), screen, 0, 0.48, -0.028);
    add(slab(0.28, 0.008, 0.11), T::MeshStandardMaterial({.color = 0xf0f0ee, .roughness = 0.5}), 0, 0.004, 0.2);
  } else {
    // A tower under the desk on the right, a big screen and a keyboard on top.
    const auto tower = T::Group();
    tower->position.set(0.62, 0, -0.05);
    g->add(tower);
    add(slab(0.22, 0.46, 0.45), body, 0, 0.23, 0, tower);
    add(T::PlaneGeometry(0.4, 0.4), T::MeshStandardMaterial({.color = 0x9db4c4, .metalness = 0.4, .roughness = 0.05, .opacity = 0.35, .transparent = true}), -0.111, 0.25, 0, tower)
        ->rotation.y = -PI / 2;
    const auto fan = T::MeshBasicMaterial({.color = T::Color(0.4, 1.4, 2.2)});
    for (const double y : Each{0.13, 0.27, 0.39}) add(T::TorusGeometry(0.045, 0.006, 6, 24), fan, -0.105, y, 0.15, tower)->rotation.y = PI / 2;
    made.floor = tower;
    add(T::BoxGeometry(0.22, 0.008, 0.16), black, 0, 0.004, -0.06);
    add(T::BoxGeometry(0.04, 0.2, 0.03), black, 0, 0.1, -0.1);
    add(slab(0.64, 0.38, 0.03), black, 0, 0.36, -0.1);
    add(T::PlaneGeometry(0.61, 0.345), screen, 0, 0.36, -0.084);
    add(slab(0.44, 0.02, 0.14), keys, 0, 0.01, 0.16);
    add(T::BoxGeometry(0.42, 0.003, 0.12), T::MeshBasicMaterial({.color = T::Color(0.6, 0.3, 1.6)}), 0, 0.021, 0.16);
  }
  return made;
}
