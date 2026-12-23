#include "hud.hpp"
#include "mode.hpp"
#include "world.hpp"
#include <array>
#include <cstdio>
#include <sstream>

static const char* tint() {
  return mode == Mode::criminal ? "#c9283a" : mode == Mode::police ? "#2f74ff" : mode == Mode::anthropic ? "#c8643c" : mode == Mode::chase ? "#d98a00" : "#0b8a5a";
}
static const char* const INK = "#14191c";
static const char* const INK2 = "#4d585f";
Hud::Hud() : chart(tint()) {}
void Hud::say(const std::string& text) {
  message = text;
  // Long enough to read, then out of the way.
  left = 4.2 + double(text.size()) * 0.07;
}
// A metal ring, a white face sunk into it, a needle, and a cap over the middle
// with the number on it.
static void face(Canvas& c, double d) {
  box(c, 0, 0, d, d, d / 2, "#e8edef", {{false, 0, 20, 32, 0, "#0b121659"}, {false, 0, 11, 7, 0, "#0b121659"}, {false, 0, 7, 0, 0, "#66727a"}, {false, 0, 5, 0, 0, "#8a969d"}});
  // Brushed metal changes with the angle, which a canvas has no paint for.
  static const std::pair<double, Paint> metal[] = {{0, "#8f9ba2"},   {.12, "#f9fbfc"}, {.22, "#ffffff"}, {.38, "#b3bdc3"}, {.5, "#87939a"},
                                                   {.66, "#e8edef"}, {.78, "#ffffff"}, {.92, "#a9b4ba"}, {1, "#8f9ba2"}};
  const double k = c.s.m[0], r = d * k / 2, X = c.s.m[4] + r, Y = c.s.m[5] + r;
  for (int j = int(Y - r); j < int(Y + r) + 1; j++)
    for (int i = int(X - r); i < int(X + r) + 1; i++) {
      const double dx = i + 0.5 - X, dy = j + 0.5 - Y, in = util::clamp(r - 0.5 - std::hypot(dx, dy), 0, 1);
      if (!in) continue;
      double at = (std::atan2(dx, -dy) * 180 / PI - 210) / 360;
      at -= std::floor(at);
      int n = 1;
      while (metal[n].first < at) n++;
      const double t = (at - metal[n - 1].first) / (metal[n].first - metal[n - 1].first);
      uint8_t* p = &c.pixels[size_t(j * c.width + i) * 4];
      for (int q = 0; q < 3; q++) p[q] = uint8_t(util::lerp(p[q], util::lerp(metal[n - 1].second.c[q], metal[n].second.c[q], t) * 255, in) + 0.5);
    }
  box(c, 0, 0, d, d, d / 2, "#0000", {{true, 0, 0, 0, 1, "#ffffffb3"}});
  const double e = d * 0.046, w = d - 2 * e;
  Paint white = Canvas::createRadialGradient(d / 2, e + w * 0.38, 0, d / 2, e + w * 0.38, w * 0.8);
  white.addColorStop(0, "#ffffff");
  white.addColorStop(0.72, "#e9eef0");
  box(c, e, e, w, w, w / 2, white, {{true, 0, 0, 0, 1.5, "#0b12164d"}, {true, 0, 5, 10, 0, "#0b121659"}});
  // The scale runs from half past seven round to half past four.
  c.save();
  c.scale(d / 200, d / 200);
  auto arc = [&](double from, double to, double width, const char* color) {
    c.beginPath();
    c.arc(100, 100, 80, (135 + 2.7 * from) * PI / 180, (135 + 2.7 * to) * PI / 180);
    c.lineWidth = width;
    c.strokeStyle = color;
    c.stroke();
  };
  arc(87, 100, 15, "#e2352a");
  for (double s = 0; s < 100; s += 2.488) arc(s, std::min(100., s + 0.6), 9, "#263036");
  for (double s = 0; s < 100; s += 9.955) arc(s, std::min(100., s + 0.9), 14, INK);
  c.restore();
}
void Hud::draw(double dt, P me, const Dial& dial, double limit, const std::string& conditions, const Damage& damage, const Route* nav, const std::vector<Mark>& marks) {
  seconds += dt;
  const double gap = util::clamp(screen.w * 0.019, 14, 30), d = util::clamp(screen.w * 0.134, 156, 204);
  chart.draw(me, seconds, nav, marks, "", gap);

  const double x = screen.w - gap - d, y = screen.h - gap + 4 - d;
  ring.w = ring.h = d;
  ring.draw(std::to_string(d), [&](Canvas& c) { face(c, d); });
  ring.show(x, y);
  needle.w = d * 0.028, needle.h = d * 0.425;
  needle.draw(std::to_string(d), [&](Canvas& c) {
    const double w = needle.w, h = needle.h;
    c.s.shadow = "#0b121659";
    c.s.shadowBlur = 3;
    c.s.shadowX = 2, c.s.shadowY = 3;
    Paint red = Canvas::createLinearGradient(0, 0, w, 0);
    for (auto [at, color] : {std::pair{0., "#ff5b4d"}, {0.5, "#ff5b4d"}, {0.5, "#b9170d"}, {1., "#b9170d"}}) red.addColorStop(at, color);
    c.fillStyle = red;
    c.beginPath();
    c.moveTo(0, h);
    c.lineTo(0, h * 0.12);
    c.quadraticCurveTo(0, 0, w / 2, 0);
    c.quadraticCurveTo(w, 0, w, h * 0.12);
    c.lineTo(w, h);
    c.closePath();
    c.fill();
  });
  needle.show(x + d * 0.486, y + d * 0.075, 1, (-135 + dial.level * 270) * PI / 180, needle.w / 2, needle.h);
  cap.w = cap.h = d * 0.6;
  cap.draw(std::to_string(d) + dial.action + "|" + std::to_string(dial.number) + dial.unit, [&](Canvas& c) {
    const double w = cap.w, u = d / 100;
    box(c, 0, 0, w, w, w / 2, vertical(0, w, {{0, "#ffffff"}, {0.55, "#eff3f4"}, {1, "#d9e0e3"}}),
        {{false, 0, 5, 8, 0, "#0b121666"}, {false, 0, 2, 0, 0, "#aab5bb"}, {true, 0, 0, 0, 1, "#ffffff"}, {true, 0, 2, 0, 0, "#ffffff"}});
    auto text = [&](const std::string& s, const std::string& font, double at, const char* color) {
      c.font = font;
      c.fillStyle = color;
      c.textAlign = "center";
      c.fillText(s, w / 2, (at - 20) * u);
    };
    const auto size = [&](double n) { return T::fixed(n * u) + "px "; };
    text(dial.action, "600 " + size(8.4) + "Barlow", 34.6, INK2);
    text(std::to_string(dial.number), "800 " + size(33) + "\"Barlow Condensed\"", 63.8, INK);
    text(dial.unit, "700 " + size(8.4) + "Barlow", 72.7, INK);
  });
  cap.show(x + d * 0.2, y + d * 0.2);

  if (limit > 0 && limit <= 100) {
    const bool over = dial.number > limit, round = region != Region::us;
    sign.draw(std::to_string(int(limit)) + (over ? "!" : ""), [&](Canvas& c) {
      const Paint back = over ? Paint("#ffd21c") : vertical(0, 64, {{0, "#ffffff"}, {1, "#eceff1"}});
      if (round)
        box(c, 0, 0, 64, 64, 32, back,
            {{false, 0, 9, 12, 0, "#0b121666"}, {false, 0, 4, 0, 0, "#65090f"}, {false, 0, 3, 0, 0, "#8c1019"}, {true, 0, 2, 0, 7, "#ffffff4d"}, {true, 0, 0, 0, 7.5, "#d01f2a"}});
      else
        box(c, 0, 0, 64, 64, 10, back,
            {{false, 0, 9, 12, 0, "#0b121666"}, {false, 0, 4, 0, 0, "#7d8990"}, {false, 0, 3, 0, 0, "#a3afb6"}, {true, 0, 0, 0, 4.5, INK}, {true, 0, 0, 0, 2, "#ffffff"}});
      c.fillStyle = INK;
      c.textAlign = "center";
      if (!round) c.font = "700 11px Barlow", c.fillText("LIMIT", 32, 22);
      c.font = "800 31px \"Barlow Condensed\"";
      c.fillText(std::to_string(int(limit)), 32, round ? 43 : 48);
    });
    sign.show(x - 13 - 64, screen.h - gap + 4 - 9 - 64);
  }

  if (damage.condition() < 100) {
    const auto zones = damage.zones();
    std::string key;
    for (auto& [name, bad] : zones) key += std::to_string(int(bad * 100)) + " ";
    wear.draw(key + std::to_string(damage.condition()), [&](Canvas& c) {
      box(c, 0, 0, 52, 89, 11, slabPaint(0, 89), slabSmall);
      c.save();
      c.translate(8, 6.2);
      c.scale(0.9, 0.9);
      // The car from above, in eight parts. Each list is a curve or a line.
      auto part = [&](const char* zone, std::initializer_list<std::array<double, 4>> way) {
        c.beginPath();
        bool first = true;
        for (auto& p : way) {
          if (first)
            c.moveTo(p[2], p[3]);
          else if (p[0] < 0)
            c.lineTo(p[2], p[3]);
          else
            c.quadraticCurveTo(p[0], p[1], p[2], p[3]);
          first = false;
        }
        c.closePath();
        const auto it = zones.find(zone);
        const double bad = it == zones.end() ? 0 : it->second;
        // From yellow to red: hsl(48 to 0, 100%, 54%).
        c.fillStyle = "#ffffff";
        if (bad > 0.015) {
          char hex[8];
          std::snprintf(hex, sizeof hex, "#ff%02x14", int(util::lerp(20, 208, util::clamp(1 - bad, 0, 1))));
          c.fillStyle = std::string(hex);
        }
        c.fill();
        c.strokeStyle = INK;
        c.lineWidth = 1.5;
        c.stroke();
      };
      part("noseLeft", {{-1, 0, 8, 17}, {9, 3, 20, 3}, {-1, 0, 20, 21}, {-1, 0, 13, 21}});
      part("noseRight", {{-1, 0, 32, 17}, {31, 3, 20, 3}, {-1, 0, 20, 21}, {-1, 0, 27, 21}});
      part("leftAhead", {{-1, 0, 8, 19}, {-1, 0, 13, 23}, {-1, 0, 13, 33}, {-1, 0, 8, 33}});
      part("rightAhead", {{-1, 0, 32, 19}, {-1, 0, 27, 23}, {-1, 0, 27, 33}, {-1, 0, 32, 33}});
      part("leftBehind", {{-1, 0, 8, 33}, {-1, 0, 13, 33}, {-1, 0, 13, 43}, {-1, 0, 8, 47}});
      part("rightBehind", {{-1, 0, 32, 33}, {-1, 0, 27, 33}, {-1, 0, 27, 43}, {-1, 0, 32, 47}});
      part("tailLeft", {{-1, 0, 8, 49}, {-1, 0, 13, 45}, {-1, 0, 20, 45}, {-1, 0, 20, 61}, {8, 61, 8, 49}});
      part("tailRight", {{-1, 0, 32, 49}, {-1, 0, 27, 45}, {-1, 0, 20, 45}, {-1, 0, 20, 61}, {32, 61, 32, 49}});
      c.restore();
      c.font = "700 17px \"Barlow Condensed\"";
      c.fillStyle = INK;
      c.textAlign = "center";
      c.fillText(std::to_string(damage.condition()) + "%", 26, 79);
    });
    wear.show(x - 13 - (limit > 0 && limit <= 100 ? 77 : 0) - 52, screen.h - gap + 4 - 8 - 89);
  }

  // The time and the weather, top left.
  std::vector<std::string> lines;
  std::istringstream in(conditions);
  for (std::string s; std::getline(in, s);) lines.push_back(s);
  purse.draw(conditions, [&](Canvas& c) {
    c.font = "600 14.5px Barlow";
    double w = 0;
    for (auto& s : lines) w = std::max(w, c.measureText(s));
    const double h = 21 + 19 * double(lines.size());
    box(c, 0, 0, w + 29, h, 16, slabPaint(0, h), slabLift);
    c.fillStyle = INK2;
    for (size_t i = 0; i < lines.size(); i++) c.fillText(lines[i], 14, 24.5 + 19 * double(i));
  });
  purse.show(gap, gap);

  left -= dt;
  shown = util::clamp(shown + (left > 0 ? dt : -dt) * 4, 0, 1);
  if (shown > 0 && !message.empty()) {
    double wide = 0;
    Canvas ruler(1, 1);
    ruler.font = "600 15px Barlow";
    notice.w = wide = std::min(560., ruler.measureText(message) + 34);
    notice.draw(message, [&](Canvas& c) {
      box(c, 0, 0, wide, 39, 11, slabPaint(0, 39), slabSmall);
      c.font = "600 15px Barlow";
      c.fillStyle = INK;
      c.textAlign = "center";
      c.fillText(message, wide / 2, 24.5, wide - 30);
    });
    notice.show((screen.w - wide) / 2, gap - 6 * (1 - shown), shown);
  }
}
