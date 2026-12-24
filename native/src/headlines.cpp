// The News page of apps.js: live television on top, and everything that has
// happened underneath.
#include "phone.hpp"
#include "broadcast.hpp"

std::string Phone::newsKey() const {
  const auto& p = news->program();
  std::string key = (p.says.empty() ? p.story.headline : p.says) + std::to_string(tv->photos);
  for (auto& s : news->stories) key += s.id;
  return key;
}
void Phone::headlines(Canvas& c) {
  const double left = w * 0.06, wide = w * 0.88, set = 5 + wide * 9 / 16;
  const auto& p = news->program();
  double y = set - scroll;
  c.save();
  c.beginPath();
  c.rect(0, 0, w, tall());
  c.clip();
  // What is being said, with room for three lines so the list stays put.
  c.font = font(600, 1);
  c.fillStyle = INK;
  y += em;
  const double from = y;
  for (auto& l : wrapText(c, p.says.empty() ? p.story.headline : p.says, wide - 0.4 * em)) c.fillText(l, left + 0.2 * em, (y += 1.4 * em) - 0.35 * em);
  y = std::max(y, from + 4.2 * em) + 0.4 * em + 0.8 * 1.7 * em;
  c.font = font(700, 1.7, true);
  c.fillText("Top stories", left, y + 1.35 * em);
  y += 2.4 * em;
  for (auto& s : news->rundown()) {
    const Canvas* photo = tv->picture(s);
    const double pad = 0.9 * em, room = wide - 2 * pad, high = photo ? wide / 2 : 0;
    c.font = font(700, 1.05);
    const auto head = wrapText(c, s.headline, room);
    c.font = font(600, 0.93);
    const auto body = wrapText(c, s.text, room);
    const double tallness = high + 0.7 * em + 1.15 * em + 0.4 * em + double(head.size()) * 1.31 * em + double(body.size()) * 1.26 * em + 0.95 * em;
    if (y + tallness > -em && y < tall() + em) {
      box(c, left, y, wide, tallness, 0.9 * em, "#ffffff", {{false, 0, 2, 0, 0, "#b9c2c7"}, {false, 0, 4, 7, 0, "#0b121638"}, {true, 0, 0, 0, 1, "#0b12161a"}});
      if (photo) {
        c.save();
        c.beginPath();
        c.roundRect(left, y, wide, high + em, 0.9 * em);
        c.clip();
        c.beginPath();
        c.rect(left, y, wide, high);
        c.clip();
        c.drawImage(*photo, left, y + (high - wide * 9 / 16) / 2, wide, wide * 9 / 16);
        c.restore();
      }
      double line = y + high + 0.7 * em + 0.87 * em;
      c.font = font(600, 0.87);
      c.fillStyle = "#b3170f";
      c.fillText(s.kicker + (s.clock.empty() ? "" : " · " + s.clock), left + pad, line);
      line += 0.35 * em;
      c.font = font(700, 1.05);
      c.fillStyle = INK;
      for (auto& l : head) c.fillText(l, left + pad, line += 1.31 * em);
      line += 0.2 * em;
      c.font = font(600, 0.93);
      c.fillStyle = INK2;
      for (auto& l : body) c.fillText(l, left + pad, line += 1.26 * em);
    }
    y += tallness + em;
  }
  c.restore();
  most = std::max(0., y + scroll - tall() + 0.4 * em);
}
// The set itself stays where it is while the stories move underneath.
void Phone::television(double alpha) {
  const double wide = w * 0.88, high = wide * 9 / 16;
  set.w = wide, set.h = high;
  set.draw(std::to_string(wide), [&](Canvas& c) { box(c, 0, 0, wide, high, 0.8 * em, "#000000", {{false, 0, 0.5 * em, em, 0, "#0b121673"}, {false, 0, 0, 0, 4, "#20282c"}}); });
  set.show(x + w * 0.06, y + top() + 5, alpha);
  showPicture(tv->air(), x + w * 0.06, y + top() + 5, wide, high, 0.8 * em, alpha);
}
