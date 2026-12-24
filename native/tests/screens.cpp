// The apps on the phone and whatever pops up over the street, used the way
// somebody would: with a finger on whatever is drawn there.
// screens [uk|pk|in|us] [life] [part, or 0 for all] [folder for pictures]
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
  // What is on television, dot for dot.
  void sent(const std::string& name) {
    if (folder.empty()) return;
    const T::Tex& air = g.tv->air();
    T::Target copy(air->width, air->height, T::Texture::rgba);
    const Screen window = std::exchange(screen, {1, double(air->width), double(air->height), &copy});
    showPicture(air, 0, 0, air->width, air->height, 0);
    screen = window;
    const auto c = T::renderer.read(copy);
    if (FILE* f = std::fopen((folder + "/" + name + ".ppm").c_str(), "wb")) {
      std::fprintf(f, "P6 %d %d 255\n", c->width, c->height);
      for (size_t i = 0; i < c->pixels.size(); i += 4) std::fwrite(&c->pixels[i], 3, 1, f);
      std::fclose(f);
    }
  }
  // A tap on the n-th thing on the page.
  bool tap(size_t n) {
    g.dashboard(0.1);
    const Phone& p = *g.phone;
    if (n >= p.spots.size()) return false;
    const auto& s = p.spots[n];
    return g.phone->click(p.x + s.x + s.w / 2, p.y + (p.page == "maps" ? p.h - p.sheet.h : p.top()) + s.y + s.h / 2);
  }
  void texts() {
    Phone& p = *g.phone;
    Gossip& talk = p.gossip;
    WayOut& e = *g.escape;
    check(talk.contacts.size() == 9 && talk.replies.size() == 3, "nine people have your number");
    check(until(8, [&] { return !talk.threads.empty(); }), "the first one writes within seconds");
    const std::string who = talk.inbox()[0].name;
    check(g.hud.texter() == who && p.unread, who + " shows up on the screen");
    wait(0.5), picture("toast");
    const auto hit = g.hud.hit(screen.w / 2, 60);
    if (check(hit && hit->kind == 'T', "it can be tapped")) g.enact(*hit);
    check(p.reading(who) && !talk.inbox()[0].unread, "which opens the conversation");
    check(until(20, [&] { return talk.idle(); }), "until they have said it all");
    wait(0.3), picture("thread");
    const size_t before = talk.threads[who].size();
    check(p.spots.size() == 3, "three things to answer");
    tap(1);
    check(talk.threads[who].size() == before + 1 && talk.threads[who].back().from.empty(), "you: " + talk.threads[who].back().text);
    wait(0.3), picture("typing");
    check(talk.typing() == who || !talk.idle(), "they are typing");
    until(4, [&] { return talk.idle(); });
    check(talk.threads[who].size() == before + 2, "them: " + talk.threads[who].back().text);
    wait(0.2);
    p.click(p.x + p.w * 0.05 + 10, p.y + p.h * 0.064 + 10);
    check(p.open && p.page == "texts" && p.thread.empty(), "back goes to the inbox");
    // Everybody has something to say, given a day or two.
    p.hide();
    for (double t = 0; t < 4000; t += 0.1) talk.update(0.1);
    check(talk.threads.size() == 9, "then all nine");
    for (auto& [name, log] : talk.threads) check(log.size() <= 40, name + ": " + std::to_string(log.size()));
    p.show("texts");
    wait(0.3), picture("inbox");
    const auto rows = talk.inbox();
    for (size_t i = 1; i < rows.size(); i++)
      if (rows[i].last->at >= rows[i - 1].last->at) check(false, "newest first");
    p.openThread("Claude"), wait(0.3), picture("claude");
    check(p.spots.empty(), "nobody argues with Claude");
    p.openThread("Tunde"), wait(0.3), picture("tunde");
    // It is all still there tomorrow.
    Gossip again(Gossip::GAP);
    check(again.threads.size() == 9 && again.inbox()[0].last->text == talk.inbox()[0].last->text, "saved");
    // And the number nobody knows.
    p.click(p.x + p.w * 0.05 + 10, p.y + p.h * 0.064 + 10);
    wait(0.2);
    check(p.scroll == 0, "the inbox starts at the top");
    tap(0), wait(0.1);
    check(p.thread == STRANGER && p.spots.size() == 1, "one thing to say to the stranger");
    wait(0.2), picture("stranger-empty");
    tap(0);
    until(20, [&] { return !e.replies().empty(); });
    wait(0.3), picture("stranger-where");
    check(p.spots.size() == 3, "three countries");
    tap(2), until(20, [&] { return !e.replies().empty(); });
    wait(0.3), picture("stranger-alley");
    check(p.spots.size() == 3 && at(WayOut::alley), "an alley, or a cab");
    tap(1);
    check(p.open && p.page == "maps" && g.pinned, "where is an alley? on the map");
    wait(0.4), picture("alley-map");
    p.show("texts"), p.openThread(STRANGER), wait(0.2);
    tap(0);
    check(!p.open && at(WayOut::pickup), "pick me up here: the cab is coming");
  }
  void clear() {
    g.sky.climate.set("Sunny");
    g.sky.climate.hour = 14;
  }
  bool at(WayOut::Stage stage) { return g.escape->stage() == stage; }
  // Anthropic mode: what everybody thinks of it, over their heads.
  void bubbles() {
    std::set<std::string> said;
    for (int i = 0; i < 400; i++) said.insert(tagFor(i));
    check(said.size() == 18, "18 opinions");
    g.seat(true);
    // Outside whichever door the most of them are.
    size_t best = 0;
    P spot;
    for (size_t i = 0; i < g.town.shops.size() && best < 3; i++) {
      const Door& d = g.town.shops[i];
      g.walker->x = d.x + d.side * 1.6, g.walker->z = d.z;
      wait(0.1);
      if (const size_t n = g.crowd.around(d.x, d.z, 3, 12).size(); n > best) best = n, spot = g.walker->at();
    }
    g.walker->x = spot.x, g.walker->z = spot.z;
    wait(0.5);
    check(best >= 3, std::to_string(best) + " people around");
    wait(1);
    // A few steps behind somebody, on the same pavement.
    if (const auto near = g.crowd.around(spot.x, spot.z, 0, 24); !near.empty()) g.walker->x = near[0].at.x, g.walker->z = near[0].at.z + 7, g.walker->yaw = 0, g.look = 0;
    wait(0.2);
    if (g.hud.texter().size()) g.hud.dismiss();
    picture("bubbles");
  }
  // Television: every kind of picture there is, and what makes the news.
  void onAir(const std::string& name) {
    g.phone->show("news"), g.phone->scroll = 0;
    wait(0.4), picture("page-" + name), sent("air-" + name);
  }
  void newsroom() {
    using Slot = Newsroom::Slot;
    Newsroom& news = g.news;
    auto kind = [&](Slot::Shot s) { return until(100, [&] { return news.program().shot == s && news.program().t > 0.6; }); };
    check(news.stories.empty() && news.rundown().size() == 5, "a quiet day has five stories");
    check(kind(Slot::anchor), "somebody at the desk"), onAir("desk");
    check(kind(Slot::photo), "a picture from the air"), onAir("aerial");
    check(kind(Slot::weather), "the weather"), onAir("weather");
    g.phone->scroll = 300, wait(0.3), picture("news-page");
    g.phone->hide();
    // Something happens: it is the first story, with a photo of it.
    g.report(Newsroom::robbery, {.name = venueName(0)});
    check(news.stories.size() == 1 && g.phone->headline, news.stories[0].headline);
    wait(0.6);
    check(g.tv->picture(news.stories[0]) != nullptr, "with a photo");
    g.report(Newsroom::robbery, {.name = venueName(0)});
    check(news.stories.size() == 1, "the same thing twice is one story");
    check(kind(Slot::anchor) && news.program().story.kind == "robbery", "straight to the desk"), onAir("robbery");
    check(!g.phone->headline, "seen");
    g.phone->scroll = 260, wait(0.3), picture("news-photo");
    g.phone->hide();
    // The police after somebody: live, from above.
    g.report(Newsroom::chase);
    g.police->start("Speeding", "test", 60), g.police->pursue();
    wait(0.2);
    check(news.live && news.program().says.starts_with("We interrupt"), "the programme is interrupted"), onAir("breaking");
    check(kind(Slot::live), "the helicopter: " + news.program().says), onAir("live");
    wait(4), sent("air-live-later");
    g.phone->hide();
    g.police->reset();
    wait(0.2);
    check(!news.live, "over once they have gone");
    // What the anchors say is written down for tomorrow.
    check(Newsroom().stories.size() == news.stories.size(), "saved");
    // The big screen on the building.
    const Door* wall = util::find(g.town.shops, [](auto& d) { return d.style == NEWS; });
    if (!check(wall, "the building")) return;
    if (g.walker) g.seat(false);
    g.place({wall->x + wall->side * 34, wall->z + 16, 0});
    g.seat(true), g.footThird = false;
    g.walker->yaw = bearing(g.walker->at(), {wall->x, wall->z}), g.look = 0, g.pitch = 0.3;
    wait(1), picture("building");
    g.walker->x = wall->x + wall->side * 1.3, g.walker->z = wall->z;
    g.footThird = true, g.pitch = 0;
    g.enter(*wall);
    check(g.room == &g.tv->room(), "in the studio"), wait(1.5), picture("studio-door");
    auto stand = [&](double x, double z, double yaw, const std::string& name) {
      check(g.room->allowed(x, z), name);
      g.walker->x = x, g.walker->z = z, g.walker->yaw = yaw, g.look = 0;
      g.footThird = false, wait(0.5), picture("studio-" + name), g.footThird = true;
    };
    kind(Slot::anchor);
    stand(1.5, 2.2, 0, "desk");
    stand(-4.5, 2.6, PI / 2, "control");
    stand(4.5, 1.6, -PI / 2, "weather");
    stand(0, 0.9 + 1.5, PI, "exit");
    check(g.tuned, "everybody in here hears it");
    g.walker->z = 5.6, g.walker->x = 0;
    check(g.room->spot(*g.walker).id == "door", "and there is a way out"), g.leave();
    wait(0.3);
    check(!g.shop && !g.tuned, "outside");
    // And the same thing at home, once it is switched on.
    const Door* home = util::find(g.town.shops, [](auto& d) { return !d.house.empty(); });
    if (!home) return;
    if (!util::has(g.ledger.houses, home->house)) g.ledger.houses.push_back(home->house);
    g.enter(*home), until(6, [&] { return g.shop && !g.fade; });
    g.walker->x = -2.4, g.walker->z = -2.3, g.walker->yaw = PI / 2;
    wait(0.3);
    check(g.room->spot(*g.walker).id == "tv" && !g.tuned, "a television");
    g.interact(), wait(0.6);
    check(g.tuned, "is on"), g.footThird = false, wait(0.3), picture("home-tv");
    g.interact(), wait(0.2);
    check(!g.tuned, "is off");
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
  const int part = argc > 3 ? std::atoi(argv[3]) : 0;
  test->clear();
  if (part < 2) test->texts();
  if (!part || part == 3) test->newsroom();
  if (part == 2) test->bubbles();
  test.reset();
  platform::close();
  std::printf("%d checks, %d wrong, %.0f s\n", checks, wrong, platform::now() - begin);
  return wrong ? 1 : 0;
}
