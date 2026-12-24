// What happens after somebody drives into another car: the people in it, the
// officer who helps them, the ambulance and its medics.
// crash [uk|pk|in|us] [life] [part, or 0 for all] [folder for pictures]
#include "../engine/gl.hpp"
#include "../platform/platform.hpp"
#include "../src/career.hpp"
#include "../src/game.hpp"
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
static const char* const stages[] = {"inside", "out", "shaken", "care", "walk", "climb", "aboard", "up", "home", "gone"};
static std::string at(P p) { return std::to_string(int(p.x)) + ", " + std::to_string(int(p.z)); }

// A small street: one other car, the player, and people who walk straight.
struct Street {
  Car car;
  Body player;
  std::vector<Car> blocked;
  std::vector<std::string> events;
  Rescue rescue;
  Street(double closing, P at, std::vector<Car> wall = {}) : blocked(std::move(wall)), rescue(setup()) {
    player.x = at.x, player.z = at.z, player.yaw = at.yaw;
    car.id = 4, car.x = at.x, car.z = at.z - 6, car.stalled = 20;
    rescue.crash(&car, closing);
  }
  Rescue::Setup setup() {
    Rescue::Setup s;
    s.walk = [](Person& o, std::optional<Way>&, P to, double dt, double pace) {
      const double left = distance(o.at(), to);
      if (left < 0.22) return true;
      o.yaw += angle(bearing(o.at(), to) - o.yaw) * std::min(1., dt * 9);
      const double k = std::min(1., pace * dt / left);
      o.x += (to.x - o.x) * k, o.z += (to.z - o.z) * k;
      return false;
    };
    s.cars = [this] {
      std::vector<const Body*> list{&car};
      for (auto& c : blocked) list.push_back(&c);
      return list;
    };
    s.player = [this] { return Rescue::Player{player, nullptr, true}; };
    s.emit = [this](const std::string& what, P, double) { events.push_back(what); };
    return s;
  }
  void run(double seconds, const std::function<void()>& each = [] {}) {
    for (double t = 0; t < seconds; t += 1 / 30.) rescue.update(1 / 30.), each();
  }
  bool heard(const char* what) const { return util::has(events, std::string(what)); }
};
static void rules() {
  const auto lane = [](double x, double z, double yaw) { return P{x, z, yaw}; };
  const std::vector<P> spots{
      lane(114.8, 60, 0),
      lane(125.2, -700, PI),
      lane(300, 5.2, PI / 2),
      lane(5.2, -2380, 0),
      lane(715, 950, 0),
      lane(2000 + SHIFT, motorway().at(2000 + SHIFT) + 9.8, PI / 2),
      lane(2000 + SHIFT, motorway().at(2000 + SHIFT) - 2.6, -PI / 2),
      lane(4000 + SHIFT, motorway().at(4000 + SHIFT) + 6.2, PI / 2),
      lane(2300 + SHIFT, links[1].at(2300 + SHIFT), PI / 2),
      lane(1500 + SHIFT, links[3].at(1500 + SHIFT) + 9.8, PI / 2),
  };
  for (const P& p : spots) {
    if (!road(p.x, p.z)) continue; // another country
    const auto path = approach(p, p.yaw);
    if (!check(path.has_value(), "a way to " + at(p))) continue;
    double least = INF;
    bool on = true;
    for (double s = 0; s <= path->length; s += 2) {
      const P q = path->at(s);
      on &= road(q.x, q.z);
      least = std::min(least, distance(q, p));
    }
    check(on && least < 8 && distance(path->at(0), p) > 45, "on the road the whole time, and past it at " + std::to_string(least) + " m");
  }
  {
    Street s(12, spots[0]);
    std::vector<std::string> seen;
    const auto v = s.rescue.victims[0];
    bool clear = true, upright = true;
    s.run(120, [&] {
      if (seen.empty() || seen.back() != stages[v->stage]) seen.push_back(stages[v->stage]);
      upright &= v->pose != Pose::asleep && v->pose != Pose::seated && v->pose != Pose::down;
      if (s.rescue.van) clear &= clearance(*s.rescue.van, s.player) > 0 && clearance(*s.rescue.van, s.car) > 0;
    });
    std::string all;
    for (auto& n : seen) all += n + " ";
    check(all == "inside out shaken care walk climb aboard gone ", "badly hurt: " + all);
    check(clear && upright && s.car.empty && s.heard("ambulance") && s.heard("examine"), "on their feet, and nobody gets run over");
    check(!s.rescue.van && s.rescue.victims.empty() && s.rescue.medics.empty(), "and everybody has left again");
  }
  for (const P& p : spots) {
    if (!road(p.x, p.z) || district(p.x, p.z)) continue;
    Street s(12, p);
    s.car.x = p.x + 4, s.car.z = p.z;
    s.run(200);
    check(s.car.empty && !s.rescue.van, "out of town at " + at(p));
  }
  {
    Street s(6, spots[0]);
    const auto v = s.rescue.victims[0];
    std::string all;
    int last = -1;
    s.run(90, [&] {
      if (v->stage != last) all += std::string(stages[last = v->stage]) + " ";
    });
    check(all == "inside out shaken care up home gone ", "only shaken: " + all);
    check(v->bandage && !s.car.empty && !s.car.ajar && !s.rescue.van, "with a bandage, and on their way");
  }
  {
    Street s(3, spots[0]);
    s.run(10);
    check(s.rescue.victims.empty() && !s.rescue.van, "a bump brings nobody");
    std::vector<Car> wall;
    for (double x : {-6, -3, 0, 3, 6})
      for (double z : {-40, 100}) {
        Car c;
        c.id = int(90 + x), c.x = 120 + x, c.z = z;
        wall.push_back(c);
      }
    Street b(12, spots[0], wall);
    b.run(200);
    check(b.car.empty && b.rescue.victims.empty(), "a blocked street does not keep the medics away");
  }
  {
    Car second;
    Street s(12, spots[0]);
    second.id = 9, second.x = s.car.x + 10.4, second.z = s.car.z + 3, second.yaw = PI, second.stalled = 20;
    s.rescue.crash(&second, 12);
    s.run(200);
    check(s.car.empty && second.empty && !s.rescue.van, "two cars, one after the other");
  }
  {
    Street s(6, spots[0]);
    s.rescue.grounded = true;
    std::set<Pose> seen;
    const auto v = s.rescue.victims[0];
    s.run(70, [&] { seen.insert(v->pose); });
    check(seen.count(Pose::inspect) && seen.count(Pose::rant) && seen.count(Pose::film) && seen.count(Pose::phone) && s.heard("rant"),
          "a shaken driver looks, complains, films and calls somebody");
  }
  // Traffic lets an ambulance through and stops for people in the road.
  const auto drive = [](const std::vector<P>& van, const std::vector<P>& people) {
    std::vector<Car> one(1);
    Car& c = one[0];
    c.id = 1, c.lane = 114.8, c.s = 200, c.hi = 700, c.speed = 9, c.x = 114.8, c.z = 200, c.yaw = PI;
    Body far;
    far.x = 600, far.z = -900;
    for (double t = 0; t < 4; t += 1 / 30.) advanceTraffic(one, 1 / 30., 0.1, far, van, people);
    return c.s;
  };
  check(drive({}, {}) > 232 && drive({{130, 240}}, {}) < 230 && drive({}, {{114.5, 218}}) < 215.5, "traffic makes way and stops for people");
}

struct Passenger {
  Game g;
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
  // Watches something from a few metres away.
  void look(P what, double turn, double far, double high, double aim = 1.1) {
    options.view = {what.x + far * std::sin(what.yaw + turn), high, what.z + far * std::cos(what.yaw + turn), what.x, aim, what.z, 50};
    g.frame(1 / 30.), g.frame(1 / 30.);
  }
  void collide(double kmh) {
    Car* hit = nullptr;
    // Somebody on an open street, going straight.
    until(40, [&] {
      for (Car* c : g.traffic.nearby())
        if (!c->police && !c->edge && c->speed > 5 && !c->suspect && std::abs(c->s - snap(c->s)) > 35 && std::abs(c->s - snap(c->s)) < 50) return hit = c, true;
      return false;
    });
    if (!check(hit, "there is somebody to drive into")) return;
    const P back = beside(hit->at(), 0, 7);
    g.vehicle = {back.x, back.z, hit->yaw};
    hit->speed = 0, hit->stalled = 3;
    g.speed = kmh;
    check(until(3, [&] { return !g.rescue->victims.empty(); }), "a crash at " + std::to_string(int(kmh)) + " km/h");
  }
  // Whether the police also get to somebody who waits for them.
  void waiting(double kmh) {
    collide(kmh);
    double t = 0;
    for (; t < 90 && !g.police->scene; t += 1 / 30.) {
      if (std::fmod(t, 5) < 1 / 30. && std::getenv("V")) {
        for (auto& u : g.police->units)
          std::printf("  %3.0f s  %3.0f m  %4.1f m/s  offset %4.1f  detour %4.1f  blocked %3.1f\n", t, distance(u->at(), g.vehicle), u->speed, u->offset, u->detour, u->blocked);
        for (Car* c : g.traffic.nearby())
          if (distance(c->at(), g.vehicle) < 90 && std::getenv("V")[0] == '2')
            std::printf("       car %d at %.1f %.1f  %.1f m/s stalled %.0f\n", c->id, c->x - g.vehicle.x, c->z - g.vehicle.z, c->speed, c->stalled);
      }
      g.frame(1 / 30.);
    }
    check(g.police->scene.has_value(), "the police are there after " + std::to_string(int(t)) + " s");
    options.view = {g.vehicle.x + 4, 26, g.vehicle.z + 30, g.vehicle.x, 0, g.vehicle.z + 14, 55};
    wait(0.1), picture("police");
  }
  void crash(bool hard) {
    collide(hard ? 75 : 34);
    Rescue& r = *g.rescue;
    if (r.victims.empty()) return;
    const auto v = r.victims[0];
    const std::string kind = hard ? "hurt-" : "fine-";
    check(v->hurt == hard, hard ? "they are hurt" : "they are fine");
    const auto stage = [&](Victim::Stage s, double seconds) { return check(until(seconds, [&] { return v->stage == s; }), std::string("then: ") + stages[s]); };
    stage(Victim::out, 12), look(v->at(), 2.4, 4.5, 1.8), picture(kind + "out");
    stage(Victim::shaken, 6);
    if (hard) {
      until(8, [&] { return v->settled; }), wait(1), look(v->at(), 2.6, 3.6, 1.6), picture("hurt-leaning");
    } else {
      for (const auto& [pose, name] : {std::pair{Pose::inspect, "looks"}, {Pose::rant, "rants"}, {Pose::film, "films"}, {Pose::phone, "calls"}}) {
        if (v->stage != Victim::shaken) break;
        if (until(26, [&] { return v->pose == pose || v->stage != Victim::shaken; }) && v->pose == pose)
          wait(1.6), look(v->at(), 2.6, 4, 1.7), picture(std::string("fine-") + name);
      }
    }
    if (check(until(30, [&] { return r.van.has_value(); }), "an ambulance comes")) {
      check(g.news.stories.size() && util::some(g.news.stories, [](auto& s) { return s.kind == "crash"; }), "and so does the news");
      until(60, [&] { return !r.van || distance(r.van->at(), v->at()) < 26; });
      if (r.van) look(r.van->at(), 2.5, 9, 2.2, 1.3), picture(kind + "coming"), look(r.van->at(), 1.2, 9, 2.2, 1.3), picture(kind + "side");
    }
    // The medics may well be quicker than the police.
    if (hard && !onDuty && !cityChase && until(40, [&] { return v->stage >= Victim::care || (g.police->agents().size() > 1 && v->helped); }) && v->helped)
      wait(1), look(v->at(), 2.4, 4, 1.8), picture("hurt-helped"), check(true, "an officer looks after them");
    if (!stage(Victim::care, 90)) return;
    wait(1.2), look(v->at(), 2.5, 3.6, 1.7), picture(kind + "care");
    wait(2.6), look(v->at(), -2.5, 3.6, 1.7), picture(kind + "light");
    if (hard) {
      stage(Victim::walk, 20), wait(1.5), look(v->at(), 2.4, 5, 1.8), picture("hurt-walk");
      check(v->bandage, "with a bandage round the head");
      stage(Victim::climb, 60), wait(0.8);
      if (r.van) look(r.van->at(), 0.55, 8, 2, 1.3), picture("hurt-climb"), look(r.van->at(), 0, 7, 1.9, 1.3), picture("hurt-inside");
      stage(Victim::aboard, 8);
      check(v->car->empty, "their car stays behind");
    } else {
      stage(Victim::up, 20), stage(Victim::home, 30);
    }
    if (g.police->phase == Patrol::Phase::clear || cityChase) check(until(120, [&] { return !r.van; }), "the ambulance drives away");
    options.view.clear();
    wait(1);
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
  startModels();
  options.sky = "Sunny";
  auto test = std::make_unique<Passenger>();
  std::printf("%s, %s\n", world->city, life.c_str());
  const int part = argc > 3 ? std::atoi(argv[3]) : 0;
  if (part < 2) rules();
  if (!part || part == 2) test->crash(true);
  if (!part || part == 3) test->crash(false);
  if (part >= 4) test->waiting(part == 4 ? 60 : part);
  test.reset();
  platform::close();
  std::printf("%d checks, %d wrong, %.0f s\n", checks, wrong, platform::now() - begin);
  return wrong ? 1 : 0;
}
