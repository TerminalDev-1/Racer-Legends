#include "icon.hpp"
#include "../engine/panel.hpp"

static Paint down(double from, double to, std::initializer_list<std::pair<double, const char*>> stops) {
  Paint p = Canvas::createLinearGradient(0, from, 0, to);
  for (auto& [at, color] : stops) p.addColorStop(at, color);
  return p;
}
static void shape(Canvas& c, const Paint& p, std::initializer_list<std::pair<double, double>> dots) {
  c.fillStyle = p;
  c.beginPath();
  bool first = true;
  for (auto& [x, y] : dots) first ? c.moveTo(x, y) : c.lineTo(x, y), first = false;
  c.closePath();
  c.fill();
}
static void round(Canvas& c, const Paint& p, double x, double y, double w, double h, double r) {
  c.fillStyle = p;
  c.beginPath();
  c.roundRect(x, y, w, h, r);
  c.fill();
}
// Everything below is on a board of 256 by 256.
void drawIcon(Canvas& c, double x, double y, double size) {
  const bool tiny = size < 28, small = size < 60;
  c.save();
  c.translate(x, y);
  c.scale(size / 256, size / 256);
  // The frame, with a side you can see.
  const double edge = tiny ? 14 : 15;
  if (!small) round(c, "#0b12162e", 10, 16, 236, 236, 58);
  round(c, "#8e9ca4", 6, 14, 244, 238, 58);
  round(c, down(4, 240, {{0, "#ffffff"}, {0.7, "#eef2f4"}, {1, "#dfe5e8"}}), 6, 4, 244, 238, 58);
  c.save();
  c.beginPath();
  c.roundRect(6 + edge, 4 + edge, 244 - 2 * edge, 238 - 2 * edge, 45);
  c.clip();
  // Evening over the hills, and the road.
  c.fillStyle = down(18, 132, {{0, "#00684a"}, {0.45, "#12a874"}, {0.8, "#8fd68a"}, {1, "#ffe579"}});
  c.fillRect(0, 0, 256, 256);
  if (!tiny) {
    Paint glow = Canvas::createRadialGradient(128, 98, 50, 128, 98, 96);
    glow.addColorStop(0, "#fff3b0b0"), glow.addColorStop(1, "#fff3b000");
    c.fillStyle = glow;
    c.fillRect(0, 0, 256, 140);
  }
  round(c, down(44, 140, {{0, "#fffbe0"}, {0.6, "#ffe579"}, {1, "#ffc21c"}}), 128 - 56, 98 - 56, 112, 112, 56);
  shape(c, "#0a6a48", {{0, 142}, {0, 116}, {34, 104}, {70, 122}, {104, 128}, {152, 128}, {190, 120}, {226, 102}, {256, 114}, {256, 142}});
  c.fillStyle = "#0a4a33";
  c.fillRect(0, 128, 256, 128);
  shape(c, down(128, 240, {{0, "#77848b"}, {1, "#39434a"}}), {{112, 128}, {144, 128}, {288, 246}, {-32, 246}});
  if (!small) {
    shape(c, "#ffffffe0", {{112, 128}, {114, 128}, {-14, 246}, {-32, 246}});
    shape(c, "#ffffffe0", {{142, 128}, {144, 128}, {288, 246}, {270, 246}});
  }
  // The shadow under the car, its wheels, body, glass and lights.
  c.save();
  c.translate(128, tiny ? 224 : 218);
  c.scale(1, 0.15);
  round(c, "#05080ab0", -88, -88, 176, 176, 88);
  c.restore();
  const double s = tiny ? 1.2 : small ? 1.1 : 1;
  c.translate(128, 216);
  c.scale(s, s);
  c.translate(-128, -216);
  round(c, "#0d1113", 56, 172, 34, 48, 9);
  round(c, "#0d1113", 166, 172, 34, 48, 9);
  // Cabin
  c.fillStyle = down(92, 150, {{0, "#57c0f5"}, {1, "#1c86cc"}});
  c.beginPath();
  c.moveTo(68, 150);
  c.bezierCurveTo(76, 120, 84, 98, 98, 95);
  c.bezierCurveTo(116, 91, 140, 91, 158, 95);
  c.bezierCurveTo(172, 98, 180, 120, 188, 150);
  c.closePath();
  c.fill();
  c.fillStyle = down(100, 146, {{0, "#2b3b47"}, {1, "#0b1115"}});
  c.beginPath();
  c.moveTo(82, 146);
  c.bezierCurveTo(88, 124, 94, 108, 102, 105);
  c.bezierCurveTo(118, 101, 138, 101, 154, 105);
  c.bezierCurveTo(162, 108, 168, 124, 174, 146);
  c.closePath();
  c.fill();
  if (!small) shape(c, "#ffffff2e", {{108, 104}, {126, 102}, {108, 146}, {86, 146}});
  // Body
  c.fillStyle = down(136, 208, {{0, "#6accfb"}, {0.16, "#36a7ec"}, {0.6, "#1a7fc4"}, {1, "#0c568d"}});
  c.beginPath();
  c.moveTo(60, 142);
  c.bezierCurveTo(90, 135, 166, 135, 196, 142);
  c.bezierCurveTo(208, 148, 212, 162, 211, 178);
  c.bezierCurveTo(211, 194, 207, 204, 200, 207);
  c.lineTo(56, 207);
  c.bezierCurveTo(49, 204, 45, 194, 45, 178);
  c.bezierCurveTo(44, 162, 48, 148, 60, 142);
  c.closePath();
  c.fill();
  if (!small) round(c, "#ffffff70", 68, 140.5, 120, 3, 1.5);
  // The bar of red light all the way across
  if (!small) round(c, "#ff2b1d50", 48, 150, 160, 26, 13);
  round(c, "#4a0a07", 54, 153, 148, tiny ? 22 : 18, 8);
  round(c, down(155, 170, {{0, "#ff8e7d"}, {0.45, "#ff3a2a"}, {1, "#d8180d"}}), 58, 156, 140, tiny ? 16 : 12, 6);
  round(c, "#0b1115", 68, 193, 120, 14, 5);
  if (!tiny) {
    round(c, "#7a5c00", 101, 177, 54, 19, 4);
    round(c, down(177, 194, {{0, "#ffe579"}, {1, "#ffd21c"}}), 101, 176, 54, 18, 4);
  }
  if (!small) {
    c.font = "800 17px \"Barlow Condensed\"";
    c.fillStyle = "#14191c";
    c.textAlign = "center";
    c.fillText("RACER", 128, 191);
  }
  c.restore();
  // The edge of the frame throws a shadow on the picture.
  if (!small) {
    c.lineWidth = 3;
    c.strokeStyle = "#0b121640";
    c.beginPath();
    c.roundRect(6 + edge + 1, 4 + edge + 1.5, 242 - 2 * edge, 236 - 2 * edge, 44);
    c.stroke();
  }
  c.restore();
}
