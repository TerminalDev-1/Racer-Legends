// The computer on your desk, the phone's Events and Homes, and a new house.
// desk [uk|pk|in|us] [mac|win] [folder for pictures]
#include "../engine/gl.hpp"
#include "../platform/platform.hpp"
#include "../src/career.hpp"
#include "../src/computer.hpp"
#include "../src/game.hpp"
#include "../src/houses.hpp"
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
constexpr double TICK = 1 / 30.;
struct Passenger {
  Game g;
  bool until(double seconds, const std::function<bool()>& done, double dt = TICK) {
    for (double t = 0; t < seconds; t += dt) {
      if (done()) return true;
      g.frame(dt);
    }
    return done();
  }
  void wait(double seconds) {
    until(seconds, [] { return false; });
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
  void write(const std::string& text) {
    for (unsigned c : codepoints(text)) g.type(c);
  }
  // Where a button on the page is, the way a hand finds it.
  void push(Desktop::Layer l, size_t i) {
    const auto& all = g.desktop.spots[l];
    if (!check(i < all.size(), "button " + std::to_string(i) + " is there")) return;
    g.click(all[i].x + all[i].w / 2, all[i].y + all[i].h / 2);
    wait(0.4);
  }
  void home() {
    const Door* d = homeDoor(g.town.shops, g.here(), g.ledger.home);
    g.vehicle = {d->x + d->side * 8, d->z, 0};
    g.seat(true);
    g.walker->x = d->x + d->side * 1.5, g.walker->z = d->z;
    g.enter(*d);
    until(5, [&] { return g.shop && !g.fade; });
  }
  void atDesk() {
    for (double x = -4.5; x < 4.6; x += 0.25)
      for (double z = -4.5; z < 4.6; z += 0.25) {
        Walker w(x, z, 0);
        if (g.room->spot(w).id == "computer") return g.walker->x = x, g.walker->z = z, void();
      }
  }
  void rules() {
    check(Desktop::address("  ") == "racer://start" && Desktop::address("Racer://Homes") == "racer://homes", "our own addresses");
    check(Desktop::address("example.com") == "https://example.com" && Desktop::address("https://a.b/C?d=E") == "https://a.b/C?d=E", "addresses on the internet");
    check(Desktop::address("houses for sale & more") == "racer://search?q=houses%20for%20sale%20%26%20more", "anything else is a search");
    Writing w;
    w.put("caf\xc3\xa9");
    w.key(Key::Backspace), w.put("e");
    for (int i = 0; i < 4; i++) w.key(Key::Left);
    w.key(Key::Delete), w.put("C"), w.key(Key::Right);
    check(w.text == "Cafe" && w.at == 2, "typing, moving and taking away");
  }
  void desk(bool mac) {
    g.ledger.cash = 1700;
    g.ledger.earn("Barista", 60), g.ledger.pay("Speeding", 40);
    home();
    check(g.shop && g.shop->style == HOME, "at home");
    atDesk();
    g.key(Key::F);
    check(!g.desktop.open, "an empty desk has nothing to switch on");
    g.ledger.buy(mac ? "imac" : "gaming-pc", "Computer", 260);
    g.room->refresh();
    wait(0.2);
    picture("desk");
    g.key(Key::F);
    check(g.desktop.open && g.typing() && g.busy(), "F switches it on");
    wait(2);
    check(g.desktop.url() == "racer://start", "it starts in the browser");
    picture("start");
    write("houses");
    wait(0.1);
    picture("typing");
    g.key(Key::Enter);
    wait(0.4);
    picture("search");
    check(g.desktop.url() == "racer://search?q=houses", "it finds things");
    push(Desktop::page, 0);
    check(g.desktop.url() == "racer://homes", "and goes there");
    picture("homes");
    if (region == Region::uk) {
      const size_t had = g.ledger.houses.size();
      const double cash = g.ledger.cash;
      push(Desktop::page, 0);
      check(g.ledger.houses.size() == had + 1 && g.ledger.cash < cash && g.ledger.home == g.ledger.houses.back(), "a house of your own");
      picture("bought");
    }
    push(Desktop::shell, 1);
    check(g.desktop.url() == "racer://search?q=houses", "back");
    push(Desktop::shell, 2);
    check(g.desktop.url() == "racer://homes", "and forward");
    g.report(Newsroom::fire, {.at = g.vehicle});
    push(Desktop::dock, mac ? 3 : 4);
    picture("news");
    push(Desktop::dock, mac ? 4 : 5);
    check(g.desktop.url() == "racer://bank", "the bank");
    picture("bank");
    push(Desktop::shell, 4);
    for (int i = 0; i < 20; i++) g.key(Key::Backspace);
    write("example.com"), g.key(Key::Enter);
    wait(0.4);
    check(g.desktop.url() == "https://example.com", "a page from the internet");
    picture("internet");
    push(Desktop::dock, mac ? 1 : 2);
    write("Ça va? ");
    g.key(Key::Enter);
    write(
        "A long line about nothing at all that goes on and on until it has to be broken somewhere, because the window is only so wide and this sentence is a great deal wider than "
        "that, and then some.");
    g.key(Key::Up), g.key(Key::Up);
    write("!");
    wait(0.1);
    picture("notes");
    check(local.get("racer-notes-v1").value_or("").find("Ça va?") != std::string::npos, "notes are kept");
    push(Desktop::shell, 0);
    picture("closed");
    if (!mac) push(Desktop::dock, 0), picture("menu");
    g.key(Key::Escape);
    check(!g.desktop.open && !g.typing() && g.shop, "Escape switches it off");
    wait(0.3);
    picture("off");
  }
  void phone() {
    if (region != Region::uk) {
      g.phone->show("homes");
      wait(0.5);
      picture("p-homes");
      return;
    }
    g.ledger.cash = 1700;
    g.phone->show("homes");
    wait(0.5);
    picture("p-homes");
    const size_t had = g.ledger.houses.size();
    // The first ones for sale come after the way home and the houses they have.
    const auto sale = g.phone->spots.at(1 + (had > 1 ? had : 0) + (had - 1)).run;
    sale();
    check(g.ledger.houses.size() == had + 1 && !g.phone->open, "the phone sells houses too");
    const House* h = houseById(g.ledger.home);
    until(10, [&] { return !g.shop && !g.fade; });
    check((g.nav && g.nav->name == h->address) || (g.walker && !g.shop), "and the car heads there: " + h->address);
    wait(1);
    picture("p-bought");
    g.phone->show("homes");
    wait(0.5);
    picture("p-two");
    g.phone->show("events");
    wait(0.5);
    picture("p-events");
    const auto run = g.phone->spots.at(0).run;
    const std::string to = g.phone->outings.list.at(0).name;
    run();
    wait(0.5);
    check(g.nav && g.nav->name.find(to) != std::string::npos, "an event is a trip away: " + to + " / " + (g.nav ? g.nav->name : "nowhere"));
  }
};
int main(int argc, char** argv) {
  options.shot = "none"; // leaves the saves alone
  const std::string where = argc > 1 ? argv[1] : "uk";
  const bool mac = argc < 3 || std::string(argv[2]) == "mac";
  if (argc > 3) folder = argv[3];
  auto size = [](const char* name, int normal) {
    const char* v = std::getenv(name);
    return v ? std::atoi(v) : normal;
  };
  if (!platform::open("Racer Legends", size("W", 1920), size("H", 1080), false) || !loadGL(platform::gl)) return 1;
  T::renderer.start();
  local.set(MODE, "civilian");
  startMode();
  startWorld(where == "pk" ? Region::pk : where == "in" ? Region::in : where == "us" ? Region::us : Region::uk);
  useSignColors();
  startWardrobe(), startCareer(), startHouses(), startModels();
  options.time = "Day";
  {
    Passenger p;
    p.wait(0.2);
    p.rules();
    p.desk(mac);
    p.phone();
  }
  std::printf("%d checks, %d wrong\n", checks, wrong);
  thinking.close(), voices.close();
  platform::close();
  return wrong > 0;
}
