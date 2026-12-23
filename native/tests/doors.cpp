// Walks into one of every kind of place, finds out what can be reached on foot
// in there, works a shift, buys a car and a computer, and goes to bed.
// doors [uk|pk|in|us]
#include "../engine/gl.hpp"
#include "../platform/platform.hpp"
#include "../src/career.hpp"
#include "../src/computers.hpp"
#include "../src/game.hpp"
#include "../src/houses.hpp"
#include "../src/world.hpp"
#include <cstdio>
#include <set>

static int wrong = 0, checks = 0;
static bool check(bool good, const std::string& what) {
  checks++;
  if (!good) wrong++;
  std::printf("  %s %s\n", good ? "ok   " : "WRONG", what.c_str());
  std::fflush(stdout);
  return good;
}
struct Passenger {
  Game g;
  void wait(double seconds) {
    for (double t = 0; t < seconds; t += 1 / 30.) g.frame(1 / 30.);
  }
  // Everything that can be reached from where the player is, and a spot for it.
  std::map<std::string, P> around() {
    std::map<std::string, P> found;
    std::set<std::pair<int, int>> seen;
    std::vector<std::pair<int, int>> next{{0, 0}};
    const P from = g.walker->at();
    while (!next.empty()) {
      const auto [i, k] = next.back();
      next.pop_back();
      const P p{from.x + i * 0.15, from.z + k * 0.15};
      if (!seen.insert({i, k}).second || !g.room->allowed(p.x, p.z)) continue;
      Person w;
      w.x = p.x, w.z = p.z;
      const Chance c = g.room->spot(w);
      if (c) found.try_emplace(c.id + (c.car ? " " + c.car->id : c.computer ? " " + c.computer->id : c.id == "case" || c.id == "take" ? " " + std::to_string(c.index) : ""), p);
      for (const auto& [a, b] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) next.push_back({i + a, k + b});
    }
    return found;
  }
  void stand(P p) { g.walker->x = p.x, g.walker->z = p.z, g.walker->stop(); }
  // In front of the door, and in.
  bool in(const Door& d) {
    if (!g.walker) g.seat(true);
    stand({d.x + d.side * 1.3, d.z});
    g.key(Key::F);
    wait(2);
    return g.shop && g.shop->style == d.style;
  }
  const Door* find(int style) {
    for (auto& d : g.town.shops)
      if (d.style == style && d.house.empty()) return &d;
    return nullptr;
  }
  void visit(const Door& d) {
    const std::string name = venueName(d.style);
    if (d.style == COURT || d.style == NEWS) return; // not built yet
    if (d.style == FLATS) {
      if (!g.walker) g.seat(true);
      stand({d.x + d.side * 1.3, d.z});
      g.key(Key::F);
      check(!g.shop, name + ": residents only");
      return;
    }
    if (!check(in(d), name + ": in")) return;
    const auto spots = around();
    std::string list;
    for (auto& [id, p] : spots) list += (list.empty() ? "" : ", ") + id;
    std::set<std::string> need{"counter"};
    if (d.style == HOME) need = {"bed", "computer", "door", "tv", "wardrobe"};
    if (d.style == JEWELER) need = {"counter", "case 0", "case 1", "case 2", "case 3"};
    if (d.style == BAR) need = {"counter", "take 0", "take 1", "take 2"};
    if (d.style == DEALER) {
      need = {"door"};
      for (auto& m : models) need.insert("car " + m.id);
    }
    if (d.style == APPLE || d.style == MICROSOFT) {
      need = {"door"};
      for (auto& c : computers)
        if (c.apple == (d.style == APPLE)) need.insert("product " + c.id);
    }
    check(util::every(need, [&](auto& id) { return spots.count(id) > 0; }), name + ": within reach are " + list);
    if (d.style < HOME && spots.count("counter")) {
      const Business& b = businesses[size_t(d.style)];
      const double cash = g.ledger.cash;
      const int shifts = g.ledger.shifts;
      stand(spots.at("counter"));
      wait(0.1);
      check(g.chances().hint.rfind("Work", 0) == 0, name + ": " + g.chances().hint);
      g.key(Key::F);
      g.serve((g.wanted + 1) % 3);
      check(g.progress == 0, name + ": the wrong order does not count");
      for (int i = 0; i < 3; i++) g.key(Key(int(Key::D1) + g.wanted)), wait(0.1);
      check(g.ledger.cash == cash + b.pay && g.ledger.shifts == shifts + 1 && g.ledger.job == -1 && !g.ordering, name + ": a shift pays " + std::to_string(int(b.pay)));
    }
    if (d.style == HOME) {
      const int jacket = g.ledger.jacket;
      stand(spots.at("wardrobe")), g.key(Key::F);
      check(g.ledger.jacket != jacket, "another jacket");
      stand(spots.at("tv")), g.key(Key::F);
      check(g.room->tv() == false, "the television goes on, and off again");
      g.sky.climate.hour = 22;
      stand(spots.at("bed")), g.key(Key::F);
      check(g.walker->pose == Pose::asleep, "asleep");
      wait(4);
      check(std::abs(g.sky.climate.hour - 8) < 0.5 && g.walker->pose == Pose::none && !g.fade, "and awake at eight");
    }
    g.leave();
    wait(0.5);
    check(!g.shop && std::hypot(g.walker->x - d.x - d.side * 1.3, g.walker->z - d.z) < 0.5 && g.town.walkable(g.walker->x, g.walker->z), name + ": out again");
  }
  void run() {
    std::set<int> been;
    for (auto& d : g.town.shops)
      if (d.house.empty() && been.insert(d.style).second) visit(d);
    if (const Door* home = homeDoor(g.town.shops, g.here(), g.ledger.home); home && !home->house.empty()) visit(*home);
    for (auto& d : g.town.shops)
      if (!d.house.empty() && d.house != g.ledger.home) {
        check(!in(d), "nobody walks into somebody else's house");
        break;
      }
    if (const Door* d = find(APPLE); d && check(in(*d), "at the Apple Store")) {
      const Computer& pc = *computerById("macbook-air");
      stand(around().at("product " + pc.id));
      g.ledger.cash = pc.price - 1;
      g.key(Key::F);
      wait(0.1);
      check(g.card && g.card->computer == &pc, "a closer look at the " + pc.name);
      g.choose();
      check(g.ledger.computers.empty(), "a pound short");
      g.ledger.cash = pc.price;
      g.choose();
      check(g.ledger.computer == pc.id && g.ledger.cash == 0, "bought");
      g.leave();
    }
    if (const Door* d = find(DEALER); check(d && in(*d), "at Legends Motors")) {
      const Model& m = *util::find(models, [&](auto& m) { return m.price > 0; });
      stand(around().at("car " + m.id));
      g.ledger.cash = m.price + 5;
      g.key(Key::F);
      wait(0.1);
      check(g.card && g.card->car == &m, "a closer look at the " + m.name);
      g.tint(1);
      g.choose();
      wait(3);
      check(g.ledger.drives == m.id && g.ledger.cash == 5 && g.model.id == m.id, "bought");
      check(!g.walker && !g.shop && std::hypot(g.vehicle.x - d->avenue, g.vehicle.z - d->z) < 8 && road(g.vehicle.x, g.vehicle.z), "and waiting outside");
      check(g.ledger.color(m.id) == m.colors[1].color, "in the right colour");
      g.speed = 0;
      check(in(*d), "back inside");
      Order o("Navigate");
      o.destination = "Garage";
      g.act(o);
      check(!g.shop && g.nav, "a trip starts outside");
    }
    const Ledger again = Ledger::of(mode);
    check(again.cars == g.ledger.cars && again.computers == g.ledger.computers && again.houses == g.ledger.houses && again.jacket == g.ledger.jacket, "all of it is saved");
  }
};
int main(int argc, char** argv) {
  options.shot = "none"; // leaves the saves alone
  options.region = argc > 1 ? argv[1] : "uk";
  const double begin = platform::now();
  if (!platform::open("Racer Legends", 320, 180, false) || !loadGL(platform::gl)) return 1;
  T::renderer.start();
  local.set(MODE, "civilian");
  startMode();
  Region r = Region::uk;
  for (int i = 0; i < 4; i++)
    if (options.region == worlds[i].key) r = Region(i);
  startWorld(r);
  useSignColors();
  startWardrobe();
  startCareer();
  startHouses();
  startModels();
  auto test = std::make_unique<Passenger>();
  std::printf("%s\n", world->city);
  test->run();
  test.reset();
  platform::close();
  std::printf("%d checks, %d wrong, %.0f s\n", checks, wrong, platform::now() - begin);
  return wrong ? 1 : 0;
}
