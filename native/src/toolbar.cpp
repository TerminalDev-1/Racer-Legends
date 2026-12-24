// The buttons at the top right: Ara, the phone, the sound, back to the start and
// a pause.
#include "hud.hpp"

static const char* const ink = "#14191c";
double Hud::toolbar(double gap, const Situation& now) {
  Canvas ruler(1, 1);
  ruler.font = "700 15px Barlow";
  const double first = 6 + 27 + 8 + ruler.measureText("Ara") + 13, wide = 16 + first + 4 * 47, x = screen.w - gap - wide;
  const auto& b = now.bar;
  tools.w = wide, tools.h = 57;
  tools.draw(std::string(b.texts ? "t" : "") + (b.live ? "l" : "") + (b.muted ? "m" : "") + (b.ara ? "a" : "") + (now.paused ? "p" : ""), [&](Canvas& c) {
    box(c, 0, 0, wide, 57, 16, slabPaint(0, 57), slabLift);
    const auto key = [&](double at, double w, bool down = false) {
      if (down)
        box(c, at, 8, w, 38, 9, "#dce3e7", keyDown);
      else
        box(c, at, 8, w, 38, 9, vertical(8, 38, {{0, "#ffffff"}, {0.7, "#edf1f3"}, {1, "#e1e7ea"}}), keyLift);
    };
    key(8, first);
    c.font = "700 15px Barlow";
    c.fillStyle = ink;
    c.fillText("Ara", 8 + 6 + 27 + 8, 32.5);
    // Lines on a field of 24 by 24, in the middle of a button.
    const auto icon = [&](int i, const std::function<void()>& way, const char* color = ink) {
      c.save();
      c.translate(8 + first + 7 + 47 * i + 10, 17);
      c.scale(20 / 24., 20 / 24.);
      c.s.roundCap = c.s.roundJoin = true;
      c.strokeStyle = color;
      c.lineWidth = 2;
      c.beginPath();
      way();
      c.stroke();
      c.restore();
    };
    for (int i = 0; i < 4; i++) key(8 + first + 7 + 47 * i, 40, i == 1 && b.muted);
    icon(0, [&] {
      c.roundRect(5, 1, 14, 22, 3);
      c.moveTo(10, 19), c.lineTo(14, 19);
      c.moveTo(9, 13), c.lineTo(15, 7), c.lineTo(13, 15), c.lineTo(12, 12), c.closePath();
    });
    icon(
        1,
        [&] {
          c.moveTo(3, 9), c.lineTo(7, 9), c.lineTo(12, 4), c.lineTo(12, 20), c.lineTo(7, 15), c.lineTo(3, 15), c.closePath();
          c.moveTo(16, 8), c.quadraticCurveTo(20, 12, 16, 16);
          c.moveTo(19, 5), c.quadraticCurveTo(26, 12, 19, 19);
        },
        b.muted ? "#4d585f" : ink);
    icon(2, [&] {
      c.moveTo(4, 12);
      c.arc(12, 12, 8, PI, PI * 2.785);
      c.moveTo(4, 4), c.lineTo(4, 12), c.lineTo(12, 12);
    });
    icon(3, [&] {
      if (now.paused)
        c.moveTo(7, 4), c.lineTo(20, 12), c.lineTo(7, 20), c.closePath();
      else
        c.moveTo(8, 5), c.lineTo(8, 19), c.moveTo(16, 5), c.lineTo(16, 19);
    });
    const auto dot = [&](double right) { box(c, right - 9, 4, 13, 13, 6.5, "#d8281e", {{false, 0, 3, 4, 0, "#0b121680"}, {false, 0, 0, 0, 2, "#ffffff"}}); };
    if (b.ara) dot(8 + first);
    const double phone = 8 + first + 7 + 40;
    if (b.live) {
      c.font = "800 10px Barlow";
      const double w = c.measureText("LIVE") + 8;
      box(c, phone + 8 - w, 1, w, 15, 7, "#d8281e", {{false, 0, 3, 4, 0, "#0b121680"}, {false, 0, 0, 0, 2, "#ffffff"}});
      c.fillStyle = "#ffffff";
      c.fillText("LIVE", phone + 12 - w, 12.2);
    } else if (b.texts)
      dot(phone);
  });
  tools.show(x, gap);
  orb.draw(x + 14, gap + 13.5, 27);
  hits.push_back({{x + 8, gap + 8, first, 38}, {'b', int(Key::N)}});
  static const Key what[] = {Key::G, Key::M, Key::R, Key::P};
  for (int i = 0; i < 4; i++) hits.push_back({{x + 8 + first + 7 + 47 * i, gap + 8, 40, 38}, {'b', int(what[i])}});
  return wide;
}
