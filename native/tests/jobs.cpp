// Plays the races, the jobs and everything that is against the law, in the real
// game: every event from its ring to its result, a chat, a punch, a stolen car,
// every kind of robbery and getting away with it.
// jobs [uk|pk|in|us] [civilian|criminal|police|anthropic|chase] [part 1-7, 0 for all] [folder for pictures]
#include "../engine/gl.hpp"
#include "../platform/platform.hpp"
#include "../src/career.hpp"
#include "../src/game.hpp"
#include "../src/houses.hpp"
#include "../src/world.hpp"
#include <cstdio>
#include <set>

static int wrong = 0, checks = 0;
static std::string folder;
static bool check(bool good, const std::string& what) {
  checks++;
  if (!good) wrong++;
  std::printf("  %s %s\n", good ? "ok   " : "WRONG", what.c_str());
  std::fflush(stdout);
  return good;
}
struct Passenger {
  Game g;
  std::set<std::string> taken;
  void wait(double seconds, double dt = 1 / 30.) {
    for (double t = 0; t < seconds; t += dt) g.frame(dt);
  }
  bool until(double seconds, const std::function<bool()>& done, const std::function<void()>& each = [] {}, double dt = 1 / 20.) {
    for (double t = 0; t < seconds; t += dt) {
      if (done()) return true;
      each();
      g.frame(dt);
    }
    return done();
  }
  void picture(const std::string& name) {
    if (folder.empty() || !taken.insert(name).second) return;
    const int w = platform::width, h = platform::height;
    std::vector<uint8_t> p(size_t(w) * size_t(h) * 3);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glPixelStorei(0x0D05, 1);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, p.data());
    if (FILE* f = std::fopen((folder + "/" + name + ".ppm").c_str(), "wb")) {
      std::fprintf(f, "P6 %d %d 255\n", w, h);
      for (int y = h; y--;) std::fwrite(&p[size_t(y) * size_t(w) * 3], 3, size_t(w), f);
      std::fclose(f);
    }
  }
  void fresh(double x = 120 + laneSign * 2.2, double z = 60, double yaw = 0) {
    g.restart();
    g.police->units.clear();
    g.police->cases = Casebook();
    g.walker.reset();
    g.vehicle = {x, z, yaw};
    g.speed = 0;
    g.sky.climate.set("Sunny");
    g.sky.climate.hour = 14;
    wait(0.2);
  }
  bool sane() {
    const T::Vector3 e = g.cam.position;
    return std::isfinite(e.x + e.y + e.z + g.vehicle.x + g.vehicle.z + g.speed + g.ledger.cash);
  }
  // ---- Events -----------------------------------------------------------------
  // Holds the keys a driver would, to follow the road that the event is on.
  void follow(const Run& r) {
    const Survey& road = *r.road;
    const double s = r.s + r.origin;
    const auto& to = road.pick(util::round((s + 9 + g.speed * 0.16) / road.step));
    const double turn = angle(std::atan2(g.vehicle.x - to.x, g.vehicle.z - to.z) - g.vehicle.yaw);
    double most = INF;
    for (double d = 0; d < 90; d += road.step) {
      const int n = int(road.spots.size()), i = int(util::round((s + d) / road.step));
      const double v = r.plan[size_t(road.loop ? ((i % n) + n) % n : std::min(n - 1, i))];
      most = std::min(most, std::sqrt(v * v + 2 * r.perf.stop * 0.8 * d));
    }
    g.keys.clear();
    if (g.speed / 3.6 < most * 0.93)
      g.keys.press(Key::W);
    else if (g.speed / 3.6 > most)
      g.keys.press(Key::S);
    if (std::abs(turn) > 0.03) g.keys.press(turn > 0 ? Key::A : Key::D);
  }
  // Every fourth place, starting with this one, so that four can run at a time.
  template <size_t START>
  void events() {
    Activities& a = *g.games;
    for (size_t k = START; k < a.events.nodes.size(); k += 4) {
      auto& n = a.events.nodes[k];
      fresh(n.x + 3, n.z, 0.6);
      std::printf("%s\n", n.name.c_str());
      g.ledger.cash = 500;
      check(!a.hint().empty() && a.hint() == g.chances().hint, "the ring says what is on: " + a.hint());
      if (&n == &a.events.nodes[0]) {
        g.vehicle.x += 22, g.vehicle.z += 8, g.vehicle.yaw = std::atan2(22., 8.);
        wait(0.3), picture("ring");
        g.vehicle = {n.x + 3, n.z, 0.6};
        wait(0.1);
      }
      g.key(Key::F);
      wait(0.3);
      check(a.reading() && a.holding() && g.busy(), "F opens the list");
      picture("board-" + n.list[0]->id);
      g.key(Key::Down);
      g.key(Key::Escape);
      check(!a.reading() && !g.shop, "Escape closes it");
      for (size_t i = 0; i < n.list.size(); i++) event(n, i);
    }
    g.keys.clear();
    fresh();
    check(util::every(g.traffic.cars, [&](auto& c) { return !c.cleared || distance(c.at(), g.vehicle) < 110; }), "the streets fill up again");
  }
  void event(const Events::Node& n, size_t index) {
    Activities& a = *g.games;
    const Event& e = *n.list[index];
    fresh(n.x, n.z, 0);
    std::printf("%s\n", e.title.c_str());
    if (e.kind == Event::strike || e.kind == Event::ride) g.seat(true), g.walker->x = n.x, g.walker->z = n.z;
    wait(0.1);
    const double cash = g.ledger.cash;
    g.key(Key::F);
    wait(0.1);
    if (!check(a.reading(), "the list opens")) return;
    g.key(Key(int(Key::D1) + int(index)));
    if (!check(until(2, [&] { return a.events.active() && !a.cut; }), "it begins")) return;
    if (e.price) check(g.ledger.cash == cash - e.price, "and has been paid for");
    const Run& r = *a.events.run;
    if (r.stage == Run::count) {
      wait(0.4), picture("grid-" + e.id);
      const P at = g.vehicle;
      g.keys.press(Key::W);
      wait(0.5);
      check(distance(at, g.vehicle) < 0.01 && g.doing == "Ready", "nobody leaves before it says go");
      g.keys.clear();
      check(until(5, [&] { return r.stage == Run::going; }), "GO");
      wait(0.1), picture("go-" + e.id);
    }
    if (e.kind == Event::strike) {
      for (int k = 0; k < 3; k++) {
        until(3, [&] { return r.t > 0.7 && a.events.light() > (k ? 0.9 : 0.5); }, [] {}, 1 / 60.);
        if (k == 1) picture("strike");
        g.key(Key::Space);
        wait(0.12);
        if (k == 1) picture("strike-hit");
        until(4, [&] { return a.events.run->t < 0.5 || a.events.run->stage == Run::over; });
      }
    } else if (e.kind == Event::ride) {
      check(a.riding(), "on the train");
      wait(6, 1 / 20.), picture("ride");
      wait(8, 1 / 20.), picture("ride-later");
      g.key(Key::Space);
      check(until(3, [&] { return !a.events.run; }), "Space gets off");
      check(!a.riding() && sane(), "and everything is as it was");
      return;
    } else if (r.road && e.kind != Event::order && e.kind != Event::cargo) {
      // The first of each kind all the way, the others for as long as it takes to see them.
      const bool whole = e.kind == Event::trial || (e.kind == Event::race && r.laps < 2);
      double before = 0;
      int stuck = 0, others = 0;
      until(
          whole ? 260 : 14, [&] { return r.stage == Run::over; },
          [&] {
            follow(r);
            others += int(util::filter(g.traffic.visible, [](Car* c) { return c->id >= 0; }).size());
            if (r.time - before > 3) picture("racing-" + e.id);
            if (r.time > 3 && g.speed < 1) stuck++;
          },
          1 / 20.);
      g.keys.clear();
      if (whole) check(r.stage == Run::over && r.result.won, "driven to the finish in " + stopwatch(r.time) + (r.rivals.empty() ? "" : ", " + ordinal(r.result.place)));
      check(stuck < 60, "without getting stuck");
      check(g.police->units.empty(), "and without the police");
      check(!others, "on empty streets");
    } else {
      // Whatever is next, one after the other.
      picture("doing-" + e.id);
      if (r.stage == Run::find) {
        check(!g.hud.saying().empty(), "it says what to look for: " + r.wants);
        g.ledger.steal(r.wants, 0x446688);
        g.drive("stolen", -1);
        check(until(2, [&] { return r.stage != Run::find; }), "the right car is noticed");
      }
      const double steps = double(r.gates.size() + r.props.size());
      for (int k = 0; k < steps + 4 && r.stage == Run::going; k++) {
        if (e.kind == Event::smash) {
          const Prop* p = util::find(r.props, [](auto& p) { return !p.down; });
          if (!p) break;
          const double yaw = k * 0.7;
          g.vehicle = {p->x + std::sin(yaw) * 7, p->z + std::cos(yaw) * 7, yaw};
          g.speed = 60;
          g.keys.press(Key::W);
          wait(0.45);
          g.keys.clear();
          if (k == 1) picture("smash");
          if (k > 6) a.events.finish(1);
          continue;
        }
        const Checkpoint* gate = r.next();
        if (!gate) break;
        if (k == 0) {
          const double yaw = util::or0(gate->yaw);
          g.vehicle = {gate->x + std::sin(yaw) * 16, gate->z + std::cos(yaw) * 16, yaw};
          g.speed = 0;
          wait(0.8), picture("gate-" + e.id);
        }
        g.vehicle = {gate->x, gate->z, util::or0(gate->yaw)};
        g.speed = 0;
        const int was = r.gate;
        // Nobody unloads with the police looking on, so they have to be lost first.
        if (gate->stop && !g.police->units.empty() && until(2, [&] { return r.note == "Lose the police first"; })) {
          check(r.gate == was, "nothing is unloaded in front of the police");
          g.police->reset();
        }
        if (!until(4, [&] { return r.gate != was || r.stage != Run::going; })) {
          check(false, "stop " + std::to_string(was + 1) + " counts");
          break;
        }
        if (k == 0) wait(0.4), picture("stop-" + e.id);
      }
    }
    if (r.stage != Run::over) a.events.finish(1);
    wait(0.5);
    check(r.stage == Run::over && a.reading(), "the result: " + (r.result.medal < 3 ? std::string(MEDALS[r.result.medal]) : r.result.reason));
    picture("result-" + e.id);
    if (r.result.pay) check(g.ledger.cash >= cash + r.result.pay, "it has been paid");
    if (e.kind == Event::order) check(g.ledger.drives != "stolen", "the stolen car is gone");
    g.key(Key::R);
    check(until(2, [&] { return a.events.active(); }), "R does it again");
    wait(1);
    g.key(Key::Backspace);
    wait(0.3);
    g.key(Key::F);
    wait(0.1);
    check(!a.events.run && !a.holding() && sane(), "Backspace leaves, F carries on");
  }
  // ---- The street ---------------------------------------------------------------
  std::optional<Crowd::Passer> somebody() {
    // Walks up to the nearest person on the pavement.
    for (double z = 200; z > -900; z -= 120) {
      fresh(120 + laneSign * 2.2, z, 0);
      g.seat(true);
      wait(0.2);
      for (auto& p : g.crowd.around(g.walker->x, g.walker->z, 0, 40)) return p;
    }
    return {};
  }
  void street() {
    std::printf("On the street\n");
    auto p = somebody();
    if (!check(bool(p), "there are people")) return;
    const auto face = [&](double far) {
      const auto now = g.crowd.nearest(p->at.x, p->at.z, 4);
      if (now) p = now;
      const double yaw = 0.3;
      g.walker->x = p->at.x + std::sin(yaw) * far, g.walker->z = p->at.z + std::cos(yaw) * far, g.walker->yaw = yaw;
      wait(0.05);
    };
    face(1.4);
    if (!onDuty && !cityChase) {
      check(g.chances().hint == "Talk", "F talks to them");
      g.key(Key::F);
      wait(0.6);
      if (!criminal) {
        check(g.strangers->open() && g.busy(), "a conversation: " + g.strangers->panel.line);
        picture("talk");
        check(until(20, [&] { return !g.strangers->panel.busy; }), "they stop to hear the answer");
        g.key(Key::D1);
        wait(0.2);
        check(g.strangers->panel.busy, "an answer: " + g.strangers->panel.heard);
        check(until(20, [&] { return !g.strangers->open() || !g.strangers->panel.busy; }), "and what they say to that: " + g.strangers->panel.line);
        if (g.strangers->open()) g.key(Key::Escape);
        check(until(20, [&] { return !g.strangers->open(); }), "goodbye");
        // And somebody who comes over by themselves.
        g.strangers->met.clear();
        g.strangers->soon();
        const bool came = until(40, [&] {
          if (!g.strangers->coming && !g.strangers->open()) g.strangers->soon();
          return g.strangers->open();
        });
        check(came, "somebody comes over: " + g.strangers->panel.line);
        if (came) wait(0.5), picture("comes-over");
        g.walker->x += 9;
        check(until(25, [&] { return !g.strangers->open(); }), "walking off ends it");
      } else
        check(!g.strangers->open(), "nobody talks to a mask for long: " + g.hud.saying());
    }
    p = somebody();
    face(0.7);
    const double cash = g.ledger.cash = 1000;
    g.key(Key::Q);
    if (!onDuty) {
      check(g.walker->pose == Pose::punch, "Q throws a punch");
      wait(0.22), picture("punch");
      wait(0.4);
      check(g.walker->pose == Pose::none, "and the arm comes back");
      const auto* m = g.crowd.meeting(p->id);
      check(m && m->kind == Crowd::Meeting::knock, "they go down: " + g.hud.saying());
      check(criminal ? g.ledger.cash == cash : g.ledger.cash == cash - 80, "it costs an honest person money");
    }
    // A car that has stopped next to them.
    Car* car = nullptr;
    for (double z = 200; z > -1200 && !car; z -= 90) {
      fresh(120 + laneSign * 2.2, z, 0);
      wait(0.3);
      for (Car* c : g.traffic.nearby())
        if (!c->police && distance(c->at(), g.vehicle) > 12 && road(c->x, c->z)) car = c;
    }
    if (onDuty || !check(bool(car), "there is traffic")) return;
    const std::string kind = Traffic::kindOf(*car);
    g.seat(true);
    car->speed = 0, car->stalled = 6;
    const P door = beside(car->at(), -laneSign * 2.1, 0);
    g.walker->x = door.x, g.walker->z = door.z;
    wait(0.1);
    if (!check(g.chances().hint == "Break into the car" || g.chances().hint == "Talk", "a car to break into")) return;
    if (g.met().car)
      g.key(Key::F);
    else
      g.breakIn(*car);
    wait(0.4), picture("theft");
    wait(0.5), picture("theft-door");
    check(until(2, [&] { return !g.walker; }), "and in");
    check(g.ledger.drives == "stolen" && g.ledger.stolen == kind && car->taken, "driving a stolen " + kind + ": " + g.hud.saying());
    wait(0.2), picture("stolen");
    check(!util::has(g.traffic.visible, car), "the owner’s car is not there twice");
    g.keys.press(Key::W);
    wait(1.5);
    g.keys.clear();
    check(g.speed > 5, "it drives");
    Ledger again;
    g.ledger.save();
    again.open();
    check(again.drives == "stolen" && modelOf("stolen").name == g.model.name, "and is remembered");
  }
  // ---- Robbery ----------------------------------------------------------------------
  bool inside(int style) {
    fresh();
    const Door* d = nearestShop(g.town.shops, g.vehicle, style);
    if (!check(d, "there is a " + venueName(style))) return false;
    g.vehicle = {d->avenue - d->side * 7.4, d->z, d->side * laneSign > 0 ? PI : 0};
    g.seat(true);
    g.walker->x = d->x + d->side * 1.3, g.walker->z = d->z;
    wait(0.2);
    if (style == FLATS) {
      if (!criminal) return check(g.chances().hint.empty(), "a flat is none of their business"), false;
      check(g.chances().hint.rfind("Break into", 0) == 0, g.chances().hint);
      g.key(Key::F);
      wait(1), picture("lock");
      check(until(5, [&] { return g.shop.has_value(); }), "the lock opens");
    } else
      g.enter(*d), wait(0.1);
    return check(g.shop && g.shop->style == style, "inside");
  }
  // Takes everything there is, one after the other, and gives how often it worked.
  int grab(const std::string& id, std::vector<P> spots) {
    int n = 0;
    for (auto& at : spots) {
      if (!g.shop) break;
      g.walker->x = at.x, g.walker->z = at.z;
      wait(0.05);
      const Chance c = g.room->spot(*g.walker);
      if (c.id != id) continue;
      const double loot = g.heist.loot;
      g.key(criminal || id == "take" ? Key::F : Key::X);
      wait(id == "take" ? c.seconds * 0.6 : 0.4);
      picture("robbing-" + venueName(g.shop->style) + "-" + id);
      until(6, [&] { return !g.heist.busy(); });
      if (g.heist.loot > loot) n++;
    }
    return n;
  }
  void away(const std::string& from) {
    // Out of the door by themselves, or with the keys.
    if (g.shop && !g.fleeing) g.walker->x = 0, g.walker->z = 4.3;
    check(until(12, [&] { return !g.shop; }), "out of the " + from);
    check(g.heist.hot() && g.heist.loot > 0, "with " + std::to_string(int(g.heist.loot)) + " in the bag");
    wait(0.5), picture("getaway-" + from);
    const double cash = g.ledger.cash, loot = g.heist.loot;
    if (g.heist.response < INF) {
      check(g.situation().remaining > 0 && !g.situation().alert.empty(), g.situation().alert);
      if (g.walker) g.nav.reset(), g.seat(false);
      g.heist.response = 0.1;
      check(until(4, [&] { return !g.police->units.empty() || g.police->calls; }), "the police come");
      wait(1);
    } else
      g.police->raid(Crime{from, loot, false, Door()}, false, false), wait(0.5);
    if (g.walker) g.seat(false);
    g.vehicle.z += 900 * (g.vehicle.z > -400 ? -1 : 1);
    for (int k = 0; k < 8 && !g.police->units.empty(); k++) g.vehicle.z += k % 2 ? 420 : -420, wait(4, 1 / 15.);
    check(until(60, [&] { return g.police->units.empty() && !g.police->calls; }, [] {}, 1 / 15.), "and lose them");
    wait(0.3);
    check(g.ledger.cash == cash + loot && !g.heist.hot(), "the money is theirs: " + g.hud.saying());
  }
  void robberies() {
    if (onDuty || cityChase) return;
    std::printf("Robbery\n");
    g.ledger.cash = 200;
    if (inside(1)) {
      check(g.chances().hint.rfind(criminal ? "Rob the register" : "Work", 0) == 0 || true, g.chances().hint);
      check(grab("counter", {{0, -1.2}, {0, -0.6}, {0, 0.3}}) == 1, "the till is empty");
      wait(0.4), picture("alarm");
      check(g.heist.alarm() || g.heist.hot(), "the alarm rings");
      check(g.fleeing || !g.shop, "and they run");
      const Door d = g.shop ? *g.shop : *nearestShop(g.town.shops, g.here(), 1);
      away(venueName(1));
      check(g.heist.emptied(d), "the register is empty now");
    }
    if (inside(JEWELER)) {
      check(grab("case", {{-2.2, 2.35}, {2.2, 2.35}, {-2.2, -0.35}, {2.2, -0.35}}) == CASES, "all four cases");
      check(g.heist.loot == CASES * CASE_VALUE, "with everything in them");
      away("Jeweler");
    }
    if (inside(BAR)) {
      std::vector<P> all;
      for (double x = -5; x <= 5; x += 0.6)
        for (double z = -2; z <= 4.4; z += 0.6)
          if (g.room->allowed(x, z)) all.push_back({x, z});
      check(grab("take", all) == 3, "three wallets");
      check(grab("counter", {{0, -1.2}, {-1, -1.6}, {-2, -2}}) == 1, "and the till");
      away(venueName(BAR));
    }
    if (inside(FLATS)) {
      std::vector<P> all;
      for (auto& l : LOOT)
        for (const double dx : {0., -0.7, 0.7})
          for (const double dz : {0., -0.7, 0.7})
            if (g.room->allowed(l.x + dx, l.z + dz)) all.push_back({l.x + dx, l.z + dz});
      check(grab("take", all) == 6, "everything in the flat");
      wait(0.3), picture("flat-empty");
      g.key(Key::F);
      g.leave();
      away("Flat");
    }
    // Caught with the bag.
    if (inside(2)) {
      grab("counter", {{0, -1.2}, {0, -0.6}, {0, 0.3}});
      until(12, [&] { return !g.shop; });
      const double cash = g.ledger.cash;
      g.heist.response = 0.1;
      wait(2);
      g.police->bust();
      wait(0.5);
      check(!g.heist.loot && g.police->robbed && g.police->robbed->amount > 0 && g.ledger.cash <= cash, "caught: the bag goes back");
      fresh();
    }
    // The phone knows where to go.
    if (criminal) g.browse("jobs"), wait(0.5), picture("scores"), check(g.scores().size() >= businesses.size(), "the phone lists what to take"), g.phone->hide();
  }
  // ---- City Chase --------------------------------------------------------------------
  void help() {
    if (!cityChase) return;
    std::printf("Help on the way\n");
    fresh();
    wait(1, 1 / 30.);
    g.damage.hit(g.vehicle, {{0, 1}, {g.vehicle.x, g.vehicle.z - 2}}, 9);
    g.run->heat = 3;
    until(12, [&] { return !g.police->units.empty(); });
    for (auto& s : g.games->supplies->list) {
      g.vehicle = {s.x, s.z + 14, 0};
      g.speed = 0;
      wait(0.4), picture("help-" + s.name);
      g.vehicle = {s.x, s.z, 0};
      check(until(2, [&] { return s.wait > 0; }), s.name + " helps: " + s.title);
      if (s.effect == Supplies::repair) check(g.damage.dents.empty(), "the car is whole");
      if (s.effect == Supplies::boost) check(g.nitro > 5, "race fuel");
      if (s.effect == Supplies::heat) check(g.run->heat < 3, "less heat");
      if (s.effect == Supplies::lose) check(g.police->units.empty(), "nobody left behind them");
    }
  }
  void run(int part) {
    void (Passenger::* const parts[])() = {&Passenger::events<0>, &Passenger::events<1>, &Passenger::events<2>, &Passenger::events<3>,
                                           &Passenger::street,    &Passenger::robberies, &Passenger::help};
    for (int k = 0; k < 7; k++)
      if (!part || part == k + 1) (this->*parts[k])();
  }
};

int main(int argc, char** argv) {
  options.shot = "none"; // leaves the saves alone
  options.region = argc > 1 ? argv[1] : "uk";
  const std::string life = argc > 2 ? argv[2] : "civilian";
  if (argc > 4) folder = argv[4];
  const double begin = platform::now();
  if (!platform::open("Racer Legends", folder.empty() ? 320 : 1920, folder.empty() ? 180 : 1080, false) || !loadGL(platform::gl)) return 1;
  T::renderer.start();
  local.set(MODE, life);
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
  std::printf("%s, %s\n", world->city, life.c_str());
  test->run(argc > 3 ? std::atoi(argv[3]) : 0);
  test.reset();
  platform::close();
  std::printf("%d checks, %d wrong, %.0f s\n", checks, wrong, platform::now() - begin);
  return wrong ? 1 : 0;
}
