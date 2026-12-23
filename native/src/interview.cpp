#include "interview.hpp"
#include "casebook.hpp"
#include "../engine/pattern.hpp"
#include "world.hpp"

// ---- What the driver said ---------------------------------------------------
static const char threat[] =
    R"~(\b(?:kill|shoot|stab|punch|hit|beat|smack|slap|fight|hurt|choke|swing on|knock|run over|run) (?:the (?:shit|hell) out of )?(?:you|your|u|y'all)\b(?! (?:up|for|about|a question))|\bcatch (?:these|my) hands\b)~";
// Aimed at the officer whatever the rest of the sentence says.
static const char insult[] =
    R"~(\b(?:(?:fuck|f[*#@-]+k?|eff|screw|forget)(?:ing|in)? (?:you|u|off|yourself|y'all|pigs?|cops?|this cop|the (?:police|cops)|all of you)|suck (?:my|it|a|on)|go to hell|go fuck|kiss my|eat (?:shit|a|my)|piss off|get (?:lost|fucked|bent)|get out (?:of )?my face|shut (?:the (?:\S+ ))?(?:up|your)|bitch(?:es|ass)?|b[*#@]+h?|ass ?holes?|a[*#@]+holes?|jack ?ass|dick ?heads?|pricks?|mother ?f\S*|bastards?|pigs?|bacon|donuts?|doughnuts?|acab|your (?:mom|mama|momma|mother|wife|daddy)|hate (?:you|cops|the police|pigs)|power trip|(?:get|got) a (?:real|actual) job|rent a cop|you(?:'re| are)? (?:\w+ ){0,3}(?:suck|stink|joke|worthless|useless|pathetic|annoying|corrupt|dirty|crooked|weak|soft|broke))\b)~";
// Insults unless the driver is talking about themselves or the situation.
static const char name[] =
    R"~(\b(?:idiots?|morons?|stupid|dumb(?:ass)?|losers?|clowns?|bozos?|fat(?:ass|so)?|ugly|punks?|trash|garbage|hoes?|pussy|pussies|cowards?|dicks?|creep|weirdo|fool)\b)~";
static const char aside[] = R"~(\b(?:i'm|i am|i was|i feel|i've been|that was|that's|it was|it's|this is|me being|my|such an?)\b[^.,!?;]*)~";
static const char curse[] =
    R"~(\b(?:\w*fuck\w*|f[*#@]+\w*|\w*shit\w*|s[*#@]+t?|damn\w*|god ?damn\w*|ass|\w+ass|crap|wtf|what the hell|hell no|hell yeah|bitch\w*|bull ?shit)\b|\bf\*+|\bs\*+)~";
static const char sorry[] = R"~(\b(?:sorry|apolog\w+|my bad|my fault|my mistake|won't happen|you're right|you are right|i messed up|i screwed up|i was wrong|forgive)\b)~";
// Somebody who is shaken up, and somebody who did not mean to do it.
static const char panic[] =
    R"~(\b(?:panic\w*|scared|scary|scar(?:es|ing) me|afraid|terrified|frightened|freak(?:ed|ing) out|nervous|shaking|trembling|anxious|anxiety|stressed|overwhelmed|froze|frozen|crying|emergency|hospital|in labou?r|didn't know what to do|first time (?:being|getting) (?:stopped|pulled)|never been (?:stopped|pulled))\b)~";
static const char denies[] = R"~((?:\b(?:not|never|wasn't|isn't|ain't|no|don't|didn't)|n't|\byou(?:'re| are|)) $)~";
static const char mistake[] =
    R"~(\b(?:(?:didn't|did not|never|don't|wasn't|was not|weren't) (?:even |really |actually )?(?:mean|meant|intend\w*|try\w*|want|reali[sz]e\w*|notice\w*|know (?:i|it|the|that|how)|see (?:the|a|any|that) (?:sign|limit)\w*|think (?:i|it) was|aware|paying|watching|looking|thinking|on purpose)|(?:by|on|an?) (?:honest )?(?:accident|mistake)|accidental\w*|unintention\w*|not (?:on purpose|intentional\w*|paying attention)|lost track|never (?:even )?looked|forgot to (?:look|check)|(?:stopped|wasn't) (?:look|check)ing|distracted|carried away|daydreaming|got away from me|wasn't my intention|foot (?:slipped|got heavy)|spaced out|zoned out|honest mistake|thought (?:it|the limit|this) was|no idea i was|crept up)\b)~";
static const char unsure[] =
    R"~(\b(?:i think|i guess|maybe|not sure|roughly|around|about|probably|possibly|i believe|if i remember|don't think so|can't remember|don't remember)\b)~";
static const char truth[] =
    R"~(\b(?:i lied|that was a lie|(?:wasn't|was not) (?:being )?(?:honest|true)|the truth is|to be honest|honest with you|i'll be honest|come clean|okay fine,? i)\b)~";
static const char thanks[] = R"~(\b(?:officer|sir|ma'am|thank you|thanks|understood|appreciate)\b)~";
static const char lawyer[] = R"~(\b(?:lawyers?|solicitors?|attorney|legal (?:aid|counsel))\b)~";
static const char refuse[] =
    R"~(\b(?:no comment|plead the fifth|the fifth|remain silent|none of your|not your business|not (?:saying|answering|talking|telling)|(?:won't|ain't|don't have to) (?:say|answer|talk|tell)|why should i|make me)\b)~";
static const char asks[] = R"~(\?\s*$|^(?:what|why|who|how|when|am i|are you|can i|can you|did i|is (?:this|that|there)|do you|for what)\b)~";
static const char yes[] =
    R"~(^(?:yes|yeah|yea|yep|yup|sure|of course|correct|right|true|uh huh|mhm|guilty|it is|i do|i am|i did|i have|i will|fine|okay|ok|maybe|a few|once|twice|couple)\b)~";
static const char no[] = R"~(^(?:no|nope|nah|never|not|negative|i don't|i didn't|i haven't|i won't|i wasn't|i've never|nothing|none|nobody|hell no)\b)~";

static std::string trimmed(const std::string& s) {
  const size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
  return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
static size_t words(const std::string& s) { return pattern::split(trimmed(s), R"(\s+)").size(); }
static std::string text(double n) { return std::to_string(int(util::round(n))); }

std::optional<int> spokenNumber(const std::string& raw) {
  static const std::map<std::string, int> tens{{"twenty", 20}, {"thirty", 30}, {"forty", 40}, {"fifty", 50}, {"sixty", 60}, {"seventy", 70}, {"eighty", 80}, {"ninety", 90}},
      ones{{"one", 1}, {"two", 2}, {"three", 3}, {"four", 4}, {"five", 5}, {"six", 6}, {"seven", 7}, {"eight", 8}, {"nine", 9}};
  std::string t = util::lower(raw);
  std::replace(t.begin(), t.end(), '-', ' ');
  if (const auto digits = pattern::match(t, R"(\b(\d{1,3})\b)")) return std::stoi((*digits)[1]);
  // The first word that can only be part of a number, and what goes with it.
  const auto list = pattern::split(trimmed(t), R"([^a-z']+)");
  for (size_t i = 0; i < list.size(); i++) {
    if (list[i] != "hundred" && !tens.count(list[i])) continue;
    int n = 0;
    if (list[i] == "hundred") {
      n = 100;
      if (i && (list[i - 1] == "one" || list[i - 1] == "two")) n *= ones.at(list[i - 1]);
      i++;
      if (i + 1 < list.size() && list[i] == "and" && (tens.count(list[i + 1]) || ones.count(list[i + 1]))) i++;
    }
    if (i < list.size() && tens.count(list[i])) n += tens.at(list[i++]);
    if (i < list.size() && ones.count(list[i])) n += ones.at(list[i]);
    return n;
  }
  return std::nullopt;
}
// Fear counts, unless they say they are not, or that the officer is.
static bool afraid(std::string rest) {
  std::string before;
  while (const auto m = pattern::match(rest, panic)) {
    // The pattern only starts at the beginning of a word, so look for it there.
    size_t at = rest.find((*m)[0]);
    while (at != std::string::npos && at && (std::isalnum((unsigned char)rest[at - 1]) || rest[at - 1] == '_')) at = rest.find((*m)[0], at + 1);
    if (at == std::string::npos) return true;
    before += rest.substr(0, at);
    if (!pattern::has(before, denies)) return true;
    before += (*m)[0];
    rest = rest.substr(at + (*m)[0].size());
  }
  return false;
}
bool Reply::has(const char* p) const { return pattern::has(low, p); }
Reply read(const std::string& raw) {
  Reply a;
  a.said = trimmed(raw);
  for (size_t at; (at = a.said.find("\u2019")) != std::string::npos;) a.said.replace(at, 3, "'");
  a.low = util::lower(a.said);
  const bool apology = a.has(sorry);
  // What is left is about somebody else.
  const std::string aimed = pattern::replaceAll(a.low, aside, " ");
  a.threat = a.has(threat);
  const bool rude = a.has(insult) || (!apology && pattern::has(aimed, name));
  a.silent = !a.said.empty() && a.said[0] == '(';
  // "That was stupid, sorry" is an apology. "Sorry you're a pig" is not.
  a.rude = rude || a.threat;
  a.curse = a.has(curse);
  a.panic = afraid(a.low) && !rude;
  a.mistake = a.has(mistake) && !rude;
  a.unsure = a.has(unsure);
  a.truth = a.has(truth);
  a.sorry = apology && !rude;
  a.polite = (apology || a.has(thanks)) && !rude;
  a.lawyer = a.has(lawyer);
  a.refuse = a.has(refuse);
  a.asks = a.has(asks);
  a.yes = a.has(yes);
  a.no = a.has(no);
  return a;
}
bool Reply::unclear() const { return !rude && !silent && !lawyer && !refuse && !panic && !mistake && !sorry && words(said) > 2; }

// ---- The questions ----------------------------------------------------------
// `judge` compares an answer with the facts: a lie comes with the evidence, the
// truth and an admission count for the driver, and a vague one gets pressed again.
static Judgement lie(std::string line) { return {Sense::lie, std::move(line), ""}; }
static Judgement honest(std::string line) { return {Sense::truth, std::move(line), ""}; }
static const Judgement plain, vague{Sense::vague, "", ""}, admit{Sense::admit, "", ""};
static std::string an(int n) { return (n == 80 ? "an " : "a ") + std::to_string(n); } // "a 55", "an 80"
static std::string mentions(const Reply& a, const std::vector<std::string>& list) {
  for (auto& item : list)
    if (a.low.find(util::lower(item)) != std::string::npos) return item;
  return "";
}
static std::string trick(const Facts& f) {
  return f.tactic == "spike_strip"    ? "a spike strip"
         : f.tactic == "roadblock"    ? "a roadblock"
         : f.tactic == "pit_maneuver" ? "a ram to the back end"
                                      : "a cruiser across your nose";
}
#define SAY []([[maybe_unused]] const Facts& f) -> std::string
#define CHIPS []([[maybe_unused]] const Facts& f) -> std::vector<std::string>
#define JUDGE []([[maybe_unused]] const Reply& a, [[maybe_unused]] const Facts& f) -> Judgement
static std::map<std::string, Question> bankOf() {
  std::map<std::string, Question> bank;
  bank["hurry"] = {SAY{return "You were moving pretty quick back there. Everything okay?";
}
, SAY { return "Take your time. What was going on back there?"; }
, {}, CHIPS { return {"Sorry, I didn't notice the sign", "I'm late for work", "Mind your own business"}; }
, JUDGE { return a.has("wasn't speeding|not speeding|didn't speed") ? lie("The radar disagrees. So does everybody you passed.") : a.sorry ? admit : plain; }
}
;
bank["anything"] = {SAY{return "Anything in the car I should know about?";
}
, SAY { return "Simple question. Anything in the car I should know about?"; }
, {}, CHIPS { return {"No, nothing in here", "Just my groceries", "Why, you want some?"}; }
, JUDGE {
  return a.has(R"(\b(?:drugs?|weed|coke|gun|weapon|knife|body|bodies|bomb|stolen|cash|money)\b)") && !a.no
             ? Judgement{Sense::odd, "That is not a thing you say to a police officer as a joke.", "explain"}
             : plain;
}
}
;
bank["explain"] = {SAY{return "You want to explain that one?";
}
, SAY { return "I'm not laughing. Explain it."; }
, {}, CHIPS { return {"It was a joke, sorry", "You heard me", "Forget I said it"}; }
, JUDGE { return a.sorry || a.has("jok|kidding|forget") ? admit : plain; }
}
;
bank["speed"] = {SAY{return "How fast do you think you were going?";
}
, SAY { return "Give me a number. How fast?"; }
, SAY { return "Any idea how fast you were going? A guess is fine."; }
, CHIPS { return {"About " + text(f.mph), "I was doing " + text(f.limit), "Fast enough"}; }
, JUDGE {
  const auto n = spokenNumber(a.said);
  if (!n) {
    if (a.mistake || a.panic) return admit;
    if (a.has("limit|legal|normal|not (?:that )?fast|slow|wasn't speeding")) return lie("I clocked you at " + text(f.mph) + " in " + an(f.limit) + ".");
    return a.has("fast|speeding|over|too much") ? admit : vague;
  }
  if (*n < f.mph - 6 && (a.unsure || a.mistake || a.panic)) return {Sense::plain, "Radar says " + text(f.mph) + ". But I can tell that was an honest guess.", ""};
  if (*n < f.mph - 6) return lie("Radar says " + text(f.mph) + ". You're " + text(f.mph - *n) + " short.");
  return honest("That's about right. I've got you at " + text(f.mph) + ".");
}
}
;
bank["hurt"] = {SAY{return "First things first. Are you hurt?";
}
, SAY { return "Look at me. Any pain, any dizziness?"; }
, {}, CHIPS { return {"I'm okay, thanks", "Just shaken up", "My neck. I'm suing somebody"}; }
, JUDGE { return a.panic || a.has("shak|shock|okay|fine|all good|i'm good") || a.said.size() >= 3 ? plain : vague; }
}
;
bank["crash"] = {SAY{return f.crash && f.crash->police ? "You hit a police car. How did you manage that?"
                            : f.crash && f.crash->car  ? "So how did you end up in the other car?"
                                                       : "So how did you end up off the road?";
}
, SAY { return "There's a crash behind me with your name on it. What happened?"; }
, SAY { return "Take your time. What happened just before the crash?"; }
, CHIPS { return {"I wasn't paying attention, sorry", "They came out of nowhere", "What crash?"}; }
, JUDGE {
  if (a.has("what crash|no crash|didn't (?:hit|crash)|never (?:hit|crashed)|wasn't me|didn't do anything")) return lie("There's glass all over the road, and half of it is yours.");
  if (a.has("\\b(?:they|he|she|other (?:car|driver)|someone|somebody|it) (?:just )?(?:hit|came|pulled|cut|swerved|crashed|ran|jumped|drove)|their fault|his fault|her fault") &&
      !a.sorry)
    return lie(std::string("The damage says you drove into ") + (f.crash && f.crash->car ? "them" : "it") + ", at about " + text(f.crash ? f.crash->impact : 0) + ".");
  return a.sorry || a.mistake || a.panic || a.yes || a.has("phone|fast|brake|looking|steer|late|lost (?:it|control)") ? admit : plain;
}
}
;
bank["trip"] = {SAY{return f.cell ? "Where were you headed?" : "Where are you headed?";
}
, SAY { return "It's not a trick question. Where are you going?"; }
, {}, CHIPS { return {f.trip.empty() ? "Nowhere, just driving" : "To " + f.trip, f.trip == "Marina" ? "Old Town" : "The Marina", "None of your business"}; }
, JUDGE {
  if (f.trip.empty()) return plain;
  const std::string place = mentions(a, f.places);
  if (place == f.trip) return honest("Matches the GPS on your dash.");
  if (place.empty() && a.has("nowhere|around|cruis|just driving|home|work")) return {Sense::plain, "Your GPS says " + f.trip + ", but alright.", ""};
  if (!place.empty()) return lie("Your GPS says " + f.trip + ". I can read it from here.");
  return a.asks ? vague : plain;
}
}
;
bank["record"] = {SAY{return "Ever been pulled over before?";
}
, SAY { return "Yes or no. Have we met before?"; }
, SAY { return "Have you been stopped before? It's fine if you have."; }
, CHIPS { return {f.seen ? "Yeah, a few times" : "No, first time", f.seen ? "Never, I've got a clean record" : "Plenty of times", "Look it up yourself"}; }
, JUDGE {
  const bool denial = a.no || a.has("never|clean|first time|no tickets"),
             admission = a.yes || a.has(R"(\b(?:few|once|twice|times|couple|lots?|plenty|many|before)\b)") || spokenNumber(a.said).value_or(0);
  if (!denial && !admission) return vague;
  if (denial && f.seen && a.unsure) return {Sense::plain, "Computer shows " + f.record + ". Easy to lose track, I suppose.", ""};
  if (denial) return f.seen ? lie("Computer shows " + f.record + ". That's not clean.") : honest(f.cell ? "First time. Hell of a way to start." : "Clean. That checks out.");
  return f.seen ? honest("Yeah, " + f.record + ". At least you said it.") : honest(f.cell ? "Your file was empty. Until today." : "Computer's got nothing on you, so relax.");
}
, true
}
;
bank["work"] = {SAY{return "What do you do for work?";
}
, SAY { return "Work. What do you do for a living?"; }
, {}, CHIPS { return {f.job.empty() ? "Nothing right now" : "I'm a " + f.job, f.job == "Teller" ? "I'm a barista" : "I work at the bank", "What do you do, eat donuts?"}; }
, JUDGE {
  const std::string role = mentions(a, f.roles);
  if (f.job.empty()) return role.empty() ? plain : Judgement{Sense::plain, "Nothing under your name at the moment, but okay.", ""};
  if (role == f.job) return honest("That's what your file says too.");
  return !role.empty() || a.no || a.has("nothing|unemployed|no job") ? lie("Your file says " + f.job + ".") : plain;
}
}
;
bank["car"] = {SAY{return "Is this your car?";
}
, SAY { return "The car. Is it yours?"; }
, {}, CHIPS { return {"Yes, it's mine", "It's a friend's", "It is now"}; }
, JUDGE { return a.no || a.has(R"(friend|borrow|stole|cousin|brother|not mine|rent|now\b)") ? Judgement{Sense::odd, "Not yours, then. Noted.", "owner"} : plain; }
}
;
bank["owner"] = {SAY{return "So whose is it, and do they know you have it?";
}
, SAY { return "Whose car is it?"; }
, {}, CHIPS { return {"I'm kidding, it's mine", "My friend lent it to me", "No idea"}; }
, JUDGE { return a.has("kidding|jok|mine") ? admit : plain; }
}
;
bank["run"] = {SAY{return "Why didn't you stop for us?";
}
, SAY { return "You kept driving. Help me understand why."; }
, SAY { return "What happened when you saw the lights? Take your time."; }
, CHIPS { return {"I panicked, I'm sorry", "I didn't see you", "Because you're slow"}; }
,
    // In the first seconds anybody can miss a siren. After that, nobody does.
    JUDGE {
  if (a.panic) return admit;
  if (f.seconds < 15 && a.has("didn't (?:see|hear|know|notice)|never saw|no idea")) return {Sense::admit, "It was only a few seconds. That happens.", ""};
  if (a.has("didn't (?:run|see|hear|know|notice)|never (?:ran|saw)|wasn't running|not running|no idea") || (a.no && !a.sorry))
    return lie(text(f.seconds) + " seconds of lights and sirens, two " + (f.water ? "boats" : "cruisers") + ". You saw us.");
  return a.sorry || a.has("scared|panic|afraid|nervous|freaked|ticket|stupid") ? admit : plain;
}
}
;
bank["dodge"] = {SAY{return "We put down " + trick(f) + " and you kept going. What was the plan?";
}
, SAY { return "What were you thinking out there?"; }
, SAY { return "We put down " + trick(f) + " and you kept going. Did you freeze up?"; }
, CHIPS { return {"I wasn't thinking", "I never saw it", "It almost worked"}; }
, JUDGE {
  if (a.has("didn't see|never saw|what (?:spike|road|cruiser)|no idea")) return lie("You looked right at it. We have it on the dash camera.");
  return a.sorry || a.panic || a.mistake || a.yes || a.has("wasn't thinking|stupid|no plan") ? admit : plain;
}
}
;
bank["heist"] = {SAY{return "Let's talk about " + f.robbed->name + ". Whose idea was that?";
}
, SAY { return "You walked into " + f.robbed->name + " and walked out with a bag. Talk."; }
, {}, CHIPS { return {"Mine. I needed the money", "I wasn't there", "Your mom's"}; }
, JUDGE {
  if (a.has("wasn't (?:me|there)|not me|didn't|never|no idea|don't know|what robbery|wrong (?:guy|person)") || (a.no && !a.sorry))
    return lie("There are four cameras in there. You looked into every one of them.");
  return a.sorry || a.yes || a.has("mine|needed|broke|my idea|money|bills|rent") ? admit : plain;
}
}
;
bank["bag"] = {SAY{return "How much did you think was in the bag?";
}
, SAY { return "The bag. How much was in it?"; }
, {}, CHIPS { return {"About " + std::string(world->money) + text(f.robbed->amount), "What bag?", "Not enough"}; }
, JUDGE {
  if (a.has("what (?:bag|money)|no bag|no idea|don't know|nothing|didn't take"))
    return lie("The one we took off you. " + text(f.robbed->amount) + " " + world->cashName + ", all of it counted.");
  std::string said = a.said;
  std::erase(said, ',');
  const auto n = pattern::match(said, R"(\d{2,5})");
  return n && std::stoi((*n)[0]) == int(f.robbed->amount) ? honest("Exactly. You counted it.") : plain;
}
}
;
bank["foot"] = {SAY{return "Then you got out and ran. Where were you going on foot?";
}
, SAY { return "Running down the street. What was that?"; }
, SAY { return "Then you got out and ran. Was that the panic too?"; }
, CHIPS { return {"I panicked", "I didn't run", "Cardio"}; }
, JUDGE {
  if (a.has("didn't run|wasn't running|never ran")) return lie("My partner is still out of breath. You ran.");
  return a.sorry || a.yes || a.has("panic|scared|stupid") ? admit : plain;
}
}
;
bank["attitude"] = {SAY{return "You talk to everybody like that, or just the police?";
}
, SAY { return "I'm waiting. What's the problem here?"; }
, {}, CHIPS { return {"Sorry, rough day", "Just the police", "Only pigs"}; }
, JUDGE { return a.sorry || a.has("rough|bad day|stress") ? admit : plain; }
}
;
bank["alone"] = {SAY{return "Was anybody else in on this?";
}
, SAY { return "Anybody else involved? Yes or no."; }
, {}, CHIPS { return {"No, just me", "My co-pilot Ara", "I want a name for yours"}; }
, JUDGE { return a.has("nova|co.?pilot|passenger|friend") ? Judgement{Sense::odd, "Nobody else was in that car. I checked.", ""} : plain; }
}
;
bank["own"] = {SAY{return "Last chance. Are you going to own what you did today?";
}
, SAY { return "Own it or don't. Which one is it?"; }
, SAY { return "Last one. Do you understand why this was dangerous?"; }
, CHIPS { return {"Yes. I did it, and I'm sorry", "No, I did nothing wrong", "Prove it"}; }
, JUDGE {
  if (a.no || a.has("prove|nothing wrong|innocent|didn't do")) return {Sense::deny, "Two cruisers and a dash camera say different.", ""};
  return a.yes || a.sorry || a.panic || a.mistake || a.has("i did|i own|i do|my fault") ? Judgement{Sense::confess, "There it is. That wasn't so hard.", ""} : vague;
}
}
;
return bank;
}
#undef SAY
#undef CHIPS
#undef JUDGE
const Question& questionOn(const std::string& topic) {
  static const auto bank = bankOf();
  return bank.at(topic);
}

// ---- Reactions --------------------------------------------------------------
// The note tells the model what just happened. The lines are for when it is
// unavailable or writes something that does not fit. They take turns.
struct Reaction {
  const char* note;
  std::vector<std::string> lines;
};
static const std::map<std::string, Reaction>& reactions() {
  static const std::map<std::string, Reaction> all{
      {"strike1",
       {"an insult, the first one. Cold, not shouting. Warn them once",
        {"Excuse me? Say that to my face again and see how this goes. That's one.", "Wow. Okay. You get exactly one of those for free.",
         "Careful. I was having a decent day until you opened your mouth."}}},
      {"strike2",
       {"a second insult. Patience almost gone. One more and it's handcuffs",
        {"That's two. One more and you're wearing handcuffs.", "Strike two. You do not want to find out what three looks like.",
         "Keep going. The cuffs are right here on my belt."}}},
      {"curse",
       {"swearing, but not at the officer. Dry remark about the language",
        {"Watch the language. I'm standing right here.", "Colorful. Try it again without the swearing.", "I've heard worse, but not from somebody in your position."}}},
      {"panic",
       {"fear, not bad intent. Believe them and calm them down, kindly",
        {"Okay. Breathe. Nobody's in trouble for being nervous.", "I can see you're shaken up. Take a second.", "Easy. I'd rather hear that than a story."}}},
      {"mistake",
       {"an honest mistake, not bad intent. Believe them and be kind about it",
        {"I believe you. It creeps up on people in a car like that.", "Alright. A mistake is a mistake, I can tell the difference.",
         "Okay. You didn't mean it, and I can hear that."}}},
      {"truth", {"the driver taking back a lie. Respect that", {"Thank you. That's all I wanted to hear.", "Good. Now we're getting somewhere."}}},
      {"sorry", {"an apology. Warm up a little", {"Alright. I appreciate that.", "Good. That's how this goes easier.", "Okay. We can work with that."}}},
      {"polite", {"a polite answer. Stay professional", {"Alright, thank you.", "Okay. Fair enough.", "Good. Keep it like that."}}},
      {"admit",
       {"an honest admission. Give them some credit", {"Honest. I don't get a lot of that.", "At least you're not lying to me.", "Okay. I respect that more than a story."}}},
      {"plain", {"an ordinary answer. Acknowledge it in a few dry words", {"Uh huh. I'm writing that down.", "Okay. Moving on.", "Alright. Let's keep going."}}},
      {"vague", {"not really an answer. Point that out", {"That's not an answer.", "You're dancing around it.", "Try that again, with an actual answer."}}},
      {"silent", {"no answer at all, just staring. Point that out", {"Nothing? The silent treatment, then.", "I've got all day. You don't.", "Cat got your tongue."}}},
      {"refuse",
       {"a refusal to answer. That's their right, but it doesn't help them",
        {"That's your right. It also goes in my notes.", "You can do that. It just makes me curious.", "Suit yourself. I'm still asking."}}},
      {"asks", {"a question for the officer. Answer it plainly from the case", {"I ask the questions here.", "We'll get to that.", "You know why we're talking."}}},
  };
  return all;
}
static std::string pick(const std::string& key, const std::vector<std::string>& list) {
  static std::map<std::string, size_t> turns;
  return list[turns[key]++ % list.size()];
}
// What the officer says back to an insult depends on the insult.
std::string comeback(const std::string& said, int count, bool isThreat) {
  static const std::vector<std::pair<const char*, std::vector<std::string>>> comebacks{
      {R"(\bpigs?\b|bacon)", {"Pig. Haven't heard that one since breakfast.", "Oink. Very original."}},
      {"donuts?|doughnuts?", {"Donut jokes. My kid tells better ones."}},
      {"your (?:mom|mama|momma|mother|wife|daddy)", {"Leave my family out of it.", "You want to bring my family into this? Bad idea."}},
      {"shut (?:the |up|your)", {"No, see, I'm the one who gets to talk.", "I'll stop talking when I have my answers."}},
      {"suck|kiss my|eat (?:shit|a|my)|dick", {"Keep it in your pants.", "That's a no from me, and from the body camera."}},
      {"real job|rent a cop", {"This is the job. Right now the job is you."}},
      {"hate (?:you|cops|the police)|acab", {"You don't have to like me. You have to answer me."}},
      {"fat|ugly", {"And yet you're the one sitting there sweating."}},
      {"idiots?|morons?|stupid|dumb|clown|loser|fool", {"One of us got caught today, and it wasn't me.", "Says the one getting questioned by the police."}},
      {"bitch|ass ?hole|bastard|prick", {"My mother calls me worse, and she likes me.", "I've been called that by better people."}},
      {"fuck|f[*#@-]|screw|piss off|go to hell|get (?:lost|bent)",
       {"Wow. You kiss your mother with that mouth?", "That's a bold thing to say to somebody with a badge.", "I get that a lot. Usually right before somebody's day gets worse."}},
  };
  std::vector<std::string> set{"Did you just threaten a police officer? On camera?"};
  if (!isThreat) {
    const std::string low = util::lower(said);
    const auto* fitting = util::find(comebacks, [&](auto& c) { return pattern::has(low, c.first); });
    set = fitting ? fitting->second : util::map(reactions().at("strike1").lines, [](auto& l) { return pattern::replace(l, R"( That's one\.$)", ""); });
  }
  const std::string tally = isThreat || count > 2 ? ""
                            : count == 2          ? pick("two", {"That's two. One more and you're in handcuffs.", "Strike two. The next one comes with handcuffs."})
                                                  : pick("one", {"That's one.", "You get one of those. That was it.", "That's strike one."});
  return trimmed(pick("back:" + set[0], set) + " " + tally);
}
// Straight answers to the questions drivers actually ask.
static std::string explain(const Reply& a, const Facts& f) {
  if (a.has("(?:free to|can i|may i|let me) (?:go|leave)")) return "Not yet. We're not finished.";
  if (a.has("arrest")) return f.cell ? "You're in an interrogation room. Take a guess." : "That depends on the next couple of minutes.";
  if (a.has(R"(\b(?:phone|call)\b)")) return f.cell ? "You get one call, when we're finished." : "You can call whoever you like after this.";
  if (a.has(R"(\b(?:water|drink|bathroom|toilet|pee|smoke|cigarette|food|eat)\b)")) return "When we're finished. The faster you talk, the faster that happens.";
  if (a.has(R"(\b(?:cuffs?|handcuffs)\b)") && f.cell) return "The cuffs stay on until I'm done.";
  if (a.has("your name|badge|who are you")) return std::string(region == Region::uk ? "PC Reyes" : "Officer Reyes") + ", badge 2217. Write it down if you like.";
  if (f.crash && a.has(R"(\b(?:other (?:car|driver|guy)|they|them|anyone|anybody|everyone)\b.*\b(?:ok\w*|alright|fine|hurt)\b)"))
    return f.crash->hurt ? "They're hurt. The paramedics are looking after them." : "Everybody's on their feet. You got lucky today.";
  if (a.has(R"(^(?:what|why|for what|how come|did i)\b)") && a.has(R"(\b(?:stop\w*|pull\w*|do|did|wrong|problem|about|here|for|want)\b)")) {
    if (f.chased) return std::string("Because you ran from two ") + (f.water ? "police boats" : "cruisers") + " for " + text(f.seconds) + " seconds.";
    if (f.crash)
      return f.crash->police ? "Because you drove into a police car."
             : f.crash->car  ? "Because you drove into somebody."
                             : "Because you put your car into the kerb at " + text(f.crash->impact) + ".";
    return f.mph ? "Because you did " + text(f.mph) + " in " + an(f.limit) + "." : "Nothing yet. It's a random check, and your number came up.";
  }
  return "";
}
std::string brief(const std::string& line, int sentences) {
  std::string out;
  for (auto& part : pattern::every(line, R"([^.!?]+[.!?]+["']?)")) {
    out += part[0];
    if (!pattern::has(part[0], R"(\?["']?$)") && words(out) > 3 && --sentences <= 0) break;
  }
  return trimmed(out);
}
static bool sayable(const std::string& line) { return line.size() >= 6 && line.size() <= 170 && !pattern::has(line, R"(\?\s*$)"); }
bool fits(const std::string& line, const std::string& mood, const std::string& said, bool chased) {
  if (!sayable(line)) return false;
  const std::string low = util::lower(line), heard = util::lower(said);
  if (pattern::has(low, R"(\b(?:driver|reyes|note|notes say|options?|the case)\b|[\[\]<>{}])")) return false;
  const auto bare = [](const std::string& t) { return trimmed(pattern::replaceAll(t, "[^a-z' ]", "")); };
  if (said.size() > 5 && bare(low).starts_with(bare(heard).substr(0, 24))) return false;
  if (pattern::has(line, R"(\d)") && mood != "asks") return false;
  // Believing somebody and blaming them do not go together.
  if ((mood == "panic" || mood == "mistake") && pattern::has(low, R"(\b(?:on you|your (?:own )?(?:fault|problem)|excuses?|not me|should have|should've|know better|lie|lying)\b)"))
    return false;
  // Details that come from the examples in the prompt, not from this driver.
  for (auto& word : pattern::every(low, R"(\b(?:nurse|pizza|gym|fries|girlfriend|shift|dad|boss|hospital|gift)\b)"))
    if (heard.find(word[0]) == std::string::npos) return false;
  // No accusing somebody of a chase that never happened.
  if (!chased && pattern::has(low, R"(\b(?:ran|running|floored|racing|chase\w*|fled)\b)")) return false;
  // Only strikes may threaten, and nothing may promise how the stop ends.
  if (pattern::has(low, R"(\b(?:free to go|good to go|all set|we're done|let you go|you can go|drive safe|have a (?:nice|good))\b)")) return false;
  return mood.starts_with("strike") || !pattern::has(low, R"(\b(?:tickets?|arrest\w*|jail|cuffs|handcuffs|station|warning)\b)");
}
bool closes(const std::string& action, const std::string& line) {
  if (!sayable(line)) return false;
  const std::string low = util::lower(line);
  if (pattern::has(low, R"(\b(?:write|note) (?:it|this|that|the ticket|a ticket)\b|^fuck|\b(?:driver|reyes|note)\b|[\[\]<>{}])")) return false;
  return action == "write_ticket" ? pattern::has(low, R"(\bticket|fine\b)") && !pattern::has(low, R"(\b(?:warning|free to go|let you go)\b)")
                                  : !pattern::has(low, R"(\b(?:tickets?|fined?|arrest\w*|jail|cuffs|station|lie|lies|lying|liar)\b)");
}

// ---- The conversation -------------------------------------------------------
Interview::Interview(Facts known, Place where) : facts(std::move(known)), place(where) {
  Facts& f = facts;
  f.seen = !f.record.starts_with("first stop");
  f.tactic = f.dodged.empty() ? "" : f.dodged[0];
  f.cell = place == Place::cell;
  // Somebody who was shaken or sincere at the window still is at the station.
  sincere = f.tone == "gentle" ? 1 : 0;
  const auto add = [&](bool when, std::initializer_list<const char*> topics) {
    if (when) util::append(plan, topics);
  };
  if (f.cell) {
    add(!!f.robbed, {"heist", "bag"});
    add(!!f.crash, {"crash"});
    add(f.chased, {"run"});
    add(!f.chased && !f.robbed, {"attitude"});
    add(!f.tactic.empty(), {"dodge"});
    add(f.onFoot, {"foot"});
    add(!f.robbed, {"trip"});
    add(true, {"work", "record", "alone", "own"});
  } else if (f.robbed)
    add(true, {"heist", "bag", "record"});
  else if (f.crash && !f.chased)
    add(true, {"hurt", "crash", "trip", "record"});
  else if (f.chased)
    add(true, {"run", "trip", "record"});
  else if (f.mph)
    add(true, {"hurry", "speed", "trip", "record"});
  else
    add(true, {"anything", "trip", "car", "record"});
}
std::string Interview::summary() const {
  return std::string(facts.cell ? "Interrogation room at the station, driver in handcuffs. " : "Roadside, at the driver's window. ") + "Stopped for: " + facts.reason + "." +
         (facts.chased ? " Ran from the police for " + text(facts.seconds) + " seconds." : "") + (facts.onFoot ? " Then ran on foot." : "");
}
std::string Interview::next() {
  topic.clear();
  pressed = 0;
  if (plan.empty()) return "";
  topic = plan.front();
  plan.pop_front();
  asked.push_back(topic);
  const Question& q = questionOn(topic);
  return (gentle() && q.soft ? q.soft : q.ask)(facts);
}
// Panicking for a short while is not the same as running from the police.
bool Interview::mercy() const { return gentle() && !facts.robbed && !facts.onFoot && facts.seconds <= 45; }
std::vector<std::string> Interview::chips() const { return topic.empty() ? std::vector<std::string>() : questionOn(topic).chips(facts); }
std::string Interview::open() {
  const Facts& f = facts;
  const std::string first = next();
  if (f.cell)
    return (f.robbed   ? "Take a seat. You're going to like this chair, you'll be in it a while. "
            : gentle() ? "Have a seat. You're okay. I just need to understand what happened. "
            : f.chased ? "Take a seat. We'll go through it from the beginning. "
                       : "You had a lot to say out there. Now you get to say it on tape. ") +
           first;
  if (f.robbed) return "Drop the bag! Hands where I can see them! " + first;
  if (f.chased) return (f.seconds < 15 ? "Okay. You stopped, that's good. " : "Hands where I can see them! ") + first;
  if (f.crash) return (f.crash->impact > 30 ? "Turn the engine off for me. That was a big one. " : "Engine off for me, please. ") + first;
  const std::string hello = f.hour < 5 || f.hour >= 18 ? "Evening. " : f.hour < 12 ? "Morning. " : "Afternoon. ";
  return hello + (f.mph ? text(f.mph) + " in " + an(f.limit) + ". " : "Just a routine check. ") + first;
}
Interview::Beat Interview::hear(const std::string& raw, const std::string& tone) {
  Beat beat;
  Reply& a = beat.a = read(raw);
  const Facts& f = facts;
  const Question& q = questionOn(topic);
  count++;
  if (tone == "panic" && a.unclear())
    a.panic = true;
  else if (tone == "mistake" && a.unclear())
    a.mistake = true;
  const bool meant = !a.panic && !a.mistake && !a.sorry;
  const Judgement result = a.silent || a.lawyer || a.refuse ? vague : q.judge(a, f);
  const auto is = [&](std::initializer_list<Sense> list) { return util::has(list, result.sense); };
  auto strike = [&] {
    strikes++;
    beat.mood = strikes > 1 ? "strike2" : "strike1";
    if (strikes >= 3) beat.ending = "strikes";
  };
  if (a.rude) {
    insults++;
    strike();
    // Being rude earns more questions, not fewer.
    if (strikes == 1 && topic != "own" && !util::has(asked, std::string("attitude")) && !util::has(plan, std::string("attitude"))) plan.push_front("attitude");
    if (a.threat) beat.ending = "strikes";
  } else if (a.curse && meant && !is({Sense::truth, Sense::admit, Sense::confess}) && ++curses % 3 == 0)
    strike();
  else if (a.lawyer)
    beat.mood = "refuse";
  else if (a.silent)
    beat.mood = "silent";
  else if (a.refuse)
    beat.mood = "refuse";
  else if (is({Sense::lie}))
    beat.mood = "caught";
  else if (a.truth && lies)
    lies--, beat.mood = "truth";
  else if (f.robbed && !meant)
    beat.mood = a.sorry ? "sorry" : "admit";
  else if (a.panic)
    beat.mood = "panic";
  else if (a.mistake)
    beat.mood = "mistake";
  else if (a.curse && meant)
    beat.mood = "curse";
  else if (a.sorry)
    beat.mood = "sorry";
  else if (a.asks && !is({Sense::truth}) && result.line.empty())
    beat.mood = "asks";
  else if (is({Sense::vague}))
    beat.mood = "vague";
  else if (is({Sense::admit}))
    beat.mood = "admit";
  else if (a.polite)
    beat.mood = "polite";

  if (beat.mood.starts_with("strike"))
    beat.line = comeback(a.said, strikes, a.threat);
  else if (beat.mood == "asks")
    beat.line = explain(a, f);
  if (a.sorry && strikes && !apologised) apologised = true, strikes--;
  if (!a.rude && !is({Sense::lie}) && (!meant || is({Sense::admit}))) sincere++;
  // A lie is still a lie when it comes with an insult.
  if (is({Sense::lie})) {
    lies++;
    if (!a.rude) beat.line = result.line;
    beat.evidence = result.line;
  } else if (!result.line.empty() && !a.rude)
    beat.line = result.line;
  if (is({Sense::truth, Sense::admit, Sense::confess}) || (!a.rude && is({Sense::plain}) && !meant)) honesty++;
  if (is({Sense::confess})) confessed = true;
  if (is({Sense::deny})) denied = true;
  if (q.lookup && is({Sense::lie, Sense::truth})) beat.lookup = true;

  // Lawyers end an interrogation. At the roadside there is nothing to end.
  if (a.lawyer && f.cell) beat.ending = "lawyer";
  if (beat.ending.empty()) follow(beat, result);
  if (beat.ending.empty()) settle(beat);
  beat.note = note(beat);
  if (reactions().count(beat.mood)) beat.lines = reactions().at(beat.mood).lines;
  return beat;
}
// Press for a real answer, dig into something odd, or go to the next topic.
void Interview::follow(Beat& beat, const Judgement& result) {
  const Reply& a = beat.a;
  const bool open = result.sense == Sense::vague || ((beat.mood == "asks" || a.rude) && result.sense == Sense::plain);
  if (open && pressed < (facts.cell ? 2 : 1)) {
    pressed++;
    beat.again = true;
    beat.next = questionOn(topic).press(facts);
    return;
  }
  // Words can fail somebody who is scared.
  if (open && !gentle() && (a.silent || a.refuse || result.sense == Sense::vague)) refusals++;
  if (!result.follow.empty()) plan.push_front(result.follow);
  beat.next = next();
}
void Interview::settle(Beat& beat) {
  const Facts& f = facts;
  if (f.cell) {
    if (beat.next.empty()) beat.ending = "verdict";
    return;
  }
  // A long run ends in handcuffs, unless it was plain panic and the driver is
  // honest about it. A short one does when the driver makes it worse.
  if (f.robbed) {
    if (count >= 2) beat.ending = "robbery";
  } else if (f.longRun && !mercy() && count >= 2)
    beat.ending = "pursuit";
  else if (f.chased && (insults > 1 || lies > 1))
    beat.ending = "pursuit";
  else if (lies >= 3)
    beat.ending = "lies";
  else if (beat.next.empty() || (honesty >= 3 && !insults && !lies))
    beat.ending = "decide";
}
std::string Interview::note(const Beat& beat) const {
  if (beat.mood == "caught") return "a lie";
  const bool kind = gentle() && beat.mood != "panic" && beat.mood != "mistake" && beat.mood != "truth";
  return std::string("That was ") + reactions().at(beat.mood).note + "." + (kind ? " They have been honest and a little shaken, so be kind." : "");
}
std::string Interview::fallback(const Beat& beat) { return beat.lines.empty() ? "" : pick(beat.mood, beat.lines); }
// What the officer may do at the window, from how the talk went.
std::vector<std::string> Interview::options() const {
  if ((insults && !apologised) || lies || refusals > 1 || facts.longRun) return {"write_ticket"};
  if (facts.chased || insults || facts.crash || facts.mph) return {"give_warning"};
  return {"let_go", "give_warning"};
}
// Only where it was not wildly over the limit.
bool Interview::forgives() const { return gentle() && facts.mph && !facts.chased && facts.mph - facts.limit <= 30; }
// What the officer says at the end to somebody who was sincere.
std::string Interview::kindly() const {
  if (!gentle()) return "";
  if (facts.longRun) return "I believe you panicked. You still have to stop for us, so it's a ticket and nothing worse.";
  if (facts.crash) return "I can see it was an accident. The fine stands, but that's the end of it. Get that car to a garage.";
  if (forgives()) return "You didn't mean it, and you were straight with me. I'm taking the fine back. Watch the signs.";
  return "I don't think you meant any harm. This one's a warning. Take it easy out there.";
}
std::string Interview::charge() const {
  if (!insults && !lies && facts.longRun) return "Failure to stop";
  return insults && !apologised ? "Disrespecting an officer" : lies ? "Lying to an officer" : "Refusing to cooperate";
}
// Every arrest ends in a cell. Owning up keeps it to one night. A robbery, lies,
// insults and showing no remorse each make it longer.
int Interview::sentence(bool quick) const {
  const int base = 1 + (facts.robbed ? (facts.robbed->amount >= 1000 ? 3 : 2) : 0);
  if (quick) return base;
  const int extra = std::min(2, lies) + std::min(2, insults) + (denied ? 1 : 0);
  return std::max(1, std::min(7, base + extra - (confessed && !lies ? 1 : 0)));
}
// What goes to court with them.
std::string Interview::summons() const {
  const Bill bill = verdict();
  if (!bill.amount && bill.nights <= 2)
    return std::string(confessed ? "You were straight with me, and I'll write that down. " : "That's everything I need. ") + "The court sees you in the morning.";
  std::string bad;
  for (auto& [is, what] : {std::pair{lies > 0, "the lies"}, std::pair{insults > 0, "the insults"}, std::pair{denied, "no remorse"}})
    if (is) bad += (bad.empty() ? ", " : " and ") + std::string(what);
  return "All of this goes to the judge" + (bad.empty() ? "" : bad + " included") + ". The court sees you in the morning.";
}
// The bill after an interrogation, itemised so the player knows why.
Interview::Bill Interview::verdict() const {
  std::string items;
  double sum = 0;
  const auto add = [&](const std::string& what, double cost) {
    sum += cost;
    if (cost > 0) items += (items.empty() ? "" : ", ") + what;
  };
  if (lies) add(text(lies) + (lies > 1 ? " lies" : " lie"), 25 * lies);
  if (insults) add(text(insults) + (insults > 1 ? " insults" : " insult"), 30 * insults);
  if (denied) add("no remorse", 25);
  if (confessed && apologised && insults) add("apology", -30);
  Bill bill{util::clamp(sum, 0, 150), sentence(), ""};
  const std::string cell = nightsIn(bill.nights);
  if (!bill.amount)
    bill.say = confessed ? std::string(gentle() && facts.chased ? "You panicked, and you told me the truth about it. " : "You owned it and you were straight with me. ") +
                               "That counts. " + cell + " in a cell, then you go home."
                         : "That's everything I need. " + cell + " in a cell. Think about it in there.";
  else {
    items[0] = char(std::toupper(items[0]));
    bill.say = "Here's how it adds up. " + items + ". That's " + text(bill.amount) + " " + world->cashName + " and " + util::lower(cell) + " in a cell.";
  }
  return bill;
}

namespace endings {
std::string arrest(const std::string& why, bool onFoot) {
  const std::string line = why == "robbery"   ? "Save the rest for the station. Step out of the car. You're under arrest for robbery."
                           : why == "strikes" ? "That's it, we're done here. Step out of the car. You're under arrest."
                           : why == "pursuit" ? "Yeah, we're not doing this on the street. Step out of the car. You're under arrest."
                           : why == "lies"    ? "That's the third story in five minutes. Step out of the car. You're under arrest."
                                              : "That's not a ticket any more, that's a career. Step out of the car. You're under arrest.";
  // Already out of the car.
  return onFoot ? pattern::replace(line, R"(Step out of the car\.)", "Turn around, hands behind your back.") : line;
}
std::string decide(const std::string& action) {
  return action == "write_ticket"   ? "I gave you every chance to make this easy. That's an extra ticket."
         : action == "give_warning" ? "Alright. I'm letting you off with a warning. Watch the speed signs."
                                    : "Okay, that's all I needed. Drive safe.";
}
std::string rights() {
  return region == Region::uk ? "You do not have to say anything. You can ask for a solicitor at the station."
                              : "You have the right to remain silent. Anything you say can and will be used against you. You have the right to an attorney.";
}
const char *crash = "Alright. The fine stands, and you can go. Get that car to a garage.", *lawyer = "And there it is. Interview's over. Your lawyer can find you in a cell.",
           *counsel = "And there it is. Interview's over. Your lawyer meets you in court.",
           *courtStrikes = "We're done! You can try that on the judge. Every word of it is in the file.",
           *cellStrikes = "We're done! Put this one in a cell. Every word of that is going on the bill.";
}
