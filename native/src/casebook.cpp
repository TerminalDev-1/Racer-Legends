#include "casebook.hpp"
#include <cstdio>

static const char* const KEY = "pacific-police";
struct Kind {
  const char* id;
  int weight;
  double fine;
  std::vector<const char*> match; // in small letters
};
static const std::vector<Kind>& kinds() {
  static const std::vector<Kind> list{
      {"light", 1, 80, {"red light"}},
      {"sign", 1, 60, {"stop sign"}},
      {"wrong", 1, 80, {"wrong side"}},
      {"speeding", 1, 60, {"speeding"}},
      {"cruiser", 3, 90, {"hitting a police car"}},
      {"careless", 1, 80, {"careless", "collision"}},
      {"leaving", 3, 80, {"leaving the scene"}},
      {"fleeing", 2, 60, {"failure to stop", "evading"}},
  };
  return list;
}
void Casebook::open() {
  *this = Casebook();
  Notes n;
  n.read(save::get(KEY).value_or(""));
  stops = int(n.number("stops")), escapes = int(n.number("escapes")), busts = int(n.number("busts")), crashes = int(n.number("crashes")), trials = int(n.number("trials"));
  for (auto& [name, value] : n.all) {
    if (name.rfind("tactic-", 0) == 0) {
      Tally t;
      if (std::sscanf(value.c_str(), "%d %d", &t.used, &t.worked) == 2) tactics[name.substr(7)] = t;
    } else if (name.rfind("offence-", 0) == 0)
      docket[name.substr(8)] = int(n.number(name));
  }
}
void Casebook::save() const {
  Notes n;
  n.put("stops", stops), n.put("escapes", escapes), n.put("busts", busts), n.put("crashes", crashes), n.put("trials", trials);
  for (auto& [name, t] : tactics) n.put("tactic-" + name, std::to_string(t.used) + " " + std::to_string(t.worked));
  for (auto& [name, times] : docket) n.put("offence-" + name, times);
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
void Casebook::add(const std::string& title) {
  std::string low = title;
  for (char& c : low)
    if (c >= 'A' && c <= 'Z') c = char(c + 32);
  for (auto& k : kinds())
    if (util::some(k.match, [&](auto* m) { return low.find(m) != std::string::npos; })) {
      docket[k.id]++;
      return save();
    }
}
void Casebook::drop(const std::string& kind) {
  auto it = docket.find(kind);
  if (it == docket.end()) return;
  if (--it->second < 1) docket.erase(it);
  save();
}
int Casebook::weight() const {
  int sum = 0;
  for (auto& k : kinds())
    if (auto it = docket.find(k.id); it != docket.end()) sum += k.weight * it->second;
  return sum;
}
double Casebook::fines() const {
  double sum = 0;
  for (auto& k : kinds())
    if (auto it = docket.find(k.id); it != docket.end()) sum += k.fine * std::min(3, it->second);
  return sum;
}
std::string nightsIn(int n) { return util::one<std::string>({"No", "One", "Two", "Three", "Four", "Five"}, util::clamp(n, 0, 5)) + (n == 1 ? " night" : " nights"); }
