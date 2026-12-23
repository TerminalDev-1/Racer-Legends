#include "menu.hpp"
#include "citychase.hpp"
#include "world.hpp"

static const char* const INK = "#14191c";
static const char* const INK2 = "#4d585f";
struct Life {
  const char *name, *line;
};
static const Life lives[] = {
    {"Civilian", "Drive wherever you like, and watch your speed. Red lights and limits are real here, and so are the fines."},
    {"Criminal", "Black mask, no face. Every police car knows you on sight, and none of them will ask you to pull over."},
    {"Police", "Uniform, siren and a map of who is speeding and who is wanted. Pull them over, write tickets, make arrests."},
    {"Anthropic", "Faces removed for safety. Every billboard is a roast, and nobody in this city will shut the fuck up about it."},
    {"City Chase", "Every cop in the city is after you, and it only gets worse. Ram them, lose them, survive as long as you can."},
};
void useSignColors() {
  signs = region == Region::in   ? SignColors{"#1a4fae", "#3670d8", "#0d2f6e", "#ffb22e", "#ffd286", "#ad7100"}
          : region == Region::pk ? SignColors{"#0c6b3d", "#1a8f56", "#064225", "#f2e2a4", "#f7eeca", "#a08d47"}
          : region == Region::us ? SignColors{"#00774f", "#0a9a69", "#004b32", "#ff9a1f", "#ffc47d", "#ab5c00"}
                                 : SignColors{"#00774f", "#0a9a69", "#004b32", "#ffd21c", "#ffe579", "#b88c00"};
}
static std::string many(int n, const std::string& one) { return std::to_string(n) + " " + one + (n == 1 ? "" : "s"); }

void Menu::show() {
  open = true;
  // What the saves say about every life right now.
  for (int i = 0; i < 5; i++) {
    const Mode m = Mode(i);
    const Ledger own = Ledger::of(m);
    const World* w = util::find(worlds, [&](auto& x) { return own.region == x.key; });
    const Record record = Record::of(m);
    Row& r = rows[i];
    r.plate = m == Mode::chase    ? record.best ? "Best " + clockText(record.best) : "No runs yet"
              : m == Mode::police ? many(own.duty.arrests, "arrest")
                                  : w->money + util::thousands(own.cash);
    r.facts = {w->city};
    if (own.fresh)
      r.facts.push_back("New");
    else {
      r.facts.push_back(modelOf(m == Mode::police ? patrolcar.id : own.drives).name);
      if (m == Mode::chase) r.facts.push_back(many(record.runs, "run"));
    }
  }
  on = -1;
  mark(int(mode));
}
void Menu::close() {
  open = false;
  on = -1;
  armed = 0;
}
void Menu::mark(int i) {
  if (i == on) return;
  on = i;
  // A blink of black hides the jump to another part of the city.
  cut = 0.55;
}
Menu::Choice Menu::pick() { return on == int(mode) ? Choice::resume : Choice::play; }
// Wiping every life takes two presses, so nobody does it by accident.
Menu::Choice Menu::erase() {
  if (armed > 0) return armed = 0, Choice::wipe;
  armed = 4;
  return Choice::none;
}
Menu::Choice Menu::key(Key k) {
  if (k == Key::Up || k == Key::W || k == Key::Left || k == Key::A)
    mark((on + 4) % 5);
  else if (k == Key::Down || k == Key::S || k == Key::Right || k == Key::D)
    mark((on + 1) % 5);
  else if (k >= Key::D1 && k <= Key::D5)
    mark(int(k) - int(Key::D1));
  else if (k == Key::Enter || k == Key::Space)
    return pick();
  else if (k == Key::Escape) {
    if (armed <= 0) return Choice::resume;
    armed = 0;
  } else if (k == Key::Delete || k == Key::Backspace)
    return erase();
  return Choice::none;
}
bool Menu::hover(double x, double y) {
  over = -1;
  for (int i = 0; i < 5; i++)
    if (x > left + tray + 10 && x < left + deck.w - tray - 10 && y > rows[i].y && y < rows[i].y + rows[i].h) over = i;
  if (x > resetX && x < lx + legend.w && y > ly && y < ly + legend.h) over = 5;
  return over >= 0;
}
Menu::Choice Menu::click(double x, double y) {
  hover(x, y);
  if (over == 5) return erase();
  // The first press on another life shows it, the second one starts it.
  if (over >= 0) {
    if (over == on) return pick();
    mark(over);
  }
  return Choice::none;
}
double Menu::taken() const {
  const double share = (left + deck.w) / screen.w;
  return share > 0.75 ? 0 : share;
}
void Menu::layout() {
  const bool low = screen.h < 700;
  const double vh = screen.h / 100;
  left = util::clamp(screen.w * 0.042, 16, 84);
  deck.w = std::min(500., screen.w - 32);
  name = util::clamp(3.7 * vh, 24, 33);
  pad = util::clamp(vh, 5, 9);
  tray = low ? 9 : 13;
  gap = low ? 7 : 9;
  text = low ? 14 : 15.5;
  lead = text * (low ? 1.3 : 1.42);
  first = low ? 7 : 12, last = low ? 10 : 15, apart = low ? 7 : 10;
  const double inset = low ? 8 : 10, bar = std::max(name * 1.05, 29.);
  Canvas ruler(1, 1);
  ruler.font = "600 " + T::fixed(text) + "px Barlow";
  lines = wrapText(ruler, lives[on].line, deck.w - 2 * (tray + inset) - 28);
  double y = tray + inset;
  for (int i = 0; i < 5; i++) {
    rows[i].h = i == on ? first + bar + (low ? 3 : 6) + lead * double(lines.size()) + apart + 17 + apart + 3 + 41 + last : bar + 2 * pad;
    rows[i].y = y;
    y += rows[i].h + gap;
  }
  deck.h = y - gap + inset + 3 + tray;
  title.h = low ? 44 : util::clamp(9.4 * vh, 48, 86);
  const double under = low ? 14 : util::clamp(2.6 * vh, 16, 26), all = title.h * 0.86 + under + deck.h;
  top = screen.w <= 900 ? screen.h - 88 - deck.h : (screen.h - all) / 2 + title.h * 0.86 + under;
  for (auto& r : rows) r.y += top;
}
void Menu::draw(double dt) {
  cut = std::max(0., cut - dt);
  armed = std::max(0., armed - dt);
  layout();
  const std::string where = std::to_string(screen.w) + "x" + std::to_string(screen.h) + signs.sign;
  dim.draw("", [&](Canvas& c) {
    Paint p = Canvas::createLinearGradient(0, 0, 64, 0);
    p.addColorStop(0, "#0b12164d");
    p.addColorStop(1, "#0b121600");
    c.fillStyle = p;
    c.fillRect(0, 0, 64, 1);
  });
  dim.stretch(0, 0, screen.w * 0.55, screen.h);
  black.draw("", [&](Canvas& c) { c.fillStyle = "#05080a", c.fillRect(-1, -1, 4, 4); });
  if (cut > 0) black.stretch(0, 0, screen.w, screen.h, cut > 0.43 ? 1 : std::pow(cut / 0.43, 1.6));

  title.w = std::min(620., screen.w - left);
  title.draw(where, [&](Canvas& c) {
    c.font = "800 " + T::fixed(title.h) + "px \"Barlow Condensed\"";
    const double y = title.h * 0.78;
    c.save();
    c.s.shadow = "#0b1216a0";
    c.s.shadowBlur = 14, c.s.shadowY = 9;
    c.fillStyle = signs.deep;
    c.fillText("Racer Legends", 0, y + 7);
    c.restore();
    const char* steps[] = {signs.deep, signs.deep, signs.sign, signs.sign, signs.sign, signs.lit, "#e3e9ec", "#ffffff"};
    for (int i = 0; i < 8; i++) c.fillStyle = steps[i], c.fillText("Racer Legends", 0, y + 7 - i);
  });
  title.show(left + 6, top - (screen.h < 700 ? 14 : util::clamp(2.6 * screen.h / 100, 16, 26)) - title.h * 0.9);

  std::string key = where + std::to_string(on) + "," + std::to_string(over);
  for (auto& r : rows) key += r.plate;
  deck.draw(key, [&](Canvas& c) {
    const double w = deck.w, inset = tray == 9 ? 8 : 10, x = tray + inset, wide = w - 2 * x;
    box(c, 0, 0, w, deck.h, 21, slabPaint(0, deck.h), slabLift);
    box(c, tray, tray, w - 2 * tray, deck.h - 2 * tray, 13, "#dce3e7", wellSink);
    for (int i = 0; i < 5; i++) {
      const Row& r = rows[i];
      const double y = r.y - top, bar = std::max(name * 1.05, 29.), line = y + (i == on ? first : pad);
      if (i == on)
        box(c, x, y, wide, r.h, 9, "#ffffff", {{false, 0, 7, 10, 0, "#0b121652"}, {false, 0, 3, 0, 0, signs.deep}, {true, 0, 0, 0, 3, signs.lit}});
      else
        box(c, x, y, wide, r.h, 9, over == i ? Paint("#ffffff") : vertical(y, r.h, {{0, "#ffffff"}, {0.7, "#edf1f3"}, {1, "#e1e7ea"}}), keyLift);
      c.textAlign = "left";
      c.fillStyle = INK;
      c.font = "700 " + T::fixed(name) + "px \"Barlow Condensed\"";
      c.fillText(lives[i].name, x + 16, line + bar / 2 + name * 0.345);
      c.font = "800 19px \"Barlow Condensed\"";
      const double plate = c.measureText(r.plate) + 18;
      box(c, x + wide - 12 - plate, line + (bar - 29) / 2, plate, 29, 5, platePaint(line + (bar - 29) / 2, 29), plateLift());
      c.fillStyle = INK;
      c.fillText(r.plate, x + wide - 12 - plate + 9, line + bar / 2 + 7);
      if (i != on) continue;
      double v = line + bar + (tray == 9 ? 3 : 6);
      c.font = "600 " + T::fixed(text) + "px Barlow";
      for (auto& l : lines) c.fillText(l, x + 16, v + lead / 2 + text * 0.35), v += lead;
      v += apart;
      c.font = "600 14px Barlow";
      c.fillStyle = INK2;
      double u = x + 16;
      for (auto& f : r.facts) c.fillText(f, u, v + 13), u += c.measureText(f) + 16;
      v += 17 + apart + 3;
      goY = v + top;
      const std::string go = i == int(mode) ? "Continue" : "Play";
      c.font = "700 17px Barlow";
      const double word = c.measureText(go);
      Canvas ruler(1, 1);
      ruler.font = "700 13px Barlow";
      const double cap = ruler.measureText("Enter") + 14;
      box(c, x + 16, v, 18 + word + 12 + cap + 11, 41, 9, vertical(v, 41, {{0, signs.lit}, {0.65, signs.sign}}), mainLift());
      c.fillStyle = "#ffffff";
      c.fillText(go, x + 34, v + 26.5);
      keycap(c, x + 34 + word + 12, v + 9, "Enter", true);
    }
  });
  deck.show(left, top);

  const std::string reset = armed > 0 ? "Press again to erase" : "Reset progress";
  Canvas ruler(1, 1);
  ruler.font = "600 15px Barlow";
  const double choose = ruler.measureText("Choose");
  ruler.font = "700 13px Barlow";
  const double del = ruler.measureText("Del") + 14;
  ruler.font = "600 15px Barlow";
  const double key1 = 12 + 24 + 7 + 24 + 7 + choose + 14, keyW = 8 + del + 7 + ruler.measureText(reset) + 12;
  legend.w = key1 + keyW + 8;
  legend.h = 49;
  legend.draw(reset + (over == 5 ? "!" : "") + where, [&](Canvas& c) {
    box(c, 0, 0, legend.w, 49, 13, slabPaint(0, 49), slabSmall);
    keycap(c, 12, 12.5, "up");
    keycap(c, 43, 12.5, "down");
    c.font = "600 15px Barlow";
    c.fillStyle = INK;
    c.fillText("Choose", 74, 29.5);
    if (armed > 0)
      box(c, key1, 7, keyW, 34, 9, vertical(7, 34, {{0, "#ef4a3d"}, {0.65, "#d8281e"}}), alarmLift);
    else
      box(c, key1, 7, keyW, 34, 9, over == 5 ? Paint("#ffffff") : vertical(7, 34, {{0, "#ffffff"}, {0.7, "#edf1f3"}, {1, "#e1e7ea"}}), keyLift);
    keycap(c, key1 + 8, 12.5, "Del", armed > 0);
    c.font = "600 15px Barlow";
    c.fillStyle = armed > 0 ? "#ffffff" : INK;
    c.fillText(reset, key1 + 15 + del, 29.5);
  });
  lx = screen.w - util::clamp(screen.w * 0.03, 16, 54) - legend.w;
  ly = screen.h - (screen.w <= 900 ? 20 : 28) - 49;
  resetX = lx + key1;
  legend.show(lx, ly);
}

void loadingScreen(const std::string& what) {
  Piece page(screen.w, screen.h, 0);
  page.draw(what, [&](Canvas& c) {
    Paint back = Canvas::createRadialGradient(screen.w / 2, screen.h / 2, 0, screen.w / 2, screen.h / 2, std::hypot(screen.w, screen.h) / 2);
    back.addColorStop(0, "#ffffff");
    back.addColorStop(1, "#d3dbdf");
    c.fillStyle = back;
    c.fillRect(0, 0, screen.w, screen.h);
    const double size = util::clamp(screen.w * 0.07, 46, 92);
    c.font = "800 " + T::fixed(size) + "px \"Barlow Condensed\"";
    const double word = c.measureText("Racer Legends"), w = word + 72, h = 26 + size * 0.95 + 30 + 44 + 15 + 22 + 24, x = (screen.w - w) / 2, y = (screen.h - h) / 2;
    box(c, x, y, w, h, 24, slabPaint(y, h), slabLift);
    for (auto [down, color] : {std::pair{2., "#aeb9bf"}, {1., "#ffffff"}, {0., INK}}) c.fillStyle = color, c.fillText("Racer Legends", x + 36, y + 26 + size * 0.76 + down);
    // The arrows of a sharp bend, in a slot.
    const double v = y + 26 + size * 0.95 + 30;
    c.save();
    c.beginPath();
    c.roundRect(x + 36, v, word, 44, 12);
    c.clip();
    c.fillStyle = signs.sign;
    c.fillRect(x + 36, v, word, 44);
    c.fillStyle = "#ffffff";
    for (double u = x + 36 - 30; u < x + 36 + word; u += 72) {
      c.beginPath();
      c.moveTo(u + 8, v), c.lineTo(u + 34, v), c.lineTo(u + 56, v + 22), c.lineTo(u + 34, v + 44), c.lineTo(u + 8, v + 44), c.lineTo(u + 30, v + 22);
      c.closePath();
      c.fill();
    }
    c.restore();
    box(c, x + 36, v, word, 44, 12, "#0000", {{true, 0, 0, 0, 1, "#0003"}, {true, 0, 4, 8, 0, "#00000080"}});
    c.font = "600 17px Barlow";
    c.fillStyle = INK2;
    c.textAlign = "center";
    c.fillText(what, screen.w / 2, v + 44 + 15 + 16);
  });
  page.show(0, 0);
}
