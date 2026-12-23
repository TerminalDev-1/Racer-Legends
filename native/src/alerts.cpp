// The part of the screen that belongs to the police, on either side of the
// chase: what they are doing, City Chase's clock and stars, who to go after,
// and the talk at the roadside.
#include "hud.hpp"

static const char* const INK = "#14191c";
static const char* const INK2 = "#4d585f";
static Paint alarm(double y, double h) { return vertical(y, h, {{0, "#ef4a3d"}, {0.65, "#d8281e"}}); }
static void star(Canvas& c, double x, double y, double r) {
  c.beginPath();
  for (int i = 0; i < 10; i++) {
    const double a = i * PI / 5, d = i % 2 ? r * 0.44 : r;
    i ? c.lineTo(x + d * std::sin(a), y - d * std::cos(a)) : c.moveTo(x + d * std::sin(a), y - d * std::cos(a));
  }
  c.closePath();
  c.fill();
}
int Hud::press(double x, double y) const {
  for (size_t i = 0; i < spots.size(); i++)
    if (auto& s = spots[i]; x >= s.x && x < s.x + s.w && y >= s.y && y < s.y + s.h) return int(i);
  return -1;
}
void Hud::report(double gap, double side, const Situation& now) {
  Canvas ruler(1, 1);
  const double middle = (screen.w - now.room) / 2, chartW = util::clamp(screen.w * 0.18, 212, 284), chartH = (chartW - 16) * 340 / 460 + 49;
  // Slabs at the bottom stand between the map and the dial. In a narrow window
  // there is no room for that, and they stand on the dial, next to the map.
  const double from = gap + chartW + 14;
  const bool narrow = side - 14 - from < 250;
  const double to = narrow ? screen.w - gap : side - 14, most = to - from, up = narrow ? gap + util::clamp(screen.w * 0.134, 156, 204) + 14 : gap;
  auto left = [&](double w) { return middle - w / 2 > from && middle + w / 2 < to ? middle - w / 2 : from + (most - w) / 2; };

  // City Chase: the clock, and a star for every level of heat.
  if (!now.banner.empty()) {
    const double size = util::clamp(screen.w * 0.019, 19, 26), r = size * 0.42;
    const std::string font = "700 " + T::fixed(size) + "px \"Barlow Condensed\"";
    ruler.font = font;
    const double a = ruler.measureText(now.banner), b = ruler.measureText(now.clock), stars = now.heat ? 6 * (2 * r + 3) + 26 : 0;
    const bool hot = now.heat >= 4;
    banner.w = a + b + stars + 40, banner.h = size + 24;
    banner.draw(now.banner + now.clock + std::to_string(now.heat) + T::fixed(size), [&](Canvas& c) {
      const double h = banner.h;
      if (hot)
        box(c, 0, 0, banner.w, h, 16, alarm(0, h),
            {{false, 0, 18, 30, 0, "#0b12164a"},
             {false, 0, 9, 5, 0, "#0b12164d"},
             {false, 0, 6, 0, 0, "#5d0b06"},
             {false, 0, 4, 0, 0, "#8f130c"},
             {true, 0, -5, 7, -4, "#00000055"},
             {true, 0, 2, 0, 0, "#ffffff80"}});
      else
        box(c, 0, 0, banner.w, h, 16, slabPaint(0, h), slabLift);
      const double y = 12 + size * 0.86;
      c.font = font;
      c.fillStyle = hot ? "#ffffff" : INK;
      c.fillText(now.banner, 20, y);
      c.fillText(now.clock, 20 + a + stars, y);
      if (now.heat)
        for (int i = 0; i < 6; i++) {
          c.fillStyle = i < now.heat ? hot ? "#ffe04a" : "#e09a00" : hot ? "#ffffff4d" : "#0b121630";
          star(c, 20 + a + 13 + r + i * (2 * r + 3), 12 + size * 0.53, r);
        }
    });
    banner.show(middle - banner.w / 2, gap);
  }

  double base = 0; // how far up the middle is taken
  if (!now.keys.empty() && !(narrow && !now.alert.empty())) {
    auto keys = now.keys;
    auto wide = [&] {
      double w = 24 - 16;
      for (auto& [k, what] : keys) {
        ruler.font = "700 13px Barlow";
        w += std::max(24., ruler.measureText(k) + 14) + 7;
        ruler.font = "600 14px Barlow";
        w += ruler.measureText(what) + 16;
      }
      return w;
    };
    // The first and the last ones matter most.
    while (keys.size() > 2 && wide() > most) keys.erase(keys.begin() + 1);
    std::string key;
    for (auto& [k, what] : keys) key += k + what;
    const double w = wide();
    help.w = w;
    help.draw(key, [&](Canvas& c) {
      box(c, 0, 0, w, 40, 11, slabPaint(0, 40), slabSmall);
      double x = 12;
      for (auto& [k, what] : keys) {
        x += keycap(c, x, 8, k) + 7;
        c.font = "600 14px Barlow";
        c.fillStyle = INK;
        c.fillText(what, x, 25);
        x += c.measureText(what) + 16;
      }
    });
    help.show(left(w), screen.h - up - 40);
    base = up + 40 + 14;
  }

  spots.clear();
  if (now.desk) {
    const auto& d = *now.desk;
    const double w = std::min(520., std::max(most, 400.)), column = (w - 42) / 2;
    ruler.font = "600 16px Barlow";
    const auto says = wrapText(ruler, d.says, w - 34);
    const double text = 52 + 21 * double(says.size()), facts = d.facts.empty() ? 0 : 38;
    const double h = text + facts + 12 + 48 * std::ceil(double(d.options.size()) / 2) + 8;
    desk.w = w, desk.h = h;
    std::string key = d.name + d.says + d.facts + std::to_string(w);
    for (auto& o : d.options) key += o;
    const double under = std::max(base, up), X = left(w), Y = screen.h - under - h;
    for (size_t i = 0; i < d.options.size(); i++) {
      const bool alone = i + 1 == d.options.size() && !(i % 2); // the last one gets the whole row
      spots.push_back({X + 17 + double(i % 2) * (column + 8), Y + text + facts + 10 + 48 * double(i / 2), alone ? 2 * column + 8 : column, 40});
    }
    desk.draw(key, [&](Canvas& c) {
      box(c, 0, 0, w, h, 16, slabPaint(0, h), slabLift);
      c.fillStyle = INK;
      c.font = "700 27px \"Barlow Condensed\"";
      c.fillText(d.name, 17, 36);
      c.font = "600 16px Barlow";
      c.fillStyle = INK2;
      for (size_t i = 0; i < says.size(); i++) c.fillText(says[i], 17, 59 + 21 * double(i));
      if (facts) {
        box(c, 17, text + 2, w - 34, 30, 8, "#dce3e7", wellSink);
        c.fillStyle = d.facts.rfind("WANTED", 0) == 0 ? "#b0150c" : INK;
        c.font = "600 14.5px Barlow";
        c.fillText(d.facts, 28, text + 22, w - 56);
      }
      for (size_t i = 0; i < d.options.size(); i++) {
        const double x = spots[i].x - X, y = spots[i].y - Y;
        box(c, x, y, spots[i].w, 38, 9, vertical(y, 38, {{0, "#ffffff"}, {0.7, "#edf1f3"}, {1, "#e1e7ea"}}), keyLift);
        const double k = keycap(c, x + 8, y + 7, std::to_string(i + 1));
        c.font = "600 15px Barlow";
        c.fillStyle = INK;
        c.fillText(d.options[i], x + 8 + k + 9, y + 24.5);
      }
    });
    desk.show(X, Y);
    base = under + h + 14;
  }

  if (!now.alert.empty()) {
    const double pad = now.pursuit ? 25 : 19;
    double size = 17.5, text;
    std::string font;
    do {
      size -= 0.5;
      ruler.font = font = "600 " + T::fixed(size) + "px Barlow";
      text = ruler.measureText(now.alert);
    } while (size > 13.5 && text + 2 * pad > most);
    const double w = std::min(most, text + 2 * pad);
    // Time that runs out is a bar along the bottom.
    const bool counting = now.remaining >= 0;
    const double tall = counting ? 51 : 43;
    alert.w = w, alert.h = tall;
    alert.draw(now.alert + (now.pursuit ? "!" : "") + (counting ? std::to_string(int(now.remaining * 400)) : "") + font, [&](Canvas& c) {
      box(c, 0, 0, w, tall, 13, slabPaint(0, tall), slabLift);
      if (counting) {
        c.save();
        c.beginPath();
        c.roundRect(0, 0, w, tall, 13);
        c.clip();
        c.fillStyle = "#0b121626";
        c.fillRect(0, tall - 6, w, 6);
        c.fillStyle = "#e0242b";
        c.fillRect(0, tall - 6, w * now.remaining, 6);
        c.restore();
      }
      if (now.pursuit) {
        c.save();
        c.beginPath();
        c.roundRect(0, 0, w, tall, 13);
        c.clip();
        c.fillStyle = "#e0242b";
        c.fillRect(0, 0, 8, tall);
        c.fillStyle = "#2163e8";
        c.fillRect(w - 8, 0, 8, tall);
        c.restore();
      }
      c.font = font;
      c.fillStyle = INK;
      c.textAlign = "center";
      c.fillText(now.alert, w / 2, 27.5, w - 2 * pad + 2);
    });
    // In a narrow window it goes under the other messages, off the car.
    const double top = gap + over(now) + (shown > 0 && message != now.alert ? 53 : 0);
    alert.show(left(w), narrow ? top : screen.h - std::max(base, up + 12) - tall);
  }

  // Who to go after, on top of the map.
  if (now.target && !(now.room && narrow)) {
    const auto& t = *now.target;
    target.w = chartW, target.h = 118;
    const int way = int(util::round(util::wrap(t.turn) / (PI / 24))), push = int(t.push * 50);
    const char* tone = t.red ? "#e5232f" : "#ffa51f";
    target.draw(t.what + t.where + std::to_string(way) + "," + std::to_string(push) + (t.siren ? "s" : "") + (t.red ? "r" : "") + std::to_string(chartW), [&](Canvas& c) {
      box(c, 0, 0, chartW, 118, 16, slabPaint(0, 118), slabLift);
      c.save();
      c.translate(29, 32);
      c.rotate(-way * PI / 24);
      c.beginPath();
      c.moveTo(0, -14), c.lineTo(12, 12), c.lineTo(0, 5.4), c.lineTo(-12, 12);
      c.closePath();
      c.fillStyle = tone;
      c.fill();
      c.strokeStyle = "#0b121659";
      c.lineWidth = 1.2;
      c.stroke();
      c.restore();
      c.fillStyle = INK;
      c.font = "700 23px \"Barlow Condensed\"";
      c.fillText(t.what, 54, 30, chartW - 66);
      c.fillStyle = INK2;
      c.font = "600 14px Barlow";
      c.fillText(t.where, 54, 49, chartW - 66);
      box(c, 12, 60, chartW - 24, 7, 3.5, "#0b121626");
      if (push > 0) box(c, 12, 60, std::max(7., (chartW - 24) * push / 50.), 7, 3.5, tone);
      const double half = (chartW - 32) / 2;
      auto button = [&](double x, const char* k, const char* what, bool lit) {
        box(c, x, 77, half, 31, 8, lit ? alarm(77, 31) : vertical(77, 31, {{0, "#ffffff"}, {0.7, "#edf1f3"}, {1, "#e1e7ea"}}), lit ? alarmLift : keyLift);
        const double wide = keycap(c, x + 6, 81, k, lit);
        c.font = "600 14px Barlow";
        c.fillStyle = lit ? "#ffffff" : INK;
        c.fillText(what, x + 6 + wide + 7, 97.5, half - wide - 18);
      };
      button(12, "Q", "Siren", t.siren);
      button(20 + half, "Z", "Next", false);
    });
    target.show(gap, screen.h - gap - chartH - 14 - 118);
  }

  if (now.paused) {
    pause.draw("", [&](Canvas& c) {
      box(c, 0, 0, 300, 90, 20, slabPaint(0, 90), slabLift);
      c.font = "800 44px \"Barlow Condensed\"";
      c.fillStyle = INK;
      c.textAlign = "center";
      c.fillText("Paused", 150, 60);
    });
    pause.show(middle - 150, screen.h * 0.42 - 90);
  }
}
