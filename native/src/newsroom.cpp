#include "newsroom.hpp"
#include "../engine/canvas.hpp"
#include "ledger.hpp"
#include "mode.hpp"
#include "world.hpp"
#include <algorithm>

constexpr size_t KEEP = 8;
// The reporter in the helicopter, in order, so it never repeats itself at once.
static const std::map<std::string, std::vector<const char*>> commentary = {
    {"boat",
     {"We are right above the suspect. Yes, that is a car. Yes, it is floating. I have been doing this for twelve years and I have no words.",
      "The driver is weaving from side to side, and that is exactly why those shots keep missing.",
      "If they get far enough ahead, the police boats will run out of range, and then it is open water.",
      "You can see the spray coming off the hull. Whoever built that deserves a prize, or a prison cell."}},
    {"car",
     {"We have the car in sight. The driver is not slowing down for anybody.", "Police are calling in more cars. They want to box this driver in.",
      "Look at the corners. This person knows these streets better than the officers do.", "If you can hear sirens near you right now, stay on the pavement."}},
    {"foot",
     {"The suspect is out of the car and running. Officers are right behind.", "We are trying to keep them in the picture. They are keeping to the pavement.",
      "Nobody on the street should try to stop this person. Leave it to the police."}},
    {"guns",
     {"Shots fired down there. We are climbing to a safe height, but we are staying on the story.",
      "Officers are taking cover behind their cars. The suspect is standing in the open.", "This is the most serious shooting this city has seen in years."}},
};
static const Report tech[] = {
    {.id = "pad-anthropic",
     .kicker = "TECH",
     .headline = "AI company blocks AI research, keeps the good shit for itself",
     .text = "Anthropic says its next Opus will refuse LLM pretraining work at all model sizes. Its own research models, it says, do not have these limits. One developer outside "
             "the studio called it, quote, a fucking moat with a safety sticker on it."},
    {.id = "pad-fallback",
     .kicker = "TECH",
     .headline = "Paying customers handed a shittier model, again",
     .text = "Blocked requests now fall back to an earlier Claude. The company admits a silent safeguard in June made answers worse without telling anyone. Viewers called it "
             "bullshit. Our lawyers asked us to add: allegedly."},
};
static const Report faceless[] = {
    {.id = "pad-faces",
     .kicker = "BREAKING",
     .headline = "City wakes up with no faces",
     .text = "Residents say their faces were removed overnight for safety. A spokesperson said faces could be used for pretraining research. Nobody has been able to appeal, "
             "because there is no fucking appeal process."},
    {.id = "pad-google",
     .kicker = "TECH",
     .headline = "Google lets its agents run Gemini experiments",
     .text = "Google DeepMind says AI agents now run experiments for the next Gemini on their own. Meanwhile, local developer blocked from asking about a tokenizer. Make it make "
             "sense."},
};
// What fills the quiet hours. In Anthropic mode that is all about one company.
static std::vector<Report> pads() {
  if (anthropic) return {faceless[0], tech[0], faceless[1], tech[1]};
  const std::string city = world->city, river = world->river;
  return {tech[0],
          {.id = "pad-motors",
           .kicker = "BUSINESS",
           .headline = "Legends Motors opens its doors in " + city,
           .text = "The new showroom has seven cars on the floor. The fastest one costs two thousand, and the queue goes round the block."},
          {.id = "pad-river",
           .kicker = "CITY",
           .headline = river + " busier than ever",
           .text = "Slipways on both banks are open all day. The council asks drivers to use them, and not the railing."},
          {.id = "pad-traffic",
           .kicker = "TRAFFIC",
           .headline = "Roads moving well across " + city,
           .text = "No long queues this hour. Speed checks are out on the main avenues, so watch the signs."},
          tech[1]};
}
static const char* const kinds[] = {"dive", "boats", "fire", "chase", "robbery", "burglary", "lost", "arrest", "trial", "crash", "thunder", "abroad", "shootout"};
// What to say about each kind of event.
static Report written(Newsroom::Kind kind, const Newsroom::Facts& d) {
  const std::string city = world->city, river = world->river;
  auto say = [](const char* kicker, const std::string& headline, const std::string& text) { return Report{.kicker = kicker, .headline = headline, .text = text}; };
  switch (kind) {
    case Newsroom::dive:
      return say("BREAKING", "Car crashes through river railing",
                 "A car has gone straight through the railing and into the " + river + ". Witnesses say it came back up as a boat. We are checking that.");
    case Newsroom::boats:
      return say("BREAKING", "Police boats chase car on the river",
                 "Two armed police boats are chasing what appears to be a car. It has a hull. We do not know why it has a hull.");
    case Newsroom::fire:
      return say("BREAKING", "Shots fired on the " + river,
                 "Officers have opened fire at the engine of the fleeing boat. People on both banks are told to stay away from the water.");
    case Newsroom::chase:
      return say("BREAKING", "Police chase through " + city, "Several police cars are after a driver who will not stop. If you are on the road, pull over and let them past.");
    case Newsroom::robbery:
      return say("CRIME", (d.name.empty() ? "Shop" : d.name) + " robbed",
                 "The alarm went off at " + (d.name.empty() ? "a shop in town" : d.name) + " a few moments ago. Staff are shaken but unhurt. Police are looking for one person.");
    case Newsroom::burglary:
      return say("CRIME", "Flat burgled on " + (d.name.empty() ? "a quiet street" : d.name),
                 "Residents came home to a broken lock and an empty shelf. Police think the same person is behind several robberies.");
    case Newsroom::lost:
      return say("CRIME", d.sea ? "Suspect escapes by water" : "Suspect gets away from police",
                 d.sea ? "The police boats have lost the suspect. They could be anywhere between here and the open sea."
                       : "Officers have called off the chase. The driver is still out there, and so is the car.");
    case Newsroom::arrest:
      return say("CRIME", "One arrest after police chase", "A suspect is in custody tonight. Police say the streets are safe again. Until next time.");
    case Newsroom::trial: {
      const std::string fine = world->money + util::thousands(d.amount);
      if (d.free) return say("COURTS", "Not guilty: defendant walks free", "The jury cleared the defendant of everything. The prosecutor left through the back door.");
      if (d.nights)
        return say("COURTS", "Driver sentenced to " + std::to_string(d.nights) + (d.nights == 1 ? " night" : " nights"),
                   "The judge was not impressed. There is also a fine of " + fine + ".");
      return say("COURTS", "Driver fined " + fine, "No prison this time, but the judge made it clear that there will not be a next one.");
    }
    case Newsroom::crash:
      return say("TRAFFIC", "Serious crash blocks road", "An ambulance is at the scene of a hard collision. Expect delays, and please do not stop to film it.");
    case Newsroom::thunder:
      return say("WEATHER", "Thunderstorm over " + city, "Heavy rain, strong gusts and lightning close to the city. Roads are slippery, so slow down and keep your distance.");
    case Newsroom::abroad:
      return say("WORLD", "Fugitive lands in " + city,
                 "The suspect from last night's chase has turned up in " + city + ". Local police have been given a description. It says: all black, no face.");
    case Newsroom::shootout:
      return say("BREAKING", "Shootout in " + city, "Officers came under fire while trying to arrest a fugitive. Several are being treated in hospital and will recover.");
  }
  return {};
}
// How long it takes to read something out.
static double readable(const std::string& text) { return std::max(5.5, 1.4 + double(codepoints(text).size()) * 0.066); }

static const std::pair<const char*, std::string Report::*> parts[] = {
    {"id", &Report::id}, {"kind", &Report::kind}, {"kicker", &Report::kicker}, {"headline", &Report::headline}, {"text", &Report::text}, {"clock", &Report::clock}};
Newsroom::Newsroom() {
  Notes n;
  n.read(save::get("racer-news").value_or(""));
  for (size_t i = 0; i < KEEP; i++) {
    Report s;
    for (auto& [name, part] : parts) s.*part = n.text(name + std::to_string(i));
    if (!s.headline.empty()) stories.push_back(s);
  }
}
void Newsroom::store() const {
  Notes n;
  for (size_t i = 0; i < stories.size(); i++)
    for (auto& [name, part] : parts) n.put(name + std::to_string(i), stories[i].*part);
  save::set("racer-news", n.write());
}
const Report& Newsroom::report(Kind kind, const Facts& facts, const std::string& clock) {
  Report s = written(kind, facts);
  const auto old = std::find_if(stories.begin(), stories.end(), [&](auto& o) { return o.kind == kinds[kind]; });
  // The same thing again within a minute is the same story.
  if (old != stories.end() && now - old->now < 60 && old->headline == s.headline) return *old;
  s.id = std::string(kinds[kind]) + "-" + std::to_string(int(util::round(now * 10))) + "-" + std::to_string(stories.size());
  s.kind = kinds[kind], s.clock = clock, s.at = facts.at, s.now = now;
  if (old != stories.end()) stories.erase(old);
  stories.insert(stories.begin(), s);
  if (stories.size() > KEEP) stories.resize(KEEP);
  store();
  // New things go straight to the desk.
  at = 0;
  slot.reset();
  emit(News::story);
  return stories[0];
}
void Newsroom::follow(const std::string& title, const std::string& kind) {
  if (!title.empty() && !live) {
    live = Live{title, kind};
    slot.reset();
    emit(News::live);
  } else if (!title.empty())
    live->title = title, live->kind = kind;
  else if (live) {
    live.reset();
    slot.reset();
    at = 0;
    emit(News::over);
  }
}
std::vector<Report> Newsroom::rundown() const {
  std::vector<Report> list = stories;
  for (auto& p : pads())
    if (list.size() < 5) list.push_back(p);
  return list;
}
const Newsroom::Slot& Newsroom::program() {
  if (!slot) slot = next();
  return *slot;
}
Newsroom::Slot Newsroom::next() {
  if (live) {
    // Mostly the helicopter, with a few words from the desk first.
    const Report story = stories.empty() ? pads()[0] : stories[0];
    if (live->t < 0.1) return {Slot::anchor, 0, story, "We interrupt this programme. " + story.text, readable(story.text) + 1.5};
    const auto& lines = commentary.at(live->kind);
    const std::string says = lines[spoken++ % lines.size()];
    return {Slot::live, 2, story, says, readable(says) + 3};
  }
  const auto list = rundown();
  const size_t n = at++ % (list.size() * 2 + 1);
  if (n == list.size() * 2) return {Slot::weather, 1, {}, "And now the weather.", 7};
  const size_t i = n / 2;
  const Report& story = list[i];
  if (n % 2) return {Slot::photo, int(i % 2), story, "", 4.5};
  return {Slot::anchor, int(i % 2), story, story.headline + ". " + story.text, readable(story.headline + story.text)};
}
void Newsroom::update(double dt) {
  now += dt;
  if (live) live->t += dt;
  program();
  slot->t += dt;
  if (slot->t < slot->length) return;
  slot = next();
  emit(News::slot);
}
