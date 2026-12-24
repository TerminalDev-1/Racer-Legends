#include "citychase.hpp"
#include <cstdio>

constexpr double LEVEL = 35, // seconds of being chased per heat level
    START = 8,               // head start, in seconds
    BREATHER = 18;           // seconds of quiet after losing them
static const char* const KEY = "pacific-chase";
// How fast cruisers may go, in metres per second, at each heat level, before
// `catchUp` lets them chase a faster car.
static double topSpeed(int heat) { return 36 + heat * 4.5; }
// How many cruisers chase you at once.
static int crew(int heat) { return std::min(7, 1 + heat); }
// The share of the player's speed they can match: 82% at one star, 95% at six. A
// faster car always pulls away, just slower as the heat goes up.
static double catchUp(int heat) { return 0.795 + heat * 0.026; }

std::string clockText(double seconds) {
  const int s = std::max(0, int(seconds));
  char text[24];
  std::snprintf(text, sizeof text, "%d:%02d", s / 60, s % 60);
  return text;
}
Record Record::of(Mode m) {
  Notes n;
  n.read(save::peek(m, KEY).value_or(""));
  return {std::max(0., n.number("best")), std::max(0, int(n.number("runs")))};
}
void Record::save() const {
  Notes n;
  n.put("best", best);
  n.put("runs", runs);
  save::set(KEY, n.write());
}
void CityChase::restart() {
  stage = Stage::ready;
  t = START;
  time = chased = 0;
  heat = 1;
  escapes = wrecks = 0;
  police.top = topSpeed(1);
  police.catchUp = catchUp(1);
  // A new run starts on clear streets, whatever was going on before.
  if (!police.units.empty()) police.finish();
  police.truce = true;
}
std::string CityChase::hear(const std::string& name) {
  if (name == "wrecked") wrecks++;
  if (name == "lost" && stage == Stage::chase) {
    escapes++;
    stage = Stage::cool;
    t = BREATHER;
    return "Lost them · Heat " + std::to_string(heat) + " · They will be back in " + std::to_string(int(BREATHER)) + "s";
  }
  if (name == "bust" && stage != Stage::over) {
    stage = Stage::over;
    t = 6;
    record.runs++;
    const bool top = time > record.best;
    if (top) record.best = time;
    record.save();
    return "Busted · You lasted " + clockText(time) + (top ? " · New best" : " · Best " + clockText(record.best));
  }
  return "";
}
std::string CityChase::update(double dt, bool free) {
  // Nothing starts a chase during the head start or the Busted screen.
  police.truce = stage == Stage::ready || stage == Stage::over;
  if (stage == Stage::over) {
    if ((t -= dt) > 0 || police.custody()) return "";
    restart();
    return "City Chase · New run · Head start " + std::to_string(int(START)) + "s";
  }
  if (!free) return ""; // the clock only runs on the street
  if (stage != Stage::chase) {
    // Spotted by a cruiser on its rounds, the breather ends early.
    if (stage == Stage::cool && police.chasing()) return go();
    if ((t -= dt) > 0) return "";
    police.cooldown = 0;
    police.truce = false;
    police.start("Wanted", "City Chase", 80);
    return go();
  }
  time += dt;
  chased += dt;
  const int now = std::min(HEAT, 1 + int(chased / LEVEL));
  std::string event;
  if (now > heat) {
    heat = now;
    event = "Heat " + std::to_string(heat) + " · More units, faster cars";
  }
  police.top = topSpeed(heat);
  police.catchUp = catchUp(heat);
  // Keep the numbers up: wrecked or lost cars are replaced, a few seconds apart,
  // always from behind.
  if (int(police.units.size()) + police.calls < crew(heat)) police.call(1, police.units.empty() ? 3 : 5);
  return event;
}
std::string CityChase::go() {
  stage = Stage::chase;
  return heat > 1 ? "Spotted · Heat " + std::to_string(heat) : "City Chase · Police in pursuit · Survive";
}
std::pair<std::string, std::string> CityChase::banner() const {
  const std::string left = std::to_string(int(std::ceil(t))) + "s", best = record.best ? " · Best " + clockText(record.best) : "";
  if (stage == Stage::ready) return {"CITY CHASE · Head start " + left + best, ""};
  if (stage == Stage::cool) return {"CITY CHASE", "Lay low " + left + " · " + clockText(time)};
  if (stage == Stage::over) return {"BUSTED · " + clockText(time) + best, ""};
  return {"CITY CHASE", clockText(time) + best};
}
