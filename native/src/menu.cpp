#include "menu.hpp"
#include "citychase.hpp"
#include "updates.hpp"
#include "world.hpp"

static const char* const INK = "#14191c";
static const char* const INK2 = "#4d585f";
struct Life {
  const char *name, *line;
};
static const Life lives[] = {
    {"Civilian", "Find a job, buy cars, race at the Speedway, drive wherever you like. The police only care if you give them a reason."},
    {"Criminal", "Black mask, no face. Rob the bar, steal cars to order, run cargo at night. Every police car knows you on sight."},
    {"Police", "Uniform, siren and a map of who is speeding and who is wanted. Pull them over, write tickets, make arrests."},
    {"Anthropic", "Faces removed for safety. Every stranger is a roast, every billboard is a roast, and your phone will not shut the fuck up about it."},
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
  else if (k == Key::U)
    updates.press();
  return Choice::none;
}
bool Menu::hover(double x, double y) {
  over = -1;
  for (int i = 0; i < 5; i++)
    if (x > left + tray + 10 && x < left + deck.w - tray - 10 && y > rows[i].y && y < rows[i].y + rows[i].h) over = i;
  auto on = [&](const Area& a) { return x > a.x && x < a.x + a.w && y > a.y && y < a.y + 34; };
  if (on(wiper)) over = 5;
  if (on(fresh)) over = 6;
  return over >= 0;
}
Menu::Choice Menu::click(double x, double y) {
  hover(x, y);
  if (over == 5) return erase();
  if (over == 6) return updates.press(), Choice::none;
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

  // The keys at the bottom right: choose, look for a new version, start over.
  const std::string reset = armed > 0 ? "Erase every life? Press again" : "Reset progress", news = updates.label();
  const bool light = updates.lights();
  Canvas ruler(1, 1);
  ruler.font = "700 13px Barlow";
  const double del = ruler.measureText("Del") + 14, u = 24;
  ruler.font = "600 15px Barlow";
  const double arrows = 12 + 24 + 7 + 24 + 7 + ruler.measureText("Choose") + 14, one = 8 + u + 7 + ruler.measureText(news) + 12, two = 8 + del + 7 + ruler.measureText(reset) + 12,
               side = util::clamp(screen.w * 0.03, 16, 54);
  // Beside the slab there is not always room for a row, but there is for a pile.
  const bool pile = screen.w > 900 && (screen.w < 1240 || arrows + one + 9 + two + 8 > screen.w - side - left - deck.w - 16);
  fresh = {pile ? 8 : arrows, 7, pile ? std::max(one, two) : one};
  wiper = {pile ? 8 : arrows + one + 9, pile ? 49. : 7., pile ? fresh.w : two};
  legend.w = wiper.x + wiper.w + 8;
  legend.h = pile ? 91 : 49;
  legend.draw(reset + news + std::to_string(over > 4 ? over : 0) + where, [&](Canvas& c) {
    box(c, 0, 0, legend.w, legend.h, 13, slabPaint(0, legend.h), slabSmall);
    auto key = [&](const Area& a, const char* cap, double word, const std::string& text, bool colored, const Paint& paint, const std::vector<BoxShadow>& lift) {
      box(c, a.x, a.y, a.w, 34, 9, paint, lift);
      keycap(c, a.x + 8, a.y + 5.5, cap, colored);
      c.font = "600 15px Barlow";
      c.fillStyle = colored ? "#ffffff" : INK;
      c.fillText(text, a.x + 15 + word, a.y + 22.5);
    };
    auto plain = [&](int i, double y) { return over == i ? Paint("#ffffff") : vertical(y, 34, {{0, "#ffffff"}, {0.7, "#edf1f3"}, {1, "#e1e7ea"}}); };
    if (!pile) {
      keycap(c, 12, 12.5, "up");
      keycap(c, 43, 12.5, "down");
      c.font = "600 15px Barlow";
      c.fillStyle = INK;
      c.fillText("Choose", 74, 29.5);
    }
    key(fresh, "U", u, news, light, light ? vertical(fresh.y, 34, {{0, signs.lit}, {0.65, signs.sign}}) : plain(6, fresh.y), light ? mainLift() : keyLift);
    key(wiper, "Del", del, reset, armed > 0, armed > 0 ? vertical(wiper.y, 34, {{0, "#ef4a3d"}, {0.65, "#d8281e"}}) : plain(5, wiper.y), armed > 0 ? alarmLift : keyLift);
  });
  const double lx = screen.w - side - legend.w, ly = screen.h - (screen.w <= 900 ? 20 : 28) - legend.h;
  for (Area* a : {&fresh, &wiper}) a->x += lx, a->y += ly;
  legend.show(lx, ly);
}

// Softens a small picture, going over it three times each way.
static void blur(Canvas& c, int r) {
  std::vector<uint8_t> from;
  for (int round = 0; round < 6; round++) {
    from = c.pixels;
    const bool down = round % 2;
    const int n = down ? c.height : c.width, lines = down ? c.width : c.height;
    const size_t step = size_t(down ? c.width : 1) * 4, next = size_t(down ? 1 : c.width) * 4;
    for (int l = 0; l < lines; l++)
      for (size_t k = 0; k < 3; k++) {
        const size_t base = size_t(l) * next + k;
        auto at = [&](int i) { return int(from[base + size_t(util::clamp(i, 0, n - 1)) * step]); };
        int sum = 0;
        for (int i = -r; i <= r; i++) sum += at(i);
        for (int i = 0; i < n; i++) c.pixels[base + size_t(i) * step] = uint8_t(sum / (2 * r + 1)), sum += at(i + r + 1) - at(i - r);
      }
  }
}
void Loading::remember(const Canvas* picture) {
  shot.reset();
  if (!picture || picture->width < 2) return;
  Canvas small(480, std::max(1, 480 * picture->height / picture->width));
  small.drawImage(*picture, 0, 0, small.width, small.height);
  blur(small, 3);
  shot = T::CanvasTexture(small);
}
void Loading::draw(double seconds, double alpha) {
  const double size = util::clamp(screen.w * 0.07, 46, 92);
  page.w = screen.w, page.h = screen.h;
  const std::string key = std::to_string(screen.w) + "x" + std::to_string(screen.h);
  page.draw(key, [&](Canvas& c) {
    Paint back = Canvas::createRadialGradient(screen.w / 2, screen.h / 2, 0, screen.w / 2, screen.h / 2, std::hypot(screen.w, screen.h) / 2);
    back.addColorStop(0, "#ffffff");
    back.addColorStop(1, "#d3dbdf");
    c.fillStyle = back;
    c.fillRect(0, 0, screen.w, screen.h);
    c.font = "800 " + T::fixed(size) + "px \"Barlow Condensed\"";
    word = c.measureText("Racer Legends");
  });
  page.show(0, 0, alpha);
  if (shot) showPicture(shot, -40, -40, screen.w + 80, screen.h + 80, 0, 0.55 * alpha);
  slab.w = word + 72, slab.h = 26 + size * 0.95 + 30 + 44 + 15 + 22 + 24;
  const double x = (screen.w - slab.w) / 2, y = (screen.h - slab.h) / 2, v = 26 + size * 0.95 + 30;
  slab.draw(key + what, [&](Canvas& c) {
    box(c, 0, 0, slab.w, slab.h, 24, slabPaint(0, slab.h), slabLift);
    c.font = "800 " + T::fixed(size) + "px \"Barlow Condensed\"";
    for (auto [down, color] : {std::pair{2., "#aeb9bf"}, {1., "#ffffff"}, {0., INK}}) c.fillStyle = color, c.fillText("Racer Legends", 36, 26 + size * 0.76 + down);
    c.font = "600 17px Barlow";
    c.fillStyle = INK2;
    c.textAlign = "center";
    c.fillText(what, slab.w / 2, v + 44 + 15 + 16);
  });
  slab.show(x, y, alpha);
  // The arrows of a sharp bend, in a slot. They move while the shaders are built.
  arrows.w = word, arrows.h = 44;
  const double slide = std::fmod(seconds, 0.9) / 0.9 * 72;
  arrows.draw(key + signs.sign + std::to_string(int(slide * 2)), [&](Canvas& c) {
    box(c, 0, 0, word, 44, 12, signs.sign);
    c.beginPath();
    c.roundRect(0, 0, word, 44, 12);
    c.clip();
    c.fillStyle = "#ffffff";
    for (double u = slide - 72; u < word; u += 72) {
      c.beginPath();
      c.moveTo(u + 8, 0), c.lineTo(u + 34, 0), c.lineTo(u + 56, 22), c.lineTo(u + 34, 44), c.lineTo(u + 8, 44), c.lineTo(u + 30, 22);
      c.closePath();
      c.fill();
    }
    box(c, 0, 0, word, 44, 12, "#0000", {{true, 0, 0, 0, 1, "#0003"}, {true, 0, 4, 8, 0, "#00000080"}});
  });
  arrows.show(x + 36, y + v, alpha);
}
