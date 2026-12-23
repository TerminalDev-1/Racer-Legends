#include "strangers.hpp"
#include "../engine/pattern.hpp"
#include "voices.hpp"

Strangers::Strangers(Crowd& crowd, std::function<Around()> facts, std::function<bool(const Walker&)> free)
    : crowd(crowd), facts(std::move(facts)), free(std::move(free)), wait(25 + util::random() * 20) {}
std::string Strangers::now(const Around& c) { return c.city + ", " + c.time + ", " + c.weather + (c.wanted ? ", the player is wanted by the police" : ""); }
static std::string role(const Persona& me, const std::string& why, const std::string& now) { return "[You: " + me.who + ". You came over to " + why + ". Now: " + now + "]\n"; }
std::optional<P> Strangers::meeting() const {
  const auto* m = talk ? crowd.meeting(talk->who.id) : nullptr;
  return m ? std::optional(m->at) : std::nullopt;
}
void Strangers::voice(const std::string& text, std::function<void()> then) {
  const auto mine = talk;
  if (auto* m = crowd.meeting(mine->who.id)) m->talking = true;
  voices.speak(text, mine->who.woman ? "stoppedWoman" : "stoppedMan", {.variant = mine->who.id, .done = [this, mine, then = std::move(then)] {
                                                                         if (auto* m = crowd.meeting(mine->who.id)) m->talking = false;
                                                                         if (talk == mine) then();
                                                                       }});
}
void Strangers::close() {
  if (talk) {
    crowd.release(talk->who.id);
    if (talk->question) thinking.stop(talk->question);
  }
  talk.reset();
  panel.close();
}
// They have had their say and walk on.
void Strangers::part(const std::string& text) {
  talk->busy = talk->leaving = panel.busy = true;
  panel.line = text;
  voice(text, [this] { close(); });
}
void Strangers::begin(const Crowd::Passer& who, const std::string& opener, const std::string& why, const std::string& reason, std::vector<std::string> choices) {
  close();
  const Around c = facts();
  talk = std::make_shared<Talk>();
  talk->who = who, talk->me = persona(who.id, who.woman), talk->why = why, talk->reason = reason;
  for (auto& text : choices) text = pattern::replace(text, "\\{time\\}", c.time);
  panel.open = panel.busy = true;
  panel.name = talk->me.name;
  panel.line = opener;
  panel.chips = std::move(choices);
  panel.answer = [this](const std::string& said) { answer(said); };
  // The model hears their opening line as its own.
  talk->turns.push_back({role(talk->me, why, now(c)) + "(You walk up to the player. Speak first.)", opener});
  if (auto* m = crowd.meeting(who.id)) m->left = 120;
  voice(opener, [this] { ready(); });
}
void Strangers::start(const Crowd::Passer& who, const std::string& opener) {
  met.insert(who.id);
  begin(who, opener, "answer the player, who stopped you in the street", "", {"How's your day going?", "What do you do?", "See you around"});
}
// Once they are done talking, anything said in the meantime gets its answer.
void Strangers::ready() {
  talk->busy = panel.busy = false;
  if (!talk->queued.empty()) answer(std::exchange(talk->queued, ""));
}
void Strangers::answer(const std::string& said) {
  if (!talk) return;
  panel.typed.clear();
  panel.typing = false;
  const auto mine = talk;
  if (mine->busy) {
    // Said while they were still talking: it waits its turn.
    if (mine->turn < 6 && !mine->leaving) mine->queued = said, panel.heard = "You: “" + said + "”";
    return;
  }
  mine->busy = panel.busy = true;
  mine->quiet = 0;
  panel.heard = said[0] == '(' ? "You say nothing." : "You: “" + said + "”";
  const Retort backup = reply(said, mine->reason, mine->me.name, mine->turn);
  // A goodbye or an insult needs no thought, only the right words.
  if (farewell(said) || hostile(said) || !thinking.ready()) return respond(said, backup);
  panel.line = "…";
  Thinking::Stranger q{mine->me.who, mine->why, now(facts()), said.substr(0, 280), {}};
  q.turns.assign(mine->turns.end() - std::min<std::ptrdiff_t>(6, std::ssize(mine->turns)), mine->turns.end());
  mine->question = thinking.stranger(std::move(q), [this, mine, said, backup](const Answer& a) {
    if (talk != mine) return;
    mine->question = 0;
    respond(said, a.failed || a.say.empty() ? backup : Retort{a.say, a.leave});
  });
}
void Strangers::respond(const std::string& said, const Retort& out) {
  // Whatever the model thinks, a goodbye or an insult ends it.
  const bool leave = out.leave || farewell(said) || hostile(said) || talk->turn >= 5;
  talk->turns.push_back({role(talk->me, talk->why, now(facts())) + "Player: " + said, out.say});
  talk->turn++;
  panel.chips.clear();
  if (leave) return part(out.say);
  panel.line = out.say;
  voice(out.say, [this] { ready(); });
}
bool Strangers::hear(const std::string& text) {
  if (!talk) return false;
  answer(text);
  return true;
}
void Strangers::tick(double dt, Walker* w) {
  const bool here = w && free(*w);
  // A conversation lasts while the player stays to have it.
  if (talk) {
    const auto at = meeting();
    const double away = w && at ? std::hypot(w->x - at->x, w->z - at->z) : INF;
    // Saying goodbye: done once they have said it, or once you are gone.
    if (talk->leaving) return away > 14 || !here ? close() : void();
    if (!here || away > 5) return talk->busy || !here ? close() : part("Rude.");
    if (talk->busy) return;
    talk->quiet = panel.typed.empty() ? talk->quiet + dt : 0;
    if (talk->quiet > 25) answer("(says nothing)");
    return;
  }
  // On the way over: once they are in front of the player, they speak.
  if (coming) {
    const auto [who, plan] = *coming;
    const auto* m = crowd.meeting(who.id);
    if (!here || !m || m->kind == Crowd::Meeting::back || m->kind == Crowd::Meeting::knock) {
      crowd.release(who.id);
      coming.reset();
    } else if (m->kind == Crowd::Meeting::talk && m->arrived) {
      coming.reset();
      if (w->remaining) w->stop();
      w->yaw = std::atan2(w->x - m->at.x, w->z - m->at.z);
      const Around c = facts();
      begin(who, plan->open(c), plan->why(c), plan->id, plan->chips);
    }
    return;
  }
  if (!here || (wait -= dt) > 0) return;
  wait = 50 + util::random() * 50;
  const Around c = facts();
  for (auto& who : crowd.around(w->x, w->z, 2.5, 18)) {
    if (met.count(who.id)) continue;
    const Reason* plan = reason(who.id, c);
    if (!plan || !crowd.approach(who, w->at())) continue;
    met.insert(who.id);
    coming = Coming{who, plan};
    return;
  }
  // Nobody suitable right now; look again a bit sooner.
  wait = 12;
}
