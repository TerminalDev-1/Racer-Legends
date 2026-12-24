// Leaves the country, in the real game: with the cab or the van, the plane
// nobody knows about, the hideout and the shooting outside it, and on a ticket
// from the airport.
// away [uk|pk|in|us] [civilian|criminal] [part 1-4] [folder for pictures]
#include "../engine/gl.hpp"
#include "../platform/platform.hpp"
#include "../src/career.hpp"
#include "../src/game.hpp"
#include "../src/houses.hpp"
#include "../src/river.hpp"
#include "../src/terminal-floor.hpp"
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
    if (folder.empty()) return;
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
  bool at(WayOut::Stage stage) { return g.escape->stage() == stage; }
  std::string hint() { return g.chances().hint; }
  void clear() {
    g.sky.climate.set("Sunny");
    g.sky.climate.hour = 14;
  }
  // Up to the hangar, one way or the other.
  void hangar() {
    WayOut& e = *g.escape;
    if (!check(at(WayOut::hangar) && g.shop && g.shop->style == HANGAR, "in the hangar")) return;
    wait(2.5), picture("hangar");
    g.look = 1.2, wait(0.5), picture("hangar-side"), g.look = 0;
    g.walker->x = g.room->speaker->x + 1.1, g.walker->z = g.room->speaker->z + 1.7;
    g.walker->yaw = bearing(g.walker->at(), g.room->speaker->at());
    wait(0.5);
    check(hint() == "Talk to him", "he is there to talk to: " + hint());
    picture("smuggler");
    g.key(Key::F);
    check(g.hud.saying().find("Smuggler") == 0 && hint() == "Get in the passenger seat & fly", "he says it is ready");
    g.key(Key::F);
    if (g.tickets.open) {
      wait(0.2), picture("where");
      check(g.tickets.choices.size() == 3, "three countries to pick from");
      g.key(Key::D1);
    }
    check(at(WayOut::flight) && g.reel, "off to " + e.city());
    static const std::pair<double, const char*> shots[] = {{2, "film-1"}, {4.5, "film-2"}, {9, "film-3"}, {13, "film-4"}, {17, "film-5"}, {20, "film-6"}, {24, "film-7"}};
    for (auto& [t, name] : shots) {
      until(30, [&, t = t] { return g.filmed >= t || g.elsewhere; });
      if (!g.elsewhere) picture(name);
    }
    until(60, [&] { return g.elsewhere; });
    check(g.elsewhere && Ledger::of(mode).region != world->key, "it lands in another country");
  }
  // By cab, by van, on foot at the hideout, or with a ticket.
  bool run(int part, int leg) {
    clear();
    WayOut& e = *g.escape;
    if (part == 3) return ticket(leg);
    if (leg == 1) return hideout(part), false;
    if (part == 1) {
      wait(0.3);
      check(g.spawnPickup() && g.pickup, "a cab is called");
      wait(1.4), picture("cab-coming");
      until(5, [&] { return e.ready(); });
      wait(0.6), picture("cab-here");
      check(g.walker && g.chances().key == 'C', "C gets in: " + hint());
      check(g.situation().alert.empty() || g.situation().alert != hint(), "said only once");
      g.key(Key::C);
      check(g.cab.has_value(), "in the cab");
      wait(4), picture("cab-ride");
      if (g.cab) {
        // There is somebody in the passenger seat, all of them inside the car.
        const P car = g.cab->at;
        for (int i = 0; i < 3; i++) {
          const double a = car.yaw + util::one<double>({2.2, 3.6, -PI / 2}, i);
          options.view = {car.x + 4.5 * std::sin(a), 1.7, car.z + 4.5 * std::cos(a), car.x, 0.9, car.z, 45};
          g.frame(0.001), g.frame(0.001), picture("cab-inside-" + std::to_string(i));
        }
        options.view.clear();
      }
      check(g.situation().alert.find("In the cab") == 0, g.situation().alert);
      check(until(30, [&] { return g.shop.has_value(); }), "it gets there by itself");
    } else {
      const Alley* a = g.closestAlley();
      if (!check(a, std::to_string(g.gaps.size()) + " alleys")) return false;
      e.tempt();
      until(20, [&] { return e.typing().empty() && !e.replies().empty(); });
      check(at(WayOut::asked) && e.log.size() == 2, "they write first");
      e.send("yes"), until(20, [&] { return !e.replies().empty(); });
      check(e.replies().size() == 3, "and ask where to");
      e.send(e.replies()[0].id), until(20, [&] { return !e.replies().empty(); });
      check(at(WayOut::alley), "an alley to " + e.to);
      e.send("show");
      check(g.pinned.has_value(), "marked on the map");
      g.seat(true);
      g.walker->x = a->front + a->side * 8, g.walker->z = a->z;
      g.police->cooldown = 60; // nobody drives past who knows them
      g.guideAlley();
      check(g.nav && g.nav->foot, "a way to walk there");
      check(until(40, [&] { return at(WayOut::coming); }), "far enough in");
      g.walker->stop(), g.nav.reset();
      g.walker->yaw = a->side > 0 ? -PI / 2 : PI / 2;
      wait(4), g.look = 0, picture("van-comes");
      wait(3), picture("van-backs");
      check(until(12, [&] { return e.ready(); }), "the van stands still");
      const P v = vanAt(*e.spot, e.van).at;
      g.walker->x = v.x - a->side * 4, g.walker->z = v.z;
      wait(0.5), picture("van-here");
      check(hint() == "Get in the van", hint());
      g.key(Key::F);
      check(until(6, [&] { return g.shop.has_value(); }), "keep your head down");
    }
    hangar();
    return g.elsewhere;
  }
  void hideout(int part) {
    WayOut& e = *g.escape;
    check(at(WayOut::taxi) && g.waiting && g.walker, "the brother's taxi waits: " + g.hud.saying());
    check(e.log.size() && e.log.back().from == BROTHER, "he has written");
    g.walker->yaw = bearing(g.walker->at(), *g.waiting);
    wait(1), picture("taxi");
    g.walker->x = g.waiting->x + 3, g.walker->z = g.waiting->z;
    wait(0.1);
    check(hint() == "Get in the taxi", hint());
    g.key(Key::C);
    check(until(6, [&] { return at(WayOut::brother) && g.shop && g.shop->style == HIDEOUT; }), "at his place");
    wait(3), picture("hideout");
    g.walker->z = 1.2, wait(0.3), picture("hideout-table");
    check(hint() == "Talk to your brother", hint());
    g.key(Key::F);
    check(at(WayOut::papers) && g.hud.saying().find("Big bro") == 0, "he explains");
    wait(0.2);
    for (int i = 0; i < 2; i++) std::printf("  %s\n", hint().c_str()), g.key(Key::F), wait(0.2);
    check(!g.ledger.alias.empty() && g.ledger.gun, "a new name and a gun: " + g.ledger.alias);
    g.walker->z = 3.2, wait(0.2);
    check(hint() == "Go outside", hint());
    g.key(Key::F);
    check(at(WayOut::armed) && !g.shop && g.police->ambushed, "outside, and they know");
    wait(1), picture("ambush");
    if (part == 1) {
      check(hint() == "Get in the car", hint());
      g.key(Key::F);
      check(!g.walker, "in the car");
      // Far away before they notice.
      const double way = g.vehicle.yaw ? 1 : -1;
      check(until(
                90, [&] { return at(WayOut::away); },
                [&] { g.vehicle.z = util::clamp(g.vehicle.z + way * 1.9, NORTH + 60, SOUTH - 60), g.vehicle.x = snap(g.vehicle.x) + laneSign * 2.2 * way * -1; }),
            "lost them: " + g.police->instruction());
      wait(12);
      check(e.log.back().text.find("you're free") != std::string::npos, "and the brother has heard");
      return;
    }
    // Stay and shoot.
    g.shoot();
    check(until(60, [&] { return g.police->fighting > 2; }, [&] { g.shoot(); }), "they stop and take cover");
    wait(0.6);
    g.shoot(), wait(0.1), picture("gunfight");
    std::printf("  %s\n", g.situation().alert.c_str());
    double least = 100;
    bool hit = false;
    const bool done = until(
        90, [&] { return g.police->units.empty(); },
        [&] {
          if (g.police->custody()) return;
          least = std::min(least, g.health);
          if (g.hurt > 0.2 && !hit) hit = true, picture("hit");
          g.health = std::max(g.health, 30.);
          if (g.walker) {
            for (auto& o : g.police->officers)
              if (!o->down) g.walker->yaw = bearing(g.walker->at(), o->at());
            g.shoot();
          }
        });
    check(done && !g.police->custody(), "nobody is left to shoot back");
    check(least < 100, "but it hurt: " + std::to_string(int(least)));
    wait(2), picture("after");
    check(at(WayOut::away), "and away");
  }
  bool ticket(int leg) {
    if (leg == 1) {
      check(g.walker && distance(g.walker->at(), {gateAt, aisle}) < 5, g.hud.saying());
      wait(0.6), picture("arrived");
      check(g.ledger.boarding.empty() && g.ledger.region == world->key, "the ticket is gone, and home is here now");
      check(until(
                60, [&] { return distance(g.walker->at(), g.vehicle) < 14; },
                [&] {
                  g.walker->yaw = PI / 2;
                  if (!g.walker->remaining) g.walker->start({});
                }),
            "out to the car");
      wait(0.2), picture("outside");
      return false;
    }
    g.seat(true);
    Walker& w = *g.walker;
    g.vehicle = {entrance - 30, aisle, PI / 2};
    w.x = entrance - 13, w.z = aisle, w.yaw = -PI / 2;
    wait(0.6), picture("terminal-front");
    w.x = entrance + 2;
    wait(0.6), picture("terminal");
    check(g.terminal->ribbon.find("Departures") == 0, g.terminal->ribbon);
    w.x = desk;
    wait(0.3);
    check(hint() == "Buy a ticket", hint());
    g.ledger.cash = 20;
    g.key(Key::F), g.key(Key::D1);
    check(g.tickets.open && g.ledger.boarding.empty(), "not for 20");
    wait(0.1), picture("too-poor"), g.key(Key::Escape);
    g.ledger.cash = 80;
    g.key(Key::F), wait(0.1), picture("tickets"), g.key(Key::D2);
    check(!g.tickets.open && g.ledger.cash == 30 && g.terminal->flights.destination(), "one ticket for 50: " + g.hud.saying());
    w.x = entrance + 18;
    wait(0.3), picture("gate");
    check(g.terminal->ribbon.find("Gate A1") != std::string::npos, g.terminal->ribbon);
    w.x = gateAt;
    wait(0.2);
    check(hint().find("Board for ") == 0, hint());
    g.key(Key::F);
    wait(2), picture("boarding");
    check(until(5, [&] { return g.reel != nullptr; }), "on board");
    static const std::pair<double, const char*> shots[] = {{1.5, "air-1"}, {4, "air-2"},  {7.5, "air-3"},  {11, "air-4"},
                                                           {15, "air-5"},  {19, "air-6"}, {22.5, "air-7"}, {24, "air-8"}};
    for (auto& [t, name] : shots) {
      until(30, [&, t = t] { return g.filmed >= t || g.elsewhere; });
      if (!g.elsewhere) picture(name);
    }
    until(30, [&] { return g.elsewhere; });
    check(g.elsewhere, "landed");
    return true;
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
  // Flying somewhere means building the city there, as the game itself does.
  for (int leg = 0; test->run(argc > 3 ? std::atoi(argv[3]) : 1, leg); leg++) {
    test.reset();
    options.region = Ledger::of(mode).region;
    for (int i = 0; i < 4; i++)
      if (options.region == worlds[i].key) r = Region(i);
    startWorld(r);
    startWardrobe();
    startCareer();
    startHouses();
    startModels();
    test = std::make_unique<Passenger>();
    std::printf("%s\n", world->city);
  }
  test.reset();
  platform::close();
  std::printf("%d checks, %d wrong, %.0f s\n", checks, wrong, platform::now() - begin);
  return wrong ? 1 : 0;
}
