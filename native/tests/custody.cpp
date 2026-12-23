// Gets stopped, talks to the officer, runs, is arrested, questioned, tried and
// locked up, and comes out again. Also a date in court, and not going to it.
// custody [uk|pk|in|us] [part 1-6, 0 for all] [folder for pictures]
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
using Stage = Patrol::Stage;
struct Passenger {
  Game g;
  int pictures = 0;
  std::set<std::string> taken;
  double dt = 1 / 30.; // longer steps are fine while people only talk
  void frame() { g.frame(dt); }
  void wait(double seconds) {
    for (double t = 0; t < seconds; t += dt) frame();
  }
  bool until(double seconds, const std::function<bool()>& done, const std::function<void()>& each = nullptr) {
    dt = each ? 1 / 12. : 1 / 30.;
    const auto slow = [&](bool good) { return dt = 1 / 30., good; };
    for (double t = 0; t < seconds; t += dt) {
      if (done()) return slow(true);
      if (each) each();
      frame();
    }
    return slow(done());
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
  void fresh() {
    g.restart();
    g.police->units.clear();
    g.police->cases = Casebook();
    g.damage = Damage();
    g.walker.reset();
    g.vehicle = {120 + laneSign * 2.2, 60, 0};
    g.speed = 0;
    g.sky.climate.set("Sunny");
    g.sky.climate.hour = 14;
    wait(0.2);
  }
  bool sane() {
    const T::Vector3 e = g.cam.position;
    return std::isfinite(e.x + e.y + e.z + g.vehicle.x + g.vehicle.z + g.speed + g.ledger.cash);
  }
  // Says the nth of the answers on offer, whenever there are any.
  std::vector<std::string> heard;
  void answers(size_t nth) {
    Dialog& d = g.cops->panel;
    if (d.open && !d.line.empty() && (heard.empty() || heard.back() != d.line)) heard.push_back(d.line);
    if (d.open && !d.busy && !d.chips.empty()) {
      const size_t n = std::min(nth, d.chips.size() - 1);
      heard.push_back("  > " + d.chips[n]);
      g.key(Key(int(Key::D1) + int(n)));
    }
  }
  void story() {
    for (auto& h : heard) std::printf("        %s\n", h.c_str());
    heard.clear();
  }
  void window() {
    std::puts("A talk at the window");
    fresh();
    const double cash = g.ledger.cash;
    g.police->violation({"Speeding", "41 mph in a 30 zone", 40});
    check(!g.police->units.empty(), "a police car comes: " + g.police->instruction());
    check(until(60, [&] { return g.police->stage() == Stage::talk; }), "and the officer walks to the window");
    check(until(4, [&] { return g.cops->panel.open; }), "who has something to say");
    g.third = true;
    wait(1.6), picture("window-outside");
    g.third = false, g.attending = false;
    wait(1), picture("window-inside");
    check(until(90, [&] { return g.police->stage() == Stage::none; }, [&] { answers(0); }), "it ends");
    check(g.ledger.cash <= cash && !g.cops->panel.open, "money left: " + std::to_string(int(g.ledger.cash)) + ", " + g.hud.saying());
    check(sane(), "every number is one");
    story();
  }
  // Every stage of an arrest, as somebody who picks the nth answer.
  void arrested(size_t nth, bool foot) {
    std::printf("Arrested %s, always answer %d\n", foot ? "on foot" : "in the car", int(nth) + 1);
    fresh();
    if (nth == 2) g.sky.climate.hour = 22.5;
    g.third = true;
    g.ledger.cash = 900;
    g.police->violation({"Speeding", "78 mph in a 30 zone", 90});
    // A long run first.
    g.police->pursue();
    if (foot) wait(1), g.seat(true);
    const double before = g.ledger.cash;
    if (!check(until(100, [&] { return g.police->stage() == Stage::talk || g.police->custody(); }), "stopped by the police")) {
      for (Car* c : g.police->streetCars()) std::printf("        police car at %.1f %.1f, %.1f m/s, player at %.1f %.1f\n", c->x, c->z, c->speed, g.here().x, g.here().z);
      for (auto& o : g.police->officers)
        std::printf("        officer at %.2f %.2f, on the way %d, wants %.2f %.2f\n", o->x, o->z, int(o->way.has_value()), g.police->post(*o).x, g.police->post(*o).z);
      std::printf("        %s, officers %d, walker %d\n", g.police->instruction().c_str(), int(g.police->officers.size()), int(g.walker.has_value()));
      return;
    }
    g.police->scene->t = 0;
    if (g.police->stage() == Stage::talk) g.police->arrest("record");
    wait(0.1);
    check(g.police->stage() == Stage::cuff && g.walker && g.footThird, "in handcuffs, outside the car");
    until(9, [&] { return g.walker->pose == Pose::cuffed; });
    wait(0.3), picture(foot ? "cuffs-foot" : nth == 2 ? "cuffs-night" : "cuffs");
    check(until(12, [&] { return g.police->stage() == Stage::escort; }), "walked to the cruiser");
    if (until(25, [&] { return g.police->stage() != Stage::escort || g.police->scene->load > 0.6; })) picture("door"), wait(1), picture("door-in");
    check(until(25, [&] { return g.police->stage() == Stage::ride; }), "and driven off");
    wait(1.4), picture("ride");
    check(until(8, [&] { return g.police->stage() == Stage::cell; }), "to the station");
    g.act("Walk");
    check(g.hud.saying() == "In custody", "nobody walks out of there: " + g.hud.saying());
    until(8, [&] { return g.cops->panel.open; });
    wait(1.5), picture("cell-" + std::to_string(nth));
    const int left = g.ledger.tickets;
    if (!check(until(400, [&] { return g.police->stage() != Stage::cell; }, [&] { answers(nth); }), "the questions end")) return story();
    story();
    if (g.police->court()) {
      check(g.police->stage() == Stage::summons, "and a judge gets to hear it");
      wait(1.6), picture("summons");
      check(until(8, [&] { return g.police->stage() == Stage::court; }), "in court");
      int shots = 0;
      bool cut = false;
      std::string last;
      check(until(
                900, [&] { return g.police->stage() != Stage::court; },
                [&] {
                  answers(nth);
                  if (cut && nth == 0 && shots % 3 == 0) wait(0.6), picture("court-" + std::to_string(shots));
                  cut = false;
                  if (g.cops->panel.line != last)
                    last = g.cops->panel.line, shots++, cut = true;
                  else if (g.cops->panel.busy)
                    g.key(Key::Space);
                }),
            "the trial ends, lines: " + std::to_string(shots));
      story();
    }
    const int nights = g.police->scene ? g.police->scene->nights : 0;
    const double fine = g.police->scene ? g.police->scene->amount : 0;
    std::printf("        nights %d, fine %.0f, tickets %d → %d\n", nights, fine, left, g.ledger.tickets);
    if (nights) {
      wait(1.4), picture("verdict");
      if (!check(until(8, [&] { return g.police->stage() == Stage::jail; }), "to jail")) return;
      wait(1), picture("jail-" + std::to_string(nth));
      const P start = g.walker->at();
      check(g.shown() && g.shown()->allowed(start.x, start.z), "standing in the cell");
      // Every spot in it, and the bunk.
      std::set<std::pair<int, int>> seen;
      std::vector<std::pair<int, int>> next{{0, 0}};
      std::optional<P> bunk;
      while (!next.empty()) {
        const auto [i, k] = next.back();
        next.pop_back();
        const P p{start.x + i * 0.1, start.z + k * 0.1};
        if (!seen.insert({i, k}).second || !g.shown()->allowed(p.x, p.z)) continue;
        Person w;
        w.x = p.x, w.z = p.z;
        if (g.shown()->spot(w).id == "bunk") bunk = p;
        for (const auto& [a, b] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) next.push_back({i + a, k + b});
      }
      check(seen.size() > 60 && seen.size() < 3000, "with room to walk, " + std::to_string(seen.size() / 100.) + " m²");
      g.act("Walk"), wait(1);
      check(distance(g.walker->at(), start) > 0.3, "and they walk");
      if (check(bunk.has_value(), "the bunk can be reached")) {
        g.walker->x = bunk->x, g.walker->z = bunk->z, g.walker->stop();
        wait(0.2);
        check(!g.chances().hint.empty(), "it says: " + g.chances().hint + ", " + g.situation().deal + ", " + g.situation().alert);
        picture("bunk");
        const int served = g.police->served();
        g.key(Key::F);
        wait(1), picture("asleep");
        wait(3);
        check(g.police->stage() != Stage::jail || g.police->served() > served, "a night goes by asleep");
      }
      if (nth == 1 && g.police->stage() == Stage::jail) {
        g.ledger.cash = 1;
        g.key(Key::X);
        check(g.police->stage() == Stage::jail && g.hud.saying().rfind("Bail is", 0) == 0, g.hud.saying());
        g.ledger.cash = 9000;
        g.key(Key::X);
        check(g.police->stage() == Stage::free, "bail opens the door");
      }
      for (int i = 0; i < 12 && g.police->stage() == Stage::jail; i++) {
        g.walker->x = bunk ? bunk->x : start.x, g.walker->z = bunk ? bunk->z : start.z, g.walker->stop();
        wait(0.2), g.key(Key::F), wait(4);
      }
    }
    until(3, [&] { return g.police->stage() == Stage::free; });
    wait(0.8), picture("free");
    check(until(10, [&] { return !g.police->custody(); }), "and out again: " + g.hud.saying());
    wait(1.5), picture("out");
    check(g.walker && !g.shown() && distance(g.walker->at(), g.vehicle) < 4 && g.town.walkable(g.walker->x, g.walker->z), "next to the car");
    check(!g.walker->hidden && !g.walker->arrested && g.walker->pose != Pose::cuffed, "without handcuffs");
    std::printf("        cash %.0f → %.0f, at %.1f o'clock, trials %d\n", before, g.ledger.cash, g.sky.climate.hour, g.police->cases.trials);
    if (!criminal) check(g.police->cases.docket.empty() && g.police->cases.trials == 1, "with nothing left on the list");
    g.act("Walk"), wait(1);
    g.walker->stop();
    g.seat(false);
    check(sane(), "every number is one");
  }
  void hours(double n) {
    for (double t = 0; t < n; t += 0.25) g.sky.climate.hour = util::mod(g.sky.climate.hour + 0.25, 24), frame();
  }
  void date(bool comes) {
    std::puts(comes ? "A date in court" : "And not going");
    fresh();
    g.police->cases.add("Speeding", "41 mph in a 30 zone");
    g.police->cases.add("Ran a red light", "at the corner");
    wait(0.2);
    check(g.summons->due().has_value(), "a letter comes");
    wait(0.8), picture("letter");
    check(!g.courtCard().empty(), g.courtCard());
    hours(2.25);
    wait(0.3);
    check(g.summons->open(), g.courtCard());
    picture("called");
    const Door* court = nullptr;
    for (auto& d : g.town.shops)
      if (d.style == COURT) court = &d;
    if (!check(court, "there is a court")) return;
    if (!comes) {
      hours(2.25);
      wait(0.3);
      check(g.summons->warrant(), g.courtCard());
      picture("warrant");
      check(g.police->warrant(), "every police car knows");
      return;
    }
    if (!g.walker) g.seat(true);
    g.walker->x = court->x + court->side * 1.3, g.walker->z = court->z, g.walker->stop();
    g.key(Key::F);
    wait(2.2);
    if (!check(g.shop && g.shop->style == COURT, "in the court")) return;
    picture("courtroom");
    const P from = g.walker->at();
    std::set<std::pair<int, int>> seen;
    std::vector<std::pair<int, int>> next{{0, 0}};
    std::optional<P> desk;
    while (!next.empty() && !desk) {
      const auto [i, k] = next.back();
      next.pop_back();
      const P p{from.x + i * 0.15, from.z + k * 0.15};
      if (!seen.insert({i, k}).second || !g.room->allowed(p.x, p.z)) continue;
      Person w;
      w.x = p.x, w.z = p.z;
      if (g.room->spot(w).id == "surrender") desk = p;
      for (const auto& [a, b] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) next.push_back({i + a, k + b});
    }
    if (!check(desk.has_value(), "the clerk can be reached")) return;
    g.walker->x = desk->x, g.walker->z = desk->z;
    wait(0.2);
    picture("clerk");
    check(!g.chances().hint.empty(), g.chances().hint);
    g.key(Key::F);
    check(g.police->stage() == Stage::summons && !g.shop, "gives themselves up");
    check(until(8, [&] { return g.police->stage() == Stage::court; }), "in front of the judge");
    check(until(400, [&] { return g.police->stage() != Stage::court; }, [&] { answers(0); }), "who decides");
    story();
    check(until(90, [&] { return !g.police->custody(); }), "and out again: " + g.hud.saying());
    check(g.police->cases.docket.empty() && !g.summons->due(), "nothing left on the list");
    check(sane(), "every number is one");
  }
  void interrupted() {
    std::puts("Starting over in the middle of it");
    for (const Stage to : {Stage::cuff, Stage::cell, Stage::court}) {
      fresh();
      g.police->violation({"Speeding", "78 mph in a 30 zone", 90});
      g.police->pursue();
      until(100, [&] { return g.police->stage() == Stage::talk; });
      g.police->arrest("record");
      until(90, [&] { return g.police->stage() == to; }, [&] { answers(1); });
      wait(2);
      check(g.police->stage() == to, "that far");
      g.restart();
      wait(1);
      check(!g.police->custody() && !g.cops->panel.open && !g.cops->dark && !g.shown() && !g.walker, "and all of it is over");
    }
  }
  // Only for looking at: motorbikes, one of them down, and the spikes.
  void parade() {
    fresh();
    g.police->units.clear();
    for (int i = 0; i < 3; i++) {
      auto u = std::make_shared<Unit>();
      u->bike = u->police = u->active = true;
      u->move(beside(g.vehicle, 1.5 - i * 2.4, -7 - i * 1.2));
      u->yaw = g.vehicle.yaw + (i == 0 ? 2.4 : i == 1 ? 1.2 : -0.5);
      u->wrecked = i == 2;
      g.police->units.push_back(u);
    }
    g.police->strip.emplace();
    g.police->strip->at = beside(g.vehicle, 0, -4);
    g.police->strip->at.yaw = g.vehicle.yaw;
    const auto look = [&](const std::string& name, P eye, double high, P to, double up) {
      // Twice, so the shadows belong to this picture.
      for (int i = 0; i < 2; i++) {
        g.cam.position.set(eye.x, high, eye.z), g.cam.lookAt({to.x, up, to.z});
        g.cam.fov = 50, g.cam.updateProjectionMatrix(), g.cam.updateMatrixWorld();
        g.sky.position(g.scene, g.cam.position, false, g.cam.direction());
        g.cops->draw(0.001, 1, true, g.here());
        g.cinema.render();
      }
      picture(name);
    };
    look("bikes", beside(g.vehicle, 3.4, -1.5), 1.7, beside(g.vehicle, -0.4, -7), 0.7);
    look("bike", beside(g.vehicle, 4.2, -7), 0.5, beside(g.vehicle, 1.5, -7), 0.6);
    look("spikes", beside(g.vehicle, -2.5, -8), 1.5, beside(g.vehicle, 0, -4), 0);
  }
  void run(int part) {
    if (part == 7) return parade();
    const std::function<void()> parts[] = {[this] { window(), date(false); }, [this] { arrested(0, false); }, [this] { arrested(1, true); },
                                           [this] { arrested(2, false); },    [this] { date(true); },         [this] { interrupted(); }};
    for (int i = 0; i < 6; i++)
      if (!part || part == i + 1) parts[i]();
  }
};
int main(int argc, char** argv) {
  options.shot = "none"; // leaves the saves alone
  options.region = argc > 1 ? argv[1] : "uk";
  if (argc > 3) folder = argv[3];
  const double begin = platform::now();
  if (!platform::open("Racer Legends", folder.empty() ? 320 : 1920, folder.empty() ? 180 : 1080, false) || !loadGL(platform::gl)) return 1;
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
  test->run(argc > 2 ? std::atoi(argv[2]) : 0);
  test.reset();
  platform::close();
  std::printf("%d checks, %d wrong, %.0f s\n", checks, wrong, platform::now() - begin);
  return wrong ? 1 : 0;
}
