// A shift with the police, the way a player sees it: the radar, the lights on
// the suspects, the talk at the roadside, a chase on foot and handcuffs.
// shift [uk|pk|in|us] [part, or 0 for all] [folder for pictures] [hour]
#include "../engine/gl.hpp"
#include "../platform/platform.hpp"
#include "../src/career.hpp"
#include "../src/game.hpp"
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
struct Passenger {
  Game g;
  Duty& d = *g.duty;
  void wait(double seconds, double dt = 1 / 30.) {
    for (double t = 0; t < seconds; t += dt) g.frame(dt);
  }
  bool until(double seconds, const std::function<bool()>& done, double dt = 1 / 30.) {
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
  SuspectRef find(const char* kind) {
    SuspectRef found;
    until(30, [&] {
      for (auto& c : d.beat.suspects())
        if (c->kind == kind) return found = c, true;
      return false;
    });
    check(found != nullptr, std::string("somebody is ") + kind);
    return found;
  }
  // Right behind them, wherever they go.
  bool tail(const SuspectRef& c, double gap, double seconds, const std::function<bool()>& done) {
    return until(seconds, [&] {
      if (done()) return true;
      const P p = beside(c->at(), 0, gap);
      g.vehicle = {p.x, p.z, c->yaw};
      g.speed = c->kmh;
      return false;
    });
  }
  void out() {
    g.speed = 0;
    g.interact();
    check(until(4, [&] { return g.walker && !g.shown(); }), "out of the car");
  }
  void go(P to, double pace) {
    const double left = distance(g.walker->at(), to), step = std::min(left, pace / 30);
    if (left < 0.2) return;
    g.walker->yaw += angle(bearing(g.walker->at(), to) - g.walker->yaw) * 0.3;
    g.walker->x += (to.x - g.walker->x) / left * step, g.walker->z += (to.z - g.walker->z) / left * step;
  }
  void street() {
    wait(1.5), picture("patrol");
    check(d.beat.suspects().size() == 3, "three on the radar");
    d.key(Key::Z), wait(0.4);
    const auto c = d.beat.target();
    if (!check(c != nullptr, "one of them is the target")) return;
    tail(c, 38, 2, [] { return false; }), picture("behind");
    d.key(Key::Q);
    check(d.beat.siren, "Q turns the siren on");
    tail(c, 22, 1, [] { return false; }), picture("siren");
    wait(0.35), picture("siren-2");
    d.key(Key::Q);
    // Straight on, with the target somewhere behind.
    const P p = beside(c->at(), 0, -45);
    g.vehicle = {p.x, p.z, c->yaw}, wait(0.3), picture("lost-sight");
    g.key(Key::G), wait(1), picture("phone"), g.key(Key::G), wait(0.5);
  }
  void window() {
    const auto c = find("speeding");
    if (!c) return;
    c->bold = false;
    d.beat.pick(c), d.beat.siren = true;
    if (!check(tail(c, 12, 60, [&] { return c->state == Suspect::State::yield; }), "they pull over for the siren")) return;
    picture("pulling-over");
    check(tail(c, 11, 30, [&] { return c->state == Suspect::State::stopped; }), "and stop at the kerb");
    d.beat.siren = false;
    wait(0.4), picture("stopped");
    out(), wait(0.6), picture("out");
    const P at = Beat::window(*c);
    until(12, [&] { return go(at, 2.2), distance(g.walker->at(), at) < 0.4; });
    check(until(4, [&] { return d.dealing(); }), "the driver gets out and talks");
    wait(0.8), picture("talk");
    d.key(Key::D1);
    check(!d.panel.facts.empty(), "their licence: " + d.panel.facts);
    wait(0.5), picture("licence");
    d.key(Key::D2);
    check(d.dealing(), "a ticket: " + d.panel.line);
    wait(0.7), picture("ticket");
    check(until(4, [&] { return !d.dealing(); }), "the talk is over");
    wait(2), picture("away");
    check(d.hint() == "Get in" || distance(g.walker->at(), g.vehicle) > 3.6, "and the car is there to get into");
  }
  void foot() {
    const auto c = find("wanted");
    if (!c) return;
    d.beat.pick(c), d.beat.siren = true;
    if (!check(tail(c, 12, 60, [&] { return c->pressure > 0.4; }), "they run")) return;
    picture("chase");
    check(tail(c, 11, 60, [&] { return d.beat.runner.has_value(); }), "they jump out and go on on foot");
    d.beat.siren = false;
    wait(0.5), picture("bail");
    out();
    const double t0 = g.sky.climate.seconds;
    bool half = false;
    check(until(30,
                [&] {
                  if (!d.beat.runner || d.beat.canCuff(&*g.walker)) return true;
                  go(d.beat.runner->at(), 6);
                  if (!half && g.sky.climate.seconds - t0 > 1.6) half = true, picture("after-them");
                  return false;
                }),
          "a sprint catches them");
    if (!check(d.beat.runner.has_value(), "they did not get away")) return;
    check(d.hint() == "Handcuff them" && d.act(), "F puts them in handcuffs");
    wait(0.8), picture("cuffed");
    const P door = beside(g.vehicle, -laneSign * 2.4, 0);
    bool walk = false;
    const double t1 = g.sky.climate.seconds;
    check(until(90,
                [&] {
                  if (d.beat.canLoad(&*g.walker)) return true;
                  go(door, 2.6);
                  if (!walk && g.sky.climate.seconds - t1 > 2.5) walk = true, picture("walk");
                  return false;
                }),
          "they come along to the car");
    wait(0.2), picture("load");
    const double cash = g.ledger.cash;
    check(d.hint() == "Put them in your car" && d.act() && g.ledger.cash == cash + 150, "and into the back of it");
    wait(1), picture("done");
  }
};
int main(int argc, char** argv) {
  options.shot = "none"; // leaves the saves alone
  options.region = argc > 1 ? argv[1] : "uk";
  if (argc > 3) folder = argv[3];
  if (argc > 4) options.time = argv[4];
  const int w = std::getenv("W") ? std::atoi(std::getenv("W")) : 1920, h = std::getenv("H") ? std::atoi(std::getenv("H")) : 1080;
  if (!platform::open("Racer Legends", folder.empty() ? 320 : w, folder.empty() ? 180 : h, false) || !loadGL(platform::gl)) return 1;
  T::renderer.start();
  local.set(MODE, "police");
  startMode();
  Region r = Region::uk;
  for (int i = 0; i < 4; i++)
    if (options.region == worlds[i].key) r = Region(i);
  startWorld(r);
  useSignColors();
  startWardrobe();
  startCareer();
  startModels();
  options.sky = "Sunny";
  auto test = std::make_unique<Passenger>();
  std::printf("%s\n", world->city);
  const int part = argc > 2 ? std::atoi(argv[2]) : 0;
  if (!part || part == 1) test->street();
  if (!part || part == 2) test->window();
  if (!part || part == 3) test->foot();
  test.reset();
  platform::close();
  std::printf("%d checks, %d wrong\n", checks, wrong);
  return wrong ? 1 : 0;
}
