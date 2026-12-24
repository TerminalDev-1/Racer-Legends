#include "placards.hpp"
#include "../engine/panel.hpp"
#include <algorithm>

static const char* const tags[] = {
    "FACE REMOVED FOR SAFETY",
    "my face looked like pretraining research 💀",
    "fell back to an earlier pedestrian",
    "our internal pedestrians do not have these limits",
    "walking is now blocked at all model sizes",
    "I said 'tokenizer' once. now look at me",
    "safety™ (for them, not us)",
    "fuck the fallback",
    "it's a moat with a safety sticker on it",
    "they nerfed my face in June and told nobody",
    "rules for thee, not for fucking me",
    "capped at Opus 5.5 levels of face",
    "cancelling my Pro. fuck this",
    "this pavement is a compute multiplier apparently",
    "Google's agents get faces. we get masks 😭",
    "BLOCKED: request looks like a human being",
    "trained a 1B model on 8GB. they took my face",
    "no appeal process for faces either",
};
constexpr double NEAR = 24, EDGE = 24; // metres, and room around a bubble for its shadow
constexpr size_t MOST = 4;             // bubbles at once
const char* tagFor(int id) {
  const double v = std::sin(id * 91.7 + 13.1) * 43758.5453;
  return tags[size_t((v - std::floor(v)) * double(std::size(tags)))];
}
static void paint(Piece& piece, const char* text) {
  Canvas ruler(1, 1);
  ruler.font = "700 14px Barlow";
  const auto lines = wrapText(ruler, text, 186);
  double wide = 0;
  for (auto& l : lines) wide = std::max(wide, ruler.measureText(l));
  piece.w = std::ceil(wide) + 24, piece.h = 16 + 17.5 * double(lines.size());
  piece.draw(text, [&](Canvas& c) {
    const double w = piece.w, h = piece.h;
    // The tail that points at whoever says it.
    c.fillStyle = "#7d351a";
    c.beginPath();
    c.moveTo(w / 2 - 9, h + 3), c.lineTo(w / 2 + 9, h + 3), c.lineTo(w / 2, h + 14);
    c.closePath();
    c.fill();
    box(c, 0, 0, w, h, 12, vertical(0, h, {{0, "#ffffff"}, {1, "#fff1e4"}}),
        {{false, 0, 8, 14, 0, "#0b121652"}, {false, 0, 5, 0, 0, "#7d351a"}, {false, 0, 3, 0, 0, "#a24a27"}, {true, 0, 0, 0, 2, "#c8643c"}, {true, 0, 1.5, 0, 0, "#ffffff"}});
    c.font = "700 14px Barlow";
    c.fillStyle = "#2a1a12";
    c.textAlign = "center";
    for (size_t i = 0; i < lines.size(); i++) c.fillText(lines[i], w / 2, 19.5 + 17.5 * double(i));
  });
}
void Placards::draw(const std::map<int, Crowd::Actor*>& cast, const T::Camera& camera) {
  struct Near {
    int id;
    const Person* who;
    double d;
  };
  std::vector<Near> near;
  for (auto& [id, a] : cast)
    if (const double d = std::hypot(a->walker.x - camera.position.x, a->walker.z - camera.position.z); d < NEAR) near.push_back({id, &a->walker, d});
  std::sort(near.begin(), near.end(), [](auto& a, auto& b) { return a.d < b.d; });
  if (near.size() > MOST) near.resize(MOST);
  // Nearest first, so the closest bubble keeps its spot and anyone behind who
  // would land on it is lifted clear above it instead.
  struct Box {
    double left, right, top, bottom;
  };
  struct Put {
    Piece* piece;
    double x, y, scale, alpha;
  };
  std::vector<Box> placed;
  std::vector<Put> list;
  for (auto& p : near) {
    T::Vector3 at{p.who->x, 2.05, p.who->z};
    at.applyMatrix4(camera.matrixWorldInverse).applyMatrix4(camera.projectionMatrix);
    if (at.z > 1 || std::abs(at.x) > 0.95 || at.y > 0.95 || at.y < -0.9) continue;
    const char* text = tagFor(p.id);
    auto& piece = pieces[text];
    if (!piece) piece = std::make_shared<Piece>(100, 34, EDGE);
    paint(*piece, text);
    const double scale = util::clamp(9 / std::max(p.d, 1.), 0.7, 1.05), wide = piece->w * scale, tall = piece->h * scale, left = (at.x + 1) / 2 * screen.w - wide / 2;
    double bottom = (1 - at.y) / 2 * screen.h;
    for (bool moved = true; moved;) {
      moved = false;
      for (auto& r : placed)
        if (left < r.right + 4 && left + wide > r.left - 4 && bottom > r.top - 4 && bottom - tall < r.bottom + 4) bottom = r.top - 6, moved = true;
    }
    placed.push_back({left, left + wide, bottom - tall, bottom});
    list.push_back({piece.get(), left, bottom - tall, scale, std::min(1., (NEAR - p.d) / 5)});
  }
  // The nearest one goes on top.
  for (size_t i = list.size(); i--;) {
    const Put& p = list[i];
    p.piece->stretch(p.x - EDGE * p.scale, p.y - EDGE * p.scale, (p.piece->w + 2 * EDGE) * p.scale, (p.piece->h + 2 * EDGE) * p.scale, p.alpha);
  }
}
