#include "summons.hpp"

std::vector<std::string> Summons::charges() const {
  std::vector<std::string> list;
  for (auto& c : police.cases.charges()) list.push_back(offence(c.kind).name + (c.times > 1 ? " ×" + std::to_string(c.times) : std::string()));
  return list;
}
std::string Summons::update(double hours) {
  Casebook& book = police.cases;
  if (police.custody() || !police.units.empty() || police.scene || criminal || cityChase) return "";
  if (!book.count()) {
    if (book.hearing) clear();
    return "";
  }
  if (book.warrant) return "";
  if (!book.hearing) {
    // Minor enough to get a letter. For anything worse they come in person.
    if (!util::some(book.docket, [](auto& c) { return offence(c.kind).traffic; })) return "";
    book.hearing = NOTICE;
    book.save();
    return "summoned";
  }
  const double before = *book.hearing, now = *book.hearing -= hours;
  if (std::floor(before * 10) != std::floor(now * 10)) book.save();
  if (now > -DOORS) return before > 0 && now <= 0 ? "called" : "";
  // Nobody came.
  book.hearing.reset();
  book.warrant = true;
  book.add("Failure to appear");
  return "warrant";
}
void Summons::clear() {
  police.cases.hearing.reset();
  police.cases.warrant = false;
  police.cases.save();
}
