#include "pullover.hpp"
#include "intent.hpp"
#include "voices.hpp"
#include "world.hpp"

Pullover::Pullover(Patrol& p, Dialog& d, std::function<Facts()> f, std::function<void(const std::string&)> c) : police(p), panel(d), facts(std::move(f)), cue(std::move(c)) {}
bool Pullover::open() const { return scene && police.scene && police.scene->id == scene && (police.stage() == Patrol::Stage::talk || police.stage() == Patrol::Stage::cell); }
void Pullover::close() {
  story.drop();
  if (scene) panel.close();
  scene = 0;
  waiting = false;
  queued.clear();
  for (auto& p : patience) thinking.stop(p->question);
  patience.clear();
}
Answered<bool> Pullover::say(std::string text, std::string who) {
  return Answered<bool>([this, text = std::move(text), who = std::move(who)](Answered<bool>::Give give) {
    if (who == "officer") {
      panel.line = text;
      panel.open = true;
    }
    if (police.scene) police.scene->t = 0;
    Voices::Line line;
    speaking = who == "officer";
    line.done = [this, give, n = ++spoken] {
      if (n == spoken) speaking = false;
      give(true);
    };
    voices.speak(text, who, line);
  });
}
Answered<Answer> Pullover::think(std::function<int(Thinking::Done)> ask, double seconds) {
  return Answered<Answer>([this, ask = std::move(ask), seconds](Answered<Answer>::Give give) {
    auto mine = std::make_shared<Patience>(Patience{0, seconds, [give] { give(Answer()); }});
    patience.push_back(mine);
    mine->question = ask([this, give, mine](const Answer& a) {
      std::erase(patience, mine);
      give(a);
    });
  });
}
// A long talk forgets its oldest turns, except how it started.
Turns Pullover::memory() const {
  if (turns.size() <= 9) return turns;
  Turns some{turns[0]};
  some.insert(some.end(), turns.end() - 8, turns.end());
  return some;
}
void Pullover::listen() {
  if (!open()) return close();
  waiting = true;
  quiet = 0;
  police.scene->t = 0;
  panel.chips = talk->chips();
  panel.busy = false;
  if (queued.empty()) return;
  answer(std::exchange(queued, ""));
}
void Pullover::begin() {
  close();
  if (!police.scene) return;
  scene = police.scene->id;
  const bool cell = police.stage() == Patrol::Stage::cell;
  Facts f = facts();
  f.tone = cell ? tone : "";
  talk.emplace(std::move(f), cell ? Interview::Place::cell : Interview::Place::road);
  turns.clear();
  panel.close();
  panel.name = region == Region::uk ? "PC Reyes" : "Officer Reyes";
  panel.place = cell ? "Interrogation" : "";
  panel.busy = true;
  panel.answer = [this](const std::string& said) { answer(said); };
  story = greet();
  story.start();
}
Story Pullover::greet() {
  asked = talk->open();
  co_await say(asked);
  listen();
}
void Pullover::answer(const std::string& said) {
  if (!open()) return;
  const std::string quote = "You: \u201c" + said + "\u201d";
  if (!waiting) {
    queued = said;
    panel.heard = quote;
    return;
  }
  waiting = false;
  panel.busy = true;
  panel.typing = false;
  panel.heard = said.starts_with("(") ? "You say nothing." : quote;
  panel.line = "…";
  story = reply(said);
  story.start();
}
void Pullover::settle(const std::string& action, const std::string& why, bool forgive) {
  close();
  police.decide(action, why, forgive);
}
Story Pullover::reply(std::string said) {
  const bool cell = talk->facts.cell;
  const std::string before_ = asked.size() > 280 ? asked.substr(asked.size() - 280) : asked, short_ = said.substr(0, 280);
  // Words like "scared" speak for themselves. For the rest, the model listens.
  std::string feeling;
  if (read(said).unclear()) {
    const Answer a = co_await think([before_, short_](Thinking::Done done) { return thinking.tone(before_, short_, done); }, 3);
    feeling = a.say;
  }
  if (!open()) co_return;
  const Interview::Beat beat = talk->hear(said, feeling);
  tone = talk->gentle() ? "gentle" : "";
  if (beat.mood.starts_with("strike")) cue("strike");
  if (beat.mood == "caught") cue("paper");
  Thinking::Officer question;
  if (turns.empty()) question.open = talk->summary();
  question.asked = before_;
  question.said = short_;
  question.note = beat.note;
  question.turns = memory();
  if (beat.lookup) {
    // The officer really looks you up, and you hear what comes back.
    co_await say(cell ? "Let's see what your file says." : "Let's see what the computer says.");
    if (!open()) co_return;
    if (cell)
      cue("paper");
    else {
      cue("radio");
      co_await say("Record shows " + talk->facts.record + ".", "dispatch");
      cue("radioOff");
      if (!open()) co_return;
    }
  }
  std::string react = beat.line;
  if (react.empty() && beat.ending != "decide" && beat.ending != "lawyer") {
    const Answer a = co_await think([question](Thinking::Done done) { return thinking.officer(question, done); });
    if (!open()) co_return;
    const std::string first = brief(a.say, beat.mood == "panic" || beat.mood == "mistake" ? 2 : 1);
    react = fits(first, beat.mood, said, talk->facts.chased) ? first : Interview::fallback(beat);
  }
  const std::string lead = react.empty() ? "" : react + " ";
  const bool foot = police.walker;
  if (beat.ending.empty()) {
    // Remember this turn, and let the model read it while the officer speaks.
    turns.emplace_back(phrase::officer(question), react);
    asked = beat.next;
    Thinking::Officer ahead;
    ahead.turns = memory();
    ahead.ahead = true;
    thinking.officer(ahead, [](const Answer&) {});
    co_await say(lead + beat.next);
    listen();
    co_return;
  }
  if (cell) {
    // With a lawyer there is nothing to add: no fine, only the arrest itself.
    const bool lawyer = beat.ending == "lawyer", strikes = beat.ending == "strikes", court = police.court();
    const Interview::Bill bill = talk->verdict();
    const double amount = lawyer ? 0 : bill.amount;
    const int nights = lawyer ? (court ? 1 : talk->sentence(true)) : bill.nights;
    std::string last;
    if (lawyer)
      last = court ? std::string(endings::counsel) : std::string(endings::lawyer) + " " + nightsIn(nights) + ".";
    else if (court)
      last = lead + (strikes ? std::string(endings::courtStrikes) : talk->summons());
    else
      last = lead + (strikes ? std::string(endings::cellStrikes) : bill.say);
    co_await say(last);
    if (!open()) co_return;
    close();
    police.discharge(amount, nights);
    co_return;
  }
  const std::string kindly = talk->kindly();
  if (beat.ending == "decide" && police.cases.enough()) {
    // The computer has the whole list, and it is too long for a ticket.
    co_await say((kindly.empty() ? lead : "") + "Hold on. Let me run your name.");
    if (!open()) co_return;
    cue("radio");
    std::string list = std::to_string(police.cases.count()) + " open offences on that driver. ";
    int n = 0;
    for (auto& c : police.cases.charges()) {
      if (n++ == 3) break;
      list += std::string(n > 1 ? ". " : "") + offence(c.kind).name + (c.times > 1 ? ", " + std::to_string(c.times) + " times" : "");
    }
    co_await say(list + ". Bring them in.", "dispatch");
    cue("radioOff");
    if (!open()) co_return;
    co_await say(endings::arrest("record", foot));
    if (!open()) co_return;
    close();
    police.arrest("record");
    co_return;
  }
  if (beat.ending != "decide") {
    co_await say(lead + endings::arrest(beat.ending, foot));
    if (!open()) co_return;
    const std::string why = beat.ending;
    close();
    police.arrest(why);
    co_return;
  }
  const auto options = talk->options();
  if (!kindly.empty()) {
    co_await say(lead + kindly);
    if (!open()) co_return;
    settle(util::has(options, std::string("give_warning")) ? "give_warning" : options[0], talk->charge(), talk->forgives());
    co_return;
  }
  question.note = "The talk is over.";
  question.options = options;
  const Answer decided = co_await think([question](Thinking::Done done) { return thinking.officer(question, done); });
  if (!open()) co_return;
  const std::string chosen = decided.calls.empty() ? "" : decided.calls[0].name, action = util::has(options, chosen) ? chosen : options[0], words = brief(decided.say);
  const bool good = action == chosen && closes(action, words);
  co_await say(lead + (good ? words : talk->facts.crash && action == "give_warning" ? std::string(endings::crash) : endings::decide(action)));
  if (!open()) co_return;
  settle(action, talk->charge(), false);
}
void Pullover::tick(double dt) {
  if (!scene) return;
  if (!open()) return close();
  for (auto& p : std::vector(patience))
    if ((p->left -= dt) <= 0) {
      std::erase(patience, p);
      thinking.stop(p->question);
      p->give();
    }
  if (!waiting) return;
  // Somebody typing is not ignoring the question.
  quiet = panel.typed.empty() ? quiet + dt : 0;
  if (quiet > 16) answer("(says nothing)");
}
bool Pullover::hear(const std::string& text) {
  // In a cell there is nobody to talk to, but walking still works by voice.
  if (!open()) return police.custody() && police.stage() != Patrol::Stage::jail;
  static const std::vector<std::string> road{"Drive", "Boost", "Pause", "Resume", "Quiet", "Sound", "Off"}, cell{"Pause", "Resume", "Quiet", "Sound", "Off"};
  const auto order = speechOrder(text);
  if (order && util::has(talk->facts.cell ? cell : road, order->mode) && util::count(text, [](char c) { return c == ' '; }) < 3) return false;
  answer(text);
  return true;
}
