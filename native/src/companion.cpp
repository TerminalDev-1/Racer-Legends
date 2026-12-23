#include "companion.hpp"
#include "world.hpp"
#include <utility>

constexpr double EVERY = 38, // quiet seconds between two of her messages
    DRIVING = 9,             // the same at the wheel, where she is better company
    AGAIN = 300;             // before the same subject may come back
static std::string sight(const std::string& name) {
  if (name == "Marina") return "sailboats and wooden docks";
  if (name == "North Pier") return "a long pier over the water";
  if (name == "Old Town") return "brick houses and red roofs";
  if (name == "City Center") return "the tallest towers in town";
  if (name == "Central Park") return "trees everywhere";
  if (name == "Airport") return "flights from Terminal 1";
  for (const char* s : world->sights)
    if (s && name == s) return "a stop on the " + std::string(world->city) + " map";
  return name == world->river ? "a waterfront promenade" : "";
}
// Conversation starters for the road. Ara asks in her own words.
static const char* const questions[] = {"What music fits this drive?",
                                        "How is your day going so far?",
                                        "Does the city look better by day or at night?",
                                        "What would you buy first with a million?",
                                        "What food are you craving right now?",
                                        "What is your dream car?",
                                        "Do you prefer the sea or the mountains?",
                                        "Who taught you how to drive?",
                                        "Do you sing in the car?",
                                        "Where would you go on a long road trip?",
                                        "Which superpower would help most behind the wheel?",
                                        "Are you an early bird or a night owl?"};
static std::string cashOf(double n) { return std::string(world->money) + std::to_string(int(util::round(n))); }
static std::string whole(double n) { return std::to_string(int(util::round(n))); }
std::string hiring(const Job& job) { return job.name + " is looking for a " + job.role + ". The shift pays " + cashOf(job.pay) + " and is " + meters(job.meters) + " away."; }

// Everything worth bringing up at the moment, the most useful first.
std::vector<Idea> Companion::ideas(const Scene& s) const {
  std::vector<Idea> list;
  auto add = [&](const std::string& key, const std::string& fact, const std::string& label = "", const std::string& go = "") -> Idea& {
    return list.emplace_back(Idea{key, fact, label, go, "", {}});
  };
  const bool night = s.hour >= 21 || s.hour < 5, wet = s.sky == "Rain" || s.sky == "Fog" || s.sky == "Storm";
  auto far = [&](const std::string& name) {
    for (auto& [n, d] : s.places)
      if (n == name) return d;
    return 0.;
  };
  const Job* best = nullptr;
  for (auto& j : s.jobs)
    if (j.meters < 700 && (!best || j.pay > best->pay)) best = &j;
  if (!best && !s.jobs.empty()) best = &s.jobs[0];
  if (s.job)
    add("shift", "The " + s.job->role + " shift at " + s.job->name + " is still open and pays " + cashOf(s.job->pay) + ".", "Go to work", "go to work");
  else if (best)
    add("job", (s.cash < 60 ? "You only have " + cashOf(s.cash) + " left. " : "") + hiring(*best), "Take the shift").job = *best;
  if (night && !s.indoors) add("home", "It is late. Home is " + meters(s.home) + " away, and sleeping there skips to 8 in the morning.", "Take me home", "go to home");
  const std::string river = world->river;
  if (s.hour >= 17.5 && s.hour < 20 && !wet) add("sunset", "The sun is going down. " + river + " is " + meters(far(river)) + " away.", river, "go to " + util::lower(river));
  if (wet)
    add(s.sky,
        s.sky == "Rain"  ? "It is raining in town."
        : s.sky == "Fog" ? "Fog is covering the city."
                         : "There is a thunderstorm over the city.",
        "Clear the sky", "make it clear");
  if (s.tickets > 2) add("tickets", "You have " + std::to_string(s.tickets) + " tickets so far. Every ticket starts at " + cashOf(25) + ".");
  const std::pair<std::string, double>* spot = nullptr;
  for (auto& p : s.places)
    if (p.second > 150 && !seen.contains(p.first) && (!spot || p.second < spot->second) && !sight(p.first).empty()) spot = &p;
  if (spot)
    add("sight " + spot->first, spot->first + " is " + meters(spot->second) + " away. It has " + sight(spot->first) + ".", "Take me there", "go to " + util::lower(spot->first))
        .place = spot->first;
  if (!s.robbed)
    add("cases", "Crown Jewelers is " + meters(s.jeweler) + " away. It has four display cases with " + cashOf(350) + " in each, and the alarm always rings.", "Drive there",
        "go to crown jewelers");
  if (s.driving) {
    std::vector<Idea> road, talk, offers;
    auto say = [&](const std::string& key, const std::string& fact) { road.push_back({key, fact, "", "", "", {}}); };
    if (!s.zone.name.empty())
      say("zone " + s.zone.name, (s.zone.name.starts_with("the ") ? "This is one of " : "This is ") + s.zone.name + ". The limit here is " + whole(s.zone.limit) + " mph" +
                                     (s.mph <= s.zone.limit ? ", and you are within it." : "."));
    if (s.shop) {
      std::string items;
      for (auto& i : s.shop->items) items += (items.empty() ? "" : ", ") + i;
      say("shop " + s.shop->name, s.shop->name + " is coming up, " + meters(s.shop->meters) + " away. It has " + util::lower(items) + ".");
    }
    const std::string km = std::to_string(int(s.clean / 1000));
    if (s.clean >= 1000) say("clean " + km, "You have driven " + km + " km without a ticket.");
    if (night) say("night", "It is night and the city lights are on.");
    for (int i = 0; i < int(std::size(questions)); i++) talk.push_back({"ask " + std::to_string(i), std::string("Ask: ") + questions[i], "", "", "", {}});
    for (auto& i : std::exchange(list, {}))
      if (s.trip.empty() || i.label.empty()) offers.push_back(i);
    for (size_t i = 0; i < std::max({road.size(), talk.size(), offers.size()}); i++)
      for (auto* group : {&road, &offers, &talk})
        if (i < group->size()) list.push_back((*group)[i]);
  }
  if (s.parked && s.car) add("speed", "The " + s.car->name + " does " + whole(s.car->top) + " mph flat out, and it is standing still.");
  // The next car up, once there is money for it.
  if (s.next)
    add("car " + s.next->id, "Legends Motors has the " + s.next->name + " for " + cashOf(s.next->price) + ", and you have " + cashOf(s.cash) + ".", "Go and see it",
        "go to legends motors");
  return list;
}
bool Companion::tick(double dt, bool free, const std::vector<Ledger::Entry>& history, double mph) {
  clock += dt;
  auto same = [](const Ledger::Entry& a, const Ledger::Entry& b) { return a.title == b.title && a.amount == b.amount; };
  if (!std::exchange(started, true))
    before = history;
  else if (history.size() != before.size() || !std::equal(history.begin(), history.end(), before.begin(), same)) {
    // A cancelled fine only takes the newest entry away.
    const bool fresh = !history.empty() && !(before.size() == history.size() + 1 && std::equal(history.begin(), history.end(), before.begin() + 1, same));
    before = history;
    if (fresh && history[0].amount > 0)
      news = history[0].title == "Robbery" ? "You got away from the police with " + cashOf(history[0].amount) + " from a robbery."
             : util::every(businesses, [&](auto& b) { return b.role != history[0].title; })
                 ? cashOf(history[0].amount) + " just came in: " + history[0].title + "."
                 : "You just finished a " + history[0].title + " shift and earned " + cashOf(history[0].amount) + ".";
  }
  if (!free) return false;
  quiet += dt;
  if (mph >= milestone) {
    record = std::min(300., std::floor(mph / 50) * 50);
    milestone = record + 50;
  }
  return quiet >= (mph > 8 ? DRIVING : EVERY) || ((!news.empty() || record) && quiet > 4);
}
std::optional<Idea> Companion::next(const Scene& s) {
  quiet = 0;
  if (!news.empty()) return Idea{"news", std::exchange(news, ""), "", "", "", {}};
  if (record)
    return Idea{"record", "You just went past " + whole(std::exchange(record, 0)) + " mph" + (s.zone.limit >= milestone - 50 ? ", and this road allows it." : "."), "", "", "", {}};
  // A question every other time. Two in a row would feel like a police stop.
  const bool asked = last.starts_with("ask");
  auto age = [&](const Idea& i) { return told.contains(i.key) ? clock - told[i.key] : INF; };
  std::vector<Idea> list = util::filter(ideas(s), [&](auto& i) { return age(i) > AGAIN; });
  std::stable_sort(list.begin(), list.end(), [&](auto& a, auto& b) { return age(a) > age(b); });
  std::stable_sort(list.begin(), list.end(), [&](auto& a, auto& b) { return (a.key.starts_with("ask") == asked) < (b.key.starts_with("ask") == asked); });
  if (list.empty()) return std::nullopt;
  const Idea idea = list[0];
  last = idea.key;
  told[idea.key] = clock;
  if (!idea.place.empty()) seen.insert(idea.place);
  return idea;
}
void Companion::retry(const Idea& idea) {
  if (idea.key == "record") return;
  if (idea.key == "news")
    news = news.empty() ? idea.fact : news;
  else
    told.erase(idea.key);
  seen.erase(idea.place);
  quiet = EVERY - 8;
}
