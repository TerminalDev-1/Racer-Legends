// The part of the screen that belongs to doors, counters and things for sale:
// what F does, the way out, and the card of a car or a computer.
#include "hud.hpp"

static const char* const INK = "#14191c";
static const char* const INK2 = "#4d585f";
static Paint key(double y, double h) { return vertical(y, h, {{0, "#ffffff"}, {0.7, "#edf1f3"}, {1, "#e1e7ea"}}); }

std::optional<Hud::Hit> Hud::hit(double x, double y) const {
  for (auto& [s, h] : hits)
    if (x >= s.x && x < s.x + s.w && y >= s.y && y < s.y + s.h) return h;
  return std::nullopt;
}
void Hud::counter(double gap, const Situation& now) {
  hits.clear();
  Canvas ruler(1, 1);
  // What F does here, and what X does above it.
  const auto press = [&](Piece& piece, const char* cap, const std::string& text, double up) {
    ruler.font = "600 17px Barlow";
    const double w = piece.w = 13 + 27 + 10 + ruler.measureText(text) + 20;
    const bool bold = *cap == 'X';
    piece.draw(text, [&](Canvas& c) {
      if (bold)
        box(c, 0, 0, w, 47, 12, vertical(0, 47, {{0, signs.lit}, {0.65, signs.sign}}), mainLift());
      else
        box(c, 0, 0, w, 47, 12, slabPaint(0, 47), slabSmall);
      box(c, 13, 9, 27, 27, 6, key(9, 27), {{false, 0, 3, 3, 0, "#0b121640"}, {false, 0, 2, 0, 0, "#a3afb6"}, {true, 0, 0, 0, 1, "#aeb9bf99"}, {true, 0, 1, 0, 0, "#ffffff"}});
      c.fillStyle = INK;
      c.font = "700 15px Barlow";
      c.textAlign = "center";
      c.fillText(cap, 26.5, 28);
      c.textAlign = "start";
      c.font = "600 17px Barlow";
      c.fillStyle = bold ? "#ffffff" : INK;
      c.fillText(text, 50, 29.5);
    });
    const double x = (screen.w - now.room - w) / 2, y = screen.h - std::max(screen.h * 0.24, gap + 150) - 47 - up;
    piece.show(x, y);
    hits.push_back({{x, y, w, 50}, {*cap == 'C' ? 'F' : *cap, 0}});
  };
  if (!now.hint.empty()) press(prompt, now.key == 'C' ? "C" : "F", now.hint, 0);
  if (!now.deal.empty()) press(second, "X", now.deal, 62);
  if (now.indoors) {
    way.draw("", [&](Canvas& c) {
      box(c, 0, 0, 118, 39, 11, slabPaint(0, 39), slabSmall);
      c.font = "600 15px Barlow";
      c.fillStyle = INK;
      c.textAlign = "center";
      c.fillText("Exit building", 59, 24.5);
    });
    const double x = screen.w - gap - 118;
    way.show(x, gap);
    hits.push_back({{x, gap, 118, 42}, {'O', 0}});
  }
  if (!now.card) return;
  const auto& d = *now.card;
  const double w = 390, in = 18, wide = w - 36;
  ruler.font = "600 14px Barlow";
  const auto about = wrapText(ruler, d.about, wide), note = d.note.empty() ? std::vector<std::string>{} : wrapText(ruler, d.note, wide);
  // Down the card: the name, what it is like, four bars, its colours, a button.
  const double text = 71, bars = text + 19 * double(about.size()) + (note.empty() ? 0 : 13 + 19 * double(note.size())) + 13;
  const double paints = bars + (d.bars.empty() ? 0 : 73), go = paints + (d.colors.empty() ? 0 : 46), h = go + 43 + 22;
  offer.w = w, offer.h = h;
  std::string id = d.title + d.tag + d.button + std::to_string(d.chosen) + (d.can ? "+" : "-");
  offer.draw(id, [&](Canvas& c) {
    box(c, 0, 0, w, h, 16, slabPaint(0, h), slabLift);
    c.font = "800 20px \"Barlow Condensed\"";
    const double tag = c.measureText(d.tag) + 16, tx = w - in - tag;
    if (d.mine)
      box(c, tx, 18, tag, 27, 5, vertical(18, 27, {{0, signs.lit}, {0.65, signs.sign}}), {{false, 0, 2, 0, 0, signs.deep}, {true, 0, 1, 0, 0, "#ffffff73"}});
    else
      box(c, tx, 18, tag, 27, 5, platePaint(18, 27), plateLift());
    c.fillStyle = d.mine ? "#ffffff" : INK;
    c.fillText(d.tag, tx + 8, 38.5);
    c.fillStyle = INK;
    c.font = "700 25px \"Barlow Condensed\"";
    c.fillText(d.title, in, 38, wide - tag - 12);
    c.font = "600 14px Barlow";
    c.fillStyle = INK2;
    c.fillText(d.kind, in, 57);
    double y = text + 14;
    for (auto& l : about) c.fillText(l, in, y), y += 19;
    c.fillStyle = "#00603f";
    y += 13;
    for (auto& l : note) c.fillText(l, in, y), y += 19;
    for (size_t i = 0; i < d.bars.size(); i++) {
      const double bw = (wide - 16) / 2, bx = in + double(i % 2) * (bw + 16), by = bars + 13 + double(i / 2) * 34;
      c.font = "600 13px Barlow";
      c.fillStyle = INK2;
      c.fillText(d.bars[i].first, bx, by);
      box(c, bx, by + 6, bw, 8, 4, "#dce3e7", {{false, 0, 1, 0, 0, "#ffffff"}, {true, 0, 1, 3, 0, "#0b12164d"}});
      box(c, bx, by + 6, bw * std::min(1., d.bars[i].second), 8, 4, signs.lit, {{true, 0, 1, 2, 0, "#0b121633"}});
    }
    for (size_t i = 0; i < d.colors.size(); i++) {
      const double x = in + 44 * double(i);
      if (int(i) == d.chosen) box(c, x - 5, paints - 5, 43, 43, 21.5, "#0000", {{true, 0, 0, 0, 3, INK}});
      box(c, x, paints, 33, 33, 16.5, Paint(d.colors[i]),
          {{false, 0, 3, 4, 0, "#0b121666"}, {true, 0, 0, 0, 1, "#00000033"}, {true, 0, -5, 7, -2, "#00000066"}, {true, 0, 5, 6, -2, "#ffffff80"}});
    }
    if (d.can)
      box(c, in, go, wide, 43, 11, vertical(go, 43, {{0, signs.lit}, {0.65, signs.sign}}), mainLift());
    else
      box(c, in, go, wide, 43, 11, "#dce3e7", wellSink);
    c.font = "600 15px Barlow";
    c.fillStyle = d.can ? "#ffffff" : INK2;
    c.textAlign = "center";
    c.fillText(d.button, w / 2, go + 26.5);
  });
  close.draw("", [&](Canvas& c) {
    box(c, 0, 0, 36, 36, 9, key(0, 36), keyLift);
    c.strokeStyle = INK;
    c.lineWidth = 2.2;
    c.beginPath();
    c.moveTo(12.5, 12.5), c.lineTo(23.5, 23.5), c.moveTo(23.5, 12.5), c.lineTo(12.5, 23.5);
    c.stroke();
  });
  const double x = screen.w - gap - w - (now.room ? now.room : 0), y = std::max(gap + 10, (screen.h - h) / 2);
  offer.show(x, y);
  close.show(x + w - 26, y - 14);
  hits.push_back({{x + w - 26, y - 14, 36, 38}, {'x', 0}});
  if (d.can) hits.push_back({{x + in, y + go, wide, 45}, {'g', 0}});
  for (size_t i = 0; i < d.colors.size(); i++) hits.push_back({{x + in + 44 * double(i), y + paints, 33, 35}, {'c', int(i)}});
}
