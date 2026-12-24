#include "ara.hpp"
#include "houses.hpp"
#include "../engine/pattern.hpp"
#include "microphone.hpp"
#include "mode.hpp"
#include "terminal.hpp"
#include "roast.hpp"
#include "voices.hpp"
#include "world.hpp"
#include <cstring>
#include <utility>
using pattern::has;

static std::string cashOf(double n) { return world->money + util::thousands(n); }
static std::string whole(double n) { return std::to_string(int(util::round(n))); }
static std::string trimmed(const std::string& s) { return pattern::replaceAll(s, "^\\s+|\\s+$", ""); }
// "10:26 · Sunny" in its two halves.
static std::pair<std::string, std::string> halves(const std::string& sky) {
  const size_t at = sky.find("·");
  return at == std::string::npos ? std::pair(sky, sky) : std::pair(trimmed(sky.substr(0, at)), trimmed(sky.substr(at + 2)));
}

Ara::Ara(Ledger& ledger, Patrol& police, const std::vector<Door>& shops, Hands h) : ledger(ledger), police(police), shops(shops), hands(std::move(h)) {
  auto go = [this](int style) { return [this, style] { hands.open(""), hands.travel(style, {}); }; };
  for (const char* app : {"maps", "wallet", "jobs", "cars", "news", "texts"}) tools[std::string("open ") + app] = [this, app] { hands.open(app); };
  tools["enter building"] = [this] { hands.enter(); };
  tools["leave building"] = [this] { hands.leave(); };
  tools["go to work"] = [this] { this->ledger.job < 0 ? hands.open("jobs") : (hands.open(""), hands.travel(this->ledger.job, {})); };
  for (int i = 0; i < int(businesses.size()); i++) {
    tools["go to " + util::lower(businesses[size_t(i)].name)] = go(i);
    tools["work as " + util::lower(businesses[size_t(i)].role)] = [this, i] {
      if (this->ledger.job >= 0 && this->ledger.job != i) return hands.open("jobs");
      hands.open("");
      hands.accept(i, {});
    };
  }
  for (auto& v : venues) tools["go to " + util::lower(v.name)] = go(v.style);
  tools["go to home"] = go(HOME);
  std::vector<std::string> plain{"make it rain", "make it clear", "sunset",       "day",       "night",      "fog",    "storm",   "stop",
                                 "boost",        "turn left",     "turn right",   "lights on", "lights off", "get in", "get out", "horn",
                                 "first person", "third person",  "cancel route", "pause",     "resume",     "walk",   "run"};
  for (auto& p : places) plain.push_back("go to " + util::lower(p.name));
  for (auto& t : plain)
    if (const auto order = command(t)) tools[t] = [this, order] { run(*order); };

  chat.push_back(std::make_shared<Message>(Message{Message::hers, "Where to? Ask for a ride, nearby jobs or a weather change.", false, {}}));
  for (const std::string text : {"What can I do in this city?", onDuty ? "Next target" : "Find me a job", "Take me to the airport"})
    chat.push_back(std::make_shared<Message>(Message{Message::suggestion, text, false, [this, text] { submit(text); }}));
  reporter.report = [this](const std::string& text) { announce(text); };
  reporter.scout = [this](const Route& plan) { scout(plan); };
}
Ara::~Ara() {
  if (request) thinking.stop(request->id);
}
void Ara::silence() {
  caption.on = false;
  caption.offer.reset();
}
// ---- Talking --------------------------------------------------------------------
// One message from Ara, in the chat and in the caption on the screen. The words
// appear as they come in, and the voice follows sentence by sentence.
std::shared_ptr<Ara::Line> Ara::line(bool aloud) {
  auto l = std::make_shared<Line>();
  l->aloud = aloud;
  l->bubble = std::make_shared<Message>();
  l->bubble->typing = true;
  chat.push_back(l->bubble);
  if (chat.size() > 60) chat.erase(chat.begin(), chat.end() - 60);
  edits++;
  return l;
}
void Ara::write(Line& l, const std::string& text) {
  l.bubble->text = text;
  edits++;
  caption.text = text;
  if (!text.empty() && !std::exchange(l.open, true)) {
    caption.offer.reset();
    caption.on = !hands.watched(); // the chat already shows it
    caption.left = INF;
    caption.shown = 0;
    if (caption.on) unread = true;
  }
  // Up to the end of the last sentence that is finished.
  size_t ready = 0;
  for (size_t i = 0; i < text.size(); i++) {
    const bool dots = text.compare(i, 3, "…") == 0;
    if (!dots && !std::strchr(".!?", text[i])) continue;
    const size_t end = i + (dots ? 3 : 1);
    if (end == text.size() || text[end] == ' ') ready = end;
  }
  if (l.aloud && ready > l.told.size() && text.compare(0, l.told.size(), l.told) == 0) {
    voices.speak(trimmed(text.substr(l.told.size(), ready - l.told.size())), "nova", {.more = !l.told.empty()});
    l.told = text.substr(0, ready);
  }
}
void Ara::end(Line& l, const std::string& text, std::optional<Offer> next) {
  if (!text.starts_with(l.told)) l.told.clear();
  l.bubble->typing = false;
  write(l, text);
  if (l.aloud && text.size() > l.told.size()) voices.speak(trimmed(text.substr(l.told.size())), "nova", {.more = !l.told.empty()});
  agent.heard();
  asked = has(text, "\\?\\s*$") ? clock + 20 : 0;
  caption.offer = next;
  if (next) chat.push_back(std::make_shared<Message>(Message{Message::proposal, next->label, false, next->run}));
  caption.left = (next ? 7 : 3.2) + double(text.size()) * 0.048;
  edits++;
}
void Ara::announce(const std::string& text, bool aloud, std::optional<Offer> next) {
  // Small talk makes room for anything that matters.
  if (request && request->tell) drop();
  end(*line(aloud), text, std::move(next));
}
void Ara::drop() {
  if (!request) return;
  const auto r = std::exchange(request, nullptr);
  r->over = true;
  thinking.stop(r->id);
  if (r->line) std::erase_if(chat, [&](auto& m) { return m == r->line->bubble; });
  edits++;
}
// What Ara knows about the player at this moment.
std::string Ara::snapshot(bool brief) const {
  const Status s = hands.status();
  const auto [time, sky] = halves(s.sky);
  if (brief) return time + ", " + util::lower(sky) + (s.mph > 8 && !s.walking ? ", driving" : "");
  std::string out = std::string(world->city) + ", " + world->country + ", local places ";
  for (const char* sight : world->sights) out += std::string(sight) + ", ";
  out += std::string(world->river) + ", " + (!s.room.empty() ? "inside " + s.room : s.walking ? "on foot" : "in the " + hands.car().name);
  if (!s.walking) out += s.mph ? ", " + std::to_string(s.mph) + " mph" : ", parked";
  out += ", " + time + ", " + util::lower(sky) + ", " + world->money + whole(ledger.cash);
  out += ledger.job < 0 ? ", no job" : ", job " + businesses[size_t(ledger.job)].role;
  out += s.trip ? ", driving to " + s.trip->name + ", " + whole(std::max(0., std::ceil(s.trip->length - s.trip->s))) + " m left" : ", no trip";
  if (!police.units.empty()) out += ", police behind the car";
  return out;
}
// Asks the model and shows the answer while it is being written. With a fact
// the content is settled and only the words are Ara's.
void Ara::converse(Ask ask, bool aloud) {
  if (!ask.fact.empty() && !thinking.possible()) return announce(ask.fact, aloud, ask.next);
  auto r = std::make_shared<Request>();
  request = r;
  r->tell = ask.tell;
  if (!ask.tell) r->line = line(aloud);
  const std::string now = snapshot(ask.tell);
  auto open = [this, r, aloud] {
    if (!r->line) r->line = line(aloud);
    return r->line;
  };
  r->id = thinking.nova(
      {ask.text, now, ask.fact, ask.tell, turns},
      [this, r, open](const std::string& soFar) {
        if (!r->over) write(*open(), soFar);
      },
      [this, r, open, now, ask, aloud](const Answer& a) {
        if (r->over) return;
        request.reset();
        auto remove = [&] {
          if (r->line) std::erase_if(chat, [&](auto& m) { return m == r->line->bubble; });
          edits++;
        };
        if (a.failed) {
          if (ask.tell)
            remove(), caption.on = false;
          else
            end(*open(), ask.fact.empty() ? "That one didn't go through. Try “find a job” or “go to the marina”." : ask.fact, ask.next);
          if (ask.failed) ask.failed();
          return;
        }
        if (a.rate) rate = a.rate;
        turns.push_back({ask.tell ? phrase::tell(now, ask.fact) : phrase::nova(ask.text, now, ask.fact), a.say.empty() ? "Okay." : a.say});
        if (turns.size() > 2) turns.erase(turns.begin());
        if (!a.say.empty())
          end(*open(), a.say, ask.next);
        else if (!a.calls.empty())
          remove();
        else
          end(*open(), "Not sure about that one. Name a place, ask for a job or change the weather.", {});
        if (ask.done) ask.done(a.calls);
      });
}
// ---- On her own -----------------------------------------------------------------
std::vector<Job> Ara::jobs(std::optional<P> from) const {
  const P at = from ? *from : hands.status().at;
  std::vector<Job> list;
  for (int i = 0; i < int(businesses.size()); i++) {
    const Door* door = nearestShop(shops, at, i);
    list.push_back(Job{businesses[size_t(i)], i, door ? util::round(distance(at, {door->x, door->z})) : INF});
  }
  std::stable_sort(list.begin(), list.end(), [](auto& a, auto& b) { return a.meters < b.meters; });
  return list;
}
void Ara::speakUp() {
  const Status s = hands.status();
  auto far = [&](P p) { return util::round(distance(p, s.at)); };
  auto door = [&](int style) {
    const Door* d = style == HOME ? homeDoor(shops, s.at, ledger.home) : nearestShop(shops, s.at, style);
    return d ? far({d->x, d->z}) : 0;
  };
  Companion::Scene now;
  now.hour = s.hour;
  now.sky = halves(s.sky).second;
  now.indoors = s.indoors;
  now.parked = !s.walking && !s.mph;
  now.driving = !s.walking && s.mph > 8;
  now.car = &hands.car();
  for (auto& m : models)
    if (!onDuty && !util::has(ledger.cars, m.id) && m.price <= ledger.cash) now.next = &m;
  now.trip = s.trip ? s.trip->name : "";
  if (!s.afloat) now.zone = zone(s.at);
  now.mph = s.mph, now.clean = clean, now.cash = ledger.cash, now.tickets = ledger.tickets;
  now.jobs = onDuty ? std::vector<Job>{} : jobs();
  for (auto& j : now.jobs)
    if (!now.shop && j.meters > 25 && j.meters < 160) now.shop = j;
  if (ledger.job >= 0) now.job = &businesses[size_t(ledger.job)];
  now.home = door(HOME), now.jeweler = door(JEWELER);
  now.robbed = util::some(ledger.history, [](auto& h) { return h.title == "Robbery"; });
  for (auto& p : places) now.places.push_back({p.name, far(p.at)});
  const auto idea = agent.next(now);
  if (!idea) return;
  if (idea->job) last = idea->job, lastNear.reset();
  std::optional<Offer> next;
  if (!idea->label.empty())
    next = Offer{idea->label, [this, idea] {
                   silence();
                   if (idea->job)
                     takeJob(*idea->job, true);
                   else if (const auto go = tool(idea->go))
                     execute(go, true);
                 }};
  converse({.fact = idea->fact, .tell = true, .next = next, .done = {}, .failed = [this, idea] { agent.retry(*idea); }}, true);
}
void Ara::tip(const std::string& fact, std::optional<Offer> next) {
  if (!request) converse({.fact = fact, .tell = true, .next = std::move(next)}, true);
}
// Ara looks through the real job board while the car drives itself.
void Ara::scout(const Route& plan) {
  if (onDuty) return;
  if (ledger.job >= 0) {
    const Business& b = businesses[size_t(ledger.job)];
    if (plan.shop) return tip("The " + b.role + " shift pays " + cashOf(b.pay) + " for three customer requests.");
    return tip("The " + b.role + " shift at " + b.name + " is still open.", Offer{"Go to work", [this] { execute(tool("go to work"), true); }});
  }
  std::optional<Job> best;
  for (auto& j : jobs(plan.goal))
    if (j.meters < 450 && (!best || j.pay > best->pay)) best = j;
  if (!best) return;
  last = best, lastNear = plan.goal;
  tip("The best paid shift near " + plan.name + " is " + best->role + " at " + best->name + ", " + cashOf(best->pay) + ".",
      Offer{"Take the shift", [this, best, near = plan.goal] { takeJob(*best, true, near); }});
}
// A word before it costs money: there are a few seconds left to slow down.
void Ara::heed(const Status& s, double dt) {
  if (s.walking || s.paused || onDuty || cityChase) return;
  const double over = police.speeding();
  clean = over > 3.9 || !police.units.empty() ? 0 : clean + s.mph * 0.447 * dt;
  if (over > 0.5 && police.units.empty() && clock > warned) {
    warned = clock + 25;
    announce("It's " + whole(police.limit) + " here and you're doing " + std::to_string(s.mph) + ". Ease off.");
  }
}
std::string Ara::nextRoast() {
  std::vector<std::string> list(std::begin(roasts), std::end(roasts));
  // The model's own opinion comes third, once she has warmed up.
  list.insert(list.begin() + 2, verdict);
  return list[size_t(roasted++) % list.size()];
}
void Ara::tick(double dt, bool typing) {
  engine = !thinking.possible() ? "Direct commands only" : rate ? "LFM3 · On device · " + std::to_string(rate) + " tokens/s" : "LFM3 · On device";
  clock += dt;
  if (caption.on) {
    caption.shown = std::min(1., caption.shown + dt * 4);
    if ((caption.left -= dt) < 0) silence();
  } else
    caption.shown = 0;
  const Status s = hands.status();
  reporter.tick({s.trip, s.walking, s.paused, s.indoors, !police.units.empty()}, dt);
  heed(s, dt);
  const double left = s.trip ? s.trip->length - s.trip->s : INF;
  const bool free = s.calm && !request && !s.paused && left > 90 && !typing && !voices.busy();
  if (!s.paused && agent.tick(std::min(dt, 0.25), free, ledger.history, s.walking ? 0 : s.mph)) speakUp();
  if (anthropic && !s.paused && police.units.empty() && (rant -= dt) < 0) {
    rant = 50;
    announce(nextRoast());
  }
}
// ---- Doing things -----------------------------------------------------------------
std::function<void()> Ara::tool(const std::string& name) const {
  const auto it = tools.find(name);
  return it == tools.end() ? nullptr : it->second;
}
void Ara::run(const Order& order) {
  if (order.mode == "Phone") return hands.open("maps");
  if (order.mode == "Off") return microphone.on() ? microphone.stop() : void();
  hands.open("");
  hands.act(order);
}
void Ara::execute(const std::function<void()>& what, bool aloud) {
  static const std::map<std::string, std::string> remarks{{"Rain", "Rain it is. Easy on the corners, the road is slick."},
                                                          {"Sunny", "Clear skies. Good day for the waterfront."},
                                                          {"Cloudy", "Clouds are rolling in."},
                                                          {"Fog", "Fog's up. Headlights on."},
                                                          {"Thunderstorm", "A thunderstorm is rolling in. Slow down, the roads are soaked."},
                                                          {"Sunset", "Golden hour. The waterfront looks best right about now."},
                                                          {"Day", "Daylight again."},
                                                          {"Night", "Night time. City lights are on."}};
  if (!what) return;
  const Status before = hands.status();
  what();
  const Status after = hands.status();
  // A new trip gets its own announcement.
  if (after.trip && after.trip != before.trip) return hands.open("");
  if (after.notice == before.notice || after.notice.empty()) return;
  const auto it = remarks.find(after.notice);
  announce(it == remarks.end() ? after.notice : it->second, aloud);
}
void Ara::searchJobs(const std::string& text, bool aloud) {
  if (onDuty) return announce("You already have a job. You're on duty.", aloud);
  auto list = jobs();
  if (has(text, "best|high|most|top|paying")) std::stable_sort(list.begin(), list.end(), [](auto& a, auto& b) { return a.pay > b.pay; });
  const Job* named = util::find(list, [&](auto& j) { return text.find(util::lower(j.role)) != std::string::npos || text.find(util::lower(j.name)) != std::string::npos; });
  const Job job = named ? *named : list[0];
  if (has(text, "take me|start |accept |drive me|sign me up|apply |go to ")) return takeJob(job, aloud);
  last = job, lastNear.reset();
  std::string others;
  int n = 0;
  for (auto& j : list)
    if (j.style != job.style && n++ < 2) others += (others.empty() ? "" : " / ") + j.role + " " + cashOf(j.pay) + ", " + meters(j.meters);
  chat.push_back(std::make_shared<Message>(Message{Message::hers, "Also nearby: " + others, false, {}}));
  converse({.text = text, .fact = hiring(job), .next = Offer{"Take the shift", [this, job, aloud] { takeJob(job, aloud); }}}, aloud);
}
void Ara::takeJob(const Job& job, bool aloud, std::optional<P> near) {
  if (ledger.job >= 0 && ledger.job != job.style) return announce("Finish the " + businesses[size_t(ledger.job)].role + " shift first, or leave it in Jobs.", aloud);
  execute([&] { hands.open(""), hands.accept(job.style, near); }, aloud);
}
// Facts that come straight from the game. Ara words them, but never has to
// guess a distance or a balance.
std::string Ara::answer(const std::string& q) {
  const Status s = hands.status();
  if (has(q, "\\b(?:flights?|fly|planes?|airfare|boarding|airport tickets?)\\b")) {
    std::string cities;
    for (auto& w : worlds)
      if (&w != world) cities += (cities.empty() ? "" : ", ") + std::string(w.city);
    return std::string("From ") + world->city + " you can fly to " + cities + ". Tickets are " + cashOf(Departures::FARE) + " at desk 01. Say “take me to the airport”.";
  }
  if (has(q, "\\b(?:rob|robbery|steal|heist)\\b"))
    return hands.loaded() ? "Little late to ask. Lose the police and the bag is yours."
                          : "Not recommending it, but every register opens, and Crown Jewelers keeps " + cashOf(350) +
                                " in each display case. The alarm rings immediately. Jewellery alarms normally give you 60 seconds. Nearby patrols recognise repeat offenders.";
  const House* house = houseById(ledger.home);
  if (has(q, "^where do (?:i|we) live|^what(?:'s| is) my address"))
    return (house ? house->address + ", " + house->hood : homeName + ", 12B") + ". Say “take me home” and the car heads there.";
  if (has(q, "^(?:what can (?:i|you|we) do|what (?:is|'s) there to do|help me|what should (?:i|we) do|i'm bored)")) {
    if (onDuty) return "There are drivers to pull over. Switch the siren on behind one, and they stop.";
    const auto list = jobs();
    const Job best = *std::max_element(list.begin(), list.end(), [](auto& a, auto& b) { return a.pay < b.pay; });
    last = best, lastNear.reset();
    return "The best paid shift is " + best.role + " at " + best.name + ", " + cashOf(best.pay) + ", " + meters(best.meters) + " away. Try " + world->sights[0] +
           " or ask for the airport.";
  }
  if (has(q, "^(?:how far|how much (?:further|longer)|how long|are we (?:there|close)|where are we (?:going|headed)|route status|eta)")) {
    if (!s.trip) return "No trip running. Name a place and the car sets off.";
    const double left = std::max(0., std::ceil(s.trip->length - s.trip->s));
    return meters(left) + " left to " + s.trip->name + ", " + duration(left / (s.walking ? 2.5 : 15)) + ".";
  }
  if (has(q, "(?:what.*balance|how much (?:money|cash)|am i (?:broke|rich)|what.*(?:fines|tickets)|how many tickets)"))
    return "You have " + cashOf(ledger.cash) + ", " + std::to_string(ledger.shifts) + " finished shifts and " + std::to_string(ledger.tickets) + " tickets.";
  if (!onDuty && !routeRequest(q) && !speechOrder(q) && has(q, "police|cops?\\b|chas|pulled over|pull me over|ticket|fined|speed limit")) {
    if (police.chasing())
      return "They're " + std::to_string(police.range) + " m back. Stop for three seconds, or stay more than " + whole(police.lead()) + " m ahead until they lose you.";
    if (!police.units.empty()) return "They want you to pull over. Stop and hold still for three seconds.";
    if (criminal || cityChase) return "Every police car knows you on sight. Stay out of their view.";
    return "The limit on this road is " + whole(limitAt(s.at)) + " mph. Four seconds over costs " + cashOf(25) + ", or " + cashOf(60) + " from 30 over. " +
           (police.known() ? "A nearby patrol will recognise you immediately." : "A patrol will pull you over.");
  }
  if (has(q, "^(?:what.*(?:weather|time)|is it (?:raining|sunny|dark)|how's the weather)")) {
    const auto [time, sky] = halves(s.sky);
    return "It's " + time + " and " + (sky == "Rain" ? "raining" : sky == "Fog" ? "foggy" : sky == "Storm" ? "a thunderstorm" : util::lower(sky)) + ".";
  }
  if (has(q, "^how fast")) return "The car is doing " + std::to_string(s.mph) + " mph.";
  if (has(q, "^(?:where am i|where are we|what(?: is|'s) (?:near|around|close)|anything (?:near|around))")) {
    const Place* near = nullptr;
    for (auto& p : places)
      if (!near || distance(p.at, s.at) < distance(near->at, s.at)) near = &p;
    const auto list = jobs();
    return "You are " + meters(distance(near->at, s.at)) + " from " + near->name + ". Closest doors are " + list[0].name + ", " + meters(list[0].meters) + " and " + list[1].name +
           ", " + meters(list[1].meters) + ".";
  }
  if (has(q, "what.*(?:my|current) (?:job|shift)|do i have a job")) {
    if (onDuty) return "You are a police officer, and you are on duty.";
    if (ledger.job < 0) return "No shift right now. Ask for a job to find one.";
    const Business& b = businesses[size_t(ledger.job)];
    return "You are on a " + b.role + " shift at " + b.name + ".";
  }
  return "";
}
void Ara::submit(const std::string& raw, bool aloud) {
  const std::string text = trimmed(raw).substr(0, 300);
  if (text.empty()) return;
  drop();
  agent.heard();
  chat.push_back(std::make_shared<Message>(Message{Message::mine, text, false, {}}));
  edits++;
  using pattern::replace;
  const std::string said = replace(replace(replace(normalizedSpeech(text), "^please ", ""), "^(?:can|could|would) (?:you|we) (?:please |just )?", ""), " please$", "");
  const Status now = hands.status();
  if (has(util::lower(text), "\\b(?:anthropic|claude|opus|fable|mythos)\\b")) return announce(nextRoast(), aloud);
  if (has(said, "\\b(?:don't|do not|never|not|instead of)\\b")) return announce("Okay, nothing changed.", aloud);
  if (onDuty && has(said, "^(?:the )?next (?:target|suspect)$")) return hands.next();
  if (const std::string fact = answer(said); !fact.empty()) return converse({.text = text, .fact = fact}, aloud);
  if ((caption.offer || last) &&
      has(said,
          "^(?:(?:i'll |let's |i want to )?(?:take|accept|do|start|get)(?: me)? (?:that|the|this|it)(?: (?:job|one|shift))?(?: then| now)?|take me there|sign me "
          "up|yes(?: do it| please)?|yeah|sure|do it|let's go|let's do it)$")) {
    if (caption.offer && (!last || !has(said, "\\b(?:job|shift)\\b"))) return Offer(*caption.offer).run();
    return takeJob(*last, aloud, lastNear);
  }
  const bool work = has(said, "\\b(?:job|jobs|shifts?|employment|hiring|work nearby|make (?:some )?money|earn)\\b") && !has(said, "^open (?:the )?jobs");
  const auto wanted = routeRequest(said);
  const auto order = speechOrder(said);
  const std::string direct = shortcut(said), wish = skyWish(said);
  const auto exact = tool(!direct.empty() ? direct : !wish.empty() ? wish : said);
  if (now.paused && (wanted || order) && !(order && order->mode == "Resume")) return announce("The game is paused. Say resume and we're off.", aloud);
  if (work && !wanted) return searchJobs(said, aloud);
  if (order && (order->mode == "Sequence" || order->mode == "Then" || order->mode == "Replace")) return execute([&] { run(*order); }, aloud);
  const bool both = compound(said);
  if (wanted && !both) return execute(wanted->order ? [&] { run(*wanted->order); } : tool(wanted->tool), aloud);
  if (!both && exact) return execute(exact, aloud);
  if (!both && order) return execute([&] { run(*order); }, aloud);
  converse({.text = text,
            .done =
                [this, both, said, aloud](const std::vector<Call>& calls) {
                  if (both)
                    for (auto& w : wishes(said)) execute(tool(w), aloud);
                  for (auto& c : calls)
                    if (!both || c.name != "set_sky") use(c, aloud);
                }},
           aloud);
}
// Carries out a tool the model called, with the same code the buttons use.
void Ara::use(const Call& call, bool aloud) {
  static const std::map<std::string, std::string> skies{{"rain", "Rain"},   {"sunny", "Sunny"}, {"cloudy", "Cloudy"},  {"fog", "Fog"},
                                                        {"storm", "Storm"}, {"day", "Day"},     {"sunset", "Evening"}, {"night", "Night"}},
      switches{{"stop", "Stop"}, {"drive", "Drive"},      {"get in", "Enter"},    {"get out", "Exit"},
               {"horn", "Horn"}, {"lights on", "Lights"}, {"lights off", "Dark"}, {"cancel trip", "Cancel"}};
  auto arg = [&](const char* name) {
    const auto it = call.args.find(name);
    return it == call.args.end() ? "" : it->second;
  };
  if (call.name == "drive_to")
    execute(tool("go to " + util::lower(arg("place"))), aloud);
  else if (call.name == "find_job")
    searchJobs(arg("sort"), aloud);
  else if (call.name == "take_job") {
    for (auto& j : jobs())
      if (j.role == arg("role")) return takeJob(j, aloud);
  } else if (call.name == "set_sky")
    execute([&] { run(skies.at(arg("sky"))); }, aloud);
  else if (call.name == "set_speed") {
    Order o("Target");
    o.mph = util::clamp(std::atoi(arg("mph").c_str()), 0, MAX_MPH);
    if (!o.mph) o = "Stop";
    execute([&] { run(o); }, aloud);
  } else if (call.name == "car")
    execute([&] { run(switches.at(arg("action"))); }, aloud);
}
bool Ara::hear(const std::string& text) {
  const std::string t = normalizedSpeech(text);
  if (!has(util::lower(text), "\\b(?:nova|ara)\\b") && clock > asked && !routeRequest(t) &&
      !has(t,
           "^(?:what|where|who|why|how|is|are|am|can|could|would|will|do|does|should|tell|find|show|get|give|take|drive|bring|go|let's|let|i want|i wish|i need|i wanna|i'd "
           "like|i'm|make|change|set|turn|start|accept|sign|yes|yeah|sure|thanks|thank|any)\\b") &&
      !has(t, "\\b(?:job|jobs|shift|work|police|cops?)\\b"))
    return false;
  submit(text, true);
  return true;
}
