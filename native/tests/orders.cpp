// Rides along with Ara: gives her orders in plain words and checks that the
// car, or the player on foot, really does them. The window stays hidden and
// nothing is drawn, so a minute of driving takes about a second.
// orders [uk|pk|in|us] [orders|life|0|1|2|3], the last four for a quarter of the places.
#include "../engine/gl.hpp"
#include "../platform/platform.hpp"
#include "../src/game.hpp"
#include "../src/navigation.hpp"
#include "../src/career.hpp"
#include "../src/houses.hpp"
#include "../src/world.hpp"
#include <chrono>
#include <cstdio>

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
  double time = 0;
  std::string tracing; // the same for a place
  int offences = 0;
  int trace = -1; // a job to follow closely
  void step(double dt = 1 / 30.) {
    time += dt;
    g.seconds += dt;
    g.sky.climate.update(dt);
    g.recovery = std::max(0., g.recovery - dt);
    g.impactTimer = std::max(0., g.impactTimer - dt);
    g.move(dt);
    g.company(dt);
    g.streets(dt);
    g.wearAndTear(dt);
    // A chauffeur does not get tickets. When there is one, say where.
    if (const int n = g.police->cases.count(); n != offences) {
      if (n > offences) std::printf("    offence %d: %s%s\n", n, g.police->cases.docket.back().kind.c_str(), where().c_str());
      offences = n;
    }
  }
  void wait(double seconds) {
    for (double t = 0; t < seconds; t += 1 / 30.) step();
  }
  // Until `done`, or until it has taken too long.
  template <class F>
  bool until(double seconds, F done) {
    for (double t = 0; t < seconds; t += 1 / 30.) {
      if (done()) return true;
      step();
    }
    return done();
  }
  void trip() {
    std::printf("%s", where().c_str());
    if (g.nav) {
      const auto& n = *g.nav;
      const P next = n.at(n.s + 0.2);
      const auto hit = g.traffic.contact(g.vehicle, {next.x, next.z, g.vehicle.yaw});
      std::printf(" %.1f of %.1f m to %.0f %.0f, back %.1f held %.1f", n.s, n.length, n.goal.x, n.goal.z, g.backing, g.held);
      if (hit) std::printf(", against %.1f %.1f %.2f", hit->other->x, hit->other->z, hit->other->yaw);
    }
    std::printf("\n");
    crowd();
  }
  // Who is standing around the car.
  void crowd() {
    auto tell = [&](const char* what, const Car& c) {
      if (distance(c.at(), g.vehicle) < 16)
        std::printf("    %s %d, %.1f m away at %.1f %.1f %.2f, speed %.1f, stalled %.1f, halt %d, passing %d %.2f (we are %.1f %.1f %.2f)\n", what, c.id,
                    distance(c.at(), g.vehicle), c.x, c.z, c.yaw, c.speed, c.stalled, int(c.halt), int(c.passing), c.round, g.vehicle.x, g.vehicle.z, g.vehicle.yaw);
    };
    for (auto& c : g.traffic.cars) tell("car", c);
    for (Car* c : g.police->streetCars()) tell("police car", *c);
  }
  std::string where() const {
    char s[200];
    const P p = g.here();
    std::snprintf(s, sizeof s, " [%.0f, %.0f  %.0f mph  %s  \"%s\"%s]", p.x, p.z, g.mph(), g.doing.c_str(), g.hud.saying().c_str(), g.walker ? "  on foot" : "");
    return s;
  }
  void say(const std::string& text) { g.ara->submit(text); }
  // The rides are about driving, so a ticket does not grow into a trial.
  void forget() { g.police->cases = Casebook(), g.police->units.clear(), offences = 0; }
  void fresh(double x = 120 + laneSign * 2.2, double z = 60, double yaw = 0) {
    g.restart();
    forget();
    g.damage = Damage();
    g.vehicle = {x, z, yaw};
    g.sky.climate.set("Sunny");
  }
  // Every place there is, one after the other, by car. `part` of `parts`.
  void tour(size_t part, size_t parts) {
    fresh();
    for (size_t i = ::places.size() * part / parts; i < ::places.size() * (part + 1) / parts; i++) {
      const auto& p = ::places[i];
      const double from = time;
      say("take me to " + p.name);
      const bool off = g.nav != nullptr;
      const double far = off ? g.nav->length : 0;
      P was = g.here();
      double still = 0;
      const bool there = until(1500, [&] {
        static int whole = 100;
        if (g.damage.condition() < whole)
          std::printf("    crash: %d%%, %.1f s after leaving, blocked %.1f, wait %.1f", g.damage.condition(), time - from, g.held, g.patience), trip();
        whole = g.damage.condition();
        if (tracing == p.name && int((time - from) * 30) % 10 == 0)
          std::printf("%5.1f s light %d room %.1f", time - from, int(signal(g.sky.climate.seconds, true)), g.rules.room(g.vehicle, g.mph(), g.sky.climate.seconds)), trip();
        still = distance(was, g.here()) > 0.01 ? 0 : still + 1 / 30.;
        was = g.here();
        if (still > 150) return true; // nothing on the road takes that long
        return !g.nav && g.speed == 0;
      });
      if (still > 150) crowd();
      // Some of them are buildings, and there it ends on foot at the door.
      const double left = g.walker ? distance(g.here(), p.at) - 40 : distance(g.vehicle, route({p.at.x + 300, p.at.z, 0}, p.name).goal);
      check(off && there && still < 150 && left < 30 && g.damage.condition() == 100,
            "drives to " + p.name + ", " + std::to_string(int(far)) + " m in " + std::to_string(int(time - from)) + " s, " + std::to_string(int(left)) + " m off" + where());
      if (g.walker) g.seat(false);
      if (g.damage.condition() < 100 || still > 150) fresh();
    }
  }
  // The phone as somebody uses it: with a finger on whatever is drawn there.
  void look() {
    Phone::View v;
    v.me = g.here(), v.nav = g.nav.get(), v.time = "10:00", v.sky = "Sunny";
    for (int i = 0; i < 12; i++) g.phone->draw(0.1, v);
  }
  bool tap(size_t n) { // the n-th thing on the page
    look();
    const Phone& p = *g.phone;
    if (n >= p.spots.size()) return false;
    const auto s = p.spots[n];
    return g.phone->click(p.x + s.x + s.w / 2, p.y + (p.page == "maps" ? p.h - p.sheet.h : p.top()) + s.y + s.h / 2);
  }
  void write(const std::string& text) {
    for (char c : text) g.type(unsigned(c));
  }
  void fingers() {
    fresh();
    g.key(Key::N);
    check(g.phone->chatting() && g.typing(), "N opens Ara, ready to type" + where());
    write("go to the marinaa");
    g.key(Key::Backspace);
    g.key(Key::Enter);
    check(g.nav && g.nav->name == "Marina", "typing sets off for the marina" + where());
    g.key(Key::G);
    fresh();
    g.key(Key::G);
    check(g.phone->open && g.phone->page == "home", "G opens the phone");
    tap(2); // after Ara and the events
    check(g.phone->page == "maps", "a tap opens the map, now on " + g.phone->page);
    look();
    // Every pin leads somewhere.
    const size_t pins = g.phone->pins.size();
    size_t good = 0;
    for (size_t i = 0; i < pins; i++) {
      g.phone->show("maps");
      look();
      const auto s = g.phone->pins[i];
      g.phone->click(g.phone->x + s.x + s.w / 2, g.phone->y + g.phone->top() + s.y + s.h / 2);
      if (g.nav) good++;
      fresh();
    }
    check(pins > 4 && good == pins, std::to_string(good) + " of " + std::to_string(pins) + " pins on the map set off");
    g.phone->show("maps");
    tap(0);
    look();
    check(g.phone->places && g.phone->spots.size() > 3, "the list of places opens");
    g.phone->wheel(g.phone->x + 50, g.phone->y + g.phone->h - 60, -3);
    check(g.phone->scroll > 0, "and scrolls");
    tap(3);
    check(g.nav != nullptr, "and takes you there" + where());
    if (g.nav && !g.nav->foot) g.phone->show("maps"), tap(0), check(!g.nav, "End trip ends it" + where());
    fresh();
    if (g.ledger.job >= 0) g.ledger.cancel();
    g.phone->show("jobs");
    tap(1);
    check(g.ledger.job == 1 && g.nav, "a tap takes a job" + where());
    g.phone->show("jobs");
    tap(1);
    check(g.ledger.job == -1, "and leaves it again");
    fresh();
    g.key(Key::C);
    const std::string before = g.ledger.drives;
    tap(1);
    check(g.ledger.color(before) == modelOf(before).colors[1].color, "paints the car");
    look();
    // After the colours of this one and of the next come the keys.
    size_t second = modelOf(before).colors.size() + 5;
    tap(second);
    check(g.ledger.drives != before && g.model.id == g.ledger.drives, "brings another car round: " + g.model.name + where());
    g.phone->show("home");
    g.key(Key::Escape);
    check(!g.phone->open, "Escape puts the phone away");
  }
  // The keys, the pages over the game, and what the Garage does.
  void life() {
    const auto said = [&](const char* what) { return g.hud.saying().find(what) != std::string::npos; };
    fresh();
    g.key(Key::H);
    check(g.guide.open && g.typing(), "H opens how to play");
    g.key(Key::Down);
    g.key(Key::Escape);
    check(!g.guide.open && !g.paused, "Escape closes that first");
    g.key(Key::Escape);
    check(g.paused, "and then pauses");
    g.key(Key::Enter);
    check(std::exchange(g.switching, false), "Enter asks for another life");
    g.key(Key::Escape);
    check(!g.paused, "Escape again and it goes on");
    say("help");
    check(g.guide.open, "so does saying help");
    g.guide.toggle(false);
    g.act("News");
    check(g.phone->open && g.phone->page == "news", "the news is on the phone");
    g.phone->hide();
    // Out of the car, away from everything, and back from there.
    fresh();
    g.key(Key::E);
    check(until(10, [&] { return g.walker.has_value(); }), "E gets out" + where());
    g.key(Key::E);
    check(!g.walker, "and in again" + where());
    // A dent, and somebody who knows how to get rid of it.
    fresh();
    const P* garage = placeOf("Garage");
    if (check(garage, "there is a garage")) {
      g.vehicle.x = garage->x, g.vehicle.z = garage->z;
      g.damage.hit(g.vehicle, {g.vehicle.x, g.vehicle.z - 2, 0, 1, 0.2}, 14);
      const double had = g.ledger.cash = 1000, cost = g.damage.cost();
      check(cost > 0 && until(4, [&] { return g.damage.dents.empty(); }), "the garage repairs it" + where());
      check(std::abs(had - g.ledger.cash - cost) < 0.01 && said("Repaired"), "for what it costs" + where());
      g.damage.hit(g.vehicle, {g.vehicle.x, g.vehicle.z - 2, 0, 1, 0.2}, 14);
      g.ledger.cash = 0;
      check(until(4, [&] { return g.damage.dents.empty(); }) && said("On the house"), "or for nothing" + where());
    }
    // Out of the car in the middle of a chase.
    fresh();
    g.police->start("Speeding", "80 in a 30", 40);
    g.police->pursue(true);
    wait(1);
    check(g.hunted(), "chased" + where());
    g.key(Key::F);
    check(until(10, [&] { return g.walker.has_value(); }), "bails out" + where());
    check(until(40, [&] { return !g.police->officers.empty(); }), "and the officers come after" + where());
    g.key(Key::E);
    check(!g.walker || g.police->custody(), "back in the car" + where());
    // What she knows.
    for (const char* q : {"can i fly somewhere", "should i rob a shop", "where do i live"}) {
      const std::string a = g.ara->answer(q);
      check(a.size() > 20, std::string(q) + ": " + a);
    }
  }
  void run() {
    fingers();
    // Orders for the car itself.
    fresh();
    say("accelerate to 40 mph");
    until(30, [&] { return std::abs(g.mph() - 40) < 0.5; });
    wait(1);
    check(std::abs(g.mph() - 40) < 1, "drives 40" + where());
    say("faster");
    wait(4);
    check(g.mph() > 44, "faster" + where());
    say("stop");
    check(until(20, [&] { return g.speed == 0; }), "stops" + where());
    fresh();
    say("turn left then turn right then stop");
    check(g.nav && g.talk.queue.size() == 2, "three orders at once, two of them waiting" + where());
    const double before = g.vehicle.yaw;
    until(60, [&] { return g.talk.queue.size() < 2; });
    check(std::abs(util::wrap(g.vehicle.yaw - before - PI / 2)) < 0.25, "left it is" + where());
    until(60, [&] { return g.talk.queue.empty(); });
    check(std::abs(util::wrap(g.vehicle.yaw - before)) < 0.25, "and right again" + where());
    check(until(30, [&] { return !g.nav && !g.task && g.speed == 0; }), "and it stops there" + where());
    // Your own hands always win.
    fresh();
    say("go to the marina");
    wait(3);
    g.keys.press(Key::W);
    step();
    check(!g.nav && g.talk.queue.empty(), "takes the wheel back" + where());
    wait(2);
    check(g.mph() > 10, "and drives" + where());
    g.keys.clear();
    // Out of the car and back.
    fresh();
    say("accelerate to 25 mph");
    wait(2);
    say("get out");
    check(until(15, [&] { return g.walker.has_value(); }) && g.speed == 0, "stops and gets out" + where());
    say("walk 10 steps");
    until(30, [&] { return !g.walker->remaining; });
    check(int(g.walker->steps - g.walker->startSteps) == 10, "walks 10 steps" + where());
    say("get in");
    check(!g.walker, "gets back in" + where());
    say("get out then walk 5 steps then get in");
    check(until(60, [&] { return !g.walker && g.talk.queue.empty() && !g.leaving; }), "out, 5 steps and in" + where());
    // On foot to a place around the corner, by the pavement.
    fresh();
    say("walk to the garage");
    check(g.walker && g.nav && g.nav->foot, "sets off on foot" + where());
    int street = 0, all = 0;
    const bool walked = until(400, [&] {
      if (g.nav && g.nav->foot && g.walker) all++, street += road(g.walker->x, g.walker->z) != 0;
      return !g.nav;
    });
    check(walked && g.walker, "walks to the garage, " + std::to_string(all ? 100 * street / all : 0) + "% of it on the road" + where());
    // Every kind of job there is: there by car, and on foot to the door.
    for (int i = 0; i < int(businesses.size()); i++) {
      if (i == JEWELER) continue; // that is a trip to the shop
      fresh();
      if (g.ledger.job >= 0) g.ledger.cancel();
      say("take me to a " + util::lower(businesses[size_t(i)].role) + " job");
      const int got = g.ledger.job;
      const double from = time;
      const bool there = until(600, [&] {
        if (trace == i && int((time - from) * 30) % 60 == 0) std::printf("%5.0f s", time - from), trip();
        return !g.nav && g.walker && !g.walker->remaining;
      });
      const auto doors = util::filter(g.town.shops, [&](auto& s) { return s.style == got; });
      const Door* door = nearestShop(doors, g.here(), got);
      const double left = door ? distance(g.here(), {door->x, door->z}) : 999;
      check(got == i && there && left < 4, businesses[size_t(i)].role + " at " + businesses[size_t(i)].name + ", " + std::to_string(int(left)) + " m from the door" + where());
      if (!there) crowd();
      if (wrong > 9) return;
    }
    // Home, and everything around the car.
    fresh();
    say("take me home");
    check(until(900, [&] { return !g.nav && g.walker && !g.walker->remaining; }), "goes home" + where());
    fresh();
    say("rain");
    check(std::string(climates[g.sky.climate.index]) == "Rain", "makes it rain" + where());
    say("make it night");
    wait(1);
    check(g.sky.climate.hour > 20 || g.sky.climate.hour < 4, "makes it night" + where());
    say("lights off");
    check(g.beams && !*g.beams, "switches the lights off" + where());
    say("pause");
    check(g.paused, "pauses" + where());
    say("resume");
    check(!g.paused, "goes on" + where());
    say("mute");
    check(Game::muted(), "goes quiet" + where());
    say("unmute");
    check(!Game::muted(), "and loud again" + where());
    say("open the map");
    check(g.phone->open && g.phone->page == "maps", "opens the map" + where());
    say("close the phone");
    check(!g.phone->open, "closes the phone" + where());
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
  auto ride = std::make_unique<Passenger>();
  std::printf("%s\n", world->city);
  if (argc > 3) ride->trace = std::isdigit(argv[3][0]) ? std::atoi(argv[3]) : -1, ride->tracing = argv[3];
  const std::string what = argc > 2 ? argv[2] : "all";
  if (what != "orders" && what != "life") what == "all" ? ride->tour(0, 1) : ride->tour(size_t(std::atoi(what.c_str())), 4);
  if (what == "all" || what == "orders") ride->run();
  if (what == "all" || what == "life") ride->life();
  ride.reset();
  platform::close();
  std::printf("%d checks, %d wrong, %.0f s\n", checks, wrong, platform::now() - begin);
  return wrong ? 1 : 0;
}
