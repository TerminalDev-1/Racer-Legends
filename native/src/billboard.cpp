// Port of billboard.js.
#include "billboard.hpp"
#include "roast.hpp"

// Easter egg: a rooftop billboard on the corner building across the first
// junction, angled at the spot where every game starts. Anthropic mode puts one
// on every fourth block near the middle of town, with another of the boards in
// roast.js. Returns which, or -1.
int roastExtra(double x, double z) {
  const double i = (x - 60) / 120, k = (z - 60) / 120;
  if ((x == 180 && z == -60) || std::abs(k) > 6 || x > 700 || util::mod(util::mod(i * 3 + k, 4) + 4, 4)) return -1;
  return 1 + int(util::mod(util::mod(i + k, 3) + 3, 3));
}
static const double W = 18, H = 7.2;

static T::Tex face(const char* const (&copy)[6]) {
  Canvas g(2048, 820);
  auto bg = g.createLinearGradient(0, 0, 0, 820);
  bg.addColorStop(0, "#1c1b19");
  bg.addColorStop(1, "#0e0e0d");
  g.fillStyle = bg;
  g.fillRect(0, 0, 2048, 820);
  // Orange strip along the bottom for the small print.
  g.fillStyle = "#d9622b";
  g.fillRect(0, 676, 2048, 144);
  g.strokeStyle = "#efe6d4";
  g.lineWidth = 10;
  g.strokeRect(20, 20, 2008, 780);
  const auto [name, line1, line2, quote, small, aside] = copy;
  g.textBaseline = "alphabetic";
  g.fillStyle = "#efe6d4";
  g.font = "900 120px 'Arial Black', Impact, sans-serif";
  g.fillText(name, 90, 175, 1860);
  // A smug little aside after the name.
  if (aside) {
    g.fillStyle = "#b9b1a2";
    const double nameW = util::least(g.measureText(name), 1860);
    g.font = "italic 700 64px Georgia, serif";
    g.fillText(aside, 120 + nameW, 170);
  }
  g.font = "900 150px Impact, 'Arial Black', sans-serif";
  g.fillStyle = "#e8492f";
  g.fillText(line1, 90, 360, 1860);
  g.fillStyle = "#efe6d4";
  g.fillText(line2, 90, 515, 1860);
  g.font = "italic 700 62px Georgia, serif";
  g.fillStyle = "#d4ccbd";
  g.fillText(quote, 92, 628, 1860);
  g.font = "900 76px 'Arial Black', Arial, sans-serif";
  g.fillStyle = "#16120f";
  g.textAlign = "center";
  g.fillText(small, 1024, 776, 1900);
  auto map = T::CanvasTexture(g);

  map->anisotropy = 8;
  return map;
}

// `x`, `z` is the middle of the roof edge it stands on and `y` the roof, in the
// space of `parent`: the city block it belongs to, so it hides when that does.
T::Object3D roastBoard(const T::Object3D& parent, double x, double y, double z, int which, double yaw) {
  auto steel = T::MeshStandardMaterial({.color = 0x3b3f44, .metalness = 0.6, .roughness = 0.5});
  auto back = T::MeshStandardMaterial({.color = 0x2a2c2f, .roughness = 0.8});
  auto rig = T::Group();
  rig->position.set(x, y, z);
  rig->rotation.y = yaw;
  const double lift = 4.2, mid = lift + H / 2;
  // All the parts of one material become a single mesh: forty small ones would
  // each be drawn again in every shadow and reflection.
  std::map<T::Mat, std::vector<T::Geometry>> parts;
  auto at = T::Dummy();
  const auto add = [&](const T::Geometry& geo, const T::Mat& mat, double px, double py, double pz, double rx = 0) {
    at->position.set(px, py, pz);
    at->rotation.set(rx, 0, 0);
    at->updateMatrix();
    parts[mat].push_back(geo.clone().apply(at->matrix));
    return at->matrix;
  };
  // Legs on the roof, each with a strut running back to a foot plate.
  for (double px = -W / 2 + 1; px <= W / 2 - 0.99; px += (W - 2) / 3) {
    add(T::BoxGeometry(0.28, mid + H / 2, 0.28), steel, px, (mid + H / 2) / 2, -0.75);
    const double strut = std::hypot(3, mid);
    add(T::BoxGeometry(0.16, strut, 0.16), steel, px, mid / 2, -2.25, std::atan2(3, mid));
    add(T::BoxGeometry(0.9, 0.08, 0.9), steel, px, 0.04, -3.75);
    add(T::BoxGeometry(0.9, 0.08, 0.9), steel, px, 0.04, -0.75);
  }
  // Frame and the board itself, lit from inside.
  add(T::BoxGeometry(W + 0.5, H + 0.5, 0.4), back, 0, mid, -0.35);
  static std::map<int, T::Mat> faces;
  auto& art = faces[which];
  if (!art) art = T::MeshBasicMaterial({.color = 0xe6e6e6, .map = face(boards[which])});
  auto board = T::Mesh(T::PlaneGeometry(W, H), art);
  board->position.set(0, mid, -0.14);
  rig->add(board);
  // A catwalk along the bottom edge with a rail, and three floodlights.
  // The rail stops just under the board's edge, so nothing crosses the words.
  const double deck = lift - 1.1;
  add(T::BoxGeometry(W + 0.4, 0.1, 1.2), steel, 0, deck, 0.35);
  add(T::BoxGeometry(W + 0.4, 0.06, 0.06), steel, 0, deck + 0.85, 0.92);
  for (double px = -W / 2 - 0.1; px <= W / 2 + 0.11; px += (W + 0.2) / 6) add(T::BoxGeometry(0.06, 0.85, 0.06), steel, px, deck + 0.42, 0.92);
  auto glow = T::MeshBasicMaterial({.color = 0xfff3d6});
  std::vector<T::Geometry> bulbs;
  // Hung off the catwalk below the board and tilted up at it, never in front of the words.
  for (double px : Each{-W / 3, 0, W / 3}) {
    add(T::BoxGeometry(0.08, 0.08, 1.1), steel, px, deck - 0.1, 1.45);
    const auto lamp = add(T::BoxGeometry(0.6, 0.32, 0.18), steel, px, deck - 0.1, 2.05, 0.9);
    bulbs.push_back(T::PlaneGeometry(0.5, 0.24).rotateY(PI).translate(0, 0, -0.1).apply(lamp));
  }
  for (const auto& [mat, list] : parts) {
    auto mesh = T::Mesh(T::mergeGeometries(list), mat);
    mesh->castShadow = true;
    rig->add(mesh);
  }
  rig->add(T::Mesh(T::mergeGeometries(bulbs), glow));
  parent->add(rig);
  return rig;
}
