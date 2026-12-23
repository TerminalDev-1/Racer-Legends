#include "heist.hpp"
#include "world.hpp"

constexpr double BAGGING = 2.8, // seconds to empty a register
    SMASH = 0.75,               // and to break into a display case
    JEWELLERY_RESPONSE = 115,
                 FLAT_RESPONSE = 100, // the neighbours take a moment to find the phone
    PICKING = 3.2,                    // and you, to open the lock
    RESPONSE = 75,                    // from the alarm until the police are on their way
    RINGING = 45,
                 REFILL = 300; // until there is something to take again

void Heist::reset() {
  stage = none;
  shop.reset();
  loot = t = ringing = 0;
  response = INF;
  repeat = false;
}
const Heist::Record* Heist::recent(const Door& d) const {
  const auto it = robbed.find({d.x, d.z});
  // While somebody is still at it for the first time, that is not closed yet.
  return it != robbed.end() && clock - it->second.at < REFILL ? &it->second : nullptr;
}
bool Heist::closed(const Door& d) const { return recent(d); }
bool Heist::emptied(const Door& d) const {
  const Record* r = recent(d);
  return r && r->till;
}
std::vector<int> Heist::broken(const Door& d) const {
  const Record* r = recent(d);
  return r ? r->cases : std::vector<int>();
}
bool Heist::raise(const Door& d) {
  if (busy() || d.style < 0 || d.style >= int(businesses.size()) || !businesses[size_t(d.style)].till || emptied(d)) return false;
  begin(d);
  record().till = true;
  stage = bagging;
  before = loot;
  emit(News::holdup, d);
  return true;
}
bool Heist::smash(const Door& d, int index) {
  if (busy() || util::has(broken(d), index)) return false;
  begin(d);
  stage = smashing;
  at = index;
  emit(News::swing, d);
  return true;
}
bool Heist::take(const Door& d, int index, const Item& what) {
  if (busy() || util::has(broken(d), index)) return false;
  begin(d);
  stage = taking;
  at = index;
  item = what;
  emit(News::reach, d);
  return true;
}
bool Heist::pick(const Door& d) {
  if (busy()) return false;
  stage = picking;
  shop = d;
  t = 0;
  emit(News::lock, d);
  return true;
}
void Heist::begin(const Door& d) {
  shop = d;
  t = 0;
  // `at` is the future for as long as nobody knows about it.
  if (!closed(d)) record() = Record();
}
void Heist::interrupt() {
  if (stage == bagging)
    ring();
  else if (busy())
    stage = ringing > 0 || response < INF ? away : none;
}
void Heist::ring() {
  stage = away;
  const bool quiet = shop->style == FLATS;
  ringing = quiet ? 0 : RINGING;
  record().at = clock;
  if (response == INF) response = delay = quiet ? FLAT_RESPONSE : shop->style == JEWELER && !record().cases.empty() ? JEWELLERY_RESPONSE : RESPONSE;
  emit(quiet ? News::tipped : News::alarm, Door(*shop));
}
void Heist::dispatch(bool seen) {
  if (response == INF) return;
  response = INF;
  recognized = seen;
  emit(News::raid, Door(*shop));
}
void Heist::update(double dt) {
  clock += dt;
  ringing = std::max(0., ringing - dt);
  const bool pending = response < INF;
  if (busy()) {
    t += dt;
    const Door here = *shop;
    if (stage == bagging) {
      loot = before + util::round(businesses[size_t(here.style)].till * std::min(1., t / BAGGING));
      if (t >= BAGGING) ring();
    } else if (stage == picking) {
      if (t >= PICKING) {
        // Inside. Somebody heard that.
        begin(here);
        ring();
        emit(News::open, here);
      }
    } else if (stage == taking) {
      if (t >= item.seconds) {
        record().cases.push_back(at);
        loot += item.value;
        stage = away;
        emit(News::taken, here);
        if (response == INF && !closed(here)) ring();
      }
    } else if (t >= SMASH) {
      const bool first = record().cases.empty();
      record().cases.push_back(at);
      loot += CASE_VALUE;
      stage = away;
      emit(News::glass, here);
      if (first) ring();
      if (shop && int(record().cases.size()) == CASES) emit(News::cleared, here);
    }
  }
  if (pending && (response -= dt) <= 1e-9) dispatch();
}
double Heist::settle() {
  const double got = loot;
  reset();
  return got;
}
std::string Heist::instruction() const {
  const std::string pounds = world->money;
  if (stage == bagging) return "Emptying the register · " + pounds + std::to_string(int(loot));
  if (stage == picking) return "Picking the lock · " + std::to_string(int(std::ceil(PICKING - t))) + "s";
  if (stage == taking) return "Taking " + item.name + " · " + pounds + std::to_string(int(item.value));
  if (response < INF) return "Police dispatch in " + std::to_string(int(std::ceil(response))) + "s";
  return "";
}
