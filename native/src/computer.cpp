#include "computer.hpp"
#include "houses.hpp"
#include "mode.hpp"
#include "world.hpp"
#include <cstring>
#include <regex>
#include <utility>

Internet internet;
static constexpr const char* NOTES = "racer-notes-v1";
static std::string cashOf(double n) { return world->money + util::thousands(n); }
static std::string face(double size, int weight = 400) { return std::to_string(weight) + " " + T::fixed(size) + "px Segoe UI"; }
static size_t before(const std::string& s, size_t at) {
  if (at) at--;
  while (at && (s[at] & 0xc0) == 0x80) at--;
  return at;
}
static size_t after(const std::string& s, size_t at) {
  if (at < s.size()) at++;
  while (at < s.size() && (s[at] & 0xc0) == 0x80) at++;
  return at;
}
// What may stand in an address, with everything else as % and two digits.
static std::string escaped(const std::string& s) {
  static const char* const digits = "0123456789ABCDEF";
  std::string out;
  for (unsigned char c : s)
    if (std::isalnum(c) || std::strchr("-_.!~*'()", c))
      out += char(c);
    else
      out += '%', out += digits[c >> 4], out += digits[c & 15];
  return out;
}
static std::string plain(const std::string& s) {
  std::string out;
  for (size_t i = 0; i < s.size(); i++)
    if (s[i] == '%' && i + 2 < s.size())
      out += char(std::strtol(s.substr(i + 1, 2).c_str(), nullptr, 16)), i += 2;
    else
      out += s[i];
  return out;
}

// ---- Typing -----------------------------------------------------------------------
void Writing::put(const std::string& more) {
  text.insert(at, more);
  at += more.size();
}
bool Writing::key(Key k) {
  if (k == Key::Left)
    at = before(text, at);
  else if (k == Key::Right)
    at = after(text, at);
  else if (k == Key::Backspace) {
    const size_t from = before(text, at);
    text.erase(from, at - from);
    at = from;
  } else if (k == Key::Delete)
    text.erase(at, after(text, at) - at);
  else
    return false;
  return true;
}
Writing* Desktop::writing() { return field == bar_ ? &address_ : field == search ? &wanted : field == paper ? &note : nullptr; }
void Desktop::type(unsigned letter) {
  Writing* w = started ? writing() : nullptr;
  if (!w || w->text.size() > 20000) return;
  w->put(util::utf8(letter));
  typed();
}
void Desktop::typed() {
  if (field == paper) local.set(NOTES, note.text);
  seconds = 0, follow = true, version++;
}
bool Desktop::key(Key k) {
  if (!open) return false;
  if (k == Key::Escape) return shutDown(), true;
  if (k >= Key::F1) return false;
  Writing* w = started ? writing() : nullptr;
  if (!w) return true;
  if (k == Key::Enter && field == paper)
    w->put("\n"), typed();
  else if (k == Key::Enter)
    go(std::string(w->text));
  else if (w->key(k))
    typed();
  else if (field == paper && (k == Key::Up || k == Key::Down)) {
    // To the same place in the line above or below.
    Canvas c(1, 1);
    c.font = face(16);
    const auto lines = rows(c, pw - 56);
    size_t i = 0;
    while (i + 1 < lines.size() && note.at >= lines[i + 1].from) i++;
    if (k == Key::Up ? i == 0 : i + 1 >= lines.size()) return true;
    const double x = c.measureText(note.text.substr(lines[i].from, note.at - lines[i].from));
    const Row to = lines[k == Key::Up ? i - 1 : i + 1];
    for (note.at = to.from; note.at < to.to;) {
      const size_t next = after(note.text, note.at);
      if (c.measureText(note.text.substr(to.from, next - to.from)) > x + 4) break;
      note.at = next;
    }
    seconds = 0, follow = true, version++;
  }
  return true;
}

// ---- On and off --------------------------------------------------------------------
void Desktop::start(const Computer& pc) {
  open = true, started = menuOpen = false;
  mac = pc.apple, name = pc.name;
  on = 0, window = none, field = nobody;
  version++;
  note.set(local.get(NOTES).value_or("Things to do\n· Earn enough for a bigger house\n· Try the Kingston Eye at night\n"));
}
void Desktop::shutDown() {
  if (!open) return;
  open = false;
  if (internet.hide) internet.hide();
  for (auto& s : spots) s.clear();
  hands.closed();
}
void Desktop::launch(int what, const std::string& url) {
  menuOpen = false;
  opening = 0, scroll = 0, field = nobody;
  window = what == notes ? notes : browser;
  if (internet.hide) internet.hide();
  version++;
  if (window == notes) {
    field = paper, seconds = 0, follow = true;
    return;
  }
  history.clear();
  at = -1;
  go(url.empty() ? "racer://start" : url);
}

// ---- The browser --------------------------------------------------------------------
std::string Desktop::address(const std::string& typed) {
  const size_t from = typed.find_first_not_of(" \t\r\n"), to = typed.find_last_not_of(" \t\r\n");
  if (from == std::string::npos) return "racer://start";
  const std::string t = typed.substr(from, to - from + 1), low = util::lower(t);
  if (low.starts_with("racer://")) return low;
  if (low.starts_with("https://") || low.starts_with("http://")) return t;
  static const std::regex site("[A-Za-z0-9_-]+(\\.[A-Za-z0-9_-]+)+(/\\S*)?");
  if (t.size() < 500 && std::regex_match(t, site)) return "https://" + t;
  return "racer://search?q=" + escaped(t);
}
void Desktop::go(const std::string& to, bool push) {
  where = address(to);
  if (push) {
    history.resize(size_t(at + 1));
    history.push_back(where);
    at = int(history.size()) - 1;
  }
  address_.set(where);
  wanted.set("");
  field = where == "racer://start" ? search : nobody;
  seconds = scroll = 0;
  done.clear();
  version++;
  if (internet.hide) internet.hide();
  if (where.starts_with("racer://out") && internet.outside) internet.outside("https://duckduckgo.com/?q=" + escaped(plain(where.substr(std::min(where.size(), size_t(14))))));
}

// ---- Drawing ------------------------------------------------------------------------
void Desktop::backdrop() {
  wall.w = W, wall.h = H;
  wall.draw(std::string(mac ? "mac" : "win") + std::to_string(W) + "x" + std::to_string(H), [&](Canvas& c) {
    // An oval of light in the browser is a circle in a stretched field here.
    const double u = mac ? 0.2 * W : 0.5 * W, v = (mac ? 1.1 : 1.2) * H, rx = (mac ? 1.2 : 0.9) * W, ry = (mac ? 0.9 : 0.8) * H;
    c.save();
    c.translate(u, v);
    c.scale(rx / 1000, ry / 1000);
    Paint p = Canvas::createRadialGradient(0, 0, 0, 0, 0, 1000);
    if (mac)
      p.addColorStop(0, "#f29a59"), p.addColorStop(0.45, "#a5469d"), p.addColorStop(0.85, "#2b1c5e"), p.addColorStop(1, "#2b1c5e");
    else
      p.addColorStop(0, "#7fd0ff"), p.addColorStop(0.45, "#1c6fd1"), p.addColorStop(0.9, "#082a6b"), p.addColorStop(1, "#082a6b");
    c.fillStyle = p;
    c.fillRect(-u / rx * 1000, -v / ry * 1000, W / rx * 1000, H / ry * 1000);
    c.restore();
  });
  wall.show(0, 0);
}
void Desktop::bars() {
  const std::string time = hands.clock(), cash = cashOf(ledger.cash), mouse = std::to_string(over.first) + "," + std::to_string(over.second);
  if (mac) {
    top.w = W, top.h = 28;
    top.draw(std::to_string(W) + time + cash + std::to_string(window) + mouse, [&](Canvas& c) {
      spots[bar].clear();
      c.fillStyle = "#ffffff80";
      c.fillRect(0, 0, W, 28);
      c.fillStyle = "#111111";
      double x = 14;
      auto word = [&](const std::string& s, int weight) {
        c.font = face(13, weight);
        c.fillText(s, x, 18.6);
        x += c.measureText(s) + 18;
      };
      word("●", 700);
      word(window == notes ? "Notes" : window == browser ? "Browser" : "Finder", 700);
      word("File", 400), word("Edit", 400), word("View", 400);
      c.font = face(12);
      const double off = c.measureText("Shut Down") + 20;
      x = W - 14 - off;
      box(c, x, 4, off, 20, 5, lit(bar) ? "#00000047" : "#00000029");
      c.fillStyle = "#111111";
      c.fillText("Shut Down", x + 10, 18.4);
      press(bar, x, 0, off, 28, [this] { shutDown(); });
      c.font = face(13);
      x -= 24 + c.measureText(time);
      c.fillText(time, x, 18.6);
      x -= 24 + c.measureText(cash);
      c.fillText(cash, x, 18.6);
    });
    top.show(0, 0);
  }
  struct Icon {
    const char *label, *glyph, *from, *to;
    std::function<void()> run;
  };
  const Icon icons[] = {{"Browser", "◎", mac ? "#5ac8fa" : "#3366cc", mac ? "#0a84ff" : "#19a3ff", [this] { launch(browser); }},
                        {"Notes", "✎", mac ? "#ffe27a" : "#ffcf4a", mac ? "#f5b900" : "#ff9d00", [this] { launch(notes); }},
                        {"Homes", "⌂", "#ff7b6e", "#d6342b", [this] { launch(browser, "racer://homes"); }},
                        {"News", "▶", "#ff5367", "#b80f25", [this] { launch(browser, "racer://news"); }},
                        {"Bank", "£", "#53d38b", "#16884b", [this] { launch(browser, "racer://bank"); }}};
  auto tile = [&](Canvas& c, const Icon& i, double x, double y, double size) {
    box(c, x, y, size, size, size > 40 ? 13 : 6, vertical(y, size, {{0, i.from}, {1, i.to}}), {{false, 0, 2, 8, 0, "#00000040"}});
    c.fillStyle = "#ffffff";
    c.font = face(size > 40 ? 24 : 16, 700);
    c.textAlign = "center";
    c.fillText(i.glyph, x + size / 2, y + size / 2 + (size > 40 ? 8.6 : 5.7));
    c.textAlign = "start";
  };
  const std::string key = std::to_string(W) + mouse + (mac ? "" : time + cash) + std::to_string(menuOpen);
  if (mac) {
    // Room above for the one that jumps up.
    const double wide = 5 * 50 + 4 * 10 + 22, X = (W - wide) / 2, Y = H - 10 - 68;
    tray.w = wide, tray.h = 78;
    tray.draw(key, [&](Canvas& c) {
      spots[dock].clear();
      box(c, 0, 10, wide, 68, 22, "#ffffff3d", {{true, 0, 0, 0, 1, "#ffffff59"}});
      double x = 11;
      for (auto& i : icons) {
        const bool up = lit(dock);
        tile(c, i, x - (up ? 2 : 0), up ? 11 : 19, up ? 54 : 50);
        press(dock, X + x - 5, Y, 60, 68, i.run);
        x += 60;
      }
    });
    tray.show(X, Y - 10);
    return;
  }
  const double Y = H - 52;
  tray.w = W, tray.h = 52;
  tray.draw(key, [&](Canvas& c) {
    spots[dock].clear();
    c.fillStyle = "#181c24d1";
    c.fillRect(-12, 0, W + 24, 64);
    double x = 12;
    c.font = face(14, 700);
    const double begin = c.measureText("Start") + 28;
    Paint blue = Canvas::createLinearGradient(x, 9, x + begin, 43);
    blue.addColorStop(0, lit(dock) ? "#4db8f5" : "#2aa3e8");
    blue.addColorStop(1, lit(dock) ? "#2f83e6" : "#1c6fd1");
    box(c, x, 9.5, begin, 33, 6, blue);
    c.fillStyle = "#ffffff";
    c.fillText("Start", x + 14, 31);
    press(dock, x, Y, begin, 52, [this] { menuOpen = !menuOpen; });
    x += begin + 6;
    // In a small window the names make way for the clock.
    c.font = face(13);
    double all = x + 12 + 35 + 18 * 3 + c.measureText(time) + c.measureText(cash);
    for (auto& i : icons) all += c.measureText(i.label) + 64;
    const bool tight = all > W;
    for (auto& i : icons) {
      c.font = face(13);
      const double wide = tight ? 50 : c.measureText(i.label) + 58;
      if (lit(dock)) box(c, x, 5, wide, 42, 6, "#ffffff1a");
      tile(c, i, x + 10, 11, 30);
      c.fillStyle = "#ffffff";
      c.font = face(13);
      if (!tight) c.fillText(i.label, x + 48, 30.6);
      press(dock, x, Y, wide, 52, i.run);
      x += wide + 6;
    }
    x = W - 12 - 35;
    box(c, x, 11, 35, 30, 8, lit(dock) ? "#e81123" : "#ffffff14");
    // The switch is a ring with a line through the top.
    c.strokeStyle = "#ffffff";
    c.lineWidth = 1.7;
    c.s.roundCap = true;
    c.beginPath();
    c.arc(x + 17.5, 26.5, 5.6, -PI / 2 + 0.6, 1.5 * PI - 0.6);
    c.stroke();
    c.beginPath();
    c.moveTo(x + 17.5, 19.4), c.lineTo(x + 17.5, 25.6);
    c.stroke();
    press(dock, x, Y, 35, 52, [this] { shutDown(); });
    c.fillStyle = "#ffffff";
    c.font = face(13);
    x -= 18 + c.measureText(time);
    c.fillText(time, x, 30.6);
    x -= 18 + c.measureText(cash);
    c.fillText(cash, x, 30.6);
  });
  tray.show(0, Y);
}
static void rounded(Canvas& c, double x, double y, double w, double h, double high, double low) {
  c.beginPath();
  c.moveTo(x + high, y);
  c.arcTo(x + w, y, x + w, y + h, high);
  c.arcTo(x + w, y + h, x, y + h, low);
  c.arcTo(x, y + h, x, y, low);
  c.arcTo(x, y, x + w, y, high);
  c.closePath();
}
// One line of text in a white well, with the part around the caret in sight.
// Returns where the caret is, from the left.
double Desktop::input(Canvas& c, Writing& w, double x, double y, double wide, double size, const std::string& hint, bool mine) {
  c.font = face(size);
  if (w.text.empty()) {
    c.fillStyle = "#757575";
    c.fillText(hint, x, y, wide);
    return x;
  }
  size_t from = 0;
  if (mine)
    while (c.measureText(w.text.substr(from, w.at - from)) > wide - 4) from = after(w.text, from);
  size_t to = w.text.size();
  while (to > from && c.measureText(w.text.substr(from, to - from)) > wide) to = before(w.text, to);
  c.fillStyle = "#1d1d1f";
  c.fillText(w.text.substr(from, to - from), x, y);
  return x + c.measureText(w.text.substr(from, w.at - from));
}
void Desktop::windowed() {
  const double side = std::round(W * (mac ? 0.05 : 0.04)), high = mac ? 28 + 22 : 20, low = mac ? 74 + 18 : 52 + 20, r = mac ? 12 : 8;
  wx = side, wy = high, ww = W - 2 * side, wh = H - high - low;
  const double head = 37, line = window == browser ? 51 : 0;
  px = wx, py = wy + head + line, pw = ww, ph = wh - head - line;
  frame.w = ww, frame.h = wh;
  const std::string mouse = over.first == shell ? std::to_string(over.second) : "";
  frame.draw(std::to_string(ww) + "x" + std::to_string(wh) + std::to_string(window) + where + address_.text + std::to_string(address_.at) + std::to_string(field) + mouse +
                 std::to_string(at) + std::to_string(version),
             [&](Canvas& c) {
               spots[shell].clear();
               box(c, 0, 0, ww, wh, r, "#ffffff", {{false, 0, 24, 70, 0, "#00000073"}, {false, 0, 0, 0, 1, "#0000001f"}});
               c.fillStyle = mac ? "#ececec" : "#f3f3f3";
               rounded(c, 0, 0, ww, 36, r, 0);
               c.fill();
               c.fillStyle = "#d6d6d6";
               c.fillRect(0, 36, ww, 1);
               const std::string title = window == notes ? "Notes" : "Browser";
               auto shut = [this] {
                 window = none, field = nobody, version++;
                 if (internet.hide) internet.hide();
               };
               c.font = face(13, 700);
               if (mac) {
                 const char* const dots[] = {"#ff5f57", "#febc2e", "#28c840"};
                 for (int i = 0; i < 3; i++) box(c, 12 + i * 20, 12, 12, 12, 6, i == 0 && lit(shell) ? "#e0443e" : dots[i]);
                 press(shell, wx + 6, wy, 24, 36, shut);
                 c.fillStyle = "#1d1d1f";
                 c.textAlign = "center";
                 c.fillText(title, 72 + (ww - 72 - 72) / 2, 23);
                 c.textAlign = "start";
               } else {
                 c.fillStyle = "#1d1d1f";
                 c.fillText(title, 12, 23);
                 const bool red = lit(shell);
                 if (red) {
                   c.fillStyle = "#e81123";
                   c.beginPath();
                   c.moveTo(ww - 46, 0), c.arcTo(ww, 0, ww, 36, r), c.lineTo(ww, 36), c.lineTo(ww - 46, 36), c.closePath();
                   c.fill();
                 }
                 c.strokeStyle = red ? "#ffffff" : "#1d1d1f";
                 c.lineWidth = 1.2;
                 c.beginPath();
                 c.moveTo(ww - 28, 13), c.lineTo(ww - 18, 23), c.moveTo(ww - 18, 13), c.lineTo(ww - 28, 23);
                 c.stroke();
                 press(shell, wx + ww - 46, wy, 46, 36, shut);
               }
               if (window != browser) return;
               c.fillStyle = "#f6f6f6";
               c.fillRect(0, 37, ww, 50);
               c.fillStyle = "#e2e2e2";
               c.fillRect(0, 87, ww, 1);
               const std::pair<const char*, std::function<void()>> steps[] = {{"‹", [this] { at > 0 ? go(history[size_t(--at)], false) : void(); }},
                                                                              {"›", [this] { at + 1 < int(history.size()) ? go(history[size_t(++at)], false) : void(); }},
                                                                              {"↻", [this] { go(history[size_t(at)], false); }}};
               double x = 10;
               for (int i = 0; i < 3; i++, x += 36) {
                 const bool can = i == 0 ? at > 0 : i == 1 ? at + 1 < int(history.size()) : true;
                 if (can && lit(shell)) box(c, x, 46, 30, 32, 6, "#e6e6e6");
                 c.fillStyle = can ? "#444444" : "#bbbbbb";
                 c.font = face(18);
                 c.textAlign = "center";
                 c.fillText(steps[i].first, x + 15, 68);
                 c.textAlign = "start";
                 press(shell, wx + x, wy + 37, 30, 50, steps[i].second);
               }
               const double wide = ww - x - 10;
               const bool mine = field == bar_;
               if (mine) box(c, x - 3, 45 - 3, wide + 6, 40, 20, "#0a84ff33");
               box(c, x, 45, wide, 34, 17, "#ffffff", {{true, 0, 0, 0, 1, mine ? "#0a84ff" : "#d8d8d8"}});
               const double to = input(c, address_, x + 15, 67, wide - 30, 14, "", mine);
               if (mine) caret[0] = wx + to, caret[1] = wy + 53, caret[2] = 18;
               press(shell, wx + x, wy + 40, wide, 44, [this] {
                 field = bar_, address_.at = address_.text.size(), seconds = 0;
                 version++;
               });
             });
  // A little bigger every moment until it is there.
  const double k = 0.96 + 0.04 * (1 - (1 - opening) * (1 - opening));
  if (opening < 1) {
    const double e = frame.edge, mx = wx + ww / 2, my = wy + wh / 2;
    frame.stretch(mx - (ww / 2 + e) * k, my - (wh / 2 + e) * k, (ww + 2 * e) * k, (wh + 2 * e) * k, opening);
  } else
    frame.show(wx, wy);
  sheet.w = pw, sheet.h = ph;
  std::string news;
  if (where == "racer://news")
    for (auto& s : hands.news()) news += s.id;
  sheet.draw(std::to_string(pw) + "x" + std::to_string(ph) + where + std::to_string(window) + "|" + std::to_string(int(scroll)) + "|" + std::to_string(ledger.cash) + ledger.home +
                 std::to_string(ledger.houses.size()) + done + news + std::to_string(field) + (over.first == page ? std::to_string(over.second) : "") + std::to_string(version),
             [&](Canvas& c) { paint(c); });
  if (opening < 1) {
    const double mx = wx + ww / 2, my = wy + wh / 2;
    sheet.stretch(mx + (px - mx) * k, my + (py - my) * k, pw * k, ph * k, opening);
  } else
    sheet.show(px, py);
}
void Desktop::paint(Canvas& c) {
  spots[page].clear();
  most = 0;
  c.fillStyle = window == notes ? "#fffdf2" : "#ffffff";
  rounded(c, 0, 0, pw, ph, 0, mac ? 12 : 8);
  c.fill();
  if (window == notes) return pageNotes(c);
  const size_t ask = where.find('?');
  const std::string path = where.starts_with("racer://") ? where.substr(8, ask == std::string::npos ? ask : ask - 8) : "";
  if (!where.starts_with("racer://")) {
    c.fillStyle = "#fff8e1";
    c.fillRect(0, 0, pw, 30);
    c.font = face(12);
    c.fillStyle = "#6b5a1e";
    c.fillText("This is the real internet. If the page stays blank, open it in your own browser.", 14, 19.5, pw - 200);
    const std::string label = "Open in your browser ↗";
    const double wide = c.measureText(label);
    c.fillStyle = "#0a5bd6";
    c.fillText(label, pw - 14 - wide, 19.5);
    if (lit(page)) c.fillRect(pw - 14 - wide, 21.5, wide, 1);
    press(page, px + pw - 24 - wide, py, wide + 24, 30, [this] {
      if (internet.outside) internet.outside(where);
    });
    return;
  }
  if (path == "start" || path.empty()) return pageStart(c);
  if (path == "homes") return pageHomes(c);
  const double wide = std::min(760., pw * 0.92), left = (pw - wide) / 2;
  double y = 26 - scroll;
  auto heading = [&](const std::string& s) {
    c.fillStyle = "#1d1d1f";
    c.font = face(26, 700);
    c.fillText(s, left, y + 28, wide);
    y += 46;
  };
  auto line = [&](double x) {
    c.fillStyle = "#eeeeee";
    c.fillRect(x, y - 1, wide, 1);
  };
  auto empty = [&](const std::string& s) {
    c.fillStyle = "#777777";
    c.font = face(14);
    c.textAlign = "center";
    c.fillText(s, pw / 2, y + 54, wide);
    c.textAlign = "start";
  };
  if (path == "search") {
    const std::string q = plain(where.substr(std::min(where.size(), size_t(17)))), low = util::lower(q);
    heading("Results for “" + q + "”");
    auto has = [&](std::initializer_list<const char*> words) { return util::some(words, [&](const char* w) { return low.find(w) != std::string::npos; }); };
    if (has({"house", "home", "property", "buy", "rent", "elmwood", "coombe"})) y = link(c, y, "Kingston Homes · Houses for sale", [this] { go("racer://homes"); });
    if (has({"news", "rln", "story", "chase", "police"})) y = link(c, y, "RLN News · What happened today", [this] { go("racer://news"); });
    if (has({"bank", "money", "wallet", "balance", "cash"})) y = link(c, y, "City Bank · Your account", [this] { go("racer://bank"); });
    y = link(c, y, "Wikipedia · " + q, [this, q] { go("https://en.m.wikipedia.org/w/index.php?search=" + escaped(q)); });
    y = link(c, y, "Search the web for “" + q + "” in your own browser", [this, q] { go("racer://out?q=" + escaped(q)); });
  } else if (path == "out")
    empty("Opened in your own browser.");
  else if (path == "news") {
    heading("RLN News");
    const auto stories = hands.news();
    if (stories.empty()) empty("Quiet day in " + std::string(world->city) + ".");
    for (auto& s : stories) {
      y += 14;
      c.fillStyle = "#b80f25";
      c.font = face(11.7, 700);
      c.fillText(util::upper(s.kicker + (s.clock.empty() ? "" : " · " + s.clock)), left, y + 12, wide);
      y += 19;
      c.fillStyle = "#1d1d1f";
      c.font = face(19, 700);
      for (auto& l : wrapText(c, s.headline, wide)) c.fillText(l, left, y + 20), y += 26;
      y += 3;
      c.fillStyle = "#444444";
      c.font = face(14);
      for (auto& l : wrapText(c, s.text, wide)) c.fillText(l, left, y + 15), y += 20;
      y += 15;
      line(left);
    }
  } else if (path == "bank") {
    heading("City Bank");
    Paint green = Canvas::createLinearGradient(left, y, left + wide, y + 111);
    green.addColorStop(0, "#16884b");
    green.addColorStop(1, "#0d5a32");
    box(c, left, y, wide, 111, 16, green);
    c.fillStyle = "#ffffff";
    c.font = face(14);
    c.fillText(std::string(world->city) + " · Current account", left + 22, y + 37);
    c.font = face(34, 700);
    c.fillText(cashOf(ledger.cash), left + 22, y + 79);
    y += 127;
    for (auto& i : ledger.history) {
      c.fillStyle = "#1d1d1f";
      const std::string sum = (i.amount < 0 ? "−" : "+") + cashOf(std::abs(i.amount));
      c.font = face(14, 700);
      const double used = c.measureText(sum);
      c.fillText(sum, left + wide - used, y + 25);
      c.font = face(14);
      c.fillText(i.title, left, y + 25, wide - used - 20);
      y += 41;
      line(left);
    }
  } else
    empty("That page does not exist.");
  most = std::max(0., y + scroll + 40 - ph);
}
double Desktop::link(Canvas& c, double y, const std::string& label, std::function<void()> run) {
  const double wide = std::min(760., pw * 0.92), left = (pw - wide) / 2;
  c.fillStyle = "#1a0dab";
  c.font = face(17);
  c.fillText(label, left, y + 30, wide);
  if (lit(page)) c.fillRect(left, y + 32.5, std::min(wide, c.measureText(label)), 1);
  c.fillStyle = "#eeeeee";
  c.fillRect(left, y + 48, wide, 1);
  press(page, px + left, py + y, wide, 48, std::move(run));
  return y + 49;
}
void Desktop::pageStart(Canvas& c) {
  const double wide = std::min(640., pw * 0.9), left = (pw - wide) / 2, high = 40 + 90 + 18 + 48 + 30 + 58 * 2 + 12 + 40;
  double y = std::max(0., (ph - high) / 2) + 40 - scroll;
  Paint rainbow = Canvas::createLinearGradient(left, 0, left + wide, 0);
  rainbow.addColorStop(0, "#0a84ff");
  rainbow.addColorStop(0.5, "#a5469d");
  rainbow.addColorStop(1, "#f29a59");
  c.fillStyle = rainbow;
  c.font = face(64, 700);
  c.s.letterSpacing = -2;
  c.fillText("Seekr", pw / 2 - c.measureText("Seekr") / 2, y + 68);
  c.s.letterSpacing = 0;
  y += 90 + 18;
  c.font = face(14, 600);
  const double find = c.measureText("Search") + 40, room = wide - find - 8;
  const bool mine = field == search;
  box(c, left, y, room, 48, 24, "#ffffff", {{false, 0, 2, 10, 0, "#0000000f"}, {true, 0, 0, 0, 1, mine ? "#0a84ff" : "#d8d8d8"}});
  const double to = input(c, wanted, left + 21, y + 30, room - 42, 16, "Search the web or type an address", mine);
  if (mine) caret[0] = px + to, caret[1] = py + y + 13, caret[2] = 21;
  press(page, px + left, py + y, room, 48, [this] { field = search, wanted.at = wanted.text.size(), seconds = 0, version++; });
  box(c, left + room + 8, y, find, 48, 24, lit(page) ? "#2b95ff" : "#0a84ff");
  c.fillStyle = "#ffffff";
  c.font = face(14, 600);
  c.fillText("Search", left + room + 28, y + 29);
  press(page, px + left + room + 8, py + y, find, 48, [this] { go(std::string(wanted.text)); });
  y += 48 + 30;
  struct Tile {
    const char *name, *to, *ink, *fill, *dark, *edge;
  };
  // Each fill is twelve parts of the ink in white, twenty under the mouse, and its edge twenty-five.
  static const Tile tiles[] = {
      {"Kingston Homes", "racer://homes", "#d6342b", "#fae7e6", "#f7d6d5", "#f5ccca"},
      {"RLN News", "racer://news", "#b80f25", "#f6e2e5", "#f1cfd3", "#edc3c9"},
      {"City Bank", "racer://bank", "#16884b", "#e3f1e9", "#d0e7db", "#c5e1d2"},
      {"Wikipedia", "https://en.m.wikipedia.org/wiki/Kingston_upon_Thames", "#3b3f45", "#e7e8e9", "#d8d9da", "#cecfd1"},
      {"OpenStreetMap", "https://www.openstreetmap.org/#map=14/51.41/-0.30", "#4a7d3a", "#e9efe7", "#dbe5d8", "#d2dfce"},
      {"Example", "https://example.com", "#2c5aa0", "#e6ebf4", "#d5deec", "#cad6e7"},
  };
  const double each = (wide - 24) / 3;
  for (int i = 0; i < 6; i++) {
    const Tile& t = tiles[i];
    const double x = left + (i % 3) * (each + 12), v = y + (i / 3) * 70;
    box(c, x, v, each, 58, 12, lit(page) ? t.dark : t.fill, {{true, 0, 0, 0, 1, t.edge}});
    c.fillStyle = t.ink;
    c.font = face(14, 700);
    c.textAlign = "center";
    c.fillText(t.name, x + each / 2, v + 34, each - 20);
    c.textAlign = "start";
    press(page, px + x, py + v, each, 58, [this, to = std::string(t.to)] { go(to); });
  }
  most = std::max(0., high - ph);
}
void Desktop::pageHomes(Canvas& c) {
  const double wide = std::min(760., pw * 0.92), left = (pw - wide) / 2;
  double y = 26 - scroll;
  c.fillStyle = "#1d1d1f";
  c.font = face(26, 700);
  c.fillText("Kingston Homes", left, y + 28);
  y += 46;
  c.fillStyle = "#555555";
  c.font = face(14);
  const House* now = houseById(ledger.home);
  c.fillText("You live at " + (now ? now->address + ", " + now->hood : "nowhere yet") + ". Balance " + cashOf(ledger.cash) + ".", left, y + 29, wide);
  y += 48;
  std::vector<const House*> all;
  for (auto& id : ledger.houses)
    if (const House* h = houseById(id)) all.push_back(h);
  const size_t owned = all.size();
  // One that was bought a moment ago stays where it was in the list.
  util::append(all, util::filter(housesForSale(), [&](const House* h) { return !util::has(ledger.houses, h->id) || (h->id == done && !moved); }));
  for (size_t i = 0; i < all.size(); i++) {
    const House& h = *all[i];
    const bool just = h.id == done && (i >= owned || moved);
    if (!just && h.id == done) continue;
    const bool mine = util::has(ledger.houses, h.id), here = h.id == ledger.home;
    if (y > -80 && y < ph + 10) {
      box(c, left, y, wide, 67, 12, just ? "#e6f6ec" : "#f5f5f7");
      double right = left + wide - 16;
      auto button = [&](const std::string& label, const char* paint, const char* bright, std::function<void()> run) {
        c.font = face(14, 600);
        const double b = c.measureText(label) + 40;
        right -= b;
        box(c, right, y + 16.5, b, 34, 17, run && lit(page) ? bright : paint);
        c.fillStyle = "#ffffff";
        c.fillText(label, right + 20, y + 38.5);
        if (run) press(page, px + right, py + y + 16.5, b, 34, std::move(run));
        right -= 12;
      };
      if (just)
        button("Drive there now", "#16884b", "#1ea35b", [this] {
          shutDown();
          hands.drive();
        });
      const bool can = !just && (mine ? !here : ledger.cash >= h.price);
      button(just   ? moved ? "Moved in" : "Bought"
             : mine ? here ? "You live here" : "Move in"
                    : cashOf(h.price),
             can ? "#0a84ff" : "#c7c7cc", "#2b95ff", !can ? nullptr : std::function<void()>([this, id = h.id, mine] {
               if (mine)
                 ledger.live(id);
               else if (!ledger.buyHouse(id))
                 return;
               done = id, moved = mine, version++;
             }));
      const double room = right - left - 28;
      c.fillStyle = "#1d1d1f";
      c.font = face(14, 700);
      c.fillText(h.address, left + 16, y + 29, room);
      c.fillStyle = "#666666";
      c.font = face(13);
      c.fillText(h.hood + " · " + std::to_string(h.bedrooms) + " bedrooms" + (h.big ? " · detached, big garden" : " · garden and garage"), left + 16, y + 48, room);
    }
    y += 77;
  }
  most = std::max(0., y + scroll + 40 - ph);
}
std::vector<Desktop::Row> Desktop::rows(Canvas& c, double wide) const {
  std::vector<Row> out;
  const std::string& t = note.text;
  size_t from = 0;
  while (true) {
    const size_t end = std::min(t.find('\n', from), t.size());
    size_t start = from;
    while (true) {
      // As many words as fit, or as many letters of one long word.
      size_t to = start, last = start;
      while (to < end) {
        const size_t next = after(t, to);
        if (c.measureText(t.substr(start, next - start)) > wide && t[to] != ' ') break;
        to = next;
        if (t[to - 1] == ' ') last = to;
      }
      if (to < end && last > start) to = last;
      if (to < end && to == start) to = after(t, start);
      out.push_back({start, to});
      if (to >= end) break;
      start = to;
    }
    if (end >= t.size()) return out;
    from = end + 1;
  }
}
void Desktop::pageNotes(Canvas& c) {
  constexpr double LINE = 25.6;
  c.font = face(16);
  const auto lines = rows(c, pw - 56);
  size_t on = 0;
  while (on + 1 < lines.size() && note.at >= lines[on + 1].from) on++;
  most = std::max(0., 44 + LINE * double(lines.size()) - ph);
  const double cy = 22 + LINE * double(on);
  if (std::exchange(follow, false)) scroll = util::clamp(scroll, cy + LINE + 22 - ph, cy - 22);
  scroll = util::clamp(scroll, 0, most);
  c.fillStyle = "#1d1d1f";
  for (size_t i = 0; i < lines.size(); i++) {
    const double y = 22 + LINE * double(i) - scroll;
    if (y > -LINE && y < ph) c.fillText(note.text.substr(lines[i].from, lines[i].to - lines[i].from), 28, y + 18.4);
  }
  caret[0] = px + 28 + c.measureText(note.text.substr(lines[on].from, note.at - lines[on].from));
  caret[1] = py + cy - scroll + 2, caret[2] = 21;
  // A click puts the caret between the two letters closest to it.
  press(page, px, py, pw, ph, nullptr);
}
void Desktop::draw(double dt) {
  if (!open) return;
  W = screen.w, H = screen.h;
  on += dt, seconds += dt;
  if (!started && on >= 0.9) started = true, launch(browser);
  if (!open) return;
  if (on < 1.25) black.draw("black", [&](Canvas& c) { c.fillStyle = "#000000", c.fillRect(0, 0, 8, 8); });
  if (!started) return black.stretch(0, 0, W, H);
  opening = std::min(1., opening + dt * 5);
  backdrop();
  if (window) {
    windowed();
    const double was = scroll;
    scroll = util::clamp(scroll, 0, most);
    if (scroll != was) version++;
  } else
    spots[shell].clear(), spots[page].clear();
  bars();
  // Real pages are drawn by Windows, on top of everything the game draws.
  if (window == browser && !where.starts_with("racer://")) {
    if (opening >= 1 && !menuOpen && internet.show)
      internet.show(where, px, py + 30, pw, ph - 30 - (mac ? 12 : 8));
    else if (menuOpen && internet.hide)
      internet.hide();
  }
  if (field != nobody && opening >= 1 && !menuOpen && std::fmod(seconds, 1.06) < 0.53 && caret[1] > (field == bar_ ? 0 : py - 4) && caret[1] + caret[2] < wy + wh) {
    bar2.draw("|", [&](Canvas& c) { c.fillStyle = "#1d1d1f", c.fillRect(0, 0, 4, 20); });
    bar2.stretch(caret[0], caret[1], 1.4, caret[2]);
  }
  spots[menu].clear();
  if (menuOpen) {
    list.w = 260, list.h = 16 + 20 + 8 + 4 + 4 * 42 + 12;
    const double x = 12, y = H - 60 - list.h;
    list.draw(name + std::to_string(over.first == menu ? over.second : -1), [&](Canvas& c) {
      box(c, 0, 0, list.w, list.h, 10, "#20242cf0");
      c.fillStyle = "#ffffff";
      c.font = face(14, 700);
      c.fillText(name, 16, 31);
    });
    const std::pair<const char*, std::function<void()>> all[] = {{"Browser", [this] { launch(browser); }},
                                                                 {"Notes", [this] { launch(notes); }},
                                                                 {"Kingston Homes", [this] { launch(browser, "racer://homes"); }},
                                                                 {"Shut down", [this] { shutDown(); }}};
    list.draw(name + "+" + std::to_string(over.first == menu ? over.second : -1), [&](Canvas& c) {
      box(c, 0, 0, list.w, list.h, 10, "#20242cf0");
      c.fillStyle = "#ffffff";
      c.font = face(14, 700);
      c.fillText(name, 16, 31);
      c.font = face(14);
      for (int i = 0; i < 4; i++) {
        if (over == std::pair<int, int>{menu, i}) box(c, 16, 48 + i * 42, 228, 38, 6, "#ffffff1a");
        c.fillStyle = "#ffffff";
        c.fillText(all[i].first, 26, 72 + i * 42);
      }
    });
    for (int i = 0; i < 4; i++) press(menu, x + 16, y + 48 + i * 42, 228, 38, all[i].second);
    list.show(x, y);
  }
  if (on < 1.25) black.stretch(0, 0, W, H, 1 - (on - 0.9) / 0.35);
}

// ---- The mouse ----------------------------------------------------------------------
void Desktop::hover(double x, double y) {
  over = {-1, -1};
  for (Layer l : {menu, dock, bar, page, shell})
    for (size_t i = 0; i < spots[l].size(); i++) {
      auto& s = spots[l][i];
      if (x >= s.x && y >= s.y && x < s.x + s.w && y < s.y + s.h && (l != page || y >= py)) return over = {l, int(i)}, void();
    }
}
void Desktop::click(double x, double y) {
  if (!started) return;
  hover(x, y);
  const auto [l, i] = over;
  if (menuOpen && l != menu && l != dock) return void(menuOpen = false);
  if (window == notes && l == page) {
    Canvas c(1, 1);
    c.font = face(16);
    const auto lines = rows(c, pw - 56);
    const Row to = lines[size_t(util::clamp((y - py - 22 + scroll) / 25.6, 0, double(lines.size()) - 1))];
    for (note.at = to.from; note.at < to.to;) {
      const size_t next = after(note.text, note.at);
      if (c.measureText(note.text.substr(to.from, note.at - to.from)) + c.measureText(note.text.substr(note.at, next - note.at)) / 2 > x - px - 28) break;
      note.at = next;
    }
    field = paper, seconds = 0, follow = true, version++;
    return;
  }
  if (l < 0) {
    if (field != paper) field = nobody, version++;
    return;
  }
  const auto run = spots[l][size_t(i)].run; // the list may change while it does
  if (run) run();
}
void Desktop::wheel(double by) {
  if (!started || !window) return;
  const double to = util::clamp(scroll - by * 90, 0, most);
  if (to != scroll) scroll = to, version++;
}
