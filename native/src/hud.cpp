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
void Hud::draw(double dt, P me, const Dial& dial, double limit, const std::string& conditions, const Damage& damage, const Route* nav, const std::vector<Mark>& marks,
               const Situation& now) {
  seconds += dt;
  const double gap = util::clamp(screen.w * 0.019, 14, 30), d = util::clamp(screen.w * 0.134, 156, 204);
  // Sirens light up the edges of the screen, red on one side and blue on the other.
  if (now.pursuit) {
    const double glow = 0.525 - 0.275 * std::cos(seconds * PI / 1.1);
    auto edge = [&](Piece& piece, const char* from, const char* to) {
      piece.draw("", [&](Canvas& c) {
        Paint p = Canvas::createLinearGradient(0, 0, 64, 0);
        p.addColorStop(0, from);
        p.addColorStop(1, to);
        c.fillStyle = p;
        c.fillRect(0, 0, 64, 1);
      });
    };
    edge(red, "#ff1c3a88", "#ff1c3a00");
    edge(blue, "#1f62ff00", "#1f62ff88");
    red.stretch(0, 0, screen.w * 0.17, screen.h, glow);
    blue.stretch(screen.w * 0.83, 0, screen.w * 0.17, screen.h, glow);
  }
  if (!now.custody) chart.draw(me, seconds, nav, marks, now.place, gap, !now.mapless);
  if (!now.ears.empty()) {
    Canvas ruler(1, 1);
    ruler.font = "600 14px Barlow";
    auto lines = wrapText(ruler, now.heard, 178);
    if (lines.size() > 3) lines.resize(3), lines[2] += "…";
    if (now.heard.empty()) lines.clear();
    ears.h = 58 + (lines.empty() ? 0 : 5 + 19 * double(lines.size()));
    ears.draw(now.ears + "|" + now.heard, [&](Canvas& c) {
      box(c, 0, 0, 212, ears.h, 14, slabPaint(0, ears.h), slabLift);
      mike(c, 13, 12, 20, signs.sign);
      c.font = "600 15px Barlow";
      c.fillStyle = INK;
      c.fillText(now.ears, 40, 27, 160);
      box(c, 14, 40, 184, 6, 3, "#ccd4d9", {{true, 0, 1, 1, 0, "#0b121640"}});
      c.font = "600 14px Barlow";
      c.fillStyle = INK2;
      for (size_t i = 0; i < lines.size(); i++) c.fillText(lines[i], 15, 67 + 19 * double(i));
    });
    const double x = gap, y = screen.h - gap + 4 - 200 - 12 - ears.h;
    ears.show(x, y);
    const int wide = int(184 * now.level);
    if (wide > 5) {
      loud.draw(std::to_string(wide), [&](Canvas& c) { box(c, 0, 0, wide, 6, 3, signs.sign); });
      loud.show(x + 14, y + 40);
    }
  }

  // The phone takes the place of the dial.
  const bool dialled = !now.room && !now.custody;
  const double x = screen.w - gap - (now.room ? now.room : d), y = screen.h - gap + 4 - d;
  if (!now.still && dialled) {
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
  }
  if (limit > 0 && limit <= 100 && dialled) {
    const bool over = !now.relaxed && dial.number > limit, round = region != Region::us;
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
  double side = !dialled ? x : (now.still ? x + d : x - 13) - (limit > 0 && limit <= 100 ? 77 : 0);
  // What the next junction wants.
  if (now.ahead != RoadRules::Sign::none && dialled) {
    const bool stop = now.ahead == RoadRules::Sign::stop;
    lights.w = stop ? 64 : 31, lights.h = stop ? 64 : 70;
    lights.draw(std::to_string(int(now.ahead)), [&](Canvas& c) {
      if (stop) {
        auto plate = [&](double at, double w, const Paint& color) {
          const double cut = w * 0.29;
          c.beginPath();
          c.moveTo(at + cut, at), c.lineTo(at + w - cut, at), c.lineTo(at + w, at + cut), c.lineTo(at + w, at + w - cut);
          c.lineTo(at + w - cut, at + w), c.lineTo(at + cut, at + w), c.lineTo(at, at + w - cut), c.lineTo(at, at + cut);
          c.closePath();
          c.fillStyle = color;
          c.fill();
        };
        c.save();
        c.s.shadow = "#0b121680", c.s.shadowBlur = 5, c.s.shadowY = 5;
        c.translate(0, 3);
        plate(0, 64, "#8a969d");
        c.restore();
        plate(0, 64, "#ffffff");
        plate(3, 58, vertical(3, 58, {{0, "#dc3a32"}, {1, "#b81d16"}}));
        c.font = "800 19px \"Barlow Condensed\"";
        c.fillStyle = "#ffffff";
        c.textAlign = "center";
        return c.fillText("STOP", 32, 38.5);
      }
      Paint body = Canvas::createLinearGradient(0, 0, 31, 0);
      body.addColorStop(0, "#333d42");
      body.addColorStop(0.6, "#161c1f");
      box(c, 0, 0, 31, 70, 9, body, {{false, 0, 8, 11, 0, "#0b121666"}, {false, 0, 3, 0, 0, "#0a0e10"}, {true, 0, 0, 0, 1.5, "#ffffff52"}});
      static const char* const tones[][2] = {{"#ffc2b8", "#ff3527"}, {"#fff0cc", "#ffb020"}, {"#d5ffe9", "#1fd57f"}};
      const int on = now.ahead == RoadRules::Sign::red ? 0 : now.ahead == RoadRules::Sign::amber ? 1 : 2;
      for (int i = 0; i < 3; i++) {
        const double y = 7 + 20 * i;
        if (i != on) {
          box(c, 7.5, y, 16, 16, 8, "#0a0d0f", {{false, 0, 1, 0, 0, "#ffffff26"}, {true, 0, 2, 3, 0, "#000000"}});
          continue;
        }
        Paint glow = Canvas::createRadialGradient(13.9, y + 5.1, 0, 13.9, y + 5.1, 14);
        glow.addColorStop(0, tones[i][0]);
        glow.addColorStop(0.48, tones[i][1]);
        box(c, 7.5, y, 16, 16, 8, glow, {{false, 0, 0, 7, 0, tones[i][1]}});
      }
    });
    lights.show(side - lights.w, screen.h - gap + 4 - (stop ? 9 : 7) - lights.h);
    side -= lights.w + 13;
  }

  if (damage.condition() < 100 && !now.walking && dialled) {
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
    wear.show(side - 52, screen.h - gap + 4 - 8 - 89);
    side -= 65;
  }

  // The money, the time and the weather, top left.
  std::vector<std::string> lines;
  std::istringstream in(conditions);
  for (std::string s; std::getline(in, s);) lines.push_back(s);
  purse.w = 340, purse.h = 80 + 19 * double(lines.size()) + (now.queue.empty() ? 0 : 37);
  purse.draw(conditions + "|" + now.cash + "|" + now.status + "|" + now.queue, [&](Canvas& c) {
    c.font = "600 14.5px Barlow";
    double w = 0;
    for (auto& s : lines) w = std::max(w, c.measureText(s));
    const double top = now.cash.empty() ? 0 : 38, status = c.measureText(now.status);
    c.font = "800 21px \"Barlow Condensed\"";
    const double plate = c.measureText(now.cash) + 20;
    if (top) w = std::max(w, plate + (now.status.empty() ? 0 : 11 + status) - 3);
    const double under = now.queue.empty() ? 0 : 37, h = 21 + top + 19 * double(lines.size()) + under;
    if (under) {
      c.font = "600 13.5px Barlow";
      w = std::min(300., std::max(w, c.measureText(now.queue) + 14));
    }
    taken = w + 29;
    box(c, 0, 0, w + 29, h, 16, slabPaint(0, h), slabLift);
    if (top) {
      box(c, 11, 11, plate, 30, 5, platePaint(11, 30), plateLift());
      c.font = "800 21px \"Barlow Condensed\"";
      c.fillStyle = INK;
      c.fillText(now.cash, 21, 33.5);
      c.font = "600 14.5px Barlow";
      c.fillText(now.status, 22 + plate, 31.5);
    }
    c.font = "600 14.5px Barlow";
    c.fillStyle = INK2;
    for (size_t i = 0; i < lines.size(); i++) c.fillText(lines[i], 14, top + 24.5 + 19 * double(i));
    if (!under) return;
    box(c, 11, h - 40, w + 7, 29, 8, "#dce3e7", wellSink);
    c.font = "600 13.5px Barlow";
    c.fillStyle = INK;
    c.fillText(now.queue, 21, h - 20.5, w - 13);
  });
  purse.show(gap, gap);
  money = {gap, gap, gap + taken, gap + 21 + (now.cash.empty() ? 0 : 38) + 19 * double(lines.size()) + (now.queue.empty() ? 0 : 37)};
  meter = {side, y, screen.w - gap, screen.h - gap + 4};
  const auto [cw, ch] = chart.size();
  street = now.custody ? Rest() : Rest{gap, screen.h - gap - ch, gap + cw, screen.h - gap};
  hits.clear();
  lane = {money.right + 14, std::min(screen.w - now.room - gap, screen.w - gap - toolbar(gap, now) - 14), gap, (screen.w - now.room) / 2};
  if (lane.right - lane.left < 240)
    lane = {gap, screen.w - gap - std::max(now.room, now.aside ? now.aside + 14 : 0), std::max(money.bottom + (now.court.empty() ? 0 : date.h + 14), gap + 57) + 14, lane.middle};
  report(gap, side, now);
  counter(gap, now);
  letters(dt, gap, now);

  left -= dt;
  shown = util::clamp(shown + (left > 0 ? dt : -dt) * 4, 0, 1);
  // Once is enough: the slab at the bottom may already say it.
  const bool texting = texted.left > 0 && !now.quiet;
  if (!texting && shown > 0 && !now.quiet && !message.empty() && message != now.alert && (!now.custody || !now.deal.empty())) {
    double wide = 0;
    Canvas ruler(1, 1);
    ruler.font = "600 15px Barlow";
    notice.w = wide = std::min({560., ruler.measureText(message) + 34, lane.right - lane.left});
    notice.draw(message, [&](Canvas& c) {
      box(c, 0, 0, wide, 39, 11, slabPaint(0, 39), slabSmall);
      c.font = "600 15px Barlow";
      c.fillStyle = INK;
      c.textAlign = "center";
      c.fillText(message, wide / 2, 24.5, wide - 30);
    });
    notice.show(lane.at(wide), lane.top + over(now) - 6 * (1 - shown), shown);
  }
  if (now.hurt > 0) {
    pain.draw("", [](Canvas& c) {
      for (int j = 0; j < c.height; j++)
        for (int i = 0; i < c.width; i++) {
          const double edge = std::min({i + 0.5, c.width - i - 0.5, j + 0.5, c.height - j - 0.5}) / c.height;
          uint8_t* p = &c.pixels[size_t(j * c.width + i) * 4];
          p[0] = 255, p[1] = 30, p[2] = 48, p[3] = uint8_t(136 * util::clamp(1 - (edge - 0.02) / 0.1, 0, 1));
        }
    });
    pain.stretch(0, 0, screen.w, screen.h);
  }
  film(dt, false);
  orb.spin(dt, now.thinking);
  const bool said = !texting && shown > 0 && !message.empty() && message != now.alert;
  if (now.quiet)
    chancePlace.reset();
  else
    speech(lane.top + over(now) + (said ? 53 * shown : 0), now);
  slipIn(lane.top + over(now) + (now.quiet || now.said.empty() ? 0 : caption.h + 14) + pushed, dt, now);
  if (now.black > 0) {
    black.draw("", [&](Canvas& c) { c.fillStyle = "#05080a", c.fillRect(-1, -1, 4, 4); });
    black.stretch(0, 0, screen.w, screen.h, now.black);
    if (now.black > 0.9 && !now.night.empty()) {
      night.draw(now.night + "|" + now.subtitle, [&](Canvas& c) {
        c.font = "700 34px \"Barlow Condensed\"";
        c.fillStyle = "#ffffff";
        c.textAlign = "center";
        c.fillText(now.night, 300, 42, 590);
        c.font = "600 16px Barlow";
        c.fillStyle = "#ffffffb0";
        c.fillText(now.subtitle, 300, 72, 590);
      });
      night.show(screen.w / 2 - 300, screen.h / 2 - 30, util::clamp((now.black - 0.9) * 10, 0, 1));
    }
  }
}

void mike(Canvas& c, double x, double y, double size, const std::string& color) {
  c.save();
  c.translate(x, y);
  c.scale(size / 24, size / 24);
  box(c, 8.5, 1.5, 7, 13, 3.5, color);
  c.strokeStyle = color;
  c.lineWidth = 2.4;
  c.s.roundCap = true;
  c.beginPath();
  c.moveTo(4.8, 10.5), c.quadraticCurveTo(4.8, 18.2, 12, 18.2), c.quadraticCurveTo(19.2, 18.2, 19.2, 10.5);
  c.moveTo(12, 18.2), c.lineTo(12, 22.3);
  c.moveTo(8, 22.3), c.lineTo(16, 22.3);
  c.stroke();
  c.restore();
}

// What Ara says, for whoever does not have her chat open.
void Hud::speech(double top, const Situation& now) {
  chancePlace.reset();
  if (now.said.empty()) return;
  const double most = std::min(560., lane.right - lane.left);
  Canvas ruler(1, 1);
  ruler.font = "600 15px Barlow";
  const double tag = now.offer.empty() ? 0 : ruler.measureText(now.offer) + 30, side = 60;
  const auto lines = wrapText(ruler, now.said, most - side - 16 - (tag ? tag + 16 : 0));
  double wide = 60;
  for (auto& l : lines) wide = std::max(wide, ruler.measureText(l));
  const double h = std::max(60., 37 + 20.3 * double(lines.size()));
  caption.w = side + wide + 16 + (tag ? tag + 16 : 0), caption.h = h;
  caption.draw(now.said + "|" + now.offer + std::to_string(int(caption.w)), [&](Canvas& c) {
    box(c, 0, 0, caption.w, h, 16, slabPaint(0, h), slabLift);
    c.font = "600 13px Barlow";
    c.fillStyle = INK2;
    c.fillText("Ara", side, 23);
    c.font = "600 15px Barlow";
    c.fillStyle = INK;
    for (size_t i = 0; i < lines.size(); i++) c.fillText(lines[i], side, 41.5 + 20.3 * double(i));
    if (!tag) return;
    const double x = caption.w - tag - 14, y = (h - 38) / 2 - 1;
    box(c, x, y, tag, 38, 10, vertical(y, 38, {{0, signs.lit}, {0.65, signs.sign}}), mainLift());
    c.fillStyle = "#ffffff";
    c.textAlign = "center";
    c.fillText(now.offer, x + tag / 2, y + 24);
  });
  const double x = lane.at(caption.w), y = top - 14 * (1 - now.fade) * (1 - now.fade);
  caption.show(x, y, now.fade);
  orb.draw(x + 12, y + (h - 36) / 2, 36, now.fade);
  if (tag) chancePlace = Spot{x + caption.w - tag - 14, y + (h - 38) / 2 - 1, tag, 41};
}
void face(Canvas& c, double x, double y, double size, const std::string& name, const char* color);
void Hud::toast(const std::string& name, const std::string& text, const char* color) {
  texted.name = name, texted.text = text, texted.color = color;
  texted.left = 5.5, texted.shown = 0;
}
void Hud::slipIn(double top, double dt, const Situation& now) {
  if ((texted.left -= dt) <= 0 || now.quiet || now.black > 0.5) return;
  texted.shown = std::min(1., texted.shown + dt / 0.3);
  const double wide = slip.w = std::min(420., lane.right - lane.left), in = 12 + 38 + 12;
  Canvas ruler(1, 1);
  ruler.font = "600 15px Barlow";
  auto lines = wrapText(ruler, texted.text, wide - in - 15);
  if (lines.size() > 2) lines.resize(2), lines[1] += "…";
  slip.h = 11 + 20 + 2 + 20.3 * double(lines.size()) + 13;
  slip.draw(texted.name + "|" + texted.text + std::to_string(wide), [&](Canvas& c) {
    box(c, 0, 0, wide, slip.h, 14, slabPaint(0, slip.h), slabLift);
    face(c, 12, (slip.h - 38) / 2 - 1, 38, texted.name, texted.color);
    c.font = "700 15px Barlow";
    c.fillStyle = INK;
    c.fillText(texted.name, in, 26);
    c.font = "600 13px Barlow";
    c.fillStyle = INK2;
    c.textAlign = "right";
    c.fillText("now", wide - 15, 26);
    c.textAlign = "start";
    c.font = "600 15px Barlow";
    c.fillStyle = INK;
    for (size_t i = 0; i < lines.size(); i++) c.fillText(lines[i], in, 47.5 + 20.3 * double(i));
  });
  const double x = lane.at(wide), y = top - 16 * std::pow(1 - texted.shown, 2);
  slip.show(x, y, texted.shown);
  hits.push_back({{x, y, wide, slip.h}, {'T', 0}});
}
bool Hud::offered(double x, double y) const {
  return chancePlace && x >= chancePlace->x && y >= chancePlace->y && x < chancePlace->x + chancePlace->w && y < chancePlace->y + chancePlace->h;
}
void Hud::film(double dt, bool on) {
  bars = util::clamp(bars + (on ? dt : -dt) / 0.45, 0, 1);
  if (!bars) return;
  const double tall = screen.h * 0.11, out = std::pow(1 - bars, 2);
  bar.draw("", [](Canvas& c) { c.fillStyle = "#000000", c.fillRect(-1, -1, 4, 4); });
  bar.stretch(0, -tall * out, screen.w, tall);
  bar.stretch(0, screen.h - tall * (1 - out), screen.w, tall + 1);
  if (!on) return;
  skip.draw("", [](Canvas& c) {
    const double wide = keycap(c, 0, 1, "Space");
    c.font = "500 13px Barlow";
    c.fillStyle = "#d8e0e8";
    c.fillText("Skip", wide + 8, 17);
  });
  skip.show(screen.w * 0.97 - 90, screen.h * 0.964 - 24, bars);
}
