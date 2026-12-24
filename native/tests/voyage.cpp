// The car in the river: the rules of the dive, the boat and the river police,
// and then the same thing the way a player sees it.
// voyage [uk|pk|in|us] [part, or 0 for all] [folder for pictures] [hour]
#include "../engine/gl.hpp"
#include "../platform/platform.hpp"
#include "../src/career.hpp"
#include "../src/game.hpp"
#include "../src/voices.hpp"
#include "../src/world.hpp"
#include <cstdio>

static int wrong = 0, checks = 0;
static std::string folder;
static bool check(bool good, const std::string& what) {
  checks++;
  if (!good) wrong++;
  std::printf("  %s %s\n", good ? "ok   " : "WRONG", what.c_str());
  std::fflush(stdout);
  return good;
}
// ---- The rules by themselves, as in voyage.test.js ---------------------------------
constexpr double TICK = 1 / 30.;
static const Craft craft{26, 1, 1};
struct Sail {
  std::vector<Voyage::News> seen;
  Voyage sea{[this](auto what, auto&) { seen.push_back(what); }};
};
static void dives() {
  using N = Voyage::News;
  int fine = 0, all = 0;
  std::vector<P> starts{{-5, -100, PI / 2}, {-6, 40, 1.2}, {-5, -700, PI / 2}, {-5, -780, PI / 2}, {-5, 78, PI / 2}};
  if (region == Region::uk) starts.push_back({-100, -355, PI});
  for (const P& from : starts)
    for (double v : {5., 14., 60.}) {
      Sail t;
      P car = from;
      all++;
      if (!t.sea.dive(car, v)) continue;
      double lowest = 0;
      for (double s = 0; s < 12 && !t.sea.sailing(); s += TICK) t.sea.update(TICK, car, 0, 0, craft), lowest = std::min(lowest, t.sea.y);
      fine +=
          t.sea.sailing() && lowest < WATER - 3 && lowest > -9 && wet(car.x, car.z) && t.seen == std::vector{N::glide, N::rail, N::splash, N::unfold, N::rise, N::breach, N::boat};
    }
  check(fine == all, "straight into the railing always ends up as a boat, " + std::to_string(fine) + " of " + std::to_string(all));
  Voyage idle;
  check(!idle.dive({-5, -100, 0}, 20) && !idle.dive({-5, -100, PI / 2}, 3) && !idle.dive({120, -100, PI / 2}, 30), "along the kerb, or slowly, nothing happens");
  fine = 0;
  for (double pause : {0.05, 1., 2., 4., 6.}) {
    Sail t;
    P car{-5, -100, PI / 2};
    t.sea.dive(car, 15);
    for (double s = 0; s < pause; s += TICK) t.sea.update(TICK, car, 0, 0, craft);
    t.sea.skip(car);
    fine += t.sea.sailing() && wet(car.x, car.z) && std::count(t.seen.begin(), t.seen.end(), N::rail) == 1;
  }
  check(fine == 5, "the film can be skipped at any moment");
}
static void sails() {
  Voyage sea;
  P car{-100, 200, 0};
  sea.settle();
  for (double t = 0; t < 12; t += TICK) sea.update(TICK, car, 1, 0, craft);
  check(sea.speed() > 22 && sea.speed() <= 26.5, "top speed " + std::to_string(sea.speed()));
  const double was = car.yaw;
  for (double t = 0; t < 1; t += TICK) sea.update(TICK, car, 1, 1, craft);
  check(car.yaw > was + 0.3, "it turns");
  bool inside = true;
  for (double t = 0; t < 120 && sea.sailing(); t += TICK) {
    const double s = std::sin(t * 0.7);
    sea.update(TICK, car, 1, s < 0 ? -1 : 1, craft);
    if (!sea.sailing())
      inside &= util::some(slips, [&](auto& p) { return std::abs(p.z - car.z) < 5; });
    else
      inside &= car.x < EAST && car.x > WEST && std::abs(sea.y - WATER) < 1.2;
  }
  check(inside, "two minutes of wild steering never leave the water");
  Sail t;
  const Slip& slip = slips[0];
  P up{slip.x - 60, slip.z, -PI / 2};
  t.sea.settle();
  for (double s = 0; s < 30 && t.sea.sailing(); s += TICK) t.sea.update(TICK, up, 1, 0, craft);
  check(t.seen.back() == Voyage::News::land && up.x > slip.x - 15 && up.x < slip.x, "a slipway turns it back into a car");
  for (double s = 0; s < 2; s += TICK) up.x += 0.3, t.sea.update(TICK, up, 0, 0, craft);
  check(t.sea.k == 0 && std::abs(t.sea.y) < 0.01, "and folds the hull away");
  t.sea.launchHere(up, 5);
  check(t.sea.sailing(), "and a car into a boat");
}
static void chases() {
  using N = Marine::News;
  const double lane = region == Region::uk ? -82 : (EAST + WEST) / 2;
  for (int way = 0; way < 4; way++) {
    std::vector<N> seen;
    Marine police([&](N what, auto&) {
      if (what != N::bump) seen.push_back(what);
    });
    Gunfire guns;
    Voyage sea;
    P car{lane, way > 1 ? 180. : 100., 0};
    sea.settle();
    police.call(2);
    const bool weave = way == 3, shot = way > 1;
    for (double t = 0; t < 200 && police.phase; t += TICK) {
      const double side = weave && police.range && police.range < 50 ? int(t / 1.5) % 2 ? 0.45 : -0.45 : 0,
                   turn = way ? util::clamp(((car.x - lane) * 0.02 + side - car.yaw) * 4, -1, 1) : 0;
      sea.update(TICK, car, way > 0, turn, {craft.top * (police.hull ? 1 : 0.06)});
      if (const auto push = police.update(TICK, car, sea.v, craft.top)) sea.v.x += push->push.x, sea.v.z += push->push.z;
      if (!shot) continue;
      const std::vector<Gunfire::Target> me{{car.x, car.z, 1.7, Gunfire::player, [&](auto& s) { police.struck(s.power); }}};
      for (auto* b : police.shooters(car, sea.v)) guns.aim(b, {b->x, 1, b->z}, {car.x, 0, car.z, sea.v.x, sea.v.z}, RIFLE, TICK);
      guns.update(TICK, me, [](double, double) { return false; });
    }
    static double straight = 0;
    if (way == 0) check(seen == std::vector{N::called, N::chase, N::bust}, "police boats catch whoever stops");
    if (way == 1) check(seen == std::vector{N::called, N::chase, N::fire, N::lost}, "and lose whoever outruns them");
    if (way == 2) straight = police.hull;
    if (way == 3)
      check(police.hull > straight && seen.back() == N::lost,
            "weaving dodges shots that hit a straight run, hull " + std::to_string(int(police.hull)) + " against " + std::to_string(int(straight)));
  }
}
// ---- In the game -------------------------------------------------------------------
struct Passenger {
  Game g;
  void wait(double seconds, double dt = TICK) {
    for (double t = 0; t < seconds; t += dt) g.frame(dt);
  }
  bool until(double seconds, const std::function<bool()>& done, double dt = TICK) {
    for (double t = 0; t < seconds; t += dt) {
      if (done()) return true;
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
  void splash() {
    g.vehicle = {-5, -100, PI / 2};
    g.speed = 60;
    g.keys.press(Key::W);
    check(until(2, [&] { return g.sea.film(); }), "through the railing");
    const auto at = [&](Voyage::Mode mode, double t, const char* name) {
      check(until(8, [&] { return g.sea.mode == mode && g.sea.t >= t; }), std::string("the film gets to ") + name), picture(name);
    };
    at(Voyage::fall, 0.15, "1-railing");
    at(Voyage::fall, 0.6, "2-fall");
    at(Voyage::sink, 0.25, "3-splash");
    at(Voyage::sink, 1.6, "4-sink");
    at(Voyage::turning, 0.9, "5-hull");
    at(Voyage::turning, 2.2, "6-floats");
    at(Voyage::rising, 1.0, "7-up");
    at(Voyage::boat, 0.4, "8-boat");
    check(!g.ledger.history.empty() && g.ledger.history[0].title.find("Criminal damage") != std::string::npos, "the railing is paid for");
    check(g.marine.phase == Marine::called, "and the river police are called");
    g.keys.press(Key::W);
    wait(5), picture("9-sailing");
    check(g.sea.speed() > 12, "it goes, " + std::to_string(int(g.mph())) + " mph");
    g.keys.press(Key::D), wait(1), picture("bend"), g.keys.release(Key::D);
    g.key(Key::V), wait(0.4), picture("wheel"), g.key(Key::V);
    g.look = 2.6, g.dragged = true, g.frame(TICK), g.look = 2.6, g.dragged = true, g.frame(TICK), picture("face"), g.look = 0;
    g.act("Exit"), check(g.hud.saying().find("on the water") != std::string::npos, "nobody gets out here");
    g.keys.clear();
  }
  // Swims off by itself, wherever there is room.
  void afloat(double x, double z, double yaw) {
    g.vehicle = {x, z, yaw};
    g.sea.settle();
    g.police->afloat = true;
  }
  void police() {
    const double lane = region == Region::uk ? -82 : (EAST + WEST) / 2;
    afloat(lane, 100, 0);
    g.marine.call(0.5);
    check(until(3, [&] { return g.marine.phase == Marine::chase; }), "two boats come");
    wait(2.5), picture("coming");
    check(until(25, [&] { return g.marine.range < 14; }), "and get there");
    g.look = 0.7, picture("alongside");
    g.marine.seconds = 9;
    g.keys.press(Key::W);
    wait(1), g.look = 2.7, g.frame(TICK), g.look = 2.7, g.frame(TICK), picture("behind"), g.look = 0;
    wait(5), picture("shooting");
    check(until(20, [&] { return g.marine.hull < 100; }), "their rounds hit");
    wait(0.1), picture("hit");
    g.keys.clear(), g.keys.press(Key::S);
    until(12, [&] { return g.sea.speed() < 1; }), g.keys.clear();
    check(until(20, [&] { return g.police->custody(); }), "whoever stops is arrested");
    g.keys.clear();
    wait(1), picture("busted");
  }
  void shore() {
    const Slip& s = slips[0];
    afloat(s.x + s.out * 45, s.z, s.out < 0 ? -PI / 2 : PI / 2);
    wait(0.5), picture("slipway");
    g.keys.press(Key::W);
    check(until(12, [&] { return !g.sea.mode; }), "up a slipway");
    wait(0.35), picture("ramp");
    check(until(8, [&] { return !g.police->afloat; }), "and back on the road");
    g.keys.clear(), g.keys.press(Key::S), wait(1), picture("street");
    g.keys.clear();
    g.vehicle = {s.x - s.out * 5, s.z, s.out < 0 ? PI / 2 : -PI / 2}, g.speed = 20;
    g.keys.press(Key::W);
    check(until(8, [&] { return g.sea.sailing(); }), "down it again");
    wait(0.5), picture("launched");
    g.keys.clear();
  }
  void crossing() {
    afloat(region == Region::uk ? -82 : (EAST + WEST) / 2, NORTH + 40, 0);
    wait(0.5);
    check(g.chances().hint == "Cross the open sea", "the way out to sea is offered"), picture("offer");
    g.key(Key::F), wait(0.5), picture("where");
    check(g.tickets.open && g.tickets.choices.size() == 3, "three countries to go to");
    g.key(Key::D1);
    wait(1.5), picture("crossing");
    check(until(5, [&] { return g.elsewhere; }), "and over there");
  }
  void arrived() {
    check(g.sea.sailing() && g.escape->stage() == WayOut::landing, std::string("off the coast of ") + world->city);
    wait(1), picture("arrived");
    g.keys.press(Key::W);
    check(until(14, [&] { return g.escape->stage() == WayOut::taxi; }), "ashore, and the taxi is there");
    g.keys.clear(), g.keys.press(Key::S), wait(1.5), picture("taxi");
    g.keys.clear();
  }
};
static void open(const std::string& key) {
  Region r = Region::uk;
  for (int i = 0; i < 4; i++)
    if (key == worlds[i].key) r = Region(i);
  startWorld(r);
}
int main(int argc, char** argv) {
  options.shot = "none"; // leaves the saves alone
  options.region = argc > 1 ? argv[1] : "uk";
  if (argc > 3) folder = argv[3];
  if (argc > 4) options.time = argv[4];
  const int w = std::getenv("W") ? std::atoi(std::getenv("W")) : 1920, h = std::getenv("H") ? std::atoi(std::getenv("H")) : 1080;
  if (!platform::open("Racer Legends", folder.empty() ? 320 : w, folder.empty() ? 180 : h, false) || !loadGL(platform::gl)) return 1;
  T::renderer.start();
  local.set(MODE, "civilian");
  startMode();
  open(options.region);
  useSignColors();
  startWardrobe();
  startCareer();
  startModels();
  options.sky = "Sunny";
  const int part = argc > 2 ? std::atoi(argv[2]) : 0;
  auto test = std::make_unique<Passenger>();
  std::printf("%s\n", world->city);
  if (!part || part == 1) dives(), sails(), chases();
  if (!part || part == 2) test->splash();
  if (!part || part == 3) test->police();
  if (!part || part == 4) test->shore();
  if (!part || part == 5) {
    test->crossing();
    test.reset();
    open(options.region == "us" ? "uk" : "us");
    test = std::make_unique<Passenger>();
    test->arrived();
  }
  test.reset();
  platform::close();
  std::printf("%d checks, %d wrong\n", checks, wrong);
  return wrong ? 1 : 0;
}
