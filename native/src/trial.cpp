#include "trial.hpp"
#include "../engine/pattern.hpp"
#include "trial-data.hpp"
#include <set>

static std::string inWords(int n) {
  static const char* const words[] = {"", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten"};
  return n >= 0 && n <= 10 ? words[n] : std::to_string(n);
}
// "Ignoring a stop sign on High Street" happened on High Street.
static std::string placeOf(const std::string& kind, const std::string& detail) {
  if (kind != "light" && kind != "sign") return detail;
  const auto m = pattern::match(detail, " on (.+)$");
  return m ? (*m)[1] : "";
}
Trial::Trial(const About& a) : about(a) {
  minor = !a.charges.empty() && util::every(a.charges, [](auto& c) { return offence(c.kind).traffic; });
  auto shown = a.charges;
  if (shown.empty()) shown.push_back({"fleeing", 1, "", 0});
  // Four counts are argued. Anything smaller is dropped by the prosecution.
  if (shown.size() > 4) shown.resize(4);
  for (int i = 0; i < int(shown.size()); i++) {
    const auto& [kind, times, detail, paid] = shown[i];
    const auto& cases = evidence.at(kind);
    const Proof& proof = cases[size_t(a.number + i) % cases.size()];
    const std::string name = offence(kind).name;
    std::vector<std::string> options{proof.gap};
    for (auto& w : proof.weak) options.push_back(w.option);
    // Not always the first button, and always the same one for this trial.
    std::rotate(options.begin(), options.begin() + (a.number + i * 2 + int(kind.size())) % 3, options.end());
    std::string where = placeOf(kind, detail), says = proof.says;
    if (where.empty())
      where = kind == "speeding" ? "well over the limit" : kind == "robbery" ? "the shop" : kind == "light" || kind == "sign" ? "that junction" : "several minutes";
    if (const size_t p = says.find("{detail}"); p != std::string::npos) says.replace(p, 8, where);
    counts.push_back({kind,
                      times > 1                              ? name + ", " + inWords(times) + " times"
                      : kind == "robbery" && !detail.empty() ? name + " of " + detail
                                                             : name,
                      says, "", times, paid, &proof, options});
  }
}
void Trial::plead(bool guilty) {
  count().pleaded = guilty;
  if (guilty) count().guilty = true;
}
bool Trial::argue(const std::string& text) {
  Count& c = count();
  c.guilty = text != c.proof->gap;
  c.answer = text;
  return !c.guilty;
}
Trial::Exchange Trial::exchange() const {
  const Count& c = counts[at];
  const Proof& p = *c.proof;
  const auto* weak = util::find(p.weak, [&](auto& w) { return w.option == c.answer; });
  return {weak ? weak->argument : p.argument, weak ? weak->counter : p.rebuttal, minor ? (weak ? p.standing : p.doubt) : p.direction};
}
void Trial::speak(const std::string& tone) { manner = tone == "sorry" ? -1 : tone == "insult" ? 2 : 0; }
int Trial::convicted() const {
  return util::count(counts, [](auto& c) { return c.guilty; });
}
// Pleading guilty takes a third off that count.
Patrol::Sentence Trial::sentence() const {
  Patrol::Sentence s;
  // Whoever is cleared of something gets the fine for it back.
  for (auto& c : counts)
    if (!c.guilty) s.refund += c.paid;
  if (!convicted()) {
    s.free = true;
    return s;
  }
  double weight = 0, amount = 0;
  for (auto& c : counts) {
    if (!c.guilty) continue;
    const double part = (c.pleaded ? 2 / 3. : 1) * std::min(3, c.times);
    weight += offence(c.kind).weight * part;
    // What was paid at the roadside counts.
    amount += std::max(0., offence(c.kind).fine * part - c.paid);
  }
  // Small things cost money. From a robbery up, or a pile of small ones, it is
  // prison.
  int nights = weight < 2 || minor ? 0 : int(std::ceil(weight / 4));
  nights += nights ? std::max(0, about.nights - 1) : 0;
  nights += manner;
  s.nights = std::max(manner > 0 ? 1 : 0, std::min(7, nights));
  s.amount = util::round(amount / 5) * 5 + about.amount;
  return s;
}
std::string Trial::remark() const {
  const Patrol::Sentence s = sentence();
  const auto number = [](double n) { return std::to_string(int(util::round(n))); };
  const std::string back = s.refund ? " The " + number(s.refund) + " you already paid goes back to you." : "";
  if (s.free)
    return (minor ? "The charge is not proven, on any count. You are free to go."
                  : "The jury finds you not guilty on every count. You are free to go. Do not let me see you here again.") +
           back;
  return std::string(util::every(counts, [](auto& c) { return c.pleaded; }) ? "You admitted what you did, and that counts for something. "
                     : convicted() < int(counts.size())                     ? "You were cleared of part of this, but not of all of it. "
                     : minor                                                ? "That was no defence. "
                                                                            : "The jury did not believe a word of it, and neither did I. ") +
         (manner < 0   ? "I have heard your apology. "
          : manner > 0 ? "And for what you just said to this court, you can have two more nights. "
                       : "") +
         (s.nights
              ? "I sentence you to " + inWords(s.nights) + (s.nights == 1 ? " night" : " nights") + " in prison" + (s.amount ? ", and a fine of " + number(s.amount) + "." : ".")
          : !s.amount ? "You have paid your fine already, and that settles it. Drive like somebody is watching."
                      : "You will pay a fine of " + number(s.amount) + (minor ? ". Next time, read the signs." : ". No prison. Not this time.")) +
         back + (s.nights ? " Take the prisoner down." : "");
}
std::string closest(const std::string& said, const std::vector<std::string>& options) {
  const auto words = [](const std::string& t) {
    std::vector<std::string> list;
    for (auto& w : pattern::split(pattern::replaceAll(util::lower(t), "[^a-z' ]", " "), R"(\s+)"))
      if (w.size() > 3 && !util::has(list, w)) list.push_back(w);
    return list;
  };
  const auto mine = words(said);
  std::string best;
  int most = 0;
  for (auto& option : options) {
    const int same = util::count(words(option), [&](auto& w) { return util::some(mine, [&](auto& m) { return m == w || (m.size() > 4 && w.starts_with(m.substr(0, 5))); }); });
    if (same > most) most = same, best = option;
  }
  return best;
}
std::string plea(const std::string& said) {
  const std::string t = util::lower(said);
  if (pattern::has(t, R"(\bnot guilty\b|\binnocent\b|didn.?t do|wasn.?t me|never did)")) return "Not guilty";
  return pattern::has(t, R"(\bguilty\b|\bi did it\b|\bi admit\b|\byes\b)") ? "Guilty" : "";
}
std::string mannerOf(const std::string& said) {
  const std::string t = util::lower(said);
  if (pattern::has(t, R"(\bsorry\b|apolog|regret|won.?t happen again|my fault|ashamed)")) return "sorry";
  return pattern::has(t, R"(\b(?:fuck\w*|shit\w*|idiot|stupid|joke|clown|corrupt|bitch|ass(?:hole)?|wig|screw|bastard|wanker)\b)") ? "insult" : "silent";
}
