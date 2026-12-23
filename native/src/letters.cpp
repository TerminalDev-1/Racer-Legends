// The part of the screen that belongs to the court: the date of the hearing
// under the money, and letters that come in on the phone.
#include "hud.hpp"

static const char* const INK = "#14191c";
static const char* const INK2 = "#4d585f";
void Hud::note(const std::string& from, const std::string& text) {
  sender = from, words = text;
  // Long enough to read, and then some to notice it.
  reading = 5 + double(text.size()) * 0.06;
}
void Hud::letters(double dt, double gap, const Situation& now) {
  Canvas ruler(1, 1);
  if (!now.court.empty()) {
    ruler.font = "600 14.5px Barlow";
    const auto lines = wrapText(ruler, now.court, 268);
    double wide = 0;
    for (auto& l : lines) wide = std::max(wide, ruler.measureText(l));
    const double w = date.w = std::max(taken, wide + 28), h = date.h = 20 + 19 * double(lines.size());
    date.draw(now.court + (now.urgent ? "!" : "") + std::to_string(int(w)), [&](Canvas& c) {
      if (now.urgent)
        box(c, 0, 0, w, h, 10, vertical(0, h, {{0, "#ef4a3d"}, {0.65, "#d8281e"}}), alarmLift);
      else
        box(c, 0, 0, w, h, 10, platePaint(0, h), plateLift());
      c.font = "600 14.5px Barlow";
      c.fillStyle = now.urgent ? "#ffffff" : INK;
      for (size_t i = 0; i < lines.size(); i++) c.fillText(lines[i], 14, 24.5 + 19 * double(i));
    });
    const double y = gap + purse.h - 59 + 38 * !now.cash.empty() + 12;
    date.show(gap, y);
    hits.push_back({{gap, y, w, h + 3}, {'t', 0}});
  }
  if (reading <= 0) return;
  arrived = util::clamp(arrived + (reading > 0.3 ? dt : -dt) * 4, 0, 1);
  if ((reading -= dt) <= 0) arrived = 0;
  if (now.black > 0.5 || now.custody) return;
  ruler.font = "600 15px Barlow";
  const double w = letter.w = 340;
  const auto lines = wrapText(ruler, words, w - 34);
  const double h = letter.h = 54 + 20.3 * double(lines.size());
  letter.draw(sender + "|" + words, [&](Canvas& c) {
    box(c, 0, 0, w, h, 16, slabPaint(0, h), slabLift);
    c.font = "700 21px \"Barlow Condensed\"";
    c.fillStyle = INK;
    c.fillText(sender, 17, 32, w - 100);
    c.font = "600 13px Barlow";
    c.fillStyle = INK2;
    c.textAlign = "right";
    c.fillText("Message", w - 17, 31);
    c.textAlign = "start";
    c.font = "600 15px Barlow";
    c.fillStyle = INK;
    for (size_t i = 0; i < lines.size(); i++) c.fillText(lines[i], 17, 55 + 20.3 * double(i));
  });
  letter.show(screen.w - now.room - gap - w, gap + (now.indoors ? 52 : 0) - 14 * (1 - arrived) * (1 - arrived), arrived);
}
