#include "ledger.hpp"
#include "world.hpp"
#include <cstdio>
#include <cstdlib>
#include <sstream>

static const char* const KEY = "pacific-career";
void Notes::read(const std::string& text) {
  std::istringstream in(text);
  for (std::string line; std::getline(in, line);) {
    const size_t at = line.find(' ');
    if (at != std::string::npos) all[line.substr(0, at)] = line.substr(at + 1);
  }
}
std::string Notes::write() const {
  std::string out;
  for (auto& [name, value] : all) out += name + " " + value + "\n";
  return out;
}
double Notes::number(const std::string& name, double other) const {
  auto it = all.find(name);
  if (it == all.end()) return other;
  char* end = nullptr;
  const double v = std::strtod(it->second.c_str(), &end);
  return end == it->second.c_str() || !std::isfinite(v) ? other : v;
}
std::string Notes::text(const std::string& name, const std::string& other) const {
  auto it = all.find(name);
  return it == all.end() ? other : it->second;
}
void Notes::put(const std::string& name, double value) {
  char s[40];
  std::snprintf(s, sizeof s, "%.10g", value);
  all[name] = s;
}

Ledger Ledger::of(Mode m) {
  Ledger l;
  const auto saved = save::peek(m, KEY);
  if (!saved) return l;
  Notes n;
  n.read(*saved);
  l.fresh = false;
  l.cash = std::max(0., n.number("cash", 120));
  l.tickets = int(n.number("tickets"));
  l.shifts = int(n.number("shifts"));
  l.job = int(n.number("job", -1));
  l.region = n.text("region", "uk");
  if (util::every(worlds, [&](auto& w) { return l.region != w.key; })) l.region = "uk";
  std::istringstream cars(n.text("cars"));
  for (std::string id; cars >> id;)
    if (modelOf(id).id == id) l.cars.push_back(id);
  l.drives = n.text("drives");
  l.home = n.text("home");
  for (auto& [name, value] : n.all)
    if (name.rfind("paint-", 0) == 0) l.paints[name.substr(6)] = std::max(0, std::atoi(value.c_str()));
  auto count = [&](const char* name) { return int(n.number(std::string("duty-") + name)); };
  l.duty = {count("tickets"), count("arrests"), count("warnings"), count("complaints"), count("escaped"), count("calls")};
  return l;
}
void Ledger::save() const {
  Notes n;
  n.put("cash", cash);
  n.put("tickets", tickets);
  n.put("shifts", shifts);
  n.put("job", job);
  n.put("region", region);
  std::string list;
  for (auto& id : cars) list += (list.empty() ? "" : " ") + id;
  n.put("cars", list);
  n.put("drives", drives);
  n.put("home", home);
  for (auto& [id, color] : paints) n.put("paint-" + id, color);
  if (onDuty)
    for (auto [name, value] : {std::pair{"tickets", duty.tickets},
                               {"arrests", duty.arrests},
                               {"warnings", duty.warnings},
                               {"complaints", duty.complaints},
                               {"escaped", duty.escaped},
                               {"calls", duty.calls}})
      n.put(std::string("duty-") + name, value);
  save::set(KEY, n.write());
}
void Ledger::open() {
  *this = of(mode);
  // City Chase hands you every car in the showroom, and starts you in the
  // Legend R1: a petrol engine, and nothing quicker but the Apex.
  if (cityChase) {
    cars.clear();
    for (auto& m : models) cars.push_back(m.id);
    if (!util::has(cars, drives)) drives = "legend";
  }
  // An officer drives what the station hands out.
  if (onDuty) cars = {patrolcar.id}, drives = patrolcar.id;
  if (cars.empty()) {
    for (auto& m : models)
      if (!m.price) cars.push_back(m.id);
    drives = "vantor";
  }
  if (!util::has(cars, drives)) drives = cars[0];
  save();
}
static void transact(Ledger& l, const std::string& title, double amount) {
  l.cash += amount;
  l.history.insert(l.history.begin(), {title, amount});
  if (l.history.size() > 6) l.history.resize(6);
  l.save();
}
void Ledger::earn(const std::string& title, double amount) { transact(*this, title, amount); }
bool Ledger::pay(const std::string& title, double amount) {
  if (cash < amount) return false;
  transact(*this, title, -amount);
  return true;
}
double Ledger::ticket(double amount, const std::string& title) {
  tickets++;
  const double fine = std::min(cash, amount);
  transact(*this, title, -fine);
  return fine;
}
bool Ledger::forgive(const std::string& title) {
  auto it = std::find_if(history.begin(), history.end(), [&](auto& e) { return e.title == title; });
  if (it == history.end()) return false;
  cash -= it->amount;
  tickets = std::max(0, tickets - 1);
  history.erase(it);
  save();
  return true;
}
void Ledger::accept(int style) { job = style, save(); }
void Ledger::cancel() { accept(-1); }
int Ledger::color(const std::string& id) const {
  const auto& colors = modelOf(id).colors;
  auto it = paints.find(id);
  return colors.empty() ? 0 : colors[size_t(it == paints.end() ? 0 : it->second) % colors.size()].color;
}
void Ledger::take(const std::string& id) {
  if (!util::has(cars, id)) return;
  drives = id;
  save();
}
void Ledger::next() {
  for (size_t i = 0; i < cars.size(); i++)
    if (cars[i] == drives) return take(cars[(i + 1) % cars.size()]);
}
