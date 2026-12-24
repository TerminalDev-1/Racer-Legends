#include "dialog.hpp"

static const char* const INK = "#14191c";
static const char* const INK2 = "#4d585f";

void addLetter(std::string& text, unsigned l, size_t most) {
  if (text.size() + 4 > most) return;
  if (l < 0x80)
    text += char(l);
  else if (l < 0x800)
    text += {char(0xc0 | l >> 6), char(0x80 | (l & 63))};
  else if (l < 0x10000)
    text += {char(0xe0 | l >> 12), char(0x80 | (l >> 6 & 63)), char(0x80 | (l & 63))};
  else
    text += {char(0xf0 | l >> 18), char(0x80 | (l >> 12 & 63)), char(0x80 | (l >> 6 & 63)), char(0x80 | (l & 63))};
}
void eraseLetter(std::string& text) {
  if (text.empty()) return;
  size_t n = text.size() - 1;
  while (n && (text[n] & 0xc0) == 0x80) n--;
  text.resize(n);
}
void Dialog::close() {
  open = busy = typing = false;
  field = true;
  typed.clear(), heard.clear(), line.clear(), place.clear(), facts.clear();
  barred = alarm = -1;
  chips.clear(), spots.clear();
  shown = 0;
  answer = nullptr;
}
double Dialog::width() const { return open ? std::min(436., std::max(340., screen.w * 0.4)) : 0; }
void Dialog::send() {
  const auto to = answer;
  std::string said = std::exchange(typed, "");
  const size_t a = said.find_first_not_of(' '), b = said.find_last_not_of(' ');
  typing = false;
  if (to && a != std::string::npos) to(said.substr(a, b - a + 1));
}
void Dialog::draw(double dt, double bottom, double room) {
  if (!open) return;
  seconds += dt;
  shown = std::min(1., shown + dt * 4.2);
  const double w = width(), in = 18, wide = w - 2 * in;
  Canvas ruler(1, 1);
  ruler.font = "600 19px Barlow";
  const auto lines = wrapText(ruler, line, wide - 4);
  ruler.font = "600 15px Barlow";
  const auto said = heard.empty() ? std::vector<std::string>() : wrapText(ruler, heard, wide - 4);
  // Answers fill whole rows, as many as fit next to each other.
  std::vector<Spot> at;
  double y = 15 + 32;
  const double heardAt = y + 10, lineAt = heardAt + (said.empty() ? 1 : 20 * double(said.size()) + 11);
  y = lineAt + 26.6 * double(std::max<size_t>(1, lines.size())) + 14;
  const auto known = facts.empty() ? std::vector<std::string>() : wrapText(ruler, facts, wide - 24);
  const double factsAt = y - 4;
  if (!known.empty()) y += 18 + 20 * double(known.size()) + 10;
  const auto wideOf = [&](size_t i) { return std::min(wide, ruler.measureText(chips[i]) + 26 + 27); };
  for (size_t i = 0; i < chips.size();) {
    size_t n = i;
    double used = -9;
    while (n < chips.size() && (n == i || used + 9 + wideOf(n) <= wide)) used += 9 + wideOf(n++);
    const double more = (wide - used) / double(n - i);
    for (double x = in; i < n; i++) {
      at.push_back({x, y, wideOf(i) + more, 42});
      x += at.back().w + 9;
    }
    y += 52;
  }
  if (chips.empty() && field) y += 40;
  const double fieldAt = y + (chips.empty() ? 0 : 3);
  const double h = field ? fieldAt + 44 + 20 : fieldAt + (chips.empty() ? 6 : 10);
  slab.w = w, slab.h = h;
  std::string key = name + "|" + place + "|" + heard + "|" + line + (busy ? "b" : "") + (field ? "f" : "") + std::to_string(int(w));
  for (auto& c : chips) key += "|" + c;
  key += "|" + facts + std::to_string(barred);
  slab.draw(key, [&](Canvas& c) {
    box(c, 0, 0, w, h, 16, slabPaint(0, h), slabLift);
    c.font = "700 21px \"Barlow Condensed\"";
    const double badge = c.measureText(name) + 22;
    box(c, in, 16, badge, 31, 7, vertical(16, 31, {{0, "#4a86ff"}, {1, "#2262e0"}}),
        {{false, 0, 4, 5, 0, "#0b121640"}, {false, 0, 2, 0, 0, "#12398c"}, {true, 0, 1, 0, 0, "#ffffff80"}});
    c.fillStyle = "#ffffff";
    c.fillText(name, in + 11, 38.5);
    c.font = "600 15px Barlow";
    c.fillStyle = INK2;
    c.fillText(place, in + badge + 10, 37);
    for (size_t i = 0; i < said.size(); i++) c.fillText(said[i], in + 2, heardAt + 15 + 20 * double(i));
    c.fillStyle = INK;
    c.font = "600 19px Barlow";
    for (size_t i = 0; i < lines.size(); i++) c.fillText(lines[i], in + 2, lineAt + 20 + 26.6 * double(i));
    if (!known.empty()) {
      box(c, in, factsAt, wide, 18 + 20 * double(known.size()), 9, "#dce3e7", wellSink);
      c.font = "600 15px Barlow";
      c.fillStyle = facts.find("WANTED") != std::string::npos ? "#b0150c" : INK;
      for (size_t i = 0; i < known.size(); i++) c.fillText(known[i], in + 12, factsAt + 24 + 20 * double(i));
    }
    for (size_t i = 0; i < chips.size(); i++) {
      const auto& s = at[i];
      const bool red = int(i) == alarm;
      c.globalAlpha = busy || int(i) == barred ? 0.45 : 1;
      if (red)
        box(c, s.x, s.y, s.w, s.h, 9, vertical(s.y, s.h, {{0, "#ef4a3d"}, {0.65, "#d8281e"}}), alarmLift);
      else
        box(c, s.x, s.y, s.w, s.h, 9, vertical(s.y, s.h, {{0, "#ffffff"}, {0.7, "#edf1f3"}, {1, "#e1e7ea"}}), keyLift);
      const double k = keycap(c, s.x + 8, s.y + 9, std::to_string(i + 1), red);
      c.font = "600 15px Barlow";
      c.fillStyle = red ? "#ffffff" : INK;
      c.fillText(chips[i], s.x + 8 + k + 8, s.y + 26.5, s.w - k - 24);
    }
    c.globalAlpha = 1;
  });
  const double X = screen.w - room - w, Y = screen.h - bottom - h + 10 * (1 - shown);
  slab.show(X, Y, shown);
  whole = {X, Y, w, h};
  spots.clear();
  if (!busy)
    for (auto& s : at) spots.push_back({X + s.x, Y + s.y, s.w, s.h});
  if (!field) return well = {}, void();
  const bool blink = typing && std::fmod(seconds, 1.06) < 0.53;
  write.w = wide;
  write.draw(typed + (blink ? "|" : "") + (typing ? "+" : "") + std::to_string(int(wide)), [&](Canvas& c) {
    if (typing) box(c, -4, -4, wide + 8, 52, 13, signs.lit);
    if (typing) box(c, -1, -1, wide + 2, 46, 10, "#eef2f4");
    box(c, 0, 0, wide, 44, 9, "#dce3e7", wellSink);
    c.font = "600 15px Barlow";
    c.fillStyle = typed.empty() ? INK2 : INK;
    // The end of a long line is what somebody is typing at.
    std::string part = typed;
    while (c.measureText(part) > wide - 30) {
      size_t n = 1;
      while (n < part.size() && (part[n] & 0xc0) == 0x80) n++;
      part.erase(0, n);
    }
    c.fillText(!typed.empty() ? part : typing ? "" : "Press Enter to write something else", 13, 27);
    if (blink) c.fillStyle = INK, c.fillRect(13 + (typed.empty() ? 0 : c.measureText(part) + 1), 12, 1.6, 20);
  });
  write.show(X + in, Y + fieldAt, shown);
  well = {X + in, Y + fieldAt, wide, 44};
}
bool Dialog::click(double x, double y) {
  if (!open) return false;
  const auto on = [&](const Spot& s) { return x >= s.x && y >= s.y && x < s.x + s.w && y < s.y + s.h; };
  typing = field && on(well);
  for (size_t i = 0; i < spots.size() && i < chips.size(); i++)
    if (on(spots[i])) {
      const auto to = answer;
      const std::string text = chips[i];
      if (to) to(text);
      return true;
    }
  return on(whole);
}
bool Dialog::key(Key k) {
  if (!open) return false;
  if (typing) {
    if (k == Key::Escape)
      typing = false;
    else if (k == Key::Enter)
      send();
    else if (k == Key::Backspace)
      eraseLetter(typed);
    return k < Key::F1 || k > Key::F12;
  }
  if (k == Key::Enter && field) return typing = true;
  const int n = int(k) - int(Key::D1);
  if (n < 0 || n > 8 || n >= int(chips.size())) return false;
  if (!busy && answer) {
    const auto to = answer;
    const std::string text = chips[size_t(n)];
    to(text);
  }
  return true;
}
void Dialog::type(unsigned l) {
  if (open && typing) addLetter(typed, l, 200);
}
