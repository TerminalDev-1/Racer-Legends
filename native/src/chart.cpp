#include "chart.hpp"

constexpr double REACH = 210, // metres from the middle to the top of the map
    EVERY = 0.06,             // seconds between two drawings
    W = 460, H = 340, K = H * 0.62 / REACH;
void Chart::draw(P me, double now, const Route* nav, const std::vector<Mark>& marks, const std::string& room, double gap, bool whole) {
  const double w = util::clamp(screen.w * 0.18, 212, 284), high = (w - 16) * H / W;
  if (panel.w != w || panel.h != (whole ? high + 49 : 45)) {
    panel.w = w, panel.h = whole ? high + 49 : 45;
    view.w = rim.w = w - 16, view.h = rim.h = high;
    last = -1;
  }
  if (now - last >= EVERY || last < 0) {
    last = now;
    name = room.empty() ? zone(me).name : room;
    if (!name.empty()) name[0] = char(std::toupper(name[0]));
    const double off = util::wrap(me.yaw - turn);
    turn = std::isnan(turn) || std::abs(off) > 2.6 ? me.yaw : turn + off * 0.22;
    if (whole) view.draw(std::to_string(++beat), [&](Canvas& c) { map(c, view.w, me, now, nav, marks); });
  }
  const double x = gap, y = screen.h - gap - panel.h;
  // Only the map itself is drawn many times a second.
  panel.draw(name + std::to_string(w) + (whole ? "" : "-"), [&](Canvas& c) {
    box(c, 0, 0, panel.w, panel.h, 16, slabPaint(0, panel.h), slabLift);
    c.fillStyle = "#14191c";
    c.font = "700 21px \"Barlow Condensed\"";
    c.textAlign = "center";
    c.fillText(name, w / 2, whole ? high + 34 : 30, w - 28);
  });
  panel.show(x, y);
  if (!whole) return;
  // The edge of the hole the map lies in, and the slab around its corners.
  rim.draw(std::to_string(w), [&](Canvas& c) { box(c, 0, 0, rim.w, rim.h, 9, "#0000", {{true, 0, 0, 0, 1, "#0b121633"}, {true, 0, 3, 7, 0, "#0b121673"}}); });
  view.show(x + 8, y + 8);
  rim.show(x + 8, y + 8);
}
void Chart::map(Canvas& c, double w, P me, double now, const Route* nav, const std::vector<Mark>& marks) {
  const double s = w * screen.scale / W; // pixels of the screen for each of the map's
  auto plain = [&] { c.setTransform(s, 0, 0, s, 0, 0); };
  plain();
  c.fillStyle = "#b9d8ae";
  c.fillRect(0, 0, W, H);
  const double cos = std::cos(turn) * K, sin = std::sin(turn) * K, ox = W / 2, oy = H * 0.64;
  // The city turns, the car stays.
  c.setTransform(cos * s, sin * s, -sin * s, cos * s, (ox - (me.x * cos - me.z * sin)) * s, (oy - (me.x * sin + me.z * cos)) * s);
  c.fillStyle = "#86c6ec";
  c.fillRect(WEST, me.z - 700, EAST - WEST, 1400);
  if (!hasWick()) c.fillRect(-2400, me.z - 700, 2400 + WEST + 1, 1400);
  // Light falls from the top of the map, however it is turned: the side of a
  // raised block shows a few pixels further down.
  const double near = 420, deep = 5 / (K * K), sx = sin * deep, sz = cos * deep;
  for (auto& g : grids) {
    if (me.x < g.west - near || me.x > g.east + near || me.z < g.north - near || me.z > g.south + near) continue;
    // The streets are what is left between the blocks.
    c.fillStyle = "#ffffff";
    c.fillRect(g.west - 14, g.north - 14, g.east - g.west + 28, g.south - g.north + 28);
    for (double x = std::max(g.west, std::floor((me.x - near) / block) * block); x < std::min(g.east, me.x + near); x += block)
      for (double z = std::max(g.north, std::floor((me.z - near) / block) * block); z < std::min(g.south, me.z + near); z += block) {
        const bool park = parkAt(x + block / 2, z + block / 2);
        c.fillStyle = park ? "#6ea367" : "#97a5ad";
        c.fillRect(x + 12 + sx, z + 12 + sz, block - 24, block - 24);
        c.fillStyle = park ? "#a5d69c" : "#d5dde1";
        c.fillRect(x + 12, z + 12, block - 24, block - 24);
      }
  }
  c.fillStyle = "#f0d9a4";
  for (auto& y : yards)
    if (std::abs(y.x - me.x) < near && std::abs(y.z - me.z) < near) c.fillRect(y.x - 46, y.z - 46, 92, 92);
  c.s.roundJoin = c.s.roundCap = true;
  auto line = [&](double width, const char* color) {
    c.lineWidth = width;
    c.strokeStyle = color;
    c.stroke();
  };
  // Bridges have no blocks beside them, so they need drawing.
  if (me.x < near) {
    c.beginPath();
    for (auto& b : bridges)
      if (std::abs(b.z - me.z) < near) c.moveTo(-240, b.z), c.lineTo(0, b.z);
    line(24, "#97a5ad");
    line(19, "#ffffff");
  }
  if (me.x > cityEast - near || me.x < -200 || std::abs(me.z - estate.north) > 900) {
    c.beginPath();
    for (auto& e : links)
      for (size_t i = 0; i < e.nodes.size(); i++) i ? c.lineTo(e.nodes[i].x, e.nodes[i].z) : c.moveTo(e.nodes[i].x, e.nodes[i].z);
    line(28, "#2a5fa8");
    line(21, "#5f97de");
  }
  if (me.z > estate.north - near) {
    c.beginPath();
    for (double d = 0; d <= circuit.length; d += 10) {
      const P p = circuit.at(d);
      d ? c.lineTo(p.x, p.z) : c.moveTo(p.x, p.z);
    }
    c.closePath();
    line(23, "#d8281e");
    line(15, "#ffffff");
  }
  if (nav) {
    c.beginPath();
    c.moveTo(me.x, me.z);
    for (auto& p : nav->path)
      if (p.s > nav->s) c.lineTo(p.x, p.z);
    line(20, "#ffffff");
    line(14, "#1b74ee");
  }
  plain();
  for (auto& m : marks) {
    const double dx = m.x - me.x, dz = m.z - me.z, pad = 20;
    double x = ox + dx * cos - dz * sin, y = oy + dx * sin + dz * cos;
    if (x < pad || x > W - pad || y < pad || y > H - pad) {
      // What matters waits at the edge, the rest stays off the map.
      if (!m.keep) continue;
      const double k = std::min(x == ox ? INF : (ox - pad) / std::abs(x - ox), y == oy ? INF : (y < oy ? oy - pad : H - pad - oy) / std::abs(y - oy));
      x = ox + (x - ox) * k, y = oy + (y - oy) * k;
    }
    auto shape = [&](double r, double corner) {
      c.beginPath();
      if (m.kind == Mark::police)
        c.roundRect(x - r, y - r, 2 * r, 2 * r, corner);
      else
        c.arc(x, y, r, 0, PI * 2);
    };
    shape(m.kind == Mark::police ? 9 : m.kind == Mark::goal ? 13 : 11, 4);
    c.fillStyle = "#fff";
    c.s.shadow = "#0b1216a0";
    c.s.shadowBlur = 5;
    c.s.shadowY = 3;
    c.fill();
    c.s.shadow = "#0000";
    shape(m.kind == Mark::police ? 6.5 : m.kind == Mark::goal ? 9.5 : 7.5, 2.5);
    c.fillStyle = m.kind == Mark::police ? (std::fmod(now, 0.7) < 0.35 ? "#e5352b" : "#2f74ff") : m.kind == Mark::goal ? "#e5352b" : m.kind == Mark::home ? "#111413" : tint;
    c.fill();
  }
  // You, always pointing the way you are going.
  c.translate(ox, oy);
  c.rotate(turn - me.yaw);
  c.beginPath();
  c.moveTo(0, -20);
  c.lineTo(15, 16);
  c.lineTo(0, 8);
  c.lineTo(-15, 16);
  c.closePath();
  c.lineWidth = 9;
  c.strokeStyle = "#fff";
  c.s.shadow = "#0b1216a0";
  c.s.shadowBlur = 7;
  c.s.shadowY = 4;
  c.stroke();
  c.s.shadow = "#0000";
  c.fillStyle = "#e2352a";
  c.fill();
  // Round corners, like the hole the map lies in.
  const double r = 9 * screen.scale;
  for (int y = 0; y < c.height; y++)
    for (int x = 0; x < c.width; x++) {
      const double dx = std::max({r - x - 0.5, x + 0.5 - c.width + r, 0.}), dy = std::max({r - y - 0.5, y + 0.5 - c.height + r, 0.});
      if (dx && dy) c.pixels[size_t(y * c.width + x) * 4 + 3] = uint8_t(255 * util::clamp(r + 0.5 - std::hypot(dx, dy), 0, 1));
    }
}
