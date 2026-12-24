#include "intent.hpp"
#include "../engine/pattern.hpp"
#include "world.hpp"
#include <utility>
using namespace pattern;

// Everyday names for the employers.
static const std::pair<const char*, const char*> trades[] = {
    {"movie theater", "Usher"},  {"cinema", "Usher"},       {"coffee shop", "Barista"},   {"cafe", "Barista"},           {"bank", "Teller"},      {"hotel", "Concierge"},
    {"grocery store", "Grocer"}, {"supermarket", "Grocer"}, {"clothes store", "Stylist"}, {"clothing store", "Stylist"}, {"pharmacy", "Cashier"}, {"jewelry store", "Jeweler"}};
std::string shortcut(const std::string& text) {
  const std::string t = replace(replace(text, "^(?:please |hey nova |nova )", ""), " please$", "");
  if (has(t, "^(?:find|show|get|open|give)(?: me)? (?:a |the |available )?(?:jobs?|shifts?|work|jobs board)$")) return "open jobs";
  if (has(t, "^(?:check|show|open)(?: me)? (?:my )?(?:balance|wallet|money)$")) return "open wallet";
  if (has(t, "^(?:take me to|go to|drive to|find) (?:the |a )?(?:coffee shop|caf(?:e|é))$")) return "go to station coffee";
  if (has(t, "^(?:i want to |i wanna |i'd like to |let me )?work (?:as |at |in )(?:a |an |the )?")) {
    std::string role;
    for (auto& [name, r] : trades)
      if (role.empty() && t.ends_with(name)) role = r;
    for (auto& b : businesses)
      if (b.role == role || t.ends_with(util::lower(b.role)) || t.ends_with(util::lower(b.name))) return "work as " + util::lower(b.role);
  }
  return "";
}
static const std::pair<const char*, const char*> skies[] = {
    {"\\b(?:stop|no more|without)(?: the)? (?:rain|raining|fog|storm|thunderstorm|thunder|lightning)\\b", "make it clear"},
    {"\\b(?:storm|stormy|thunderstorm|thunder|lightning)\\b", "storm"},
    {"\\b(?:rain|rainy|raining|drizzle|pour|pouring|wet)\\b", "make it rain"},
    {"\\b(?:sunny|sunshine|clear|dry)\\b", "make it clear"},
    {"\\b(?:fog|foggy|mist|misty)\\b", "fog"},
    {"\\b(?:sunset|golden hour|evening|dusk)\\b", "sunset"},
    {"\\b(?:night|dark|night time|nighttime|midnight)\\b", "night"},
    {"\\b(?:day|daytime|daylight|bright|morning|noon)\\b", "day"},
};
std::vector<std::string> wishes(const std::string& text) {
  std::vector<std::string> out;
  for (auto [from, to] : {std::pair{0, 5}, {5, 8}})
    for (int i = from; i < to; i++)
      if (has(text, skies[i].first)) {
        out.push_back(skies[i].second);
        break;
      }
  return out;
}
bool compound(const std::string& text) {
  return has(text, "\\b(?:and|then)\\b|,") && util::some(skies, [&](auto& s) { return has(text, s.first); }) && has(text, "\\b(?:go|going|head|drive|take|bring|visit)\\b");
}
std::string skyWish(const std::string& text) {
  if (has(text, "\\b(?:too|so|way too|damn) (?:dark|dim)\\b|can't see (?:anything|shit|nothing|the road)")) return "day";
  if (has(text, "\\b(?:too|so|way too|damn) (?:bright|sunny)\\b")) return "night";
  if (!has(text, "^(?:i wish|i want|i wanna|i need|i'd like|i would like|make|let|set|change|switch|turn|give|put)\\b") ||
      !has(text, "\\b(?:it|it's|weather|time|sky|some|storm|thunderstorm|thunder|lightning)\\b"))
    return "";
  for (auto& [p, wish] : skies)
    if (has(text, p)) return wish;
  return "";
}

std::string meters(double distance) { return distance >= 1000 ? T::fixed(distance / 1000, 1) + " km" : std::to_string(int(std::ceil(distance))) + " m"; }
std::string duration(double seconds) {
  if (seconds < 55) return "about " + std::to_string(std::max(5, int(std::ceil(seconds / 5)) * 5)) + " seconds";
  const int minutes = int(util::round(seconds / 60));
  return "about " + std::to_string(minutes) + (minutes == 1 ? " minute" : " minutes");
}
static std::string named(const std::string& name) { return has(name, "^(Marina|Garage|City Center|North Pier)$") ? "the " + name : name; }

std::optional<Wanted> routeRequest(const std::string& text) {
  if (!has(text, "\\b(take|go|going|bring|drive|head|guide|navigate|route|ride|travel|visit|walk|run|directions|drop me|let's|get)\\b")) return std::nullopt;
  const std::string river = util::lower(world->river);
  std::string term = text;
  if (const size_t at = term.find("ocean drive"); at != std::string::npos) term.replace(at, 11, river);
  term = replace(term, "\\b(?:the )?coffee shop\\b|\\bcaf(?:e\\b|é)|\\bpacific coffee\\b", "station coffee");
  term = replace(term, "\\b(?:the )?(?:beach|seaside|ocean|coast)\\b(?! drive)", river);
  term = replace(term, "\\b(?:the )?(?:harbou?r|boats)\\b", "marina");
  term = replace(term, "\\b(?:the )?bank\\b", "north bank");
  term = replace(term, "north north", "north");
  term = replace(term, "\\bdowntown\\b", "city center");
  term = replace(term, "centre", "center");
  // Its full name stays the way it is.
  if (term.find("crown jewelers") == std::string::npos) term = replace(term, "\\b(?:the |a )?(?:jewel(?:le)?ry (?:store|shop|stop)|jewel(?:l)?ers?)\\b", "crown jewelers");
  if (has(term, "\\b(?:home(?! park)|my (?:place|apartment|flat|room|crib)|bayview|the apartments?)\\b")) return Wanted{std::nullopt, "go to home"};
  std::vector<std::string> found, work;
  for (auto& p : places)
    if (term.find(util::lower(p.name)) != std::string::npos) found.push_back(p.name);
  auto known = [&](const std::string& name, const std::string& also) {
    if (term.find(util::lower(name)) != std::string::npos || (!also.empty() && has(term, also.c_str()))) work.push_back(name);
  };
  for (auto& v : venues) known(v.name, v.also);
  for (auto& b : businesses) known(b.name, b.also);
  if (found.size() + work.size() != 1) return std::nullopt;
  if (!work.empty()) return Wanted{std::nullopt, "go to " + util::lower(work[0])};
  Order o("Navigate");
  o.destination = found[0];
  o.travel = has(text, "\\brun\\b") ? "run" : has(text, "\\bwalk\\b") ? "walk" : "";
  return Wanted{o, ""};
}

std::string normalizedSpeech(const std::string& raw) {
  std::string t = replaceAll(util::lower(raw), "^\\s+|\\s+$", "");
  t = replace(t, "[.,!?]+$", "");
  t = replaceAll(t, "[-,]", " ");
  t = replace(t, "^(?:(?:yo|bro|brother|man|so|alright|just|um|uh|hey|okay|ok) +)+(?=\\S)", "");
  t = replace(t, "^(?:nova|ara|arra|ahra|aura|era|ra)[ .:]+", "");
  t = replaceAll(replaceAll(t, "\\s+", " "), "^ | $", "");
  t = replace(t, "(\\S)(?: (?:please|bro|brother|sir|man|mate|thanks|thank you))+$", "$1");
  t = replace(t, "^drive (left|right)$", "turn $1");
  t = replace(t, "^(?:get|hit|it|make) rain(?:ed)?$", "make it rain");
  t = replace(t, "^blow down$", "slow down");
  t = replace(t, "^(?:get )?(?:out|ouch)$", "get out");
  t = replace(t, "\\b(?:more|mild?e?s?|mouse) (per|an) hour\\b", "miles $1 hour");
  return replaceAll(t, "\\bm\\.p\\.h\\b", "mph");
}
std::optional<Order> speechOrder(const std::string& raw) {
  const std::string text = normalizedSpeech(raw);
  if (text.empty() || has(text, "\\b(?:do not|don't|never|not)\\b")) return std::nullopt;
  return command(text);
}

void TripReporter::tick(const State& now, double dt) {
  if (now.paused) return;
  const double remaining = now.trip ? std::max(0., std::ceil(now.trip->length - now.trip->s)) : 0;
  if (trip && now.trip != trip) {
    const Trip was = std::exchange(trip, nullptr);
    // Already through the door, so there is nothing left to say.
    if (now.indoors) return;
    if (was->s >= was->length - 0.01) {
      if (was->door)
        report("You're at " + was->name + ". Press F to step inside.");
      else if (!now.trip && !was->shop)
        report("You've arrived at " + named(was->name) + ".");
    } else if (!now.trip)
      report("Trip to " + named(was->name) + " ended." + (now.walking ? "" : " You have the wheel."));
  }
  if (!trip) {
    if (!now.trip || now.trip->through || now.trip->board || has(now.trip->name, "^(?:Parking|Stop sign)")) return;
    trip = now.trip;
    half = trip->length / 2;
    time = 0;
    door = stopped = scouted = near = halfway = false;
    if (remaining >= 12)
      report((now.walking ? "Walking to " : "You're on the way to ") + named(trip->name) + ". " + meters(remaining) + " to go, " + duration(remaining / (now.walking ? 2.5 : 14)) +
             ".");
    return;
  }
  if (now.police && !now.walking) {
    if (!stopped) report("Police behind you. Pulling over now, then back to the trip.");
    stopped = true;
    return;
  }
  if (stopped) {
    stopped = false;
    return report("All clear. Back on the way to " + named(trip->name) + ", " + meters(remaining) + " left.");
  }
  time += dt;
  if (now.walking) return;
  // Something useful to hear while the car drives itself.
  if (!scouted && time > 6 && remaining > 70) {
    scouted = true;
    scout(*trip);
  } else if (!near && remaining <= 45 && trip->length > 110) {
    near = true;
    report("Nearly there. " + trip->name + " is " + meters(remaining) + " ahead.");
  } else if (!halfway && trip->length > 260 && remaining <= half) {
    halfway = true;
    report("Halfway. " + meters(remaining) + " left, " + duration(remaining / 17) + ".");
  }
}
