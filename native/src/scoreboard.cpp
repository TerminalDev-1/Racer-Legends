// What events.css lays out: the list at a ring, the panel with the clock, three
// two one, and how it went.
#include "activities.hpp"
#include "world.hpp"

static const char* const INK = "#14191c";
static const char* const INK2 = "#4d585f";
// Medals are metal; one you do not have yet is the hole it goes in.
static void disc(Canvas& c, double x, double y, double d, int medal) {
  static const char* const tones[][2] = {{"#f3bd22", "#9a6d00"}, {"#c3cdd3", "#74828a"}, {"#cf8147", "#7d4317"}};
  if (medal > 2) return box(c, x, y, d, d, d / 2, "#dce3e7", wellSink);
  const double k = d / 23, big = d > 30 ? 2 : 1;
  box(c, x, y, d, d, d / 2, tones[medal][0], {{false, 0, 3 * big, 4 * big, 0, "#0b12164d"}, {false, 0, 2 * big, 0, 0, tones[medal][1]}});
  Paint shine = Canvas::createRadialGradient(x + d * 0.34, y + d * 0.26, 0, x + d * 0.34, y + d * 0.26, d * 0.42);
  shine.addColorStop(0, "#ffffffd9");
  shine.addColorStop(1, "#ffffff00");
  box(c, x, y, d, d, d / 2, shine, {{true, 0, 0, 0, 2 * k, "#ffffff66"}, {true, 0, -2 * k, 3 * k, 0, "#00000038"}});
}
static std::string narrow(double size, int weight = 700) { return std::to_string(weight) + " " + T::fixed(size) + "px \"Barlow Condensed\""; }
static void plate(Canvas& c, double x, double y, double w, double h) { box(c, x, y, w, h, 5, platePaint(y, h), plateLift()); }

double Activities::tall() const {
  if (reading() || cut || !events.active() || riding()) return 0;
  return clock.h + 14 + 34 + 14;
}
void Activities::draw(double dt, double room) {
  const double middle = (screen.w - room) / 2;
  spots.clear();
  curtain = util::clamp(curtain + (cut && cut->t < 0.34 ? dt : -dt) / 0.26, 0, 1);
  if (curtain > 0) {
    black.draw("", [](Canvas& c) { c.fillStyle = "#000000", c.fillRect(-1, -1, 4, 4); });
    black.stretch(0, 0, screen.w, screen.h, curtain);
  }
  if (tall() > 0) drawClock(middle);
  if (board) drawBoard(middle);
  shown += dt;
  const bool words = codepoints(big).size() > 6;
  const double life = words ? 1.9 : 0.95;
  if (shown < life && !after && !board) {
    // Letters cut out of thick board.
    const double size = words ? util::clamp(screen.w * 0.036, 26, 46) : util::clamp(screen.w * 0.13, 70, 170);
    count.w = std::min(1200., screen.w), count.h = size * 1.35;
    count.draw(big + (green ? "!" : "") + T::fixed(size), [&](Canvas& c) {
      c.font = narrow(size, 800);
      c.textAlign = "center";
      const double x = count.w / 2, y = size * 0.95;
      c.save();
      c.s.shadow = "#0b1216a6", c.s.shadowBlur = words ? 6 : 14, c.s.shadowY = words ? 6 : 13;
      c.fillStyle = signs.deep;
      c.fillText(big, x, y);
      c.restore();
      for (int i = words ? 4 : 7; i > 0; i--) {
        c.fillStyle = words ? i > 3 ? signs.deep : i > 1 ? signs.sign : "#e3e9ec" : i > 5 ? signs.deep : i > 2 ? signs.sign : i > 1 ? signs.lit : "#e3e9ec";
        c.fillText(big, x, y + i);
      }
      c.fillStyle = green ? signs.plate : "#ffffff";
      c.fillText(big, x, y);
    });
    const double t = shown / life, in = std::min(1., t / 0.14), out = util::clamp((t - 0.68) / 0.32, 0, 1), grow = 1.5 - 0.5 * (1 - std::pow(1 - in, 3));
    const double y = (words ? std::max(screen.h * 0.21, 30 + tall()) : screen.h * 0.25) + count.h / 2;
    count.stretch(middle - count.w * grow / 2, y - count.h * grow / 2, count.w * grow, count.h * grow, in * (1 - out));
  }
  if (after) drawResult(middle);
}

// ---- The list at a ring --------------------------------------------------------
void Activities::drawBoard(double middle) {
  const double w = std::min(580., screen.w - 32), inner = w - 40 - 24, text = inner - 28 - 30 - 14 - 110;
  Canvas ruler(1, 1);
  ruler.font = "600 14.5px Barlow";
  struct Offer {
    const Event* e;
    std::vector<std::string> lines;
    std::string small;
    double y, h;
    int medal;
  };
  std::vector<Offer> offers;
  double y = 12;
  std::string key = board->name + std::to_string(pick) + "|" + std::to_string(int(w));
  for (const Event* e : board->list) {
    Offer o{e, wrapText(ruler, e->line, text), goalOf(*e), y, 0, 3};
    const auto it = events.best.find(e->id);
    if (it != events.best.end()) {
      const auto& b = it->second;
      o.medal = b.medal;
      const std::string best = b.time ? stopwatch(b.time) : b.place ? ordinal(b.place) : b.score ? std::to_string(b.score) : "";
      if (!best.empty()) o.small += (o.small.empty() ? "" : "  ·  ") + std::string("Best ") + best;
    }
    o.h = 11 + 24 + 3 + 19.6 * double(o.lines.size()) + 5 + (o.small.empty() ? 0 : 17) + 12;
    y += o.h + 11;
    key += e->id + o.small + std::to_string(o.medal);
    offers.push_back(o);
  }
  const double list = y + 1, top = 20 + 20 + 1 + 36 + 13, h = top + list + 15 + 23 + 18, X = middle - w / 2, Y = std::max(24., (screen.h - h) / 2);
  menu.w = w, menu.h = h;
  menu.draw(key, [&](Canvas& c) {
    box(c, 0, 0, w, h, 16, slabPaint(0, h), slabLift);
    c.font = "600 15px Barlow";
    c.fillStyle = INK2;
    c.fillText("Events", 24, 35);
    c.font = narrow(36);
    c.fillStyle = INK;
    c.fillText(board->name, 24, 71, w - 48);
    box(c, 20, top, w - 40, list, 12, "#dce3e7", wellSink);
    for (size_t i = 0; i < offers.size(); i++) {
      const Offer& o = offers[i];
      const double x = 32, y = top + o.y;
      const bool on = int(i) == pick;
      if (on)
        box(c, x, y, inner, o.h, 9, "#ffffff", {{false, 0, 6, 9, 0, "#0b121652"}, {false, 0, 3, 0, 0, signs.deep}, {true, 0, 0, 0, 3, signs.lit}});
      else
        box(c, x, y, inner, o.h, 9, vertical(y, o.h, {{0, "#ffffff"}, {0.7, "#edf1f3"}, {1, "#e1e7ea"}}), keyLift);
      // The number, on a bigger key than usual.
      const double k = y + (o.h - 29) / 2;
      if (on)
        box(c, x + 14, k, 30, 29, 5, vertical(k, 29, {{0, signs.lit}, {0.65, signs.sign}}), {{false, 0, 2, 0, 0, signs.deep}, {true, 0, 1, 0, 0, "#ffffff73"}});
      else
        box(c, x + 14, k, 30, 29, 5, vertical(k, 29, {{0, "#ffffff"}, {0.7, "#edf1f3"}, {1, "#e1e7ea"}}),
            {{false, 0, 3, 3, 0, "#0b121640"}, {false, 0, 2, 0, 0, "#a3afb6"}, {true, 0, 0, 0, 1, "#aeb9bf99"}});
      c.font = "700 16px Barlow";
      c.fillStyle = on ? "#ffffff" : INK;
      c.textAlign = "center";
      c.fillText(std::to_string(i + 1), x + 29, k + 20.3);
      c.textAlign = "start";
      c.fillStyle = INK;
      c.font = narrow(22);
      c.fillText(o.e->title, x + 58, y + 30, text);
      c.font = "600 14.5px Barlow";
      for (size_t n = 0; n < o.lines.size(); n++) c.fillText(o.lines[n], x + 58, y + 52.5 + 19.6 * double(n));
      c.font = "600 13px Barlow";
      c.fillStyle = INK2;
      c.fillText(o.small, x + 58, y + o.h - 16.5, text);
      const bool medal = o.e->kind != Event::ride;
      const double right = x + inner - 14 - (medal ? 34 : 0);
      if (medal) disc(c, right + 11, y + (o.h - 23) / 2, 23, o.medal);
      const std::string pay = reward(*o.e);
      c.font = narrow(20, 800);
      const double wide = c.measureText(pay) + 18;
      plate(c, right - wide, y + (o.h - 29) / 2, wide, 29);
      c.fillStyle = INK;
      c.fillText(pay, right - wide + 9, y + o.h / 2 + 7);
    }
    double x = 24;
    const double foot = h - 18 - 23;
    const auto note = [&](const char* what) {
      c.font = "600 14px Barlow";
      c.fillStyle = INK2;
      c.fillText(what, x, foot + 16.5);
      x += c.measureText(what) + 19;
    };
    x += keycap(c, x, foot, "up") + 7, x += keycap(c, x, foot, "down") + 7, note("Choose");
    x += keycap(c, x, foot, "Enter") + 7, note("Start");
    x += keycap(c, x, foot, "Esc") + 7, note("Leave");
  });
  menu.show(X, Y);
  for (size_t i = 0; i < offers.size(); i++) spots.push_back({X + 32, Y + top + offers[i].y, inner, offers[i].h, int(i)});
}

// ---- The panel with the clock ---------------------------------------------------
void Activities::drawClock(double middle) {
  const Run& run = *events.run;
  const Event& event = *run.event;
  const bool race = event.kind == Event::race, timed = run.stage != Run::strike;
  const std::string line = run.stage == Run::strike ? "Punch " + std::to_string(std::min<size_t>(3, run.swings.size() + 1)) + " of 3" : headline(run);
  const std::string time = timed ? stopwatch(run.stage == Run::find ? run.left : run.time) : "";
  const bool late = run.left < 20;
  std::string away;
  const Events::Player me = hands.me();
  if (race) {
    // Who is right in front, and by how much.
    const Rival* ahead = nullptr;
    for (auto& r : run.rivals)
      if (!r.done && r.s > run.s && (!ahead || r.s < ahead->s)) ahead = &r;
    if (run.stage != Run::count) away = ahead ? ahead->name + "  +" + T::fixed(std::max(0.1, (ahead->s - run.s) / std::max(8., me.v)), 1) + " s" : run.place == 1 ? "Leading" : "";
  } else if (const Checkpoint* gate = run.next(); gate && !run.road) {
    const double far = util::round(plan ? plan->left : distance(*gate, me));
    if (far > 12) away = far >= 1000 ? T::fixed(far / 1000, 1) + " km" : std::to_string(int(far)) + " m";
  }
  const std::string place = race ? std::to_string(run.place ? run.place : int(run.rivals.size()) + 1) : "", of = race ? "/" + std::to_string(run.rivals.size() + 1) : "";
  std::string key = event.id + place + of + "|" + line + "|" + time + "|" + away + (late ? "!" : "") + std::to_string(int(screen.w));
  const bool aims = !race && !run.targets.empty() && timed;
  if (aims)
    for (double t : run.targets) key += T::fixed(t, 1) + (run.time > t ? "x" : "");
  Canvas ruler(1, 1);
  ruler.font = narrow(50, 800);
  const double number = race ? ruler.measureText(place) : 0;
  ruler.font = narrow(24);
  const double box1 = race ? 12 + number + ruler.measureText(of) + 12 : 0;
  ruler.font = narrow(25);
  double what = std::max(190., ruler.measureText(line));
  ruler.font = "600 15px Barlow";
  what = std::max(what, ruler.measureText(away));
  ruler.font = "600 13.5px Barlow";
  double goals = 0;
  if (aims)
    for (double t : run.targets) goals += (goals ? 10 : 0) + 16 + ruler.measureText(stopwatch(t));
  // The width does not change with every tenth of a second.
  ruler.font = narrow(38);
  const double wide = timed ? std::max(goals, ruler.measureText(std::string(time.size() - 4, '0') + "00.0")) : 0;
  const double w = std::max(std::min(430., screen.w * 0.92), 13 + (race ? box1 + 20 : 9) + what + (timed ? 20 + wide : 0) + 20), h = 82;
  clock.w = w, clock.h = h;
  clock.draw(key, [&](Canvas& c) {
    box(c, 0, 0, w, h, 16, slabPaint(0, h), slabLift);
    double x = 22;
    c.fillStyle = INK;
    if (race) {
      box(c, 13, 12, box1, 57, 8, platePaint(12, 57), plateLift());
      c.fillStyle = INK;
      c.font = narrow(50, 800);
      c.fillText(place, 25, 57.5);
      c.font = narrow(24);
      c.fillText(of, 25 + number, 57.5);
      x = 13 + box1 + 20;
    }
    const double rows = 15 + 3 + 26 + (away.empty() ? 0 : 3 + 18), y = (h - rows) / 2 - 0.5;
    c.font = "600 14px Barlow";
    c.fillStyle = INK2;
    c.fillText(event.title, x, y + 12);
    c.font = narrow(25);
    c.fillStyle = INK;
    c.fillText(line, x, y + 40);
    c.font = "600 15px Barlow";
    c.fillText(away, x, y + 61);
    if (!timed) return;
    c.textAlign = "right";
    c.font = narrow(38);
    c.fillStyle = late ? "#d01f2a" : INK;
    c.fillText(time, w - 20, aims ? 45 : 54);
    c.textAlign = "start";
    if (!aims) return;
    static const char* const tones[] = {"#f3bd22", "#c3cdd3", "#cf8147"};
    double at = w - 20 - goals;
    c.font = "600 13.5px Barlow";
    for (size_t i = 0; i < 3; i++) {
      const bool gone = run.time > run.targets[i];
      const std::string t = stopwatch(run.targets[i]);
      c.globalAlpha = gone ? 0.6 : 1;
      box(c, at, 54, 11, 11, 5.5, tones[i], {{true, 0, 1, 0, 0, "#ffffff99"}, {true, 0, -1, 2, 0, "#00000059"}});
      c.fillStyle = gone ? INK2 : INK;
      c.fillText(t, at + 16, 64.5);
      const double long_ = c.measureText(t);
      if (gone) c.fillRect(at + 16, 59.5, long_, 1.3);
      at += 26 + long_;
    }
    c.globalAlpha = 1;
  });
  const double gap = util::clamp(screen.w * 0.019, 14, 30);
  clock.show(middle - w / 2, gap);
  keys.w = 240;
  double end = 0;
  keys.draw("", [&](Canvas& c) {
    const auto lay = [&](bool paint) {
      double x = 7;
      for (auto [k, what] : {std::pair{"R", "Restart"}, {"Backspace", "Leave"}}) {
        if (paint)
          x += keycap(c, x, 5, k) + 7;
        else
          c.font = "700 13px Barlow", x += std::max(24., c.measureText(k) + 14) + 7;
        c.font = "600 13.5px Barlow";
        c.fillStyle = INK;
        if (paint) c.fillText(what, x, 21);
        x += c.measureText(what) + 10;
      }
      return x + 1;
    };
    end = lay(false);
    box(c, 0, 0, end, 34, 11, slabPaint(0, 34), slabSmall);
    lay(true);
    keysWide = end;
  });
  keys.show(middle - keysWide / 2, gap + h + 14);
}

// ---- How it went ----------------------------------------------------------------
void Activities::drawResult(double middle) {
  const Run& run = *events.run;
  const Event& event = *run.event;
  const auto& result = run.result;
  const bool medal = result.medal < 3, fresh = result.record && result.won;
  const std::string head = util::upper(medal ? MEDALS[result.medal] : result.won ? "No medal" : result.reason);
  std::vector<std::pair<std::string, std::string>> rows;
  if (event.kind == Event::race && result.won) rows.push_back({"Finished", ordinal(result.place)});
  if (event.kind == Event::strike)
    rows.push_back({"Best punch", std::to_string(run.score)});
  else if (result.won)
    rows.push_back({"Time", stopwatch(result.time)});
  if (event.kind == Event::slalom && result.won) rows.push_back({"Cones hit", std::to_string(run.hits)});
  if ((event.kind == Event::fare || event.kind == Event::order) && result.won) rows.push_back({"Bumps", std::to_string(run.bumps)});
  if (!run.targets.empty() && result.won && result.medal && event.kind != Event::race) {
    const int aim = result.medal - 1;
    std::string name = MEDALS[aim];
    name[0] = char(std::toupper(name[0]));
    rows.push_back({name + " at", stopwatch(run.targets[size_t(aim)])});
  }
  if (result.pay) rows.push_back({"Paid", world->money + std::to_string(result.pay)});
  const double w = std::min(400., screen.w - 32), title = 24 + 20 + 53, badge = fresh ? 32 : 0,
               table = rows.empty() ? 0 : 25 + 23 * double(rows.size()) + 9 * (double(rows.size()) - 1);
  const double buttons = title + badge + (table ? 16 + table + 20 : 20), h = buttons + 43 + 24, half = (w - 52 - 12) / 2;
  std::string key = event.id + head + std::to_string(medal) + std::to_string(fresh);
  for (auto& [a, b] : rows) key += a + b;
  card.w = w, card.h = h;
  card.draw(key, [&](Canvas& c) {
    box(c, 0, 0, w, h, 16, slabPaint(0, h), slabLift);
    if (medal) disc(c, w - 26 - 62, 26, 62, result.medal);
    c.font = "600 16px Barlow";
    c.fillStyle = INK2;
    c.fillText(event.title, 26, 40);
    c.font = narrow(54, 800);
    c.fillStyle = INK;
    c.fillText(head, 26, 90, w - 52 - (medal ? 70 : 0));
    if (fresh) {
      c.font = narrow(17, 800);
      const double wide = c.measureText("New best") + 18;
      plate(c, 26, title + 6, wide, 26);
      c.fillStyle = INK;
      c.fillText("New best", 35, title + 24.5);
    }
    if (table) {
      const double top = title + badge + 16;
      box(c, 26, top, w - 52, table, 11, "#dce3e7", wellSink);
      for (size_t i = 0; i < rows.size(); i++) {
        const double y = top + 13 + 32 * double(i) + 17;
        c.font = "600 17px Barlow";
        c.fillStyle = INK;
        c.fillText(rows[i].first, 41, y);
        c.font = narrow(22);
        c.textAlign = "right";
        c.fillText(rows[i].second, w - 41, y + 1);
        c.textAlign = "start";
      }
    }
    const auto button = [&](double x, const char* k, const char* what, bool main) {
      box(c, x, buttons, half, 41, 9,
          main ? vertical(buttons, 41, {{0, signs.lit}, {0.65, signs.sign}}) : vertical(buttons, 41, {{0, "#ffffff"}, {0.7, "#edf1f3"}, {1, "#e1e7ea"}}),
          main ? mainLift() : keyLift);
      c.font = "700 15px Barlow";
      const double wide = 24 + 9 + c.measureText(what), at = x + (half - wide) / 2;
      keycap(c, at, buttons + 9, k, main);
      c.font = "700 15px Barlow";
      c.fillStyle = main ? "#ffffff" : INK;
      c.fillText(what, at + 33, buttons + 26);
    };
    button(26, "R", "Again", false);
    button(26 + half + 12, "F", "Carry on", true);
  });
  const double in = 1 - std::pow(1 - std::min(1., *after / 0.32), 3), X = middle - w / 2, Y = screen.h * 0.17 + 26 * (1 - in);
  card.show(X, Y, in);
  spots.push_back({X + 26, Y + buttons, half, 43, -1});
  spots.push_back({X + 26 + half + 12, Y + buttons, half, 43, -2});
}
