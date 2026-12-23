// Port of home.js: apartment 12B, or whichever house you bought. Living room and
// kitchen on the left, the bed behind a slatted screen on the right, and either
// the sea or a back garden across the back.
#include "computers.hpp"
#include "fabric.hpp"
#include "houses.hpp"
#include "ledger.hpp"
#include "room.hpp"

constexpr double left = -5, right = 5, back = -4.8, front = 4.9;
using Stops = std::vector<std::pair<double, const char*>>;
// Furniture the player walks around: x, z, half width, half depth.
static const Tall solid{{-4.55, -2.3, 0.5, 1.35}, {-2.95, -2.3, 0.45, 0.75}, {-1.25, -2.3, 0.62, 1.3}, {-4.6, 2.75, 0.5, 2.1},   {-2.35, 2.5, 0.48, 1},   {3.85, -3.15, 1.2, 1.05},
                        {3.65, -1.5, 1.4, 0.14},  {4.65, 1.5, 0.42, 1.2},    {4.55, 3.9, 0.5, 0.55},   {0.85, -4.38, 0.82, 0.4}, {0.85, -3.86, 0.28, 0.2}};
// What the camera behind the player has to stay out of: the screen, the
// wardrobe, the cabinets and the fridge.
static const Tall high{{3.65, -1.5, 1.4, 0.06}, {4.65, 1.5, 0.42, 1.2}, {-4.75, 2.75, 0.3, 2.1}};
static double hash(double n) {
  const double v = std::sin(n * 91.7 + 1.3) * 43758.5453;
  return v - std::floor(v);
}
static std::string rgba(const char* color, double alpha) { return std::string("rgba(") + color + "," + T::fixed(alpha, 3) + ")"; }
static T::Tex houseNumber(const std::string& text) {
  Canvas p(128, 64);
  p.fillStyle = "#c9a25a";
  p.fillRect(0, 0, 128, 64);
  p.fillStyle = "#2b2116";
  p.font = "bold 44px Georgia";
  p.textAlign = "center";
  p.fillText(text, 64, 48);
  return T::CanvasTexture(p);
}
// Out of a house's back window: the lawn, a fence, the trees at the end and the
// roofs of the next street.
static T::Tex backGarden(bool night) {
  Canvas c(2048, 1024);
  const auto horizon = 560;
  Paint sky = Canvas::createLinearGradient(0, 0, 0, horizon);
  for (const auto& [t, color] : night ? Stops{{0, "#050a1a"}, {0.7, "#142449"}, {1, "#2c3d63"}} : Stops{{0, "#5aa4df"}, {0.7, "#b4d9ef"}, {1, "#eef3ec"}})
    sky.addColorStop(t, color);
  c.fillStyle = sky;
  c.fillRect(0, 0, 2048, horizon);
  if (!night)
    for (int i = 0; i < 18; i++) {
      c.fillStyle = rgba("255,255,255", (0.12 + hash(i) * 0.12));
      c.beginPath();
      c.ellipse(hash(i + 3) * 2048, 90 + hash(i + 9) * 260, 120 + hash(i) * 160, 18 + hash(i + 1) * 16, 0, 0, 7);
      c.fill();
    }
  // Roofs of the houses behind, with chimneys and lit windows at night.
  for (int i = 0; i < 9; i++) {
    const auto x = i * 240 - 60 + hash(i) * 40;
    const auto top = 470 + hash(i + 4) * 40;
    c.fillStyle = night ? "#161b27" : util::one<const char*>({"#b46a4a", "#d8cdb4", "#9a4b36"}, i % 3);
    c.fillRect(x, top + 50, 200, 150);
    c.fillStyle = night ? "#0d1119" : "#5b4a3e";
    c.beginPath();
    c.moveTo(x - 14, top + 54);
    c.lineTo(x + 40, top);
    c.lineTo(x + 160, top);
    c.lineTo(x + 214, top + 54);
    c.fill();
    c.fillRect(x + 150, top - 30, 18, 40);
    for (int k = 0; k < 2; k++) {
      c.fillStyle = night ? (hash(i * 3 + k) > 0.4 ? "#ffd58c" : "#0b0f18") : "#3d5362";
      c.fillRect(x + 30 + k * 100, top + 80, 40, 46);
    }
  }
  // Trees along the bottom of the garden.
  for (int i = 0; i < 16; i++) {
    const auto x = i * 140 + hash(i + 2) * 60;
    const auto r = 70 + hash(i + 6) * 50;
    c.fillStyle = night ? "#0c160f" : util::one<const char*>({"#3f6a34", "#4d7a3c", "#37602f"}, i % 3);
    c.beginPath();
    c.arc(x, 640 - r * 0.4, r, 0, 7);
    c.fill();
  }
  // The fence, then the lawn up to the window.
  c.fillStyle = night ? "#1a140e" : "#8a6a48";
  c.fillRect(0, 640, 2048, 90);
  c.fillStyle = night ? "#120e0a" : "#6f5236";
  for (double x = 0; x < 2048; x += 46) c.fillRect(x, 640, 4, 90);
  Paint lawn = Canvas::createLinearGradient(0, 730, 0, 1024);
  lawn.addColorStop(0, night ? "#0d1a10" : "#5f8a3c");
  lawn.addColorStop(1, night ? "#09120b" : "#4c7631");
  c.fillStyle = lawn;
  c.fillRect(0, 730, 2048, 294);
  for (int i = 0; i < 1400; i++) {
    c.fillStyle = night ? "rgba(40,70,45,.25)" : rgba("120,170,80", 0.25 * hash(i));
    c.fillRect(hash(i + 1) * 2048, 730 + std::pow(hash(i + 2), 0.7) * 294, 2, 6 + hash(i) * 10);
  }
  // A patio and a table at the near end.
  c.fillStyle = night ? "#1d1f24" : "#c8bca8";
  c.fillRect(0, 930, 2048, 94);
  c.fillStyle = night ? "#101216" : "#3a3f45";
  c.fillRect(820, 860, 260, 14);
  c.fillRect(840, 874, 10, 70);
  c.fillRect(1050, 874, 10, 70);
  return T::CanvasTexture(c, true, 8);
}

// The view from the twelfth floor, painted once by day and once by night.
static T::Tex panorama(bool night, bool garden) {
  if (garden) return backGarden(night);
  Canvas c(2048, 1024);
  const auto horizon = 520;
  Paint sky = Canvas::createLinearGradient(0, 0, 0, horizon);
  for (const auto& [t, color] : night ? Stops{{0, "#050a1a"}, {0.7, "#122244"}, {1, "#2c3d63"}} : Stops{{0, "#4f9bdc"}, {0.65, "#a9d3ee"}, {1, "#e9f1ee"}})
    sky.addColorStop(t, color);
  c.fillStyle = sky;
  c.fillRect(0, 0, 2048, horizon);
  if (!night)
    for (int i = 0; i < 26; i++) {
      const auto x = hash(i) * 2048;
      const auto y = 120 + hash(i + 40) * 290;
      const auto w = 90 + hash(i + 80) * 220;
      for (int k = 0; k < 7; k++) {
        c.fillStyle = rgba("255,255,255", (0.07 + hash(i * 9 + k) * 0.08));
        c.beginPath();
        c.ellipse(x + (k - 3) * w * 0.16, y + hash(i + k * 5) * 12, w * 0.3, 10 + hash(k + i) * 13, 0, 0, 7);
        c.fill();
      }
    }
  Paint sea = Canvas::createLinearGradient(0, horizon, 0, 830);
  for (const auto& [t, color] : night ? Stops{{0, "#1a2c4d"}, {1, "#081225"}} : Stops{{0, "#7fb6cf"}, {0.25, "#3f8bb0"}, {1, "#1f6a8c"}}) sea.addColorStop(t, color);
  c.fillStyle = sea;
  c.fillRect(0, horizon, 2048, 400);
  for (int i = 0; i < 900; i++) {
    const auto t = std::pow(hash(i), 1.6);
    const auto y = horizon + 4 + t * 300;
    c.fillStyle = night ? rgba("150,180,230", 0.1 * hash(i + 5)) : rgba("255,255,255", 0.2 * hash(i + 5));
    c.fillRect(hash(i + 3) * 2048, y, 8 + t * 60, 1 + t * 2);
  }
  // The pier, with sailboats either side of it.
  c.fillStyle = night ? "#0d1420" : "#75604b";
  c.fillRect(1180, 640, 420, 9);
  for (double x = 1184; x < 1600; x += 26) c.fillRect(x, 648, 5, 34);
  for (const auto& [x, y, s] : Rows<3>{{300, 590, 1}, {620, 560, 0.6}, {980, 610, 1.2}, {1720, 575, 0.8}, {1900, 625, 1.3}}) {
    c.fillStyle = night ? "#5d6c88" : "#ffffff";
    c.beginPath();
    c.moveTo(x, y - 62 * s);
    c.lineTo(x + 30 * s, y - 6 * s);
    c.lineTo(x, y - 6 * s);
    c.fill();
    c.fillStyle = night ? "#1b2436" : "#243c54";
    c.fillRect(x - 17 * s, y - 4 * s, 52 * s, 9 * s);
    if (night) {
      c.fillStyle = "#ffd68a";
      c.fillRect(x, y - 66 * s, 4, 4);
    }
  }
  // Promenade, then the roofs across the street.
  c.fillStyle = night ? "#1a1d27" : "#b7ab99";
  c.fillRect(0, 800, 2048, 224);
  for (int i = 0; i < 40; i++) {
    const auto x = i * 54 + hash(i) * 24;
    const auto h = 46 + hash(i + 2) * 34;
    c.strokeStyle = night ? "#0c120f" : "#7a6247";
    c.lineWidth = 5;
    c.beginPath();
    c.moveTo(x, 822);
    c.lineTo(x + 5, 822 - h);
    c.stroke();
    c.strokeStyle = night ? "#142018" : "#47733c";
    for (int k = 0; k < 7; k++) {
      const auto bend = std::cos(k * 0.9);
      c.beginPath();
      c.moveTo(x + 5, 822 - h);
      c.quadraticCurveTo(x + 5 + bend * 22, 806 - h, x + 5 + bend * 36, 826 - h + std::abs(std::sin(k)) * 16);
      c.stroke();
    }
    if (night && i % 2) {
      Paint glow = Canvas::createRadialGradient(x, 812, 0, x, 812, 42);
      glow.addColorStop(0, "rgba(255,208,130,.9)");
      glow.addColorStop(1, "rgba(255,190,110,0)");
      c.fillStyle = glow;
      c.fillRect(x - 42, 770, 84, 84);
    }
  }
  const std::array<const char*, 3> tones = night ? std::array<const char*, 3>{"#171c28", "#1d2230", "#131824"} : std::array<const char*, 3>{"#a89985", "#8a9299", "#b48368"};
  for (int i = 0; i < 15; i++) {
    const auto x = i * 146 - 30;
    const auto edge = std::abs(i - 7) / 7.;
    const auto top = 905 - edge * edge * edge * 520 - hash(i + 7) * 34;
    c.fillStyle = tones[size_t(i) % 3];
    c.fillRect(x, top, 138, 1024 - top);
    c.fillStyle = night ? "#0e121b" : "#5f666b";
    c.fillRect(x - 3, top - 7, 144, 11);
    c.fillRect(x + 30 + hash(i) * 40, top - 26, 30, 22);
    for (double y = top + 20; y < 1010; y += 30)
      for (int k = 0; k < 6; k++) {
        const auto lit = night && hash(i * 50 + k * 7 + y) > 0.5;
        c.fillStyle = lit ? util::one<const char*>({"#ffd58c", "#ffe9bd", "#f2b46a"}, k % 3) : night ? "#0b0f18" : "#3d5362";
        c.fillRect(x + 10 + k * 21, y, 13, 18);
      }
  }
  return T::CanvasTexture(c, true, 8);
}

// `television` is what is on the TV.
Rooms apartment(const Ledger& ledger, bool garden, const T::Mat& television) {
  auto made = std::make_unique<Room>(0x1a1f27, 0xffffff, 0x8d7b67, 1);
  Room& room = *made;
  T::Scene& scene = room.scene;
  const auto mat = [&](int color, double roughness = 0.85, double metalness = 0) {
    return T::MeshStandardMaterial({.color = color, .metalness = metalness, .roughness = roughness});
  };
  const auto wall = mat(0xe6dfd2, 0.95);
  const auto accent = mat(0x2f5a5c, 0.9);
  const auto trim = mat(0xf3eee5, 0.8);
  const auto walnut = mat(0x6b4630, 0.5);
  const auto pale = mat(0xb99467, 0.55);
  const auto charcoal = mat(0x2a2f35, 0.7);
  const auto black = mat(0x14171b, 0.4);
  const auto steel = mat(0xc3c9cd, 0.3, 0.8);
  const auto brass = mat(0xc9a25a, 0.3, 0.85);
  const auto linen = mat(0xefe9de, 0.95);
  const auto sofaCloth = mat(0x6f7f86, 0.95);
  const auto mustard = mat(0xd29a3a, 0.95);
  const auto teal = mat(0x2f6d70, 0.95);
  const auto rugA = mat(0xd8cfbf, 1);
  const auto rugB = mat(0x3c5a63, 1);
  const auto stone = mat(0xe9e6df, 0.25);
  const auto cabinet = mat(0x32474b, 0.6);
  const auto leaf = mat(0x47743c, 0.8);
  const auto clay = mat(0xb7684a, 0.85);
  const auto slat = mat(0x8a5f3f, 0.55);
  const auto cube = T::BoxGeometry();
  const auto cyl = T::CylinderGeometry(0.5, 0.5, 1, 28);
  const auto ball = T::SphereGeometry(0.5, 24, 18);
  const auto make = [&](const T::Mat& m, double x, double y, double z, double w, double h, double d, const T::Geometry& geo = {}, bool shadow = true) {
    const auto o = T::Mesh(geo ? geo : cube, m);
    o->position.set(x, y, z);
    o->scale.set(w, h, d);
    o->castShadow = shadow;
    o->receiveShadow = true;
    scene.add(o);
    return o;
  };
  // Cushions keep their rounded corners at any size.
  const auto soft = [&](const T::Mat& m, double x, double y, double z, double w, double h, double d, double r = 0.07) {
    return make(m, x, y, z, 1, 1, 1, T::RoundedBoxGeometry(w, h, d, 4, std::min({r, w / 2, h / 2, d / 2})));
  };

  // Floor, ceiling and walls.
  std::vector<T::Mat> boards;
  for (const int color : {0xa98058, 0x9c744e, 0xb48b62, 0xa37a53}) boards.push_back(mat(color, 0.45));
  for (int i = -16; i <= 16; i++)
    for (int k = -2; k <= 2; k++) {
      // Staggered boards, trimmed so none pokes out past the glass or the front wall.
      const auto mid = k * 2.4 + (i & 1) * 0.9;
      const auto z0 = util::most(back, mid - 1.197);
      const auto z1 = util::least(front, mid + 1.197);
      if (z1 > z0) make(boards[size_t(i * 7 + k * 3 + 120) % 4], i * 0.31, -0.05, (z0 + z1) / 2, 0.306, 0.1, z1 - z0, cube, false);
    }
  make(mat(0xf4f0e8, 1), 0, 2.98, 0, 10.4, 0.1, 10.4, cube, false);
  make(wall, left - 0.1, 1.5, 0, 0.2, 3, 10, cube, false);
  make(accent, right + 0.1, 1.5, 0, 0.2, 3, 10, cube, false);
  make(wall, 0, 1.5, front + 0.2, 10.4, 3, 0.2, cube, false);
  for (const double x : Each{left + 0.02, right - 0.02}) make(trim, x, 0.06, 0, 0.03, 0.12, 9.8, cube, false);
  make(trim, 0, 0.06, front + 0.09, 10, 0.12, 0.03, cube, false);
  // Front door, with the number on it.
  make(trim, 0, 1.12, front + 0.09, 1.28, 2.26, 0.05);
  make(walnut, 0, 1.08, front + 0.06, 1.06, 2.14, 0.07);
  make(brass, 0.4, 1.02, front - 0.01, 0.16, 0.03, 0.05);
  const auto plate = T::MeshStandardMaterial({.map = houseNumber("12B"), .metalness = 0.4, .roughness = 0.4});
  make(plate, 0, 1.72, front + 0.018, 0.17, 0.085, 0.01)->rotation.y = PI;
  soft(charcoal, 0, 0.015, front - 0.55, 1.2, 0.03, 0.7, 0.014);

  // Floor-to-ceiling windows over the sea.
  const auto sunny = T::MeshBasicMaterial({.map = panorama(false, garden)});
  const auto starry = T::MeshBasicMaterial({.map = panorama(true, garden), .transparent = true});
  for (const auto& [m, z] : {std::pair{sunny, -17.}, std::pair{starry, -16.9}}) {
    const auto o = T::Mesh(T::PlaneGeometry(34, 17), m);
    o->position.set(0, 1.5, z);
    scene.add(o);
  }
  for (const double x : Each{-5, -3.35, -1.7, -0.05, 1.6, 3.3, 5}) make(charcoal, x, 1.5, back, 0.07, 3, 0.09);
  for (const double y : Each{0.05, 2.9}) make(charcoal, 0, y, back, 10, 0.1, 0.1);
  make(T::MeshPhysicalMaterial({.color = 0xbfd8e2, .roughness = 0.2, .clearcoat = 0.35, .clearcoatRoughness = 0.3, .opacity = 0.08, .transparent = true}), 0, 1.5, back, 10, 2.9,
       0.02, cube, false);
  // Curtains gathered at the sides.
  for (const double s : Each{-1, 1})
    for (int i = 0; i < 6; i++) make(linen, s * (4.88 - i * 0.085), 1.46, back + 0.17 + (i % 2) * 0.045, 0.1, 2.8, 0.09, cyl);

  // Living corner: television, low table, sofa.
  make(walnut, -4.72, 0.26, -2.3, 0.46, 0.36, 2.5);
  make(black, -4.72, 0.06, -2.3, 0.36, 0.06, 2.3);
  make(black, -4.86, 1.25, -2.3, 0.05, 1.02, 1.78);
  const auto screen = T::Mesh(T::PlaneGeometry(1.72, 0.96), television);
  screen->position.set(-4.83, 1.25, -2.3);
  screen->rotation.y = PI / 2;
  scene.add(screen);
  const auto tvGlow = room.lamp(0x8fb8ff, 0, -4.2, 1.2, -2.3, 5, 1.6);
  make(rugA, -2.7, 0.008, -2.3, 3.5, 0.016, 3.1, cube, false);
  for (int i = -3; i <= 3; i++) make(rugB, -2.7, 0.011, -2.3 + i * 0.42, 3.3, 0.016, i % 2 ? 0.05 : 0.11, cube, false);
  soft(pale, -2.95, 0.38, -2.3, 0.72, 0.05, 1.3, 0.02);
  for (const double x : Each{-0.28, 0.28})
    for (const double z : Each{-0.54, 0.54}) make(black, -2.95 + x, 0.18, -2.3 + z, 0.035, 0.36, 0.035, cyl);
  make(teal, -2.98, 0.42, -2.6, 0.24, 0.03, 0.32)->rotation.y = 0.2;
  make(linen, -2.97, 0.447, -2.6, 0.22, 0.025, 0.29)->rotation.y = -0.1;
  make(clay, -2.9, 0.46, -2, 0.11, 0.11, 0.11, cyl);
  soft(sofaCloth, -1.2, 0.27, -2.3, 0.95, 0.3, 2.3, 0.08);
  soft(sofaCloth, -0.86, 0.6, -2.3, 0.26, 0.62, 2.3, 0.1);
  for (const double z : Each{-1.05, 1.05}) soft(sofaCloth, -1.22, 0.46, -2.3 + z, 0.95, 0.42, 0.22, 0.09);
  for (const double z : Each{-0.48, 0.48}) {
    soft(sofaCloth, -1.28, 0.48, -2.3 + z, 0.78, 0.17, 0.92, 0.07);
    soft(sofaCloth, -1.04, 0.74, -2.3 + z, 0.18, 0.42, 0.88, 0.08);
  }
  soft(mustard, -1.14, 0.72, -3.06, 0.15, 0.38, 0.38, 0.07)->rotation.z = -0.25;
  soft(teal, -1.14, 0.72, -1.5, 0.15, 0.38, 0.38, 0.07)->rotation.z = -0.25;

  // Kitchen along the left wall, with an island.
  make(cabinet, -4.68, 0.45, 2.45, 0.62, 0.9, 3.2);
  make(stone, -4.67, 0.92, 2.45, 0.68, 0.045, 3.26);
  make(cabinet, -4.82, 2.05, 2.1, 0.34, 0.78, 2.5);
  make(trim, -4.985, 1.3, 2.45, 0.02, 0.72, 3.2, cube, false);
  for (int i = -3; i <= 3; i++) {
    make(black, -4.365, 0.46, 2.45 + i * 0.455 + 0.2275, 0.012, 0.8, 0.008, cube, false);
    if (i < 3) make(brass, -4.35, 0.76, 2.45 + i * 0.455 + 0.455, 0.018, 0.018, 0.16);
  }
  for (int i = -1; i <= 1; i++) make(black, -4.645, 2.05, 2.1 + i * 0.62, 0.012, 0.76, 0.008, cube, false);
  make(T::MeshBasicMaterial({.color = T::Color(2.2, 1.8, 1.2)}), -4.78, 1.65, 2.1, 0.03, 0.015, 2.4, cube, false);
  make(black, -4.67, 0.947, 1.6, 0.5, 0.01, 0.62);
  for (const auto& [x, z] : Rows<2>{{-0.12, -0.15}, {0.12, -0.15}, {-0.12, 0.16}, {0.12, 0.16}}) make(charcoal, -4.67 + x, 0.954, 1.6 + z, 0.17, 0.006, 0.17, cyl);
  make(steel, -4.67, 0.93, 2.75, 0.42, 0.035, 0.56);
  make(black, -4.67, 0.95, 2.75, 0.35, 0.004, 0.48);
  make(steel, -4.9, 1.08, 2.75, 0.026, 0.3, 0.026, cyl);
  make(steel, -4.81, 1.22, 2.75, 0.2, 0.024, 0.024);
  make(clay, -4.72, 1.04, 3.45, 0.15, 0.2, 0.15, cyl);
  for (int i = 0; i < 5; i++) make(pale, -4.72 + (i - 2) * 0.022, 1.2, 3.42 + ((i * 7) % 5) * 0.014, 0.012, 0.24, 0.012, cyl)->rotation.z = (i - 2) * 0.11;
  make(steel, -4.62, 0.95, 4.45, 0.72, 1.9, 0.76);
  make(black, -4.255, 1.16, 4.45, 0.008, 0.012, 0.74, cube, false);
  for (const double y : Each{0.72, 1.5}) make(black, -4.23, y, 4.16, 0.03, 0.42, 0.025);
  make(cabinet, -2.35, 0.45, 2.5, 0.62, 0.9, 1.7);
  make(stone, -2.35, 0.92, 2.5, 0.82, 0.05, 1.9);
  for (const double z : Each{1.95, 2.5, 3.05}) {
    make(walnut, -1.75, 0.66, z, 0.34, 0.045, 0.34, cyl);
    make(black, -1.75, 0.33, z, 0.04, 0.66, 0.04, cyl);
    make(black, -1.75, 0.012, z, 0.32, 0.024, 0.32, cyl);
  }
  make(linen, -2.35, 0.98, 2.2, 0.34, 0.07, 0.34, ball);
  for (int i = 0; i < 4; i++) make(i == 1 ? clay : i == 2 ? leaf : mustard, -2.35 + std::cos(i * 1.6) * 0.07, 1.02, 2.2 + std::sin(i * 1.6) * 0.07, 0.085, 0.085, 0.085, ball);
  const auto bulbs = T::MeshBasicMaterial({.color = T::Color(3.2, 2.5, 1.5)});
  const auto cone = mat(0xc9a25a, 0.3, 0.85);
  cone->side = T::DoubleSide;
  for (const double z : Each{2, 3}) {
    make(black, -2.35, 2.5, z, 0.012, 0.9, 0.012, cyl, false);
    make(cone, -2.35, 2.02, z, 1, 1, 1, T::CylinderGeometry(0.05, 0.16, 0.17, 24, 1, true), false);
    make(bulbs, -2.35, 1.96, z, 0.09, 0.09, 0.09, ball, false);
  }

  // Bedroom behind the slats.
  make(walnut, 3.8, 0.18, -3.15, 2.3, 0.22, 1.85);
  make(walnut, 4.94, 0.72, -3.15, 0.1, 1.15, 2.1);
  soft(linen, 3.8, 0.42, -3.15, 2.12, 0.28, 1.74, 0.09);
  soft(teal, 3.42, 0.5, -3.15, 1.42, 0.2, 1.84, 0.08);
  soft(linen, 4.1, 0.6, -3.15, 0.2, 0.05, 1.8, 0.02);
  for (const double z : Each{-3.58, -2.72}) soft(linen, 4.6, 0.63, z, 0.42, 0.16, 0.68, 0.075);
  make(walnut, 4.7, 0.26, -1.86, 0.44, 0.48, 0.4);
  make(brass, 4.7, 0.6, -1.86, 0.03, 0.22, 0.03, cyl);
  const auto shadeCloth = T::MeshBasicMaterial({.color = T::Color(1.9, 1.45, 0.95)});
  make(shadeCloth, 4.7, 0.78, -1.86, 1, 1, 1, T::CylinderGeometry(0.09, 0.14, 0.18, 24), false);
  for (int i = 0; i < 17; i++) make(slat, 2.35 + i * 0.165, 1.5, -1.5, 0.045, 2.94, 0.09);
  // Wardrobe, one side open on the jackets.
  make(walnut, 4.68, 1.15, 0.95, 0.6, 2.3, 1);
  make(black, 4.375, 1.15, 0.95, 0.01, 2.2, 0.008, cube, false);
  for (const double z : Each{0.88, 1.02}) make(brass, 4.365, 1.1, z, 0.02, 0.2, 0.02);
  make(walnut, 4.96, 1.15, 2, 0.06, 2.3, 1.1);
  for (const double y : Each{0.03, 2.28}) make(walnut, 4.68, y, 2, 0.6, 0.06, 1.1);
  make(walnut, 4.68, 1.15, 2.54, 0.6, 2.3, 0.04);
  make(steel, 4.7, 1.98, 2, 0.02, 0.02, 1.05);
  std::vector<T::Object3D> hanging;
  for (int i = 0; i < int(std::size(jackets)); i++) {
    hanging.push_back(soft(mat(jackets[i].color, 0.9), 4.7, 1.5, 1.6 + i * 0.155, 0.44, 0.78, 0.09, 0.04));
    make(steel, 4.7, 1.93, 1.6 + i * 0.155, 0.012, 0.09, 0.012, cyl, false);
  }
  for (int i = 0; i < 3; i++) make(i % 2 ? linen : charcoal, 4.68, 0.12, 1.65 + i * 0.35, 0.28, 0.1, 0.11);
  // Reading corner and plants.
  soft(mustard, 4.45, 0.3, 3.95, 0.8, 0.3, 0.8, 0.1);
  soft(mustard, 4.78, 0.66, 3.95, 0.2, 0.62, 0.8, 0.09);
  for (const double z : Each{-0.38, 0.38}) soft(mustard, 4.45, 0.5, 3.95 + z, 0.72, 0.2, 0.14, 0.06);
  make(black, 3.75, 0.015, 4.45, 0.3, 0.03, 0.3, cyl);
  make(black, 3.75, 0.85, 4.45, 0.025, 1.7, 0.025, cyl);
  make(shadeCloth, 3.75, 1.72, 4.45, 1, 1, 1, T::CylinderGeometry(0.14, 0.22, 0.26, 24), false);
  const auto plant = [&](double x, double z, double size) {
    make(clay, x, 0.2 * size, z, 1, 1, 1, T::CylinderGeometry(0.2 * size, 0.15 * size, 0.4 * size, 24));
    for (int i = 0; i < 11; i++) {
      const auto a = i * 2.4;
      const auto blade = make(leaf, x + std::cos(a) * 0.14 * size, (0.75 + (i % 4) * 0.13) * size, z + std::sin(a) * 0.14 * size, 0.13 * size, 0.8 * size, 0.025 * size, ball);
      blade->rotation.set(std::sin(a) * 0.5, -a, -std::cos(a) * 0.5);
    }
  };
  plant(-0.3, -4.35, 0.85);
  // The desk under the window, with whatever computer you bought on it.
  make(walnut, 0.85, 0.74, -4.38, 1.64, 0.05, 0.78);
  for (const double x : Each{0.1, 1.6})
    for (const double z : Each{-4.7, -4.06}) make(black, x, 0.36, z, 0.04, 0.72, 0.04, cyl);
  make(walnut, 0.85, 0.62, -4.68, 1.5, 0.22, 0.1);
  // The chair, tucked in under the desk.
  make(black, 0.85, 0.47, -4.0, 0.5, 0.07, 0.48);
  make(black, 0.85, 0.86, -3.74, 0.48, 0.7, 0.06);
  make(steel, 0.85, 0.23, -3.98, 0.05, 0.42, 0.05, cyl);
  for (int k = 0; k < 5; k++) make(black, 0.85 + std::cos(k * 1.26) * 0.24, 0.03, -3.98 + std::sin(k * 1.26) * 0.24, 0.06, 0.05, 0.06, ball);
  const auto deskLamp = room.lamp(0xfff0d8, 0, 0.85, 1.4, -4, 3, 1.6);
  const auto devices = std::make_shared<std::map<std::string, T::Object3D>>();
  room.refresh = [=, &room, &ledger] {
    const Computer* now = computerById(ledger.computer);
    for (auto& [id, o] : *devices) o->visible = now && id == now->id;
    if (!now || devices->count(now->id)) return;
    const Device made = deviceMesh(*now);
    made.root->position.set(0.85, 0.765, -4.42);
    if (made.floor) made.floor->position.set(1, -0.765, 0.05);
    room.scene.add(made.root);
    (*devices)[now->id] = made.root;
  };
  plant(-4.6, -4.3, 0.9);
  // Two prints on the teal wall.
  for (const auto& [z, color, w] : Rows<3>{{-0.3, 0xd2612a, 0.7}, {3.1, 0x2c6d8c, 0.6}}) {
    make(black, right - 0.02, 1.72, z, 0.03, w * 0.75, w);
    make(linen, right - 0.037, 1.72, z, 0.01, w * 0.68, w * 0.93, cube, false);
    make(mat(color), right - 0.044, 1.66, z, 0.008, w * 0.22, w * 0.62, cube, false);
    make(mat(0xe8b45c), right - 0.044, 1.84, z + w * 0.18, 0.008, w * 0.14, w * 0.14, ball, false);
  }

  room.sun(0xfff2dc, 2, {-3, 5.2, -11}, 7, 7, 24, {0.5, 0, 0.5});
  std::vector<std::pair<std::shared_ptr<T::Lamp>, double>> warm;
  for (const auto& [x, y, z, power] : Rows<4>{{-2.35, 1.8, 2.5, 8}, {4.5, 1, -1.9, 4}, {3.7, 1.75, 4.2, 5}, {-1.2, 2.5, -1, 8}, {1.6, 2.5, 1.4, 8}})
    warm.push_back({room.lamp(0xffcf94, power, x, y, z, 8, 1.6), power});

  const auto watching = std::make_shared<bool>(false);
  room.reflections = 0.35;
  // Where the player lies down: feet here, head towards the pillow.
  room.bed = {2.95, 0.71, -2.72}, room.bedYaw = PI / 2;
  room.allowed = [](double x, double z) {
    return x > left + 0.35 && x < right - 0.35 && z > back + 0.45 && z < front - 0.2 &&
           !util::some(solid, [&](auto& s) { return std::abs(x - s[0]) < s[2] + 0.22 && std::abs(z - s[1]) < s[3] + 0.22; });
  };
  room.spot = [=, &ledger](const Person& w) -> Chance {
    const auto near = [&](double x, double z, double r) { return std::hypot(w.x - x, w.z - z) < r; };
    if (w.z < -2.6 && w.x > -0.2 && w.x < 1.9) {
      const Computer* pc = computerById(ledger.computer);
      return {"computer", pc ? "Use your " + pc->name : "Your desk · Buy a computer on Eden Walk"};
    }
    if (near(3, -3.1, 2.1) && w.z < -1.5) return {"bed", "Sleep until morning"};
    if (near(4.1, 1.5, 1.5)) return {"wardrobe", "Change jacket"};
    if (w.x < -1.6 && near(-3.4, -2.3, 2.6)) return {"tv", *watching ? "Turn the TV off" : "Watch TV"};
    return w.z > 2.7 && std::abs(w.x) < 2 ? Chance{"door", "Go outside"} : Chance{};
  };
  room.enter = [=, &room](const Door& door, const std::vector<int>&) {
    room.refresh();
    // The number of whichever house this is, on the door.
    if (const House* h = houseById(door.house)) plate->map = houseNumber(h->address.substr(0, h->address.find(' ')));
  };
  room.tv = [=] { return *watching = !*watching; };
  // `day` runs from 0 at night to 1, `warmth` peaks at sunrise and sunset.
  room.draw = [=, &room, &ledger](Walker& w, T::Camera& cam, bool third, double time, double pitch, double look, const Mood& m) {
    starry->opacity = 1 - m.day;
    sunny->color.setRGB(1.05 + m.warmth * 0.35, 1.05 - m.warmth * 0.12, 1.05 - m.warmth * 0.42);
    starry->color.setScalar(1.15);
    room.scene.sunIntensity = m.day * 2.6;
    room.scene.sunColor.setRGB(1, 0.95 - m.warmth * 0.28, 0.88 - m.warmth * 0.5);
    room.scene.ambient = 0.4 + m.day * 0.95;
    for (auto& [lamp, power] : warm) lamp->intensity = power * (1 - m.day * 0.75);
    deskLamp->intensity = ledger.computer.empty() ? 0 : 1.4;
    screen->visible = *watching;
    tvGlow->intensity = *watching ? 2.2 + std::sin(time * 5) * 0.5 : 0;
    for (size_t i = 0; i < hanging.size(); i++) hanging[i]->visible = int(i) != m.jacket;
    const bool asleep = w.pose == Pose::asleep;
    room.avatar->draw(&w, third || asleep, time);
    if (!asleep) return roomCamera(cam, w, third, pitch, look, {left + 0.2, right - 0.2, back + 0.25, front - 0.1}, high);
    cam.position.set(1.75, 2.2, -1.75);
    cam.lookAt({3.7, 0.4, -3.1});
    cam.fov = 58;
  };
  return made;
}
