#include "terminal.hpp"
#include "countryside.hpp"
#include "flight.hpp"
#include "room.hpp"
#include "terminal-floor.hpp"

// ---- The tickets -----------------------------------------------------------------------
const World* Departures::destination() const {
  const size_t at = ledger.boarding.find(' ');
  if (at == std::string::npos || ledger.boarding.substr(0, at) != world->key) return nullptr;
  for (auto& w : worlds)
    if (ledger.boarding.substr(at + 1) == w.key) return &w;
  return nullptr;
}
bool Departures::buy(const World& to, bool wanted) {
  if (wanted || !ledger.boarding.empty() || &to == world || ledger.cash < FARE) return false;
  // The boarding pass goes into the same save as its charge.
  ledger.boarding = std::string(world->key) + " " + to.key;
  return ledger.pay(std::string(world->code) + " → " + to.code, FARE);
}
bool Departures::land() {
  const World* to = destination();
  if (!to) return false;
  ledger.region = to->key;
  ledger.boarding.clear();
  ledger.save();
  return true;
}
// ---- The hall ---------------------------------------------------------------------------
Terminal::Terminal(T::Scene& scene, Ledger& ledger, Tickets& t, std::function<bool()> w, std::function<void(const std::string&)> s)
    : flights{ledger}, tickets(t), wanted(std::move(w)), say(std::move(s)) {
  const bool uk = region == Region::uk;
  scene.add(hall);
  hall->position.set(entrance, uk ? 0.085 : 0, aisle);
  const auto cube = T::BoxGeometry();
  std::map<int, T::Mat> materials;
  const auto box = [&](int color, double x, double y, double z, double w, double h, double l) {
    T::Mat& m = materials[color];
    if (!m) m = T::MeshStandardMaterial({.color = color, .metalness = 0.17, .roughness = 0.37});
    const auto o = T::Mesh(cube, m);
    o->position.set(x, y, z);
    o->scale.set(w, h, l);
    o->receiveShadow = true;
    hall->add(o);
    return o;
  };
  constexpr int steel = 0x2c4457, chalk = 0xe5e9e6, amber = 0xffb543;
  const double face = -PI / 2;
  box(0xb0bbc1, uk ? 16 : 14, -0.08, 0, uk ? 44 : 48, 0.18, 49);
  box(steel, 12, 7, 0, 42, 0.65, 41);
  box(chalk, 12, 6.55, 0, 42, 0.32, 41);
  box(steel, -0.1, 5.25, 0, 0.5, 2.6, 40);
  ::board(hall, std::string(world->code) + "    /    TERMINAL  1", -0.39, 5.23, 0, 12, 1.8, face, "#10283d");
  ::board(hall, "↑   DEPARTURES     •     Tickets", -0.41, 3.76, 0, 6, 0.81, face, "#ffc340", "#102135");
  for (const double side : Each{-1, 1}) {
    for (int i = 0; i < 7; i++) {
      const double z = side * (4.5 + i * 2.5);
      box(0x28607a, 0, 2, z, 0.1, 4, 2.46);
      box(steel, -0.1, 2, z - 1.2, 0.2, 4, 0.12);
      box(0xe2ecec, -0.11, 1.4, z, 0.1, 0.13, 2.44);
    }
    box(steel, 16, 3, side * 10.5, 32, 6, 0.25);
    for (double x = -6; x <= 32; x += 6) {
      box(steel, x, 3.25, side * 8, 0.45, 6.5, 0.45);
      box(amber, x, 1, side * 8, 0.48, 0.42, 0.48);
    }
    for (int i = 0; i < 7; i++) {
      const double x = 17.6 + i * 1.24;
      box(steel, x, 0.47, side * 6, 0.92, 0.19, 1);
      box(0x25577b, x, 0.99, side * 6.43, 0.92, 1, 0.15);
      box(steel, x, 0.24, side * 6, 0.15, 0.46, 0.62);
    }
    box(amber, 16, 0.021, side * 1.05, 31, 0.012, 0.08);
    for (int j = 0; j < 4; j++) {
      box(steel, 28 + j * 0.94, 1, side * 1.7, 0.08, 2, 0.08);
      box(amber, 28 + j * 0.94, 1.2, side * 1.7, 0.12, 0.13, 0.95)->rotation.y = PI / 2;
    }
  }
  for (int x = 1; x < 32; x += 2) {
    box(0x82959a, x, 0.02, 0, 0.018, 0.015, 21);
    box(0x9c7353, x, 6.22, 0, 0.25, 0.38, 21);
    if (x % 4 == 1) box(0xfff9d8, x, 6, 0, 0.16, 0.1, 17)->material()->emissive = T::Color(0xffefd6);
  }
  for (int z = -10; z < 11; z += 2) box(0x82959a, 16, 0.019, z, 32, 0.015, 0.016);
  box(steel, 12, 0.55, -2.65, 3.8, 1.1, 1.3);
  box(chalk, 12, 1.15, -2.65, 4, 0.14, 1.5);
  box(amber, 12, 0.87, -1.98, 3.8, 0.09, 0.04);
  box(steel, 12, 1.46, -2.55, 0.89, 0.48, 0.1);
  ::board(hall, "01   /   Tickets", 12, 2.4, -3.2, 3, 0.65, face, "#ffbf3a", "#142437");
  ::board(hall, "GATE  A1     ↑", 27, 3.45, 0, 6, 1, face, "#13283b", "#ffcf49");
  ::board(hall, "←    Baggage     /     Exit", 2, 3.2, 0, 6, 0.85, -face, "#15314b");
  for (int i = -5; i <= 5; i++) box(steel, 32, 3, i * 2, 0.14, 6, 0.1);
  box(steel, 32, 0.4, 0, 0.24, 0.8, 20);
  box(steel, 32, 5, 0, 0.24, 0.15, 20);
  gather(*hall);
  const auto plane = jet();
  gather(*plane);
  plane->position.set(54, 3, -2);
  hall->add(plane);
  if (!uk)
    box(0x747d84, 65, -0.14, 0, 70, 0.22, 170);
  else {
    const auto exhibit = jet();
    gather(*exhibit);
    exhibit->scale.setScalar(0.8);
    exhibit->rotation.y = 1.15;
    exhibit->position.set(660, 4.2, 806);
    scene.add(exhibit);
  }
  for (int i = 0; i < 7; i++) people.push_back(std::make_unique<Pedestrian>(hall, i == 0 ? "clerk" : "passenger" + std::to_string(i)));
}
void Terminal::choose() {
  std::vector<Tickets::Choice> list;
  for (auto& w : worlds) {
    if (&w == world) continue;
    list.push_back({std::string(w.code) + "     " + w.city + "   ·   " + world->money + T::fixed(Departures::FARE, 0),
                    [this, &w] { say(flights.buy(w, wanted()) ? "Boarding pass issued  ·  Walk ahead to Gate A1" : "Unable to issue a ticket"); }});
  }
  const bool can = flights.ledger.cash >= Departures::FARE;
  tickets.show(std::string(world->code) + "    /    Departures", list, can ? "Cancel" : "Insufficient funds  ·  Close", can);
}
std::string Terminal::spot(const Walker* w) const {
  if (!w || w->x < entrance - 1 || w->x > entrance + 31 || std::abs(w->z - aisle) > 6) return "";
  if (const World* to = flights.destination()) return w->x > gateAt - 3 ? std::string("Board for ") + to->city : "";
  return w->x >= desk - 4 && w->x <= desk + 4 ? "Buy a ticket" : "";
}
void Terminal::passengers(double time) {
  const double face = -PI / 2;
  const auto draw = [&](size_t i, double x, double z, double yaw, Pose pose = Pose::none, bool moving = false) {
    Person p;
    p.x = x, p.z = z, p.yaw = yaw, p.pose = pose;
    p.steps = time * 2, p.remaining = moving;
    people[i]->draw(&p, x < 32, time);
  };
  draw(0, 12, -3.8, PI, Pose::waiting);
  for (int i = 1; i <= 3; i++) draw(size_t(i), 29 - i * 1.2 + boarding * 1.9, -1, face, Pose::none, boarding > 0);
  draw(4, 19, -6, PI, Pose::seated);
  draw(5, 21.4, 6, 0, Pose::seated);
  const double path = std::fmod(time * 1.3, 36);
  draw(6, 5 + std::min(path, 36 - path), 3, path < 18 ? face : -face, Pose::none, true);
}
bool Terminal::interact(Walker& w) {
  if (spot(&w).empty()) return false;
  w.stop();
  if (boarded || tickets.open) return true;
  if (wanted())
    say("Travel unavailable during a police response");
  else if (!flights.destination())
    choose();
  else {
    boarded = true;
    w.yaw = -PI / 2;
    say("Boarding  ·  Seat 4A");
  }
  return true;
}
void Terminal::update(P me, double, double time) {
  const double far = std::hypot(me.x - entrance, me.z - aisle);
  hall->visible = far < 425;
  if (hall->visible) passengers(time);
  ribbon.clear();
  Walker w;
  w.x = me.x, w.z = me.z;
  if (boarded || far > 36 || tickets.open || !spot(&w).empty()) return;
  const World* to = flights.destination();
  ribbon = to                     ? std::string(world->code) + " → " + to->code + "    /    Gate A1    ·    Seat 4A"
           : std::sin(me.yaw) > 0 ? "Arrivals   /   Exit to car park"
                                  : "Departures   /   Tickets at desk 01";
}
bool Terminal::board(double dt, Walker& w, double time) {
  boarding += dt;
  if (boarding >= 3.7) return true;
  ribbon = std::string("Boarding   /   ") + world->code + " → " + flights.destination()->code;
  w.x += dt * 1.45;
  w.z += (aisle - w.z) * dt * 3;
  w.steps += dt * 2;
  w.remaining = 1;
  passengers(time + boarding);
  return false;
}
// ---- What is on the screen ----------------------------------------------------------------
static const char* const INK = "#14191c";
void Ribbon::draw(const std::string& text, double up) {
  if (text.empty()) return;
  Canvas ruler(1, 1);
  ruler.font = "700 17px Barlow";
  const double w = plate.w = ruler.measureText(text) + 40;
  plate.draw(text, [&](Canvas& c) {
    box(c, 0, 0, w, 47, 9, platePaint(0, 47), plateLift());
    c.font = "700 17px Barlow";
    c.fillStyle = INK;
    c.fillText(text, 20, 29.5);
  });
  plate.show((screen.w - w) / 2, screen.h - up - 47);
}
void Tickets::show(const std::string& t, std::vector<Choice> list, const std::string& l, bool c) { title = t, choices = std::move(list), leave = l, can = c, open = true; }
void Tickets::draw(double room) {
  if (!open) return;
  const double w = std::min(480., screen.w * 0.92), wide = w - 48, h = 22 + 34 + 14 + 59 * double(choices.size() + 1) + 17;
  slab.w = w, slab.h = h;
  sheet.draw("", [](Canvas& c) { c.fillStyle = "#05080a", c.fillRect(-1, -1, 4, 4); });
  sheet.stretch(0, 0, screen.w, screen.h, 0.5);
  std::string key = title + leave + (can ? "+" : "-");
  for (auto& c : choices) key += c.text;
  slab.draw(key, [&](Canvas& c) {
    box(c, 0, 0, w, h, 16, slabPaint(0, h), slabLift);
    c.fillStyle = INK;
    c.font = "700 34px \"Barlow Condensed\"";
    c.fillText(title, 24, 50, wide);
    for (size_t i = 0; i <= choices.size(); i++) {
      const bool last = i == choices.size();
      const double y = 81 + 59 * double(i);
      if (last)
        box(c, 24, y, wide, 48, 11, vertical(y, 48, {{0, "#ffffff"}, {0.7, "#edf1f3"}, {1, "#e1e7ea"}}), keyLift);
      else if (can)
        box(c, 24, y, wide, 48, 11, vertical(y, 48, {{0, signs.lit}, {0.65, signs.sign}}), mainLift());
      else
        box(c, 24, y, wide, 48, 11, "#dce3e7", wellSink);
      keycap(c, 36, y + 13, last ? "Esc" : std::to_string(i + 1), !last && can);
      c.font = "600 17px Barlow";
      c.fillStyle = last ? INK : can ? "#ffffff" : "#4d585f";
      c.textAlign = "center";
      c.fillText(last ? leave : choices[i].text, w / 2 + 12, y + 30, wide - 90);
      c.textAlign = "start";
    }
  });
  const double x = (screen.w - room - w) / 2, y = (screen.h - h) / 2;
  slab.show(x, y);
  spots.clear();
  for (size_t i = 0; i <= choices.size(); i++) spots.push_back({x + 24, y + 81 + 59 * double(i), wide, 48});
}
bool Tickets::key(Key k) {
  if (!open) return false;
  const int i = int(k) - int(Key::D1);
  if (k == Key::Escape)
    open = false;
  else if (can && i >= 0 && i < int(choices.size())) {
    open = false;
    const auto run = choices[size_t(i)].run;
    run();
  }
  return true;
}
bool Tickets::click(double x, double y) {
  if (!open) return false;
  for (size_t i = 0; i < spots.size(); i++) {
    const auto& s = spots[i];
    if (x >= s[0] && x < s[0] + s[2] && y >= s[1] && y < s[1] + s[3]) return key(i == choices.size() ? Key::Escape : Key(int(Key::D1) + int(i)));
  }
  return true;
}
