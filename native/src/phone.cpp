#include "phone.hpp"
#include "houses.hpp"
#include "hud.hpp"
#include "intent.hpp"
#include "microphone.hpp"
#include "mode.hpp"
#include "sites.hpp"
#include "voices.hpp"
#include "world.hpp"
#include <cstdio>
#include <utility>

static constexpr const char *INK = Phone::INK, *INK2 = Phone::INK2;
static std::string cashOf(double n) { return world->money + util::thousands(n); }

void disc(Canvas& c, double x, double y, double d, int medal); // in scoreboard.cpp
// ---- Drawing ----------------------------------------------------------------------
// Two colours mixed, `t` of the way to the second.
static Paint mixed(const char* a, const char* b, double t) {
  Paint p(a);
  const Paint q(b);
  for (int i = 0; i < 4; i++) p.c[i] = util::lerp(p.c[i], q.c[i], t);
  return p;
}
static std::string hex(const Paint& p) {
  char s[10];
  std::snprintf(s, sizeof s, "#%02x%02x%02x", int(p.c[0] * 255 + 0.5), int(p.c[1] * 255 + 0.5), int(p.c[2] * 255 + 0.5));
  return s;
}
// The little pictures are lines on a field of 24 by 24, as in an SVG file.
static void picture(Canvas& c, double x, double y, double size, const char* path, const char* color, double width = 2) {
  c.save();
  c.translate(x, y);
  c.scale(size / 24, size / 24);
  c.s.roundCap = c.s.roundJoin = true;
  c.strokeStyle = color;
  c.lineWidth = width;
  c.beginPath();
  double at[2] = {0, 0}, from[2] = {0, 0};
  char what = 'M';
  for (const char* s = path; *s;) {
    if (*s == ' ' || *s == ',') {
      s++;
      continue;
    }
    if (std::isalpha((unsigned char)*s)) {
      what = *s++;
      if (what == 'z') c.closePath(), at[0] = from[0], at[1] = from[1];
      continue;
    }
    char* end;
    const double a = std::strtod(s, &end);
    s = end;
    const bool rel = std::islower((unsigned char)what);
    if (what == 'h' || what == 'H')
      at[0] = a + (rel ? at[0] : 0);
    else if (what == 'v' || what == 'V')
      at[1] = a + (rel ? at[1] : 0);
    else {
      while (*s == ' ' || *s == ',') s++;
      const double b = std::strtod(s, &end);
      s = end;
      at[0] = a + (rel ? at[0] : 0), at[1] = b + (rel ? at[1] : 0);
      if (what == 'M' || what == 'm') {
        c.moveTo(from[0] = at[0], from[1] = at[1]);
        what = what == 'M' ? 'L' : 'l';
        continue;
      }
    }
    c.lineTo(at[0], at[1]);
  }
  c.stroke();
  c.restore();
}
void Orb::draw(double x, double y, double size, double alpha) {
  for (Piece* p : {&base, &swirl, &shine}) p->w = p->h = size;
  const std::string key = std::to_string(size);
  base.draw(key, [&](Canvas& c) { box(c, 0, 0, size, size, size / 2, "#fff8ec", {{false, 0, 3, 5, 0, "#0b12164d"}, {false, 0, 0, 0, 1, "#0b121626"}}); });
  swirl.draw(key, [&](Canvas& c) {
    static const Paint colors[] = {"#ff9fb6", "#ffcf87", "#f6f59a", "#a5f0bb", "#93dcff", "#b9a6ff", "#ff9ce0", "#ff9fb6"};
    const double r = c.width / 2.;
    for (int j = 0; j < c.height; j++)
      for (int i = 0; i < c.width; i++) {
        const double dx = i + 0.5 - r, dy = j + 0.5 - r, in = util::clamp(r - std::hypot(dx, dy), 0, 1), a = util::mod(std::atan2(dx, -dy) / (2 * PI) + 1, 1) * 7;
        const int n = std::min(6, int(a));
        uint8_t* p = &c.pixels[size_t(j * c.width + i) * 4];
        for (int q = 0; q < 3; q++) p[q] = uint8_t(util::lerp(colors[n].c[q], colors[n + 1].c[q], a - n) * 255);
        p[3] = uint8_t(in * 255);
      }
  });
  shine.draw(key, [&](Canvas& c) {
    auto glow = [&](double u, double v, std::initializer_list<std::pair<double, const char*>> stops) {
      Paint p = Canvas::createRadialGradient(u * size, v * size, 0, u * size, v * size, size * 0.75);
      for (auto& [at, color] : stops) p.addColorStop(at, color);
      c.fillStyle = p;
      c.beginPath();
      c.arc(size / 2, size / 2, size / 2, 0, 2 * PI);
      c.fill();
    };
    glow(0.46, 0.44, {{0, "#fffaf1"}, {0.12, "#fffaf1"}, {0.34, "#fffaf1b8"}, {0.62, "#fffaf100"}, {1, "#fffaf100"}});
    glow(0.34, 0.26, {{0, "#ffffff"}, {0.09, "#ffffff"}, {0.26, "#ffffff00"}, {1, "#ffffff00"}});
  });
  base.show(x, y, alpha);
  swirl.show(x, y, alpha, turn + 0.0001, size / 2, size / 2);
  shine.show(x, y, alpha);
}

Phone::Phone(Ara& ara, Ledger& ledger, const std::vector<Door>& doors, Hands h) : ara(ara), ledger(ledger), doors(doors), hands(std::move(h)) {}
void Phone::talk() {
  if (microphone.asking()) return microphone.finish();
  voices.quiet("nova");
  microphone.ask([this](const std::string& said) { ara.submit(said, true); });
}
void Phone::show(const std::string& name) {
  if (name != "nova" && microphone.asking()) microphone.stop();
  open = true;
  if (page != name) scroll = 0;
  page = name;
  places = false;
  typing = name == "nova";
  if (name == "texts") unread = false;
  if (name == "events") outings = hands.events();
  if (typing) ara.unread = false, ara.silence(), scroll = 1e9;
  last = -1, drawn = -1;
  version++;
}
void Phone::hide() {
  open = typing = false;
  if (microphone.asking()) microphone.stop();
  spots.clear(), pins.clear();
}
double Phone::width() const {
  const double gap = util::clamp(screen.w * 0.019, 14, 30);
  return std::min({346., screen.w * 0.93, (screen.h - 2 * gap - 76) * 0.52});
}
std::string Phone::font(int weight, double size, bool narrow) const {
  return std::to_string(weight) + " " + T::fixed(size * em) + "px " + (narrow ? "\"Barlow Condensed\"" : "Barlow");
}
void Phone::button(Canvas& c, double x, double y, double w, double h, double r, int look) {
  if (look == 1)
    box(c, x, y, w, h, r, vertical(y, h, {{0, signs.lit}, {0.65, signs.sign}}), mainLift());
  else if (look == 2)
    box(c, x, y, w, h, r, platePaint(y, h), plateLift());
  else
    box(c, x, y, w, h, r, vertical(y, h, {{0, "#ffffff"}, {0.7, "#edf1f3"}, {1, "#e1e7ea"}}), keyLift);
}
// Money on a number plate, up against `right`. Returns how wide it is.
double Phone::plate(Canvas& c, double right, double middle, const std::string& text, double size) {
  c.font = font(800, size, true);
  const double s = size * em, wide = c.measureText(text) + 0.84 * s, high = 1.3 * s;
  box(c, right - wide, middle - high / 2, wide, high, 0.25 * s, platePaint(middle - high / 2, high), plateLift());
  c.fillStyle = INK;
  c.fillText(text, right - wide + 0.42 * s, middle + 0.34 * s);
  return wide;
}
double Phone::row(Canvas& c, double y, const Row& r, bool receipt) {
  const double x = w * 0.06, wide = w * 0.88, high = (receipt ? 2.95 : r.detail.empty() ? 2.9 : 4.15) * em;
  if (receipt)
    box(c, x, y, wide, high, 0.8 * em, "#ffffffb8", {{true, 0, 0, 0, 1, "#0b121617"}});
  else if (r.off)
    box(c, x, y, wide, high, 0.8 * em, "#dce3e7", {{true, 0, 0, 0, 1, "#0b12161f"}});
  else
    button(c, x, y, wide, high, 0.8 * em, r.chosen ? 1 : 0);
  const double used = r.price.empty() ? 0 : plate(c, x + wide - 0.95 * em, y + high / 2, r.price, 1.2);
  const double room = wide - used - 2.6 * em;
  c.fillStyle = r.chosen ? "#ffffff" : r.off ? INK2 : INK;
  c.font = font(600, receipt ? 1 : 1.05);
  c.fillText(r.name, x + 0.95 * em, y + (r.detail.empty() ? high / 2 + 0.36 * em : 1.75 * em), room);
  if (!r.detail.empty()) {
    c.font = font(600, 0.95);
    c.fillStyle = r.chosen ? "#e2f3eb" : INK2;
    c.fillText(r.detail, x + 0.95 * em, y + 3.1 * em, room);
  }
  if (r.run && !r.off) press(x, y, wide, high, r.run);
  return y + high + 0.8 * em;
}

// ---- Pages ------------------------------------------------------------------------
void Phone::home(Canvas& c, const View& now) {
  const double left = w * 0.06, wide = w * 0.88;
  double y = 0.2 * em;
  c.fillStyle = INK;
  c.font = font(700, 4.6, true);
  c.fillText(now.time, left, y + 3.5 * em);
  const double clock = c.measureText(now.time);
  c.font = font(600, 1.05);
  c.fillStyle = INK2;
  c.fillText(now.sky, left + clock + 0.8 * em, y + 3.4 * em);
  y += 5.1 * em;
  // The balance.
  const double card = 8.1 * em;
  button(c, left, y, wide, card, em, 1);
  c.fillStyle = "#ffffff";
  c.font = font(600, 1);
  c.fillText("Available balance", left + 1.2 * em, y + 1.95 * em);
  c.font = font(800, 2.3, true);
  const std::string money = cashOf(ledger.cash);
  const double plateW = c.measureText(money) + 1.45 * em;
  box(c, left + 1.2 * em, y + 2.65 * em, plateW, 2.9 * em, 0.4 * em, platePaint(y + 2.65 * em, 2.9 * em), plateLift());
  c.fillStyle = INK;
  c.fillText(money, left + 1.92 * em, y + 4.95 * em);
  c.font = font(600, 1);
  c.fillStyle = "#ffffff";
  const Business* work = ledger.job < 0 ? nullptr : &businesses[size_t(ledger.job)];
  c.fillText(criminal ? "Wanted by the police"
             : onDuty ? "On duty · " + std::to_string(ledger.duty.arrests) + (ledger.duty.arrests == 1 ? " arrest" : " arrests")
             : work   ? work->role + " · " + work->name
                      : "Explore jobs nearby",
             left + 1.2 * em, y + 7 * em, wide - 2.4 * em);
  press(left, y, wide, card, [this] { show("wallet"); });
  y += card + 1.4 * em;
  struct App {
    const char *page, *name, *color, *ink;
    std::vector<const char*> lines;
  };
  std::vector<App> apps{{"events", "Events", "#8a5226", "#ffffff", {"M5 22V3M5 4h14l-3 4.5 3 4.5H5"}},
                        {"maps", "Maps", "#1668c4", "#ffffff", {"M3 5l6-2 6 2 6-2v16l-6 2-6-2-6 2zM9 3v16m6-14v16"}}};
  apps.push_back({"jobs", onDuty ? "Duty" : criminal ? "Scores" : "Jobs", "#ffbf14", INK, {"M4 7H20L22 9V19L20 21H4L2 19V9zM8 7V4h8v3M2 12l10 2 10-2M12 12v4"}});
  apps.push_back({"news", "News", "#d32a26", "#ffffff", {"M3 5h15v14H5a2 2 0 0 1-2-2zM18 9h3v8a2 2 0 0 1-3 2M6.5 8.5h8v4h-8zM6.5 15.5h8"}});
  apps.push_back({"wallet", "Wallet", "#0b8259", "#ffffff", {"M4 4H20L22 6V18L20 20H4L2 18V6zM2 9h20M6 15h6"}});
  apps.push_back({"cars", "Cars", "#edf1f3", INK, {"M3 17v-5l2.5-5.5h13L21 12v5zM3 12h18M5 17v2.5M19 17v2.5M6.5 14.6h2M15.5 14.6h2"}});
  apps.push_back({"homes", "Homes", "#5a6970", "#ffffff", {"M3 11l9-7 9 7M5 9.5V20h5v-6h4v6h5V9.5"}});
  apps.push_back({"texts", "Texts", "#1f9d53", "#ffffff", {"M4 5H20L22 7V16L20 18H9L4 21V18L2 16V7z"}});
  const double each = wide / 4, size = 4.2 * em;
  for (size_t i = 0; i < apps.size(); i++) {
    const App& a = apps[i];
    if (i && i % 4 == 0) y += size + 3.1 * em;
    const double u = left + each * (double(i % 4) + 0.5) - size / 2;
    const std::string top = hex(mixed(a.color, "#ffffff", 0.3)), side = hex(mixed(a.color, "#000000", 0.38));
    box(c, u, y, size, size, 1.05 * em, vertical(y, size, {{0, top.c_str()}, {0.62, a.color}}),
        {{false, 0, 5, 7, 0, "#0b121652"}, {false, 0, 3, 0, 0, side.c_str()}, {true, 0, 0, 0, 1, "#0000001f"}, {true, 0, 1.5, 0, 0, "#ffffff8c"}});
    for (auto* l : a.lines) picture(c, u + em, y + em, size - 2 * em, l, a.ink);
    c.font = font(600, 1);
    c.fillStyle = INK;
    c.textAlign = "center";
    c.fillText(a.name, u + size / 2, y + size + 1.6 * em);
    c.textAlign = "start";
    if (page == "home" && ((std::string(a.page) == "texts" && unread) || (std::string(a.page) == "news" && headline)))
      box(c, u + size - 0.75 * em, y - 0.3 * em, 1.1 * em, 1.1 * em, 0.55 * em, "#d8281f", {{false, 0, 0, 0, 2, "#ffffff"}});
    press(u, y, size, size + 2 * em, [this, page = std::string(a.page)] { show(page); });
  }
  const double high = 3.2 * em;
  y = tall() - high - 1.1 * em;
  button(c, left, y, wide, high, 0.8 * em, 0);
  c.fillStyle = INK;
  c.font = font(600, 1.05);
  c.fillText("Ask Ara", left + 3.4 * em, y + 2 * em);
  c.fillStyle = INK2;
  c.font = font(600, 1.5);
  c.fillText("›", left + wide - 1.6 * em, y + 2.1 * em);
  press(left, y, wide, high, [this] { show("nova"); });
}
static double paragraph(Canvas& c, const std::string& text, double x, double y, double wide, double lead) {
  for (auto& l : wrapText(c, text, wide)) c.fillText(l, x, y += lead);
  return y;
}
void Phone::jobs(Canvas& c) {
  const double left = w * 0.06, wide = w * 0.88;
  double y = 0.9 * em - scroll;
  auto title = [&](const std::string& s) {
    c.font = font(700, 1.7, true);
    c.fillStyle = INK;
    c.fillText(s, left, y + 1.35 * em);
    y += 1.75 * em;
  };
  auto text = [&](const std::string& s) {
    c.font = font(600, 1);
    c.fillStyle = INK2;
    y = paragraph(c, s, left, y, wide, 1.35 * em) + 1.2 * em;
  };
  if (onDuty) {
    const auto& d = ledger.duty;
    title("Your shift");
    text(std::to_string(d.arrests) + " arrested · " + std::to_string(d.tickets) + " ticketed · " + std::to_string(d.warnings) + " warned · " + std::to_string(d.escaped) +
         " got away · " + std::to_string(d.complaints) + (d.complaints == 1 ? " complaint" : " complaints"));
    for (auto& r : hands.duty()) y = row(c, y, r);
  } else if (criminal) {
    title("Worth a visit");
    text("Everything in the bag is yours once the police have lost you. Every police car knows the mask.");
    for (auto& r : hands.scores()) y = row(c, y, r);
  } else {
    title(ledger.job < 0 ? "Open shifts" : "Your shift");
    text("Choose a job to travel there. Press F at the door, then at the counter. Fill three requests to get paid.");
    for (int i = 0; i < int(businesses.size()); i++) {
      if (ledger.job >= 0 && ledger.job != i) continue;
      const Business& b = businesses[size_t(i)];
      const bool mine = ledger.job == i;
      y = row(c, y,
              {b.role, b.name + (mine ? " · Directions" : ""), cashOf(b.pay),
               [this, i, mine] {
                 hide();
                 mine ? hands.travel(i) : hands.accept(i);
               },
               mine});
    }
    if (ledger.job >= 0) {
      button(c, left, y, wide, 2.8 * em, 0.8 * em, 0);
      c.font = font(600, 1);
      c.fillStyle = "#c3261d";
      c.textAlign = "center";
      c.fillText("Leave shift", left + wide / 2, y + 1.75 * em);
      c.textAlign = "start";
      press(left, y, wide, 2.8 * em, [this] { ledger.cancel(), show("jobs"); });
      y += 3.6 * em;
    }
  }
  most = std::max(0., y + scroll - tall() + 0.4 * em);
}
void Phone::wallet(Canvas& c) {
  const double left = w * 0.06, wide = w * 0.88;
  double y = 0.4 * em - scroll;
  button(c, left, y, wide, 8.1 * em, em, 1);
  c.fillStyle = "#ffffff";
  c.font = font(600, 1);
  c.fillText(std::string(world->city) + " · City account", left + 1.2 * em, y + 1.95 * em, wide - 2.4 * em);
  c.fillText(std::to_string(ledger.shifts) + " shifts · " + std::to_string(ledger.tickets) + " tickets", left + 1.2 * em, y + 7 * em);
  c.font = font(800, 2.3, true);
  const std::string money = cashOf(ledger.cash);
  const double plateW = c.measureText(money) + 1.45 * em;
  box(c, left + 1.2 * em, y + 2.65 * em, plateW, 2.9 * em, 0.4 * em, platePaint(y + 2.65 * em, 2.9 * em), plateLift());
  c.fillStyle = INK;
  c.fillText(money, left + 1.92 * em, y + 4.95 * em);
  y += 9.5 * em;
  c.font = font(700, 1.7, true);
  c.fillText("Recent activity", left, y + 1.35 * em);
  y += 2.2 * em;
  if (ledger.history.empty()) {
    c.font = font(600, 1);
    c.fillStyle = INK2;
    y = paragraph(c, "Nothing yet. What you earn and what you pay shows up here.", left, y, wide, 1.35 * em) + 1.2 * em;
  }
  for (auto& h : ledger.history) y = row(c, y, {h.title, "", (h.amount < 0 ? "−" : "+") + cashOf(std::abs(h.amount)), {}, false}, true);
  most = std::max(0., y + scroll - tall() + 0.4 * em);
}
// Houses for sale in Kingston, and the ones you already own. Buying one makes it
// home and the car drives you straight there.
void Phone::homes(Canvas& c) {
  const double left = w * 0.06, wide = w * 0.88;
  double y = 0.4 * em - scroll;
  auto title = [&](const std::string& s) {
    c.font = font(700, 1.7, true);
    c.fillStyle = INK;
    c.fillText(s, left, y + 1.35 * em);
    y += 2.2 * em;
  };
  auto text = [&](const std::string& s) {
    c.font = font(600, 1);
    c.fillStyle = INK2;
    y = paragraph(c, s, left, y, wide, 1.35 * em) + 1.2 * em;
  };
  if (region != Region::uk) return text("Kingston Homes only sells houses in Kingston upon Thames. Fly home to buy one.");
  const auto rooms = [](const House& h) { return h.hood + " · " + std::to_string(h.bedrooms) + " bedrooms"; };
  const House* now = houseById(ledger.home);
  button(c, left, y, wide, 7.3 * em, em, 1);
  c.fillStyle = "#ffffff";
  c.font = font(600, 1);
  c.fillText("You live at", left + 1.2 * em, y + 1.95 * em);
  c.fillText(now ? rooms(*now) : "Pick one below", left + 1.2 * em, y + 6.1 * em, wide - 2.4 * em);
  c.font = font(800, 1.9, true);
  c.fillText(now ? now->address : "No house yet", left + 1.2 * em, y + 4.35 * em, wide - 2.4 * em);
  y += 8.3 * em;
  if (now)
    y = row(c, y,
            {"Take me home", "", "",
             [this] {
               hide();
               hands.travel(HOME);
             },
             true});
  auto go = [this] {
    hide();
    hands.home();
  };
  if (ledger.houses.size() > 1) {
    title("Your houses");
    for (auto& id : ledger.houses)
      if (const House* h = houseById(id)) {
        const bool here = id == ledger.home;
        y = row(c, y, {h->address, h->hood + (here ? " · You live here" : " · Move in"), here ? "Home" : "Go", [this, id, go] { ledger.live(id), go(); }, here});
      }
  }
  y += 0.3 * em;
  title("For sale");
  text("Elmwood has family houses with gardens, south of the airport. Coombe Hill has big detached houses up north. Buy one and the car takes you there.");
  for (const House* h : housesForSale()) {
    const bool mine = util::has(ledger.houses, h->id);
    const double lacks = h->price - ledger.cash;
    y = row(c, y,
            {h->address,
             rooms(*h) + (mine        ? " · Yours"
                          : lacks > 0 ? " · " + cashOf(lacks) + " short"
                                      : ""),
             mine ? "Yours" : cashOf(h->price),
             [this, mine, id = h->id, go] {
               if (mine)
                 ledger.live(id);
               else if (!hands.buy(id))
                 return show("homes");
               go();
             },
             mine, !mine && lacks > 0});
  }
  most = std::max(0., y + scroll - tall() + 0.4 * em);
}
void Phone::events(Canvas& c) {
  const double left = w * 0.06, wide = w * 0.88;
  double y = 0.2 * em - scroll;
  c.font = font(600, 1);
  c.fillStyle = INK2;
  y = paragraph(c, outings.intro, left, y, wide, 1.35 * em) + 1.2 * em;
  for (auto& o : outings.list) {
    const double high = (2.75 + 1.3 * double(o.lines.size())) * em, d = 1.15 * em, each = d + 0.45 * em;
    button(c, left, y, wide, high, 0.8 * em, 0);
    c.font = font(700, 1.2, true);
    c.fillStyle = INK;
    const std::string far = meters(o.away);
    double right = left + wide - 0.95 * em - c.measureText(far);
    c.fillText(far, right, y + high / 2 + 0.42 * em);
    right -= 0.8 * em + (o.medals.empty() ? 0 : each * double(o.medals.size()) - 0.45 * em);
    for (size_t i = 0; i < o.medals.size(); i++) disc(c, right + each * double(i), y + (high - d) / 2, d, o.medals[i]);
    const double room = right - left - 1.7 * em;
    c.font = font(600, 1.05);
    c.fillStyle = INK;
    c.fillText(o.name, left + 0.95 * em, y + 1.75 * em, room);
    c.font = font(600, 0.95);
    c.fillStyle = INK2;
    for (size_t i = 0; i < o.lines.size(); i++) c.fillText(o.lines[i], left + 0.95 * em, y + (3.1 + 1.3 * double(i)) * em, room);
    press(left, y, wide, high, [this, name = o.name] {
      hide();
      Order o;
      o.mode = "Navigate", o.destination = name;
      hands.act(o);
    });
    y += high + 0.8 * em;
  }
  most = std::max(0., y + scroll - tall() + 0.4 * em);
}
// One car: what it is, its colours and the button that brings it round.
double Phone::car(Canvas& c, double top, const Model& m) {
  const bool mine = util::has(ledger.cars, m.id), current = ledger.drives == m.id;
  // Laid out for a phone of full size, and drawn as small as this one is.
  const double k = em / 14.9, y = top / k, left = w * 0.06 / k, wide = w * 0.88 / k, in = left + 13, room = wide - 26;
  // As many colours in a row as there is room for.
  const int across = std::max(1, int((room + 11) / 44)), rows = (int(m.colors.size()) + across - 1) / across;
  const double high = mine ? 213 + 49 * rows : 216;
  const double next = top + (high + 14) * k;
  if (top > tall() + 20 || next < -20) return next;
  auto tap = [&](double a, double b, double e, double f, std::function<void()> run) { press(a * k, b * k, e * k, f * k, std::move(run)); };
  c.save();
  c.scale(k, k);
  button(c, left, y, wide, high, 13, 0);
  const std::string state = current ? "Driving" : mine ? "Yours" : cashOf(m.price);
  c.font = "800 20px \"Barlow Condensed\"";
  const double tag = c.measureText(state) + 16;
  if (mine)
    box(c, left + wide - 13 - tag, y + 14, tag, 27, 5, vertical(y + 14, 27, {{0, signs.lit}, {0.65, signs.sign}}),
        {{false, 0, 2, 0, 0, signs.deep}, {true, 0, 1, 0, 0, "#ffffff73"}});
  else
    box(c, left + wide - 13 - tag, y + 14, tag, 27, 5, platePaint(y + 14, 27), plateLift());
  c.fillStyle = mine ? "#ffffff" : INK;
  c.fillText(state, left + wide - 5 - tag, y + 34.5);
  c.fillStyle = INK;
  c.font = "700 25px \"Barlow Condensed\"";
  c.fillText(m.name, in, y + 34, room - tag - 10);
  c.font = "600 14px Barlow";
  c.fillStyle = INK2;
  c.fillText(m.kind, in, y + 53);
  const std::pair<const char*, double> bars[] = {{"Speed", m.top / 302}, {"Power", m.go / 1.6}, {"Grip", m.grip / 1.45}, {"Armour", 0.36 / m.soft}};
  for (int i = 0; i < 4; i++) {
    const double bw = (room - 16) / 2, bx = in + (i % 2) * (bw + 16), by = y + 80 + (i / 2) * 36, full = bw * std::min(1., bars[i].second);
    c.font = "600 13px Barlow";
    c.fillStyle = INK2;
    c.fillText(bars[i].first, bx, by);
    box(c, bx, by + 7, bw, 8, 4, "#dce3e7", {{false, 0, 1, 0, 0, "#ffffff"}, {true, 0, 1, 3, 0, "#0b12164d"}});
    box(c, bx, by + 7, full, 8, 4, signs.lit, {{true, 0, 1, 2, 0, "#0b121633"}});
  }
  double at = y + 146;
  if (mine) {
    const int now = ledger.color(m.id);
    for (size_t i = 0; i < m.colors.size(); i++) {
      const double cx = in + 3 + (int(i) % across) * 44;
      if (i && int(i) % across == 0) at += 45;
      const Paint paint(m.colors[i].color);
      if (m.colors[i].color == now) box(c, cx - 5, at - 5, 43, 43, 21.5, "#0000", {{true, 0, 0, 0, 3, INK}});
      box(c, cx, at, 33, 33, 16.5, paint, {{false, 0, 3, 4, 0, "#0b121666"}, {true, 0, 0, 0, 1, "#00000033"}, {true, 0, -5, 7, -2, "#00000066"}, {true, 0, 5, 6, -2, "#ffffff80"}});
      tap(cx, at, 33, 33, [this, id = m.id, i] { hands.paint(id, int(i)), version++; });
    }
    at += 53;
  }
  const std::string label = mine ? current ? "You are driving it" : "Drive this one" : "See it at Legends Motors";
  button(c, in, at, room, 43, 11, current || !mine ? 0 : 1);
  c.font = "600 15px Barlow";
  c.fillStyle = current ? "#8b979e" : mine ? "#ffffff" : INK;
  c.textAlign = "center";
  c.fillText(label, in + room / 2, at + 26.5);
  c.textAlign = "start";
  if (!current)
    tap(in, at, room, 43, [this, id = m.id, mine] {
      if (!mine) {
        hide();
        return hands.travel(DEALER);
      }
      if (hands.swap(id)) hide();
    });
  c.restore();
  return next;
}
void Phone::cars(Canvas& c) {
  double y = 0.2 * em - scroll;
  c.font = font(600, 1);
  c.fillStyle = INK2;
  if (onDuty) {
    paragraph(c, "On duty you drive the Interceptor. It belongs to the station, so it is not for sale and neither is anything else.", w * 0.06, y, w * 0.88, 1.35 * em);
    most = 0;
    return;
  }
  y = paragraph(c, "Your cars come to wherever you are. New ones are at Legends Motors.", w * 0.06, y, w * 0.88, 1.35 * em) + 1.1 * em;
  auto rank = [&](const Model& m) { return ledger.drives == m.id ? 0 : util::has(ledger.cars, m.id) ? 1 : 2; };
  for (int r = 0; r < 3; r++)
    for (auto& m : models)
      if (rank(m) == r) y = car(c, y, m);
  most = std::max(0., y + scroll - tall() + 0.2 * em);
}
void Phone::bubble(Canvas& c, double x, double y, double bw, double tall, double size, bool mine) {
  const double r = size, small = 0.25 * size;
  auto shape = [&](double grow, double down) {
    const double a = x - grow, b = y - grow + down, e = x + bw + grow, f = y + tall + grow + down, l = mine ? r : small, q = mine ? small : r;
    c.beginPath();
    c.moveTo(a + r, b);
    c.arcTo(e, b, e, f, r);
    c.arcTo(e, f, a, f, q);
    c.arcTo(a, f, a, b, l);
    c.arcTo(a, b, e, b, r);
    c.closePath();
  };
  c.save();
  c.s.shadow = mine ? "#0b121640" : "#0b121633";
  c.s.shadowBlur = 3, c.s.shadowY = 2;
  c.fillStyle = mine ? vertical(y, tall, {{0, "#3b82f6"}, {1, "#1b62dc"}}) : Paint("#ffffff");
  shape(0, 0);
  c.fill();
  c.restore();
  if (mine) return;
  c.strokeStyle = "#0b12161a";
  c.lineWidth = 1;
  shape(-0.5, 0);
  c.stroke();
}
void Phone::chat(Canvas& c) {
  const double left = w * 0.06, wide = w * 0.88, size = 0.97 * em, lead = size * 1.38, pad = 0.85 * size, room = tall() - 4 * em;
  c.font = font(600, 0.97);
  // From the top down, and then as far up as it takes to see the last one.
  std::vector<std::vector<std::string>> lines;
  double all = 0.4 * em;
  auto high = [&](size_t i) { return ara.chat[i]->kind < Ara::Message::suggestion ? double(std::max<size_t>(1, lines[i].size())) * lead + 1.24 * size : 1.35 * em + 1.2 * em; };
  auto below = [&](size_t i) { return ara.chat[i]->kind < Ara::Message::suggestion ? 0.6 * em : 0.85 * em; };
  for (size_t i = 0; i < ara.chat.size(); i++) {
    lines.push_back(wrapText(c, ara.chat[i]->text, wide * 0.88 - 2 * pad));
    all += high(i) + below(i);
  }
  most = std::max(0., all - room);
  scroll = util::clamp(scroll, 0, most);
  double y = 0.4 * em - scroll;
  for (size_t i = 0; i < ara.chat.size(); i++) {
    const auto& m = *ara.chat[i];
    const double tall = high(i);
    if (y + tall > -10 && y < room + 10) {
      double widest = m.typing ? 0.9 * em : 0;
      for (size_t n = 0; n < lines[i].size(); n++) widest = std::max(widest, c.measureText(lines[i][n]) + (m.typing && n + 1 == lines[i].size() ? 0.9 * em : 0));
      if (m.kind >= Ara::Message::suggestion) {
        c.font = font(600, 1);
        const double bw = std::min(wide, c.measureText(m.text) + 1.9 * em);
        button(c, left, y, bw, tall, 0.8 * em, m.kind == Ara::Message::proposal ? 2 : 0);
        c.fillStyle = INK;
        c.fillText(m.text, left + 0.95 * em, y + tall / 2 + 0.36 * em, wide - 1.9 * em);
        press(left, y, bw, tall, m.run);
        c.font = font(600, 0.97);
      } else {
        const bool mine = m.kind == Ara::Message::mine;
        const double bw = widest + 2 * pad, x = mine ? left + wide - bw : left;
        bubble(c, x, y, bw, tall, size, mine);
        c.fillStyle = mine ? "#ffffff" : INK;
        for (size_t n = 0; n < lines[i].size(); n++) c.fillText(lines[i][n], x + pad, y + 0.62 * size + (double(n) + 0.74) * lead);
        if (m.typing && std::fmod(seconds, 0.9) < 0.55) {
          const double tx = x + pad + (lines[i].empty() ? 0 : c.measureText(lines[i].back()) + 0.25 * em), ty = y + tall - 0.62 * size - 0.98 * lead;
          box(c, tx, ty + 0.12 * lead, 0.45 * em, 0.95 * em, 0.18 * em, INK);
        }
      }
    }
    y += tall + below(i);
  }
}
void Phone::select(const std::string& place) {
  places = false;
  const Venue* v = util::find(venues, [&](auto& x) { return x.name == place; });
  const int style = place == "Home" ? HOME : place == "Crown Jewelers" ? JEWELER : v ? v->style : -1;
  if (style >= 0) {
    hide();
    return hands.travel(style);
  }
  Order o("Navigate");
  o.destination = place, o.travel = "auto";
  hands.act(o);
}
void Phone::trip(Canvas& c, const View& now) {
  const Route* nav = now.nav;
  if (nav) places = false;
  std::vector<std::string> names{"Home", "Crown Jewelers"};
  for (auto& v : venues) names.push_back(v.name);
  for (auto& p : ::places) names.push_back(p.name);
  const double wide = sheet.w, pad = 1.1 * em, room = wide - 2 * pad, well = places ? 14.9 * em : 0, high = 10.9 * em + well;
  sheet.h = high;
  // The bottom of the sheet has the same round corners as the glass.
  auto shape = [&](double up) {
    const double r = 1.2 * em, q = w * 0.093;
    c.beginPath();
    c.moveTo(0, up + r);
    c.arcTo(0, up, r, up, r);
    c.arcTo(wide, up, wide, up + r, r);
    c.lineTo(wide, high - q);
    c.arcTo(wide, high, wide - q, high, q);
    c.lineTo(q, high);
    c.arcTo(0, high, 0, high - q, q);
    c.closePath();
  };
  c.fillStyle = "#ffffff";
  shape(0);
  c.fill();
  c.fillStyle = slabPaint(0, high);
  shape(2);
  c.fill();
  c.fillStyle = INK;
  c.font = font(700, 1.75, true);
  c.fillText(nav ? nav->name : "Where to?", pad, 2.55 * em, room);
  c.font = font(600, 1);
  c.fillStyle = INK2;
  const std::string left = nav ? util::thousands(std::ceil(std::max(0., nav->length - nav->s))) + " m · " : "";
  c.fillText(nav ? left + (nav->foot ? "On foot" : nav->through ? "Turning" : "Auto drive") : "Tap a place, or ask Ara", pad, 4.1 * em, room);
  const double y = 5.35 * em;
  button(c, pad, y, room, 2.75 * em, 0.65 * em, 1);
  c.font = font(600, 1.02);
  c.fillStyle = "#ffffff";
  c.textAlign = "center";
  c.fillText(nav ? "End trip" : places ? "Hide places" : "Explore places", wide / 2, y + 1.75 * em);
  c.textAlign = "start";
  press(pad, y, room, 2.75 * em, [this, nav] {
    if (nav) return hands.act("Cancel");
    places = !places;
    scroll = 0;
    version++;
  });
  if (!places) return;
  const double from = y + 3.65 * em, open = 14 * em, line = 2.7 * em;
  most = std::max(0., double(names.size()) * line - open);
  scroll = util::clamp(scroll, 0, most);
  box(c, pad, from, room, open, 0.7 * em, "#dce3e7", wellSink);
  c.save();
  c.beginPath();
  c.rect(pad, from + 1, room, open - 2);
  c.clip();
  c.font = font(600, 1);
  for (size_t i = 0; i < names.size(); i++) {
    const double at = from + double(i) * line - scroll;
    if (at + line < from || at > from + open) continue;
    c.fillStyle = INK;
    c.fillText(names[i], pad + 0.9 * em, at + 1.75 * em);
    c.fillStyle = "#0b12161f";
    if (i + 1 < names.size()) c.fillRect(pad + 0.9 * em, at + line - 1, room - 1.8 * em, 1);
    const double a = std::max(at, from), b = std::min(at + line, from + open);
    if (b - a > 8) press(pad, a, room, b - a, [this, name = names[i]] { select(name); });
  }
  c.restore();
}
// The map, drawn on 520 by 700 like the original.
void Phone::chart(Canvas& c, const View& now) {
  const double s = c.width / 520.;
  c.setTransform(s, 0, 0, s, 0, 0);
  const P me = now.me;
  const Route* nav = now.nav;
  const P goal = nav ? nav->goal : me;
  const double scale = nav ? std::min({1.25, 355 / (std::abs(me.x - goal.x) + 25), 385 / (std::abs(me.z - goal.z) + 25)}) : 0.79;
  const double cx = nav ? (goal.x + me.x) / 2 : hasWick() ? me.x : std::max(205., me.x), cz = nav ? (goal.z + me.z) / 2 : me.z - 95;
  auto X = [&](double x) { return 260 + (x - cx) * scale; };
  auto Z = [&](double z) { return 354 + (z - cz) * scale; };
  auto fill = [&](const char* color, double x, double y, double wide, double high) {
    const double a = std::max(x, 0.), b = std::max(y, 0.), e = std::min(x + wide, 520.), f = std::min(y + high, 700.);
    if (e <= a || f <= b) return;
    c.fillStyle = color;
    c.fillRect(a, b, e - a, f - b);
  };
  fill("#99d7f4", 0, 0, 520, 700);
  fill("#b4d8ac", X(cityEast), 0, 5000, 700);
  // The countryside south of town, with the Speedway in it.
  fill("#b4d8ac", X(0), Z(estate.north), 1400, 1400);
  if (hasWick()) fill("#b4d8ac", 0, 0, X(-225), 700);
  const bool small = scale < 0.3;
  for (auto& g : grids) {
    fill("#e6e9e9", X(g.west - 15), Z(g.north - 10), (g.east - g.west + 25) * scale, (g.south - g.north + 20) * scale);
    for (double x = g.west; x < g.east; x += block)
      for (double z = g.north; z < g.south; z += block) {
        if (X(x) > 520 || Z(z) > 700 || X(x + block) < 0 || Z(z + block) < 0) continue;
        if (!siteAt(x + block / 2, z + block / 2).empty())
          fill("#ead7b0", X(x + 12), Z(z + 12), 96 * scale, 96 * scale);
        else if (parkAt(x + block / 2, z + block / 2))
          fill("#a2dcb5", X(x), Z(z), block * scale, block * scale);
        else if (small)
          fill("#d9dee3", X(x + 14), Z(z + 14), 90 * scale, 90 * scale);
        else
          for (int i = 14; i < 104; i += 32)
            for (int j = 14; j < 104; j += 32) fill("#d4dadf", X(x + i), Z(z + j), 26 * scale, 25 * scale);
      }
  }
  for (auto& y : yards) fill("#f4f5f5", X(y.x - 46), Z(y.z - 46), 92 * scale, 92 * scale);
  c.s.roundJoin = c.s.roundCap = true;
  auto stroke = [&](const char* color, double wide) {
    c.strokeStyle = color;
    c.lineWidth = wide;
    c.stroke();
  };
  // Straight streets are boxes, which is a lot less work than lines.
  auto streets = [&](const char* color, double wide) {
    for (auto& g : grids) {
      for (double x = g.west; x <= g.east; x += block) fill(color, X(x) - wide / 2, Z(g.north) - wide / 2, wide, (g.south - g.north) * scale + wide);
      for (double z = g.north; z <= g.south; z += block) fill(color, X(g.west) - wide / 2, Z(z) - wide / 2, (g.east - g.west) * scale + wide, wide);
    }
    for (auto& b : bridges) fill(color, X(-240), Z(b.z) - wide / 2, 240 * scale, wide);
  };
  auto roads = [&] {
    c.beginPath();
    for (auto& e : links)
      for (size_t i = 0; i < e.nodes.size(); i++) i ? c.lineTo(X(e.nodes[i].x), Z(e.nodes[i].z)) : c.moveTo(X(e.nodes[i].x), Z(e.nodes[i].z));
  };
  const bool afar = X(cityEast - 200) < 520;
  streets("#cbd1d6", std::max(5., 18 * scale));
  if (afar) roads(), stroke("#cbd1d6", std::max(5., 18 * scale)), stroke("#ffffff", std::max(3., 15 * scale));
  streets("#ffffff", std::max(3., 15 * scale));
  if (Z(estate.north) < 720) {
    c.beginPath();
    for (double d = 0; d <= circuit.length; d += 12) {
      const P p = circuit.at(d);
      d ? c.lineTo(X(p.x), Z(p.z)) : c.moveTo(X(p.x), Z(p.z));
    }
    c.closePath();
    stroke("#c8323a", std::max(5., 20 * scale));
    stroke("#4b535b", std::max(3., 15 * scale));
  }
  c.textAlign = "center";
  for (auto& e : links) {
    if (e.dir) continue;
    const double x = util::clamp(cx, e.start + 100, e.end - 100), y = Z(e.at(x)) + (nav && std::abs(Z(goal.z) - Z(e.at(x))) < 65 ? 40 : -26);
    if (X(x) < 0 || X(x) > 520 || y < 100 || y > 560) continue;
    c.font = "700 19px Barlow";
    const std::string full = e.name.empty() ? world->road : e.name, name = scale < 0.25 ? full.substr(0, full.find(' ')) : full;
    const double wide = c.measureText(name) + 20;
    c.fillStyle = name[0] == 'A' ? "#006249" : "#124687";
    c.beginPath();
    c.roundRect(X(x) - wide / 2, y - 19, wide, 28, 5);
    c.fill();
    c.fillStyle = "#ffffff";
    c.fillText(name, X(x), y + 2);
  }
  if (const double x = X(hasWick() ? -120 : -48); x > -20 && x < 540) {
    c.save();
    c.translate(x, 355);
    c.rotate(-PI / 2);
    c.fillStyle = "#3985ac";
    c.font = "700 18px Barlow";
    std::string river = world->river;
    for (char& l : river) l = char(std::toupper((unsigned char)l));
    c.fillText(river, 0, 0);
    c.restore();
  }
  for (auto& m : now.cars) {
    const double r = m.kind == Mark::police ? 3.5 : 2.5;
    fill(m.kind == Mark::police ? "#344fd9" : "#788897", X(m.x) - r, Z(m.z) - r, 2 * r, 2 * r);
  }
  if (now.wreck) {
    // Where the crash was, until the police are done with it.
    const double x = X(now.wreck->x), y = Z(now.wreck->z);
    c.beginPath();
    c.moveTo(x, y - 19), c.lineTo(x + 20, y + 15), c.lineTo(x - 20, y + 15);
    c.closePath();
    c.fillStyle = "#ffce2b";
    c.fill();
    stroke("#d9241c", 5);
    c.fillStyle = "#1b1b1b";
    c.font = "700 24px Barlow";
    c.fillText("!", x, y + 11);
  }
  if (nav) {
    c.beginPath();
    c.moveTo(X(me.x), Z(me.z));
    for (auto& p : nav->path)
      if (p.s > nav->s) c.lineTo(X(p.x), Z(p.z));
    stroke("#ffffff", 22);
    stroke("#1148cb", 16);
    stroke("#3085ff", 9);
  }
  // Every pin can be tapped, even where several names want the same spot.
  pins.clear();
  auto dot = [&](double x, double y, double r, const char* color) {
    c.beginPath();
    c.arc(x, y, r, 0, PI * 2);
    c.fillStyle = color;
    c.fill();
  };
  struct Label {
    double x, y, wide;
  };
  std::vector<Label> labels{{X(me.x), Z(me.z), 68}};
  std::vector<Place> spots;
  auto offer = [&](const std::string& name, P p) {
    if (X(p.x) >= 0 && X(p.x) <= 520 && Z(p.z) >= 24 && Z(p.z) <= 640) spots.push_back({name, p});
  };
  if (nav)
    offer(nav->name, nav->goal);
  else {
    if (const Door* d = homeDoor(doors, me, ledger.home)) offer("Home", {d->x, d->z});
    for (auto& v : venues) offer(v.name, {v.x, v.z});
    for (auto& p : ::places) offer(p.name, p.at);
  }
  const double k = w / 520;
  for (auto& [name, p] : spots) {
    const double x = X(p.x), y = Z(p.z);
    c.font = "700 24px Barlow";
    const double wide = c.measureText(name) + 32, beside = wide / 2 + 22;
    std::optional<Label> best;
    for (auto [right, down] : {std::pair{0., -37.}, {0., 37.}, {beside, 0.}, {-beside, 0.}, {0., -86.}, {0., 86.}}) {
      const double u = util::clamp(x + right, wide / 2 + 7, 513 - wide / 2), v = y + down;
      if (v <= 26 || v >= 545 || util::some(labels, [&](auto& b) { return std::abs(b.x - u) < (b.wide + wide) / 2 + 6 && std::abs(b.y - v) < 46; })) continue;
      // A name never covers a pin, its own included.
      if (util::some(spots, [&](auto& o) { return std::abs(X(o.at.x) - u) < wide / 2 + 13 && std::abs(Z(o.at.z) - v) < 33; })) continue;
      best = {u, v, wide};
      break;
    }
    auto run = [this, name = name] { select(name); };
    pins.push_back({(x - 14) * k, (y - 14) * k, 28 * k, 28 * k, run});
    if (best) {
      c.strokeStyle = "#8496a8";
      c.lineWidth = 2;
      c.beginPath();
      c.moveTo(x, y);
      c.lineTo(best->x, best->y);
      c.stroke();
    }
    dot(x, y, 13, "#ffffff");
    dot(x, y, 9, "#f44e51");
    if (!best) continue;
    labels.push_back(*best);
    box(c, best->x - wide / 2, best->y - 20, wide, 40, 20, "#ffffff", {{false, 0, 2, 5, 0, "#223c5655"}});
    c.fillStyle = INK;
    c.fillText(name, best->x, best->y + 8.5);
    pins.push_back({(best->x - wide / 2) * k, (best->y - 21) * k, wide * k, 42 * k, run});
  }
  c.textAlign = "start";
  c.translate(X(me.x), Z(me.z));
  c.rotate(-me.yaw);
  dot(0, 0, 52, "#106bff24");
  dot(0, 0, 29, "#ffffff");
  dot(0, 0, 24, "#1665ec");
  c.beginPath();
  c.moveTo(0, -15), c.lineTo(11, 12), c.lineTo(0, 6), c.lineTo(-11, 12);
  c.closePath();
  c.fillStyle = "#ffffff";
  c.fill();
}

// ---- All of it ---------------------------------------------------------------------
void Phone::draw(double dt, const View& now) {
  orb.spin(dt, ara.wondering());
  seconds += dt;
  shown = util::clamp(shown + (open ? dt : -dt) * 7, 0, 1);
  if (shown <= 0) return;
  const double gap = util::clamp(screen.w * 0.019, 14, 30), all = width(), tallest = all / 0.52;
  em = all / 23.2;
  w = all - 14, h = tallest - 14;
  x = screen.w - gap - 3 - all + 7;
  const double slide = (1 - shown) * (1 - shown);
  y = screen.h - gap - 4 - tallest + 7 + slide * 30;
  const std::string size = std::to_string(all) + "|";
  body.w = all, body.h = tallest;
  body.draw(size, [&](Canvas& c) {
    const double r = all * 0.125;
    box(c, 0, 0, all, tallest, r, "#fbfcfc",
        {{false, 0, 24, 44, 0, "#0b121680"},
         {false, 0, 10, 8, 2, "#0b121659"},
         {false, 0, 5, 0, 4, "#7a868d"},
         {false, 0, 0, 0, 4, "#8a969d"},
         {false, 0, 0, 0, 3, "#dfe5e8"},
         {false, 0, 0, 0, 1, "#98a4ab"}});
    box(c, 7, 7, w, h, w * 0.106, vertical(7, h, {{0, "#f7f9fa"}, {1, "#e6ebee"}}), {});
  });
  body.show(x - 7, y - 7, shown);

  const double from = top();
  if (page == "maps") {
    map.w = w, map.h = w * 700 / 520;
    if (drawn < 0 || seconds - drawn > 0.07) {
      drawn = seconds;
      map.draw(std::to_string(seconds), [&](Canvas& c) { chart(c, now); });
    }
    map.show(x, y + from, shown);
  }
  // The page itself is only drawn again when something on it has changed.
  std::string key = size + page + std::to_string(version) + "|" + std::to_string(int(scroll)) + "|" + std::to_string(ledger.cash) + std::to_string(ledger.job) + "|";
  if (page == "maps") key += now.nav ? now.nav->name + util::thousands(std::ceil(now.nav->length - now.nav->s)) : "-";
  if (page == "home") key += now.time + now.sky;
  if (page == "nova") key += std::to_string(ara.edits) + (ara.wondering() ? std::to_string(std::fmod(seconds, 0.9) < 0.55) : "");
  if (page == "jobs" && onDuty)
    for (auto& r : hands.duty()) key += r.name + r.detail;
  if (page == "jobs" && criminal)
    for (auto& r : hands.scores()) key += r.detail;
  if (page == "texts") key += textKey();
  if (page == "news") key += newsKey(), headline = false;
  const bool waiting = unread || unseen || util::some(gossip.inbox(), [](auto& r) { return r.unread; });
  if (page == "home") key += waiting ? "!" : "", key += headline ? "n" : "", unread = waiting;
  if (page == "wallet") key += ledger.history.empty() ? "" : ledger.history[0].title + std::to_string(ledger.history.size());
  if (page == "nova" && last != ara.edits) last = ara.edits, scroll = 1e9; // new words are at the bottom
  sheet.w = w;
  if (page != "maps")
    sheet.h = tall() - (page == "nova" ? 4 * em : 0);
  else
    sheet.h = 10.9 * em + (places && !now.nav ? 14.9 * em : 0);
  sheet.draw(key, [&](Canvas& c) {
    spots.clear();
    most = 0;
    if (page == "home") home(c, now);
    if (page == "jobs") jobs(c);
    if (page == "wallet") wallet(c);
    if (page == "cars") cars(c);
    if (page == "homes") homes(c);
    if (page == "events") events(c);
    if (page == "nova") chat(c);
    if (page == "texts") texts(c);
    if (page == "news") headlines(c);
    if (page == "maps") trip(c, now);
    scroll = util::clamp(scroll, 0, most);
  });
  sheet.show(x, page == "maps" ? y + h - sheet.h : y + from, shown);
  if (page == "news") television(shown);
  if (page == "home") orb.draw(x + w * 0.06 + 0.9 * em, y + from + tall() - 3.6 * em, 1.8 * em, shown);
  if (page == "nova") {
    field.w = w * 0.88, field.h = 2.95 * em;
    const bool blink = typing && std::fmod(seconds, 1.06) < 0.53;
    // Listening takes the place of typing for a moment.
    const bool asking = microphone.asking(), silent = text.empty() && microphone.possible();
    const std::string wait = asking || (!microphone.on() && !microphone.status.empty()) ? microphone.status : "Ask Ara…";
    const int loud = asking ? int(microphone.level * 8) : 0;
    field.draw(size + text + (blink ? "|" : "") + (typing ? "+" : "") + (silent ? "m" : "") + (asking ? std::to_string(loud) : "") + wait, [&](Canvas& c) {
      if (typing) box(c, -4, -4, field.w + 8, field.h + 8, 0.9 * em + 4, signs.lit);
      if (typing) box(c, -1, -1, field.w + 2, field.h + 2, 0.9 * em + 1, "#eef2f4");
      box(c, 0, 0, field.w, field.h, 0.9 * em, "#dce3e7", wellSink);
      const double key = 2.23 * em, right = field.w - 0.35 * em - 2.36 * em;
      const bool lit = asking || !text.empty();
      if (loud) box(c, right - 0.05 * em * loud, 0.33 * em - 0.03 * em * loud, 2.36 * em + 0.1 * em * loud, key + 0.06 * em * loud, 0.75 * em, "#14764f40");
      button(c, right, 0.33 * em, 2.36 * em, key, 0.65 * em, lit ? 1 : 0);
      if (silent)
        mike(c, right + 0.53 * em, 0.73 * em, 1.3 * em, lit ? "#ffffff" : INK);
      else
        picture(c, right + 0.53 * em, 0.8 * em, 1.3 * em, "M12 20V4M5 11l7-7 7 7", lit ? "#ffffff" : INK, 2.6);
      c.font = font(600, 1);
      c.fillStyle = text.empty() ? INK2 : INK;
      // The end of a long line is what somebody is typing at.
      std::string part = text;
      const double room = right - 1.7 * em;
      while (c.measureText(part) > room) {
        size_t n = 1;
        while (n < part.size() && (part[n] & 0xc0) == 0x80) n++;
        part.erase(0, n);
      }
      c.fillText(!text.empty() ? part : blink && !asking ? "  " + wait : wait, em, 1.85 * em);
      if (blink && !asking) {
        c.fillStyle = INK;
        c.fillRect(em + (text.empty() ? 0 : c.measureText(part) + 1), 0.8 * em, 1.6, 1.4 * em);
      }
    });
    field.show(x + w * 0.06, y + h * 0.95 - 3.75 * em, shown);
  }

  // The status bar, the name of the page and the buttons around it.
  const std::map<std::string, std::string> titles{{"nova", "Ara"},    {"maps", "Maps"},     {"wallet", "Wallet"}, {"cars", "Cars"},
                                                  {"homes", "Homes"}, {"events", "Events"}, {"news", "RLN News"}, {"texts", thread.empty() ? "Messages" : thread}};
  const auto found = titles.find(page);
  const std::string title = page == "home" ? world->city : page == "jobs" ? onDuty ? "Duty" : criminal ? "Scores" : "Jobs" : found == titles.end() ? "" : found->second;
  head.w = w, head.h = h * 0.135;
  keys.clear();
  const double kw = 2.36 * em, kh = 2.23 * em, ky = h * 0.064;
  if (page != "home")
    keys.push_back({w * 0.05, ky, kw, kh, [this] {
                      // Inside a conversation, back goes to the inbox first.
                      const bool inside = page == "texts" && !thread.empty();
                      thread.clear();
                      scroll = 0;
                      show(inside ? "texts" : "home");
                    }});
  keys.push_back({w * 0.95 - kw, ky, kw, kh, [this] { hands.act("Hide"); }});
  head.draw(size + title + now.time + (page == "home" ? "h" : "") + ara.engine, [&](Canvas& c) {
    c.fillStyle = INK;
    c.font = font(600, 0.95);
    c.fillText(now.time, w * 0.08, h * 0.02 + 1 * em);
    box(c, w * 0.366, h * 0.02 - 0.05 * em, w * 0.268, 1.47 * em, 0.74 * em, "#000000");
    c.save();
    c.translate(w * 0.92 - 2.85 * em, h * 0.02 + 0.13 * em);
    c.scale(2.85 * em / 46, 2.85 * em / 46);
    c.strokeStyle = INK;
    c.lineWidth = 2.4;
    c.s.roundCap = c.s.roundJoin = true;
    c.beginPath();
    for (auto [u, a, b] : {std::array{2., 13., 10.}, {6., 13., 8.}, {10., 13., 5.}, {14., 13., 2.}, {44., 6., 10.}}) c.moveTo(u, a), c.lineTo(u, b);
    c.moveTo(25, 8), c.lineTo(38, 8);
    c.stroke();
    c.beginPath();
    c.roundRect(22, 3, 19, 10, 2);
    c.stroke();
    c.restore();
    auto cap = [&](double at, const char* lines) {
      button(c, at, ky, kw, kh, 0.54 * em, 0);
      picture(c, at + 0.53 * em, ky + 0.46 * em, 1.3 * em, lines, INK, 2.6);
    };
    if (page != "home") cap(w * 0.05, "M15 4l-8 8 8 8");
    cap(w * 0.95 - kw, "M5 5l14 14M19 5l-14 14");
    const double left = page == "home" ? w * 0.06 : w * 0.05 + kw + 0.7 * em;
    c.fillStyle = INK;
    c.font = font(700, 1.9, true);
    c.fillText(title, left, ky + 1.78 * em, w * 0.95 - kw - left - em);
    if (page != "nova" || ara.engine.empty()) return;
    const double used = c.measureText(title);
    c.font = font(600, 0.8);
    c.fillStyle = INK2;
    c.fillText(ara.engine, left + used + 0.6 * em, ky + 1.7 * em, w * 0.95 - kw - left - used - 1.4 * em);
  });
  head.show(x, y, shown);
  // The glass sits a little lower than the edge around it.
  glass.w = w, glass.h = h;
  glass.draw(size, [&](Canvas& c) {
    box(c, 0, 0, w, h, w * 0.106, "#0000", {{true, 0, 3, 7, 0, "#0b121638"}, {true, 0, 0, 0, 1, "#0b121640"}});
    if (page != "maps") box(c, w * 0.305, h * 0.974, w * 0.39, 4, 2, INK);
  });
  glass.show(x, y, shown);
}
bool Phone::click(double px, double py) {
  if (!open) return false;
  px -= x, py -= y;
  if (px < -7 || py < -7 || px > w + 7 || py > h + 7) return typing = false, false;
  auto on = [](const std::vector<Spot>& list, double u, double v) {
    for (auto& s : list)
      if (u >= s.x && v >= s.y && u < s.x + s.w && v < s.y + s.h && s.run) {
        const auto run = s.run; // the list may change while it does
        run();
        return true;
      }
    return false;
  };
  if (on(keys, px, py)) return true;
  if (page == "nova" && py > h * 0.95 - 3.9 * em) {
    if (px > w * 0.94 - 2.8 * em) key(Key::Enter);
    typing = true;
    return true;
  }
  const double from = page == "maps" ? h - sheet.h : top();
  if (page == "maps" && py < from) {
    on(pins, px, py - top());
    return true;
  }
  on(spots, px, py - from);
  return true;
}
bool Phone::wheel(double px, double py, double by) {
  if (!open || px < x || px > x + w || py < y || py > y + h) return false;
  const double to = util::clamp(scroll - by * 60, 0, most);
  if (to != scroll) scroll = to, version++;
  return true;
}
bool Phone::key(Key k) {
  if (!open || !typing) return false;
  if (k == Key::Escape)
    typing = false;
  else if (k == Key::Enter) {
    const std::string said = std::exchange(text, "");
    said.empty() ? talk() : ara.submit(said);
  } else if (k == Key::Backspace && !text.empty()) {
    size_t n = text.size() - 1;
    while (n && (text[n] & 0xc0) == 0x80) n--;
    text.resize(n);
  }
  return k < Key::F1 || k > Key::F12;
}
void Phone::type(unsigned l) {
  if (!open || !typing || text.size() > 296) return;
  text += util::utf8(l);
}
