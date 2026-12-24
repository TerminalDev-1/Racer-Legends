#include "escape.hpp"
#include "career.hpp"
#include <algorithm>

// ---- Alleys --------------------------------------------------------------------------
std::vector<Alley> alleys(const std::vector<Door>& shops, const std::vector<Block4>& buildings) {
  std::vector<Alley> found;
  const auto behind = [&](const Door& s) { return util::find(buildings, [&](auto& b) { return std::abs(b.z - s.z) < 1 && std::abs(b.x - (s.avenue - s.side * 30)) < 3; }); };
  std::vector<std::vector<Door>> rows;
  for (auto& s : shops) {
    auto* row = util::find(rows, [&](auto& r) { return r[0].avenue == s.avenue && r[0].side == s.side; });
    if (row)
      row->push_back(s);
    else
      rows.push_back({s});
  }
  for (auto& row : rows) {
    std::stable_sort(row.begin(), row.end(), [](auto& a, auto& b) { return a.z < b.z; });
    for (size_t i = 1; i < row.size(); i++) {
      const Door &a = row[i - 1], &b = row[i];
      if (b.z - a.z > 31) continue; // that is a street
      const Block4 *p = behind(a), *q = behind(b);
      if (!p || !q) continue;
      const double from = p->z + p->l, to = q->z - q->l, wide = to - from;
      if (wide < 3.5) continue;
      const double front = a.side > 0 ? std::min(p->x + p->w, q->x + q->w) : std::max(p->x - p->w, q->x - q->w);
      found.push_back({a.avenue, a.side, (from + to) / 2, front, wide});
    }
  }
  return found;
}
double Alley::depth(const P& p) const {
  if (std::abs(p.z - z) > wide / 2 + 0.4) return -1;
  const double d = (front - p.x) * side;
  return d > 0 && d < 26 ? d : -1;
}
constexpr double PULL = 11, // how far in somebody has to be
    PARK = 4.6,             // how far in the middle of the van ends up
    LANE = 3.2, ARRIVE = 4.2, REVERSE = 5.2;
static_assert(VAN == ARRIVE + REVERSE + 0.5);
Van vanAt(const Alley& a, double t) {
  const double d = a.side * laneSign; // the way traffic goes on this side of the road
  const double x0 = a.avenue - a.side * LANE, past = a.z + d * 8.5, x1 = a.front - a.side * PARK, ahead = d > 0 ? PI : 0;
  if (t < ARRIVE) {
    const double u = std::max(0., t / ARRIVE), e = 1 - (1 - u) * (1 - u);
    return {{x0, past - d * 62 * (1 - e), ahead}, 124 * (1 - u) / ARRIVE, false};
  }
  const double u = util::clamp((t - ARRIVE - 0.4) / REVERSE, 0, 1);
  if (!u) return {{x0, past, ahead}, 0, true};
  if (u >= 1) return {{x1, a.z, -a.side * PI / 2}, 0, false};
  // Back along the lane, round the corner, and straight in.
  const double corner = 5.4, straight = std::abs(past - (a.z + d * corner)), bend = corner * PI / 2, last = std::abs(x1 - (x0 - a.side * corner));
  const double total = straight + bend + last, s = u * u * (3 - 2 * u) * total, speed = 6 * u * (1 - u) * total / REVERSE;
  if (s < straight) return {{x0, past - d * s, ahead}, speed, true};
  if (s < straight + bend) {
    const double q = (s - straight) / corner; // 0 to a quarter turn
    return {{x0 - a.side * corner * (1 - std::cos(q)), a.z + d * corner * (1 - std::sin(q)), ahead + angle(-a.side * PI / 2 - ahead) * (q * 2 / PI)}, speed, true};
  }
  return {{x0 - a.side * (corner + s - straight - bend), a.z, -a.side * PI / 2}, speed, true};
}
// ---- The way out -----------------------------------------------------------------------
// The name on the new passport, per country, taken in turn.
static const char* const aliases[4][3] = {{"Tom Ashdown", "Jack Penrose", "Harry Fenwick"},
                                          {"Bilal Qureshi", "Hamza Sheikh", "Usman Tariq"},
                                          {"Arjun Mehta", "Kabir Anand", "Rohan Desai"},
                                          {"Danny Russo", "Nick Calloway", "Ray Delgado"}};
constexpr size_t KEEP = 40;
constexpr double ARRIVAL = 2.6, WINDOW = 50; // of the cab, and how long it waits
static std::string upTo(double s) { return std::to_string(int(std::ceil(s))) + "s"; }

WayOut::WayOut(Ledger& l, std::function<void(News, const std::string&)> e) : ledger(l), emit(std::move(e)) {
  Notes n;
  n.read(save::get("escape").value_or(""));
  now = Stage(int(n.number("stage")));
  to = n.text("to"), from = n.text("from");
  trips = int(n.number("trips"));
  for (int i = 0; n.all.count("text" + std::to_string(i)); i++) {
    const std::string line = n.text("text" + std::to_string(i));
    const size_t at = line.find('|');
    log.push_back({line.substr(0, at), line.substr(at + 1)});
  }
  // What is not worth keeping through a pause of a day.
  if (now == riding) now = taxi;
  if (now == sea) now = away;
  if (now == coming || now == pickup || now == hangar || now == flight) now = alley;
  if (now == away && !trips) now = none;
}
void WayOut::save() const {
  Notes n;
  n.put("stage", double(now)), n.put("to", to), n.put("from", from), n.put("trips", trips);
  for (size_t i = 0; i < log.size(); i++) n.put("text" + std::to_string(i), log[i].from + "|" + log[i].text);
  save::set("escape", n.write());
}
void WayOut::become(Stage next) {
  now = next;
  save();
  emit(News::stage, "");
}
std::vector<const World*> WayOut::places() const {
  std::vector<const World*> list;
  for (auto& w : worlds)
    if (&w != world) list.push_back(&w);
  return list;
}
std::string WayOut::city() const {
  for (auto& w : worlds)
    if (to == w.key) return w.city;
  return "";
}
void WayOut::text(const std::string& who, const std::string& what, double wait) { queue.push_back({who, what, wait < 0 ? 1.1 + double(codepoints(what).size()) * 0.022 : wait}); }
void WayOut::note(const std::string& who, const std::string& what) {
  log.push_back({who, what});
  if (log.size() > KEEP) log.erase(log.begin(), log.end() - KEEP);
  save();
  emit(News::text, who.empty() ? "" : who + ": " + what);
}
std::vector<WayOut::Answer> WayOut::replies() const {
  if (!queue.empty()) return {};
  switch (now) {
    case none:
    case away:
      return {{"hey", "Hey bro, get me out of here"}};
    case asked:
      return {{"yes", "Yeah"}, {"no", "Not now"}};
    case where: {
      std::vector<Answer> list;
      for (auto* w : places()) list.push_back({std::string("go ") + w->key, w->city});
      return list;
    }
    case alley:
      return {{"pickup", "Pick me up here"}, {"show", "Where’s an alley?"}, {"off", "Forget it"}};
    default:
      return {};
  }
}
bool WayOut::send(const std::string& id) {
  const auto list = replies();
  const auto* reply = util::find(list, [&](auto& r) { return r.id == id; });
  if (!reply) return false;
  note("", reply->text);
  if (id == "hey" || id == "yes") {
    become(where);
    text(STRANGER, id == "yes" ? "good. where to?" : "I know who you are. I can get you out. where to?");
  } else if (id == "no" || id == "off") {
    become(trips ? away : none);
    told = true;
    text(STRANGER, "up to you. you have my number.");
  } else if (id.rfind("go ", 0) == 0) {
    to = id.substr(3);
    become(alley);
    text(STRANGER, city() + ". ok.");
    text(STRANGER, "you have to be discreet. go into one of the alleys and I'll meet you there. on foot. no police behind you.");
  } else if (id == "pickup") {
    become(pickup);
    van = 0;
    text(STRANGER, "alright, stay put. cab's coming to you with my guy inside. jump in quick.", 0.5);
    emit(News::pickup, "");
  } else if (id == "show")
    emit(News::guide, "");
  return true;
}
// Calls the cab straight to the player, at the start or from the texts.
bool WayOut::callPickup() {
  if (busy()) return false;
  become(pickup);
  van = 0;
  emit(News::pickup, "");
  return true;
}
// They write first, once the police have had a proper go at somebody.
void WayOut::tempt() {
  if (now != none || told) return;
  told = true;
  text(STRANGER, "hey", 4);
  text(STRANGER, "saw what you did. too hot for you here now? want to migrate?", 2.6);
  become(asked);
}
void WayOut::update(double dt, const P* walker, bool hunted, const Alley* closest) {
  clock += dt;
  if (!queue.empty() && (queue[0].left -= dt) <= 0) {
    const Typing t = queue[0];
    queue.erase(queue.begin());
    note(t.from, t.text);
  }
  if (now == none && !told && clock > 70) tempt();
  if (now == alley) {
    deep = walker && closest ? closest->depth(*walker) : -1;
    if (deep < PULL || !queue.empty()) return void(warned = deep > 0 && warned);
    if (hunted) {
      if (!warned) text(STRANGER, "you've brought the police. lose them first.", 0.6);
      warned = true;
      return;
    }
    spot = *closest;
    become(coming);
    van = 0;
    text(STRANGER, "I see you. backing in.", 0.5);
  } else if (now == coming) {
    const double was = van;
    van += dt;
    if (was < VAN && van >= VAN) emit(News::van, "");
  } else if (now == pickup) {
    const double was = van;
    van += dt;
    if (was < ARRIVAL && van >= ARRIVAL)
      emit(News::ready, "");
    else if (van >= ARRIVAL + WINDOW) {
      van = -1;
      become(alley);
      text(STRANGER, "too slow. cab had to bounce. text me when you're ready.", 0.6);
      emit(News::missed, "");
    }
  }
}
double WayOut::pickupLeft() const { return now == pickup && van >= ARRIVAL ? std::max(0., ARRIVAL + WINDOW - van) : 0; }
bool WayOut::ready() const { return (now == coming && van >= VAN) || pickupLeft() > 0; }
std::string WayOut::instruction() const {
  switch (now) {
    case alley:
      return deep > 0 ? "Deeper into the alley" : "";
    case coming:
      return ready() ? "Get in the van" : "Wait for the van";
    case pickup:
      return ready() ? "Jump in the cab · " + upTo(pickupLeft()) : "Pickup cab on its way";
    case landing:
      return "Take the slipway ashore · A taxi is waiting";
    case taxi:
      return "Get in the taxi";
    case papers:
      return gun && renamed ? "Outside · The car is running" : "Take what is on the table";
    default:
      return "";
  }
}
// The van never shows up for somebody who gets arrested or starts over.
void WayOut::abort() {
  van = -1;
  queue.clear();
  if (now == coming || now == pickup || now == hangar)
    become(alley);
  else if (now == armed)
    settled();
}
void WayOut::board() {
  if (now != coming && now != pickup) return;
  van = -1;
  become(hangar);
}
void WayOut::fly() { step(hangar, flight); }
// Straight out to sea. Nobody needs a smuggler for that.
bool WayOut::sail(const std::string& country) {
  if (busy() || !util::some(places(), [&](auto* w) { return country == w->key; })) return false;
  to = country;
  queue.clear();
  become(sea);
  return true;
}
// The next city is in the other country.
void WayOut::land(bool bySea) {
  from = world->key;
  trips++;
  ledger.region = to;
  ledger.job = -1;
  ledger.boarding.clear();
  ledger.save();
  note(BROTHER, "it's your brother. whole world is watching you on tv 😂 there's a taxi waiting where you land. get in, he knows the way.");
  become(bySea ? landing : taxi);
}
void WayOut::passport() {
  if (now != papers || renamed) return;
  renamed = true;
  ledger.alias = aliases[int(region)][size_t(std::max(0, trips - 1)) % 3];
  ledger.save();
  emit(News::identity, ledger.alias);
}
void WayOut::pistol() {
  if (now != papers) return;
  gun = ledger.gun = true;
  ledger.save();
  emit(News::gun, "");
}
// Out of the door. A car waits at the kerb and the police are on their way.
void WayOut::go() {
  if (now == papers && gun && renamed) become(armed);
}
void WayOut::settled() {
  if (now != armed) return;
  become(away);
  text(BROTHER, "heard it from here. you lost them. you're free. live your life. but they won't stop looking for you, so keep that thing on you.", 5);
}
