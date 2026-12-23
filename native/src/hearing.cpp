#include "hearing.hpp"
#include "../engine/pattern.hpp"
#include "voices.hpp"
#include "world.hpp"

Hearing::Hearing(Dialog& p, Stage s, std::function<void(const Patrol::Sentence&)> f) : panel(p), stage(std::move(s)), finish(std::move(f)) {}
Answered<bool> Hearing::line(std::string who, std::string text, std::string shot) {
  return Answered<bool>([this, who, text, shot = shot.empty() ? who : shot](Answered<bool>::Give give) {
    static const std::map<std::string, std::string> names{
        {"judge", "Judge"}, {"clerk", "Court clerk"}, {"prosecutor", "Prosecutor"}, {"defender", "Your lawyer"}, {"foreman", "Jury foreman"}};
    panel.name = names.at(who);
    panel.place = trial->minor ? "Traffic court" : "Court Two";
    panel.line = text;
    panel.heard.clear();
    panel.busy = panel.field = panel.typing = false;
    panel.open = true;
    panel.chips = {"Next"};
    panel.answer = [this](const std::string&) { skip(); };
    stage("cut", shot);
    stage("say", who);
    // The next line may start in here, so this one has to be over first.
    next = [this, who, give] {
      next = nullptr;
      stage("hush", who);
      give(true);
    };
    Voices::Line spoken;
    const auto mine = std::make_shared<bool>(true);
    const auto over = next;
    next = [over, mine] {
      if (std::exchange(*mine, false)) over();
    };
    spoken.done = next;
    voices.speak(text, who == "defender" ? "clerk" : who == "prosecutor" ? "driver" : who == "judge" ? "judge" : "dispatch", spoken);
  });
}
void Hearing::skip() {
  if (!next) return;
  const auto go = next;
  for (const char* who : {"clerk", "driver", "judge", "dispatch"}) voices.quiet(who);
  go();
}
Answered<std::string> Hearing::reply(std::vector<std::string> options, Take t) {
  return Answered<std::string>([this, options, t](Answered<std::string>::Give give) {
    panel.name = "You";
    panel.field = true;
    panel.typed.clear();
    panel.chips = options;
    panel.answer = [this](const std::string& said) { answer(said); };
    stage("cut", "pov");
    take = t;
    done = give;
  });
}
// Anything that is not an answer gets a word from the bench.
void Hearing::answer(const std::string& said) {
  if (!done) return;
  const std::string value = take(said);
  if (value.empty()) {
    panel.line = "\u201cAnswer the question, please.\u201d";
    return;
  }
  panel.heard = "You: \u201c" + said + "\u201d";
  std::exchange(done, nullptr)(value);
}
void Hearing::begin(const Trial::About& about) {
  close();
  trial.emplace(about);
  record = about.record;
  panel.close();
  stage("begin", trial->minor ? "traffic" : "");
  story = hold();
  story.start();
}
Story Hearing::hold() {
  Trial& t = *trial;
  const bool traffic = t.minor;
  const std::vector<std::string> pleas{"Guilty", "Not guilty"}, last{"I'm sorry. It won't happen again", "Nothing to say", "This court is a joke"};
  co_await line("clerk", traffic ? "All rise. The traffic court is now in session." : "All rise. Court is now in session.", "wide");
  stage("gavel", "");
  co_await line("judge", std::string("Be seated. ") + (record.empty() ? "" : "I see we have met before. ") +
                             (traffic ? "This is a traffic matter, so there is no jury today. I decide." : "Let us hear what this is about."));
  do {
    co_await line("clerk", "Count " + std::to_string(t.at + 1) + ": " + t.count().name + ". How do you plead?", t.at ? "clerk" : "me");
    const std::string said = co_await reply(pleas, plea);
    t.plead(said == "Guilty");
    if (t.count().pleaded) {
      co_await line("judge", "I accept your plea to " + t.count().name + ". I'll reduce the penalty for this count by a third.");
      continue;
    }
    co_await line("prosecutor", t.count().evidence);
    co_await line("defender", t.count().proof->hint);
    const std::vector<std::string> options = t.count().options;
    const std::string chosen = co_await reply(options, [options](const std::string& s) { return util::has(options, s) ? s : closest(s, options); });
    t.argue(chosen);
    const Trial::Exchange words = t.exchange();
    co_await line("defender", words.defender);
    co_await line("prosecutor", words.prosecutor);
    co_await line("judge", words.judge);
  } while (t.next());
  co_await line("judge", "Before I hear the verdict, is there anything you want to say to this court?");
  const std::string words = co_await reply(last, [](const std::string& s) { return s; });
  t.speak(mannerOf(words));
  if (t.manner > 0) {
    stage("gavel", "");
    co_await line("judge", "Order! One more word like that and it gets a lot longer.");
  }
  std::vector<Trial::Count> tried;
  for (auto& c : t.counts)
    if (!c.pleaded) tried.push_back(c);
  if (!traffic && !tried.empty()) co_await line("judge", "Members of the jury, have you reached a verdict?", "jury");
  for (auto& c : tried) {
    if (traffic)
      co_await line("judge", "On the count of " + c.name + (c.guilty ? ", I find against you." : ", the evidence does not hold. Not guilty."));
    else
      co_await line("foreman", "On the count of " + c.name + ", we find the defendant … " + (c.guilty ? "guilty." : "not guilty."));
  }
  co_await line("judge", pattern::replaceAll(t.remark(), R"((fine of|The) (\d+))", "$1 " + std::string(world->money) + "$2"));
  stage("gavel", "");
  const Patrol::Sentence result = t.sentence();
  close();
  finish(result);
}
void Hearing::close() {
  if (!trial) return;
  story.drop();
  trial.reset();
  next = nullptr, done = nullptr, take = nullptr;
  panel.close();
  stage("end", "");
}
bool Hearing::hear(const std::string& text) {
  if (!trial) return false;
  if (done)
    answer(text);
  else if (pattern::has(util::lower(text), R"(\b(?:next|skip|go on|continue)\b)"))
    skip();
  return true;
}
