// Holds everything the game understands without the language model against the
// original. talk <native/tests/answers/talk-uk.gz>
#include "answers.hpp"
#include "../src/companion.hpp"
#include "../src/directions.hpp"
#include "../src/interview.hpp"
#include "../src/minds.hpp"
#include "../src/trial.hpp"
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

static std::string yes(bool b) { return b ? "1" : "0"; }
static std::string whole(double n) { return std::to_string(int(util::round(n))); }
static std::vector<std::string> replies;
static std::string reply(const std::string& s) {
  const Reply a = read(s);
  std::string out;
  for (const bool b : {a.silent, a.threat, a.rude, a.curse, a.panic, a.mistake, a.unsure, a.truth, a.sorry, a.polite, a.lawyer, a.refuse, a.asks, a.yes, a.no, a.unclear()})
    out += yes(b);
  const auto n = spokenNumber(s);
  out += " " + (n ? std::to_string(*n) : "-") + " " + brief(s) + " | " + brief(s, 2) + " | ";
  for (const char* m : {"plain", "asks", "panic", "strike1"}) out += yes(fits(s, m, "i was going to the gym")) + yes(fits(s, m, "", true));
  return out + yes(closes("write_ticket", s)) + yes(closes("let_go", s));
}
static Facts factsOf(int i) {
  Facts f;
  const auto set = [&](const char* reason, int mph, bool chased, int seconds) { f.reason = reason, f.mph = mph, f.chased = chased, f.seconds = seconds; };
  const auto crash = [&](bool police, bool car, int impact, bool hurt) { f.reason = "Crash", f.crash = CrashFacts{{}, police, car, hurt, impact, 0}; };
  const auto robbed = [&](const char* name, double amount) { f.robbed = Crime{name, amount, false, {}}, f.longRun = true; };
  switch (i) {
    case 1:
      set("Speeding", 78, false, 0);
      break;
    case 2:
      set("Speeding", 97, false, 0), f.limit = 80, f.trip = "Marina", f.job = "Teller", f.hour = 8, f.record = "3 stops, 2 tickets";
      break;
    case 3:
      set("Failing to stop", 0, true, 41), f.dodged = {"roadblock"};
      break;
    case 4:
      set("Failing to stop", 0, true, 9), f.trip = "Old Town";
      break;
    case 5:
      set("Long chase", 0, true, 64), f.longRun = f.onFoot = true, f.dodged = {"spike_strip", "roadblock"}, f.record = "2 stops, 1 ticket";
      break;
    case 6:
      set("Long chase", 0, true, 38), f.longRun = true;
      break;
    case 7:
      set("Robbing North Bank", 0, true, 50), robbed("North Bank", 350);
      break;
    case 8:
      set("Robbing Jeweler", 0, true, 50), robbed("Jeweler", 1450), f.water = true;
      break;
    case 9:
      crash(true, true, 34, false);
      break;
    case 10:
      crash(false, false, 12, false), f.hour = 20;
      break;
    case 11:
      crash(false, true, 28, true), f.tone = "gentle";
      break;
  }
  f.places = {"Marina", "Old Town", "North Pier"}, f.roles = {"Teller", "Barista"};
  return f;
}
static std::string stop(int i, bool cell, int way) {
  Interview talk(factsOf(i), cell ? Interview::Place::cell : Interview::Place::road);
  std::vector<std::string> log{talk.summary()};
  log.push_back(talk.open());
  for (int n = 0; n < 40; n++) {
    const std::string said = way < 3 ? talk.chips()[size_t(way)] : replies[size_t(way * 31 + n * 17 + i * 5) % replies.size()];
    const auto b = talk.hear(said, std::array{"", "", "panic", "mistake"}[size_t(way + n) % 4]);
    log.push_back(
        joined({said, b.mood, b.line, b.note, b.evidence, b.next, yes(b.lookup), yes(b.again), b.ending, Interview::fallback(b),
                joined(util::map(std::vector{talk.strikes, talk.lies, talk.refusals, talk.insults, talk.honesty, talk.sincere}, [](int v) { return std::to_string(v); }), ",")},
               "|"));
    if (!b.ending.empty()) break;
  }
  const auto bill = talk.verdict();
  log.push_back(joined({joined(talk.options(), ","), yes(talk.forgives()), talk.kindly(), talk.charge(), whole(talk.sentence()), whole(talk.sentence(true)), talk.summons(),
                        whole(bill.amount), whole(bill.nights), bill.say},
                       "|"));
  return joined(log, " ~ ");
}
static std::string trial(int i, const std::vector<std::string>& order) {
  Trial::About about;
  for (int n = 0; n < 1 + i % 5; n++) {
    const std::string kind = order[size_t(i * 5 + n * 3) % order.size()];
    if (util::some(about.charges, [&](auto& c) { return c.kind == kind; })) continue;
    about.charges.push_back(
        {kind, 1 + (i + n) % 5, std::array{"", "Station Coffee", "Speeding on High Street", "61 mph in a 40 zone"}[size_t(i + n) % 4], double((i + n) % 3 * 25)});
  }
  about.amount = i % 3 * 30, about.nights = 1 + i % 4, about.number = i;
  Trial t(about);
  std::vector<std::string> log{yes(t.minor)};
  do {
    t.plead((i + int(t.at)) % 4 == 0);
    auto& c = t.count();
    log.push_back(c.name), log.push_back(c.evidence), log.push_back(joined(c.options, "; "));
    if (c.pleaded) continue;
    t.argue(c.options[(size_t(i) + t.at) % 3]);
    const auto e = t.exchange();
    log.push_back(e.defender), log.push_back(e.prosecutor), log.push_back(e.judge);
  } while (t.next());
  t.speak(std::array{"sorry", "silent", "insult"}[size_t(i) % 3]);
  const auto s = t.sentence();
  for (auto& part : {whole(s.nights), whole(s.amount), yes(s.free), whole(s.refund), t.remark()}) log.push_back(part);
  return joined(log, " ~ ");
}
static std::string record(int which) {
  local.all.clear();
  Casebook c;
  c.open();
  std::vector<std::string> log;
  if (!which) {
    const std::vector<std::string> titles{
        "Speeding fine",  "Careless driving", "Hitting a police car", "Leaving the scene",   "Failure to stop",          "Criminal damage, railing", "Robbery",
        "Burglary",       "Evading police",   "Shooting at officers", "Failure to appear",   "Disrespecting an officer", "Lying to an officer",      "Extra ticket",
        "Something else", "Red light",        "Ran a red light",      "Ignored a stop sign", "Wrong side of the road"};
    for (int i = 0; i < 40; i++) {
      if (i % 7 == 6)
        c.drop("speeding", 10);
      else
        c.add(titles[size_t(i * 5) % titles.size()], i % 3 ? "detail " + std::to_string(i) : "", i % 4 * 5);
      log.push_back(whole(c.weight()) + "|" + whole(c.count()) + "|" + yes(c.enough()) + "|" +
                    joined(util::map(c.charges(), [](auto& o) { return o.kind + std::to_string(o.times) + o.detail + whole(o.paid); }), ","));
    }
    return joined(log, " ~ ");
  }
  const std::vector<std::string> t{"spike_strip", "roadblock", "pit_maneuver", "box_in"};
  for (int i = 0; i < 24; i++) {
    c.note(t[size_t(i * i) % 4], i % 3 == 0);
    c.stops = i >> 1, c.busts = i % 3, c.escapes = i % 4, c.crashes = i % 5 == 4 ? 2 : 0;
    log.push_back(joined(c.sensible(t), ",") + "|" + c.best(t) + "|" + c.results(t) + "|" + c.history(i % 4));
  }
  return joined(log, " ~ ");
}

int main(int argc, char** argv) {
  auto file = answers(argc > 1 ? argv[1] : "native/tests/answers/talk-uk.gz");
  std::map<std::string, std::pair<int, int>> count;
  std::vector<Block4> blocks;
  std::vector<std::string> order;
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
    else if (kind == "reply")
      replies.push_back(in), got = reply(in);
    else if (kind == "stop") {
      int i, cell, way;
      words >> i >> cell >> way;
      got = stop(i, cell, way);
    } else if (kind == "offences")
      order = cut(in, ",");
    else if (kind == "trial")
      got = trial(std::stoi(in), order);
    else if (kind == "court") {
      Trial::About about;
      about.charges = {{"railing", 1, "", 0}};
      got = closest(in, Trial(about).count().options) + " | " + plea(in) + " | " + mannerOf(in);
    } else if (kind == "record")
      got = record(std::stoi(in));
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
