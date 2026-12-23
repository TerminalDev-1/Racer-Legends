// Port of street.js: what happens between the player and the people and cars on
// the street, apart from the drawing: what somebody says when they are stopped,
// which car can be broken into, and who a punch lands on.
#include "street.hpp"
#include "../engine/canvas.hpp"
#include "../engine/pattern.hpp"
#include "../engine/util.hpp"

using Lines = std::vector<std::string>;
template <class L>
static const auto& pick(const L& list, int n) {
  const int size = int(list.size());
  return list[size_t(((n % size) + size) % size)];
}
static const std::vector<std::string> everyday = {
    "Mind how you go. The drivers round here are mental.",
    "I've lived in {city} my whole life and I still get lost.",
    "If you're after work, the shops are always hiring.",
    "Is it me, or are there more police about today?",
    "Sorry, can't stop, I'm late. Well, I can stop a bit.",
    "Just out for a walk. Doctor's orders.",
    "You're not from round here, are you?",
    "Nice car, by the way. Was that yours?",
    "Don't stand in the road, mate. Seriously.",
    "Somebody nicked my bike last week. Right outside the shop.",
    "Have you tried the bar? Proper pints, rubbish music.",
    "Lovely to meet you. Right, I'm off.",
    "I'd tell you a secret, but you look like you'd sell it.",
    "My cousin works at the dealership. Don't buy the Brute.",
};
static const std::vector<std::string> late = {
    "Bit late to be wandering about, isn't it?",
    "I'm only out because I couldn't sleep.",
};
static const std::vector<std::string> early = {
    "Morning. Need a coffee before I talk to anyone, honestly.",
};
static const std::vector<std::string> again = {
    "Yes? Still me.",
    "We've done this bit already.",
    "Are you following me?",
    "Twice in one day. People will talk.",
};
static const std::vector<std::string> done = {
    "Alright, that's enough chatting. I've got things to do.",
    "Look, I really have to go.",
};
static const std::vector<std::string> officer = {
    "Evening, officer. I didn't see anything, honest.",
    "Officer! Someone's parked on the double yellows all week.",
    "Is everything alright, officer?",
    "Busy day? Saw a car fly past doing about a hundred.",
};
static const std::vector<std::string> masked = {
    "Why are you wearing a mask? Please don't hurt me.",
    "I don't want any trouble. I've got nothing on me.",
    "Get away from me!",
};
static const std::vector<std::string> hunted = {
    "You're the one off the news! Stay back.",
    "The police are looking for you, you know.",
};
static const std::vector<std::string> frightened = {
    "I saw what you did. Stay away from me.",
    "Don't touch me! I'll scream.",
};
static const std::vector<std::string> faceless = {
    "My face got flagged as pretraining research.",
    "They removed my face for safety. I feel very safe.",
    "I asked how a tokenizer works and woke up like this.",
    "Don't look at me. There's nothing to look at.",
};
static const std::map<std::string, Lines> weathers = {
    {"rain", {"Absolutely chucking it down, isn't it?", "Forgot my umbrella. Again."}},
    {"storm", {"Did you hear that thunder? Nearly dropped my phone.", "Should not be out in this. Neither should you."}},
    {"fog", {"Can barely see my own hand in this.", "Fog like this, anything could be out there."}},
    {"sunny", {"Lovely day for it, isn't it?", "Sun's out. Everyone's in a good mood for once."}},
};
static const Lines given[] = {{"Dev", "Mo", "Tom", "Sam", "Ollie", "Jordan", "Kofi", "Callum", "Imran", "Luca", "Ray", "Ben"},
                              {"Priya", "Grace", "Leah", "Aisha", "Nadia", "Chloe", "Fatima", "Jess", "Maya", "Rosa", "Hannah", "Zara"}}; // men, women
static const std::vector<std::array<std::string, 2>> lives = {
    {"a nurse on her way home", "a nurse on his way home"},
    {"a student", "a student"},
    {"a builder on a lunch break", "a builder on a lunch break"},
    {"a retired teacher", "a retired teacher"},
    {"a delivery rider", "a delivery rider"},
    {"a barista on a break", "a barista on a break"},
    {"an office worker", "an office worker"},
    {"a busker", "a busker"},
    {"a taxi driver off duty", "a taxi driver off duty"},
    {"a dog walker without the dog", "a dog walker without the dog"},
};
static const Lines moods = {"chatty", "tired", "blunt", "warm", "sarcastic", "in a hurry", "laid back", "nosy", "cheerful", "nervous"};
// One line from somebody on the street. The same person says the same thing in
// the same situation.
std::string chat(const Moment& m) {
  const int id = m.id, times = m.times;
  std::string line;
  if (m.scared)
    line = pick(frightened, id);
  else if (m.mode == Mode::criminal)
    line = pick(masked, id + times);
  else if (m.wanted)
    line = pick(hunted, id + times);
  else if (times >= 3)
    line = pick(done, id);
  else if (times > 0)
    line = pick(again, id + times);
  else if (m.mode == Mode::police)
    line = pick(officer, id);
  else if (m.mode == Mode::anthropic)
    line = pick(faceless, id);
  else {
    const std::string w = util::lower(m.weather);
    const auto says = [&](const char* what) { return w.find(what) != std::string::npos; };
    const std::string sky = says("storm") || says("thunder") ? "storm" : says("rain") ? "rain" : says("fog") ? "fog" : says("sun") || says("clear") ? "sunny" : "";
    const Lines* topic = &everyday;
    // About one in three talks about the hour or the weather.
    if (id % 3 == 0) {
      if (m.hour >= 22 || m.hour < 5)
        topic = &late;
      else if (m.hour < 9)
        topic = &early;
      else if (!sky.empty())
        topic = &weathers.at(sky);
    }
    line = pick(*topic, id);
  }
  return pattern::replace(line, "\\{city\\}", m.city);
}
// The nearest car that can be broken into: an ordinary car, stopped or
// crawling, close enough to reach the door.
std::optional<Prey> stealable(const std::vector<Car*>& cars, P w, double reach) {
  std::optional<Prey> best;
  for (Car* c : cars) {
    if (c->police || c->suspect || c->taken || c->empty || c->id < 0 || c->motion || c->speed > 2.5) continue;
    const double d = std::hypot(c->x - w.x, c->z - w.z);
    if (d < reach && (!best || d < best->d)) best = Prey{c, d};
  }
  return best;
}
// Where a fist ends up: a little in front of whoever throws it.
P fist(P w, double reach) { return {w.x - std::sin(w.yaw) * reach, w.z - std::cos(w.yaw) * reach}; }

// ---- People who come over to talk ------------------------------------------
static double hash(double n) {
  const double x = std::sin(n * 127.1 + 311.7) * 43758.5453;
  return x - std::floor(x);
}
static int dice(double n, int most) { return int(hash(n) * most); }
// The same person is always the same person.
Persona persona(int id, bool woman) {
  const std::string name = pick(given[woman], dice(id, 997)), life = pick(lives, dice(id + 3, 991))[woman ? 0 : 1], mood = pick(moods, dice(id + 7, 983));
  return {name, name + ", " + life + ", " + mood};
}
const std::vector<Reason>& reasons() {
  using C = const Around&;
  static const std::vector<Reason> all = {
      {"lost",
       [](C c) -> std::string { return "ask the way to " + c.place; },
       [](C c) -> std::string { return "Sorry, quick one. Do you know where " + c.place + " is? I'm completely lost."; },
       {"It's just round the corner", "No idea, sorry", "I'm not from here either"},
       [](C c) { return !c.place.empty(); }},
      {"jacket",
       [](C) -> std::string { return "compliment the player's jacket"; },
       [](C) -> std::string { return "Sorry, I have to ask. Where did you get that jacket? It's class."; },
       {"Thanks, picked it up ages ago", "It's one of a kind", "Why, you want it?"},
       nullptr},
      {"time",
       [](C c) -> std::string { return "ask the player for the time (it is " + c.time + ")"; },
       [](C) -> std::string { return "Excuse me, have you got the time? My phone's died."; },
       {"It's {time}", "No watch, sorry", "Time you got a new phone"},
       nullptr},
      {"weather",
       [](C c) -> std::string { return "moan about the weather (" + c.weather + ")"; },
       [](C c) -> std::string {
         return pattern::has(util::lower(c.weather), "rain|storm")  ? "Unbelievable, this rain. I only came out for milk."
                : pattern::has(util::lower(c.weather), "fog")       ? "Can you even see where you're going in this fog?"
                : pattern::has(util::lower(c.weather), "sun|clear") ? "Gorgeous out, isn't it? Makes a change."
                                                                    : "Grey again. Does the sun ever actually come out round here?";
       },
       {"Tell me about it", "I like it", "It's alright"},
       nullptr},
      {"bus",
       [](C) -> std::string { return "ask the player for a couple of quid for the bus"; },
       [](C) -> std::string { return "Sorry to bother you. You couldn't spare a couple of quid for the bus, could you?"; },
       {"Sorry, I'm skint", "Here you go", "Walk, it's good for you"},
       nullptr},
      {"survey",
       [](C) -> std::string { return "ask the player three quick questions for a survey about how people drive round here"; },
       [](C) -> std::string { return "Hi! Got one minute for a survey about the roads round here? Three questions, promise."; },
       {"Go on then", "Not today", "The drivers are mental"},
       nullptr},
      {"tip",
       [](C c) -> std::string { return "recommend " + c.place + " to the player"; },
       [](C c) -> std::string { return "You look like you need a break. Have you been to " + c.place + "? Honestly, it's the best thing round here."; },
       {"What's good there?", "Never heard of it", "Not my thing"},
       [](C c) { return !c.place.empty(); }},
      {"bored",
       [](C) -> std::string { return "say hello, bored of waiting for a friend who is late"; },
       [](C) -> std::string { return "Hiya. Sorry, I'm waiting for a mate who's twenty minutes late, and I'm bored out of my mind."; },
       {"Who are you waiting for?", "Ring them", "Good luck with that"},
       nullptr},
      {"car",
       [](C c) -> std::string { return "say they saw the player driving the " + c.car + " earlier"; },
       [](C c) -> std::string { return "Wait, was that you in the " + c.car + " earlier? I heard it from two streets away."; },
       {"Yeah, that was me", "Wasn't me", "Want a ride?"},
       [](C c) { return !c.car.empty(); }},
      {"warn",
       [](C) -> std::string { return "warn the player that the police are looking for them"; },
       [](C) -> std::string { return "Oi. Police were just round the corner asking about you. Thought you should know."; },
       {"What did they say?", "Thanks for the heads up", "Wasn't me"},
       [](C c) { return c.wanted; }},
      {"news",
       [](C) -> std::string { return "say they recognise the player from the news"; },
       [](C) -> std::string { return "Hang on. Aren't you the one from the news? You are, aren't you?"; },
       {"Never seen it", "Keep your voice down", "Yeah, and?"},
       [](C c) { return c.wanted; }},
  };
  return all;
}
const Reason* reason(int id, const Around& c) {
  static const Lines never = {"jacket", "survey", "bus"}, chased = {"warn", "news", "lost", "time"}, news = {"warn", "news"};
  std::vector<const Reason*> pool;
  // Somebody wanted by the police mostly hears about it.
  for (auto& r : reasons())
    if ((!r.when || r.when(c)) && !(c.wanted && util::has(never, r.id)) && (c.wanted ? util::has(chased, r.id) : !util::has(news, r.id))) pool.push_back(&r);
  return pool.empty() ? nullptr : pick(pool, dice(id + 11, 977));
}
// Said to end a conversation, or to start a fight.
bool farewell(const std::string& said) {
  return pattern::has(
      util::lower(said),
      R"(\b(?:bye|goodbye|see (?:you|ya)|later|gotta go|got to go|i'm off|leave me alone|go away|get away|get lost|piss off|jog on|not interested|no thanks|stop talking|leave it there|take care|nice (?:chatting|talking|meeting)|good ?night|cheers then|i'?ll leave you)\b)");
}
bool hostile(const std::string& said) {
  return pattern::has(
      util::lower(said),
      R"(\b(?:fuck (?:off|you)|piss off|shut up|i'?ll (?:kill|punch|hit|smack|stab|shoot) you|(?:kill|punch|hit|smack|stab|shoot) you|idiot|moron|loser|ugly|hag|prick|twat|wanker|weirdo|creep|freak)\b)");
}
// What somebody says back when the language model is not there. It listens for
// the gist of the player's words and stays in character.
Retort reply(const std::string& said, const std::string& r, const std::string& name, int turn) {
  const std::string s = util::lower(said);
  const auto has = [&](const char* p) { return pattern::has(s, p); };
  const int n = dice(double(codepoints(said).size()) * 7 + turn, 997);
  if (hostile(said)) return {pick(Lines{"Whoa, alright. Forget I asked.", "Charming. Have a nice life.", "No need for that. I'm going."}, n), true};
  if (farewell(said)) return {pick(Lines{"Yeah, see you around.", "Alright, take care.", "Cheers, bye!"}, n), true};
  if (has(R"(\b(?:your name|who are you|what'?s your name)\b)")) return {name + ". Nice to meet you, I think.", false};
  if (has(R"(\b(?:how are you|how'?s it going|you good|you alright)\b)"))
    return {pick(Lines{"Can't complain. Well, I can, but nobody listens.", "Not bad, ta. Better now I've had a moan."}, n), false};
  if (has(R"(\b(?:what do you do|your job|for work|for a living)\b)")) return {"Honestly? Whatever pays. Today, standing here talking to you.", false};
  if (has(R"(\b(?:police|cops?|feds|officers?)\b)"))
    return {pick(Lines{"Keep your head down and they won't bother you.", "There's loads of them about today. Something's going on."}, n), false};
  if (has(R"(\b(?:car|ride|drive|lift)\b)"))
    return {pick(Lines{"I'll walk, thanks. I've seen how people drive round here.", "Nice try. My mum told me about people like you."}, n), false};
  if (has(R"(\b(?:thanks|thank you|cheers|ta)\b)")) return {pick(Lines{"No worries.", "Any time."}, n), turn >= 1};
  if (r == "time" && has(R"(\d|o'?clock|half|quarter)")) return {"Already? I'm so late. Cheers, legend.", true};
  if (r == "lost")
    return {has(R"(\b(?:no|dunno|don't know|not sure|no idea)\b)") ? "No worries, I'll ask someone else." : "Brilliant, thank you. I'd still be walking in circles.", true};
  if (r == "bus") return has(R"(\b(?:here|sure|yeah|go on|take)\b)") ? Retort{"You're a lifesaver. Seriously, thank you.", true} : Retort{"Fair enough. Worth a try.", true};
  if (has(R"(\?\s*$)") || has(R"(^(?:what|why|who|where|when|how|do you|are you|is it|can you)\b)"))
    return {pick(Lines{"Good question. No idea, honestly.", "Couldn't tell you. Ask me something easier.", "Depends who's asking. You, so maybe."}, n), false};
  if (has(R"(^(?:yes|yeah|yep|sure|ok|okay|go on)\b)")) return {pick(Lines{"Knew you'd say that.", "Love that. Right then."}, n), turn >= 2};
  if (has(R"(^(?:no|nah|nope|not really)\b)")) return {pick(Lines{"Fair enough.", "Suit yourself."}, n), turn >= 1};
  return {turn >= 2 ? "Right, I'd better get going. Nice chatting." : pick(Lines{"Ha, fair.", "Can't argue with that.", "That's one way of looking at it."}, n), turn >= 2};
}
