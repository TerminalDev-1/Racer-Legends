#include "casebook.hpp"
#include <cstdio>
#include <sstream>

static const char* const KEY = "pacific-police";
static const std::vector<Offences>& offences() {
  static const std::vector<Offences> list{
      {"light", "running a red light", 1, 80, true, {"red light"}},
      {"sign", "ignoring a stop sign", 1, 60, true, {"stop sign"}},
      {"wrong", "driving on the wrong side of the road", 1, 80, true, {"wrong side"}},
      {"absent", "not turning up in court", 2, 70, true, {"failure to appear"}},
      {"speeding", "speeding", 1, 60, true, {"speeding", " mph in "}},
      {"careless", "careless driving", 1, 80, true, {"careless", "collision"}},
      {"cruiser", "ramming a police car", 3, 90, false, {"hitting a police car"}},
      {"leaving", "leaving the scene of a crash", 3, 80, false, {"leaving the scene", "hit and run"}},
      {"railing", "criminal damage to the river railing", 2, 80, false, {"criminal damage"}},
      {"fleeing", "failing to stop for the police", 2, 60, false, {"failure to stop", "evading", "busted"}},
      {"abuse", "abusing an officer", 1, 40, false, {"extra ticket", "abus", "threat"}},
      {"robbery", "robbery", 6, 150, false, {"robbery"}},
      {"burglary", "burglary", 5, 120, false, {"burglary"}},
      {"shooting", "shooting at police officers", 8, 250, false, {"shooting"}},
      {"identity", "entering the country without papers", 4, 120, false, {"without papers"}},
  };
  return list;
}
const Offences& offence(const std::string& id) {
  const Offences* o = util::find(offences(), [&](auto& k) { return id == k.id; });
  return o ? *o : offences()[0];
}
void Casebook::open() {
  *this = Casebook();
  Notes n;
  n.read(save::get(KEY).value_or(""));
  for (auto& [name, to] :
       {std::pair{"stops", &stops}, {"alarms", &alarms}, {"escapes", &escapes}, {"busts", &busts}, {"crashes", &crashes}, {"trials", &trials}, {"acquitted", &acquitted}})
    *to = int(n.number(name));
  if (n.all.count("hearing")) hearing = n.number("hearing");
  warrant = n.number("warrant") > 0;
  for (auto& [name, value] : n.all) {
    if (name.rfind("tactic-", 0) == 0) {
      Tally t;
      if (std::sscanf(value.c_str(), "%d %d", &t.used, &t.worked) == 2) tactics[name.substr(7)] = t;
    }
  }
  // In the order they happened. An older save only has the offences themselves.
  std::istringstream order(n.text("offences"));
  std::vector<std::string> kinds;
  for (std::string id; order >> id;) kinds.push_back(id);
  for (auto& [name, value] : n.all)
    if (name.rfind("offence-", 0) == 0 && !util::has(kinds, name.substr(8))) kinds.push_back(name.substr(8));
  for (auto& id : kinds)
    if (const int times = int(n.number("offence-" + id)); times > 0 && id == offence(id).id) docket.push_back({id, times, n.text("detail-" + id), n.number("paid-" + id)});
}
void Casebook::save() const {
  Notes n;
  n.put("stops", stops), n.put("alarms", alarms), n.put("escapes", escapes), n.put("busts", busts), n.put("crashes", crashes);
  n.put("trials", trials), n.put("acquitted", acquitted), n.put("warrant", warrant);
  if (hearing) n.put("hearing", *hearing);
  for (auto& [name, t] : tactics) n.put("tactic-" + name, std::to_string(t.used) + " " + std::to_string(t.worked));
  std::string order;
  for (auto& o : docket) {
    order += (order.empty() ? "" : " ") + o.kind;
    n.put("offence-" + o.kind, o.times), n.put("detail-" + o.kind, o.detail), n.put("paid-" + o.kind, o.paid);
  }
  n.put("offences", order);
  save::set(KEY, n.write());
}
void Casebook::note(const std::string& tactic, bool worked) {
  Tally& t = tactics[tactic];
  t.used++;
  t.worked += worked;
  save();
}
static Casebook::Tally tally(const Casebook& c, const std::string& name) {
  auto it = c.tactics.find(name);
  return it == c.tactics.end() ? Casebook::Tally() : it->second;
}
std::vector<std::string> Casebook::sensible(const std::vector<std::string>& options) const {
  const auto kept = util::filter(options, [&](auto& name) {
    const Tally t = tally(*this, name);
    return t.used < 2 || double(t.worked) / t.used > 0.25;
  });
  return kept.empty() ? options : kept;
}
std::string Casebook::best(const std::vector<std::string>& options) const {
  std::string name;
  double top = -1;
  for (auto& o : options) {
    const Tally t = tally(*this, o);
    const double score = t.used ? double(t.worked) / t.used : 0.6;
    if (score > top) top = score, name = o;
  }
  return name;
}
std::string Casebook::results(const std::vector<std::string>& options) const {
  std::string out;
  for (auto& o : options) {
    const Tally t = tally(*this, o);
    out += (out.empty() ? "" : ", ") + o + (t.used ? " " + std::to_string(t.worked) + " of " + std::to_string(t.used) + " worked" : " never used");
  }
  return out;
}
std::string Casebook::history(int tickets) const {
  if (stops <= 1 && !tickets) return "first stop, no tickets";
  std::string out;
  const auto add = [&](int n, const char* one, const char* more, bool always) {
    if (n || always) out += (out.empty() ? "" : ", ") + std::to_string(n) + " " + (n == 1 ? one : more);
  };
  add(stops, "stop", "stops", true), add(tickets, "ticket", "tickets", true);
  add(crashes, "crash", "crashes", false), add(busts, "arrest", "arrests", false), add(escapes, "escape", "escapes", false);
  return out;
}
void Casebook::add(const std::string& title, const std::string& detail, double paid) {
  const std::string low = util::lower(title);
  const Offences* kind = util::find(offences(), [&](auto& k) { return util::some(k.match, [&](auto* m) { return low.find(m) != std::string::npos; }); });
  if (!kind) return;
  if (Count* same = util::find(docket, [&](auto& o) { return o.kind == kind->id; })) {
    same->times++;
    if (!detail.empty()) same->detail = detail;
    same->paid += paid;
  } else
    docket.push_back({kind->id, 1, detail, paid});
  save();
}
void Casebook::drop(const std::string& kind, double paid) {
  Count* same = util::find(docket, [&](auto& o) { return o.kind == kind; });
  if (!same) return;
  same->paid = std::max(0., same->paid - paid);
  if (--same->times < 1) docket.erase(docket.begin() + (same - docket.data()));
  save();
}
int Casebook::weight() const {
  int sum = 0;
  for (auto& o : docket) sum += offence(o.kind).weight * o.times;
  return sum;
}
int Casebook::count() const {
  int sum = 0;
  for (auto& o : docket) sum += o.times;
  return sum;
}
std::vector<Casebook::Count> Casebook::charges() const {
  auto list = docket;
  std::stable_sort(list.begin(), list.end(), [](auto& a, auto& b) { return offence(a.kind).weight * a.times > offence(b.kind).weight * b.times; });
  return list;
}
void Casebook::clear() {
  docket.clear();
  save();
}
std::string nightsIn(int n) {
  return util::one<std::string>({"No", "One", "Two", "Three", "Four", "Five", "Six", "Seven"}, util::clamp(n, 0, 7)) + (n == 1 ? " night" : " nights");
}
