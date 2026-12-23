// Holds everything the game understands without the language model against the
// original: node native/tests/talk.mjs uk > talk.txt, then talk.exe talk.txt
#include "../src/companion.hpp"
#include "../src/directions.hpp"
#include "../src/minds.hpp"
#include "../src/world.hpp"
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <utility>

static std::string num(double v) {
  if (!std::isfinite(v)) return "-";
  // Like toPrecision(9): trailing zeros stay.
  if (v == 0) return "0.00000000";
  char s[60];
  const int e = int(std::floor(std::log10(std::abs(v)) + 1e-12));
  std::snprintf(s, sizeof s, "%.*f", std::max(0, 8 - e), v);
  return s;
}
static std::string show(const std::optional<Order>& o) {
  if (!o) return "-";
  std::string s = o->mode + "|" + o->side + "|" + o->destination + "|" + o->travel + "|" + o->topic + "|" + o->direction + "|" + num(o->mph) + "|" + num(o->delta) + "|" +
                  num(o->count) + "|" + num(o->degrees) + "|" + (o->down ? "1" : "0") + "|" + (o->run ? "1" : "0") + "|" + (o->building ? "1" : "0");
  if (o->actions.empty()) return s;
  s += "[";
  for (size_t i = 0; i < o->actions.size(); i++) s += (i ? ";" : "") + show(o->actions[i]);
  return s + "]";
}
static std::string joined(const std::vector<std::string>& list, const char* between) {
  std::string out;
  for (size_t i = 0; i < list.size(); i++) out += (i ? between : "") + list[i];
  return out;
}
static std::vector<std::string> cut(const std::string& s, const std::string& at) {
  std::vector<std::string> out;
  for (size_t from = 0;;) {
    const size_t to = s.find(at, from);
    out.push_back(s.substr(from, to == std::string::npos ? to : to - from));
    if (to == std::string::npos) return out;
    from = to + at.size();
  }
}
static unsigned seed = 12345;
static double dice() { return (seed = seed * 1103515245u + 12345u) / 4294967296.0; }
static double from(double a, double b) { return a + (b - a) * dice(); }

static std::string company(int scene) {
  Companion agent;
  std::vector<Ledger::Entry> history;
  std::vector<std::string> said;
  double clean = 0;
  for (int t = 0; t < 900; t++) {
    const double mph = scene % 2 ? 30 + (t * 7) % 140 : 0;
    const bool onFoot = scene == 2;
    clean += mph * 0.447;
    if (t == 200) history.insert(history.begin(), {"Barista", 65});
    if (t == 300) history.insert(history.begin(), {"Speeding", -25});
    if (t == 330) history.erase(history.begin());
    if (t == 400) history.insert(history.begin(), {"Robbery", 180});
    if (!agent.tick(1, t % 50 > 3, history, mph)) continue;
    Companion::Scene s;
    for (int i = 0; i < int(businesses.size()); i++) s.jobs.push_back(Job{businesses[size_t(i)], i, 60. + (i * 137 + t) % 900});
    std::stable_sort(s.jobs.begin(), s.jobs.end(), [](auto& a, auto& b) { return a.meters < b.meters; });
    for (auto& j : s.jobs)
      if (!s.shop && j.meters > 100 && j.meters < 160) s.shop = j;
    s.hour = util::mod(17 + scene * 3 + t / 200., 24);
    s.sky = std::array{"Sunny", "Rain", "Fog", "Cloudy", "Storm", "Clear"}[size_t(scene)];
    s.parked = !onFoot && !mph, s.driving = mph > 8, s.indoors = scene == 0, s.robbed = scene == 1;
    s.car = &models[size_t(scene)], s.next = scene == 4 ? &models[5] : nullptr;
    s.trip = scene == 3 ? "Marina" : "";
    s.zone = scene == 5 ? Zone{"the avenues", 30} : Zone{"Old Town", 20};
    s.mph = mph, s.clean = clean, s.cash = 40 + scene * 90, s.tickets = scene;
    s.job = scene == 5 ? &businesses[1] : nullptr;
    s.home = 640 + scene, s.jeweler = 1200;
    for (auto& p : places) s.places.push_back({p.name, util::round(std::hypot(p.at.x - t, p.at.z + t))});
    const auto idea = agent.next(s);
    if (!idea) continue;
    said.push_back(idea->key + ": " + idea->fact + " (" + idea->label + ", " + (idea->job ? idea->job->role : idea->go) + ")");
    if (t % 5 == 0) agent.retry(*idea);
  }
  return joined(said, " ~ ");
}

int main(int argc, char** argv) {
  std::ifstream file(argc > 1 ? argv[1] : "talk.txt", std::ios::binary);
  std::map<std::string, std::pair<int, int>> count;
  std::vector<Block4> blocks;
  int wrong = 0, shown = 0;
  auto unescape = [](std::string s) {
    std::string out;
    for (size_t i = 0; i < s.size(); i++) out += s[i] == '\\' ? (s[++i] == 'n' ? '\n' : s[i]) : s[i];
    return out;
  };
  for (std::string line; std::getline(file, line);) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    const auto part = cut(line, "\t");
    if (part[0] == "region") {
      Region r = Region::uk;
      for (int i = 0; i < 4; i++)
        if (part[1] == worlds[i].key) r = Region(i);
      startWorld(r);
      startCareer();
      startModels();
      continue;
    }
    if (part.size() < 3) continue;
    const std::string &kind = part[0], in = unescape(part[1]), want = unescape(part[2]);
    std::istringstream words(in);
    std::string got;
    if (kind == "command")
      got = show(command(in));
    else if (kind == "speech")
      got = normalizedSpeech(in) + " > " + show(speechOrder(in));
    else if (kind == "wish") {
      const std::string t = normalizedSpeech(in);
      const auto r = routeRequest(t);
      got = shortcut(t) + " / " + skyWish(t) + " / " + joined(wishes(t), "+") + " / " + (compound(t) ? "1" : "0") + " / " + (!r ? "-" : r->order ? show(r->order) : r->tool);
    } else if (kind == "meters")
      got = meters(std::stod(in)) + " " + duration(std::stod(in) / 7);
    else if (kind == "pace") {
      Order o;
      double v;
      words >> o.mode >> v;
      o.mph = 55;
      const Paced p = stepVoice(v, o, 0.4, 0.02, 30);
      got = num(p.speed) + " " + p.action;
    } else if (kind == "talk") {
      Conversation c;
      std::vector<std::string> steps;
      for (auto& raw : cut(in, "/")) {
        const bool busy = raw[0] == '!';
        const auto o = command(raw.substr(busy));
        if (!o) {
          steps.push_back("?");
          continue;
        }
        const auto a = c.resolve(*o, busy);
        if (a && a->mode == "Navigate") c.last = a->destination;
        steps.push_back(show(a) + " {" + joined(util::map(c.queue, describe), ", ") + "} " + show(c.question));
      }
      while (!c.queue.empty()) steps.push_back(show(c.next()));
      got = joined(steps, " / ");
    } else if (kind == "nearby") {
      if (blocks.empty())
        for (int i = 0; i < 4000; i++) {
          const double x = from(0, 1500), z = from(-2400, 900);
          blocks.push_back({x, z, 0, 0});
        }
      P car;
      double speed;
      std::string rest;
      words >> car.x >> car.z >> car.yaw >> speed;
      std::getline(words >> std::ws, rest);
      const auto r = nearby(car, *command(rest), blocks, speed);
      got = r ? r->name + " " + num(r->length) + " " + std::to_string(r->path.size()) + " " + num(r->limit) + " " + num(r->goal.x) + " " + num(r->goal.z) + " " +
                    (r->through ? "1" : "0")
              : "-";
    } else if (kind == "path") {
      P a, b;
      words >> a.x >> a.z >> b.x >> b.z;
      const auto r = footpath(
          a, "there",
          [](double x, double z) {
            const double u = std::fmod(std::fmod(x, 40) + 40, 40), v = std::fmod(std::fmod(z, 40) + 40, 40);
            return !(u > 9 && u < 33 && v > 7 && v < 31);
          },
          b);
      // Of two ways that are equally good it may take the other one.
      got = r ? std::abs(r->length - std::stod(want == "-" ? "0" : want)) < 12 ? want : num(r->length) : "-";
    } else if (kind == "parse") {
      std::string name;
      words >> name;
      const Parsed p = parse(mindOf(name), in.substr(name.size() + 1));
      for (auto& c : p.calls) {
        got += (got.empty() ? "" : ";") + c.name;
        bool first = true;
        for (auto& [k, v] : c.args) got += (std::exchange(first, false) ? "" : ",") + k + "," + v;
      }
      got += " | " + p.say;
    } else if (kind == "line") {
      const auto at = cut(in, " @ ");
      auto yes = [](bool b) { return std::string(b ? "1" : "0"); };
      got = spoken(at[0]) + " | " + spoken(at[0], true) + " | " + yes(grounded(at[0], at[1])) + " | " + question(at[1]) + " | " + yes(answers(at[0], at[1])) + " | " +
            yes(answers(at[0], at[1], true));
    } else if (kind == "company")
      got = company(std::stoi(in));
    auto& [right, bad] = count[kind];
    if (got == want) {
      right++;
      continue;
    }
    bad++, wrong++;
    if (++shown <= 25) std::printf("%s: %s\n  should be %s\n  but was   %s\n", kind.c_str(), in.substr(0, 200).c_str(), want.substr(0, 700).c_str(), got.substr(0, 700).c_str());
  }
  for (auto& [kind, n] : count) std::printf("%-8s %5d right, %d wrong\n", kind.c_str(), n.first, n.second);
  std::printf("%d wrong\n", wrong);
  return wrong || count.empty();
}
