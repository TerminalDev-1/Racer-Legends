#include "commands.hpp"
#include "../engine/pattern.hpp"
#include "navigation.hpp"
#include <map>
using namespace pattern;

static const std::vector<std::string> small{"zero", "one",    "two",    "three",    "four",     "five",    "six",     "seven",     "eight",    "nine",
                                            "ten",  "eleven", "twelve", "thirteen", "fourteen", "fifteen", "sixteen", "seventeen", "eighteen", "nineteen"},
    tens{"zero", "ten", "twenty", "thirty", "forty", "fifty", "sixty", "seventy", "eighty", "ninety"};
static std::string words(int n) {
  if (n < 20) return small[size_t(n)];
  const int unit = n >= 100 ? 100 : 10;
  const std::string first = n >= 100 ? small[size_t(n / 100)] + " hundred" : tens[size_t(n / 10)];
  return first + (n % unit ? " " + words(n % unit) : "");
}
static const std::map<std::string, int>& numbers() {
  static const auto all = [] {
    std::map<std::string, int> out;
    for (int i = 0; i < 1000; i++) {
      out[words(i)] = i;
      if (i >= 100) out[replace(words(i), "one hundred", "a hundred")] = i;
    }
    return out;
  }();
  return all;
}
static double numberOf(const std::string& text) {
  auto it = numbers().find(text);
  return it == numbers().end() ? UNSET : it->second;
}
static bool digits(const std::string& s) { return !s.empty() && s.find_first_not_of("0123456789") == std::string::npos; }

static const std::vector<std::pair<const char*, std::vector<const char*>>> phrases{
    {"Exit", {"walk out", "walk out of the car", "get out", "get out of the car", "exit", "exit car", "leave the car", "step out"}},
    {"Enter", {"get in", "get back in", "get in the car", "enter car", "return to car", "back to the car"}},
    {"First", {"first person", "driver view", "inside view", "cockpit"}},
    {"Third", {"third person", "outside view", "chase camera"}},
    {"Left", {"look left", "turn left", "face left"}},
    {"Right", {"look right", "turn right", "face right"}},
    {"Around", {"turn around", "look behind", "look back"}},
    {"Forward", {"look forward", "look straight", "face forward", "straight ahead"}},
    {"Up", {"look up"}},
    {"Down", {"look down"}},
    {"Center", {"level view", "look ahead"}},
    {"Car", {"look at the car", "look at car", "find car"}},
    {"Sea", {"look at the ocean", "look at the sea"}},
    {"Walk", {"walk", "walk forward", "move", "move forward", "start walking"}},
    {"Back", {"walk backwards", "walk back", "move backwards", "move back"}},
    {"Run", {"run", "run forward", "start running"}},
    {"Stop", {"stop walking", "stand still", "park", "stop moving", "stop running"}},
    {"Help", {"help", "commands", "show commands", "what can i say"}},
    {"Close", {"close", "hide commands", "close help"}},
    {"Lights", {"lights on", "headlights on"}},
    {"Dark", {"lights off", "headlights off"}},
    {"Dawn", {"sunrise", "dawn"}},
    {"Rain", {"rain", "rainy", "make it rain", "start raining", "rainy weather"}},
    {"Sunny", {"sunny", "clear skies", "clear weather", "stop raining", "stop the storm", "make it sunny", "make it clear"}},
    {"Cloudy", {"cloudy", "overcast", "make it cloudy"}},
    {"Fog", {"fog", "foggy", "make it foggy"}},
    {"Storm", {"storm", "stormy", "thunderstorm", "thunder", "lightning", "start a storm", "make it storm", "stormy weather"}},
    {"Day", {"day", "make it day", "daytime", "day time", "morning"}},
    {"Evening", {"sunset", "evening"}},
    {"Night", {"make it night", "night", "night time"}},
    {"Quiet", {"mute", "sound off"}},
    {"Sound", {"unmute", "sound on"}},
    {"Horn", {"horn", "honk", "beep"}},
    {"Hold", {"hold speed", "cruise", "maintain speed"}},
    {"Restart", {"reset", "start over"}},
};
// Steps, turns by a number of degrees and the phrases above.
static std::optional<Order> explore(const std::string& text) {
  for (auto& [mode, list] : phrases)
    for (const char* phrase : list)
      if (text == phrase) return Order(mode);
  auto count = [](const std::string& value) {
    return value == "a" ? 1. : value == "to" ? 2. : value == "for" ? 4. : digits(value) ? std::stod(value) : numberOf(replace(value, "hundred and ", "hundred "));
  };
  if (const auto turn = match(text, "^(?:turn|look) (left|right) (.+) degrees?$")) {
    const double degrees = count((*turn)[2]);
    if (degrees > 0 && degrees <= 180) {
      Order o((*turn)[1] == "left" ? "Left" : "Right");
      o.degrees = degrees;
      return o;
    }
  }
  if (const auto steps = match(text, "^(?:(move|walk|take|run|go) )?(?:(forward|back|backwards?|left|right) )?(?:for )?(.+?) steps?(?: (forward|back|backwards?|left|right))?$")) {
    const auto& s = *steps;
    std::vector<std::string> parts;
    for (size_t from = 0;;) {
      const size_t to = s[3].find(" thousand", from);
      parts.push_back(s[3].substr(from, to == std::string::npos ? to : to - from));
      if (to == std::string::npos) break;
      from = to + 9;
    }
    double n = UNSET;
    if (parts.size() == 1)
      n = count(parts[0]);
    else if (parts.size() == 2 && count(parts[0]) < 10)
      n = count(parts[0]) * 1000 + (parts[1].empty() ? 0 : count(replace(replace(parts[1], "^ +", ""), "^and ", "")));
    if (n >= 1 && n <= 9999) {
      Order o("Steps");
      o.count = n;
      o.direction = !s[4].empty() ? s[4] : !s[2].empty() ? s[2] : "forward";
      o.run = s[1] == "run";
      return o;
    }
  }
  return std::nullopt;
}

static const char* const speedUnits = " (?:miles (?:per|an) hour|mph|miles)$";
static double spokenNumber(const std::string& value) {
  const std::string text = replace(replace(replace(value, "^(?:about|around|roughly|approximately|like) ", ""), "hundred and ", "hundred "),
                                   "^(one|two) (twenty|thirty|forty|fifty|sixty|seventy|eighty|ninety)", "$1 hundred $2");
  if (digits(text)) return std::stod(text);
  if (const double n = numberOf(text); !std::isnan(n)) return n;
  double out = 0;
  int length = 0;
  for (auto& word : split(text, " ")) {
    const auto it = std::find(small.begin(), small.begin() + 10, word == "oh" ? "zero" : word);
    if (it == small.begin() + 10 || ++length > 3) return UNSET;
    out = out * 10 + double(it - small.begin());
  }
  return length ? out : UNSET;
}
static const std::pair<const char*, const char*> aliases[] = {
    {"Boost", "^(floor it|hit the gas|give it some gas|boost now)$"},
    {"Stop", "^(hit the brakes|come to a stop|full stop|brakes)$"},
    {"Drive", "^(go straight|straight on|keep going|drive straight)$"},
    {"Hold", "^(hold this speed|keep this speed)$"},
    {"QueueStatus", "^(what(?: is|'s) (?:up )?next|what(?: is|'s) in (?:the )?(?:queue|backlog))$"},
    {"SpeedStatus", "^how fast (?:am i|are we) going$"},
    {"ClearQueue", "^(?:cancel|clear|empty) (?:the )?(?:queue|backlog|pending (?:commands|requests))$"},
    {"UndoQueue", "^(?:cancel|remove|drop|undo) (?:the )?last(?: (?:request|one|command|step))?$"},
    {"Skip", "^(?:skip(?: this| ahead| this one)?|do the next one)$"},
};
static Order ask(const char* topic, const std::string& travel = "") {
  Order o("Ask");
  o.topic = topic;
  o.travel = travel;
  return o;
}
static Order target(double mph, bool down) {
  Order o("Target");
  o.mph = mph;
  o.down = down;
  return o;
}
static Order go(const std::string& place, const std::string& travel = "") {
  Order o("Navigate");
  o.destination = place;
  o.travel = travel;
  return o;
}
static Order around(const char* mode, const Order& inside) {
  Order o(mode);
  o.actions = {inside};
  return o;
}
static Order adjust(double delta) {
  Order o("Adjust");
  o.delta = delta;
  return o;
}
static std::string placeCalled(const std::string& text) {
  for (auto& p : places)
    if (util::lower(p.name) == text) return p.name;
  return "";
}
std::optional<Order> command(const std::string& spoken) {
  std::string text = util::lower(spoken);
  text = replaceAll(text, "\\bm p h\\b", "mph");
  text = replaceAll(text, "\\bg p s\\b", "gps");
  text = replaceAll(text, "\\bcentre\\b", "center");
  text = replaceAll(text, "[-.,!?]", " ");
  text = replaceAll(text, "\\bplease\\b", "");
  text = replaceAll(replaceAll(text, "\\s+", " "), "^ | $", "");
  if (text.empty()) return std::nullopt;
  // Corrections apply to the latest instruction, even when two sentences came
  // in as one.
  const std::string clean = replace(text, "^(?:(?:um|uh|oh|well|okay|you know|like|hey|wait|hang on) )+", "");
  if (clean != text) return command(clean);
  if (has(text, "^(?:scratch that|forget that)$")) return "Cancel";
  const auto correction = match(text, "^(?:.* )?(?:actually|scratch that|change of plan|forget that|instead of that|i mean|no instead|no) (.+)$");
  const bool instead = text.size() > 8 && text.ends_with(" instead");
  if (correction || instead) {
    if (const auto action = command(correction ? (*correction)[1] : text.substr(0, text.size() - 8))) return around("Replace", *action);
    return std::nullopt;
  }
  for (auto& [mode, p] : aliases)
    if (has(text, p)) return Order(mode);
  if (has(text, "^(?:accelerate to|speed up to|set (?:the |my )?speed to|cruise at)$")) return ask("speed");
  if (has(text, "^(go faster|faster|slower)$")) return adjust(text == "slower" ? -10 : 10);
  if (const auto relative = match(text, "^(speed up|slow down|increase|decrease) by (.+)$")) {
    const double delta = spokenNumber(replace((*relative)[2], speedUnits, ""));
    if (delta > 0 && delta <= MAX_MPH) return adjust(has((*relative)[1], "down|decrease") ? -delta : delta);
    return std::nullopt;
  }
  if (const double plain = spokenNumber(text); plain <= MAX_MPH) {
    Order o("Number");
    o.mph = plain;
    return o;
  }
  if (has(text, "^(?:where are we (?:going|headed)|how far(?: away)?(?: is it)?|how much further)$")) return "TripStatus";
  if (has(text, "^(?:what time is it|what(?: is|'s) the (?:time|weather))$")) return "Conditions";

  static const std::pair<const char*, const char*> rewrites[] = {
      {"^(?:add|put) (.+?) (?:on|to) (?:my|the) (?:queue|backlog)$", "then $1"},
      {"^(?:add|put) (?:this )?(?:on|to) (?:my|the) (?:queue|backlog) ", "then "},
      {"^(?:turn|steer) (?:to )?(?:my |the )?(right|left) now$", "turn $1"},
      {"^(boost|drive|turn right|turn left) (?=(?:turn |steer |accelerate to |boost$))", "$1 then "},
      {"^(?:at the next (?:intersection|junction|light) )?(?:steer|go|bear|take the|take the next|next|turn to the) (left|right)(?: turn)?$", "turn $1"},
      {"^(?:at the next (?:intersection|junction|light) )turn (left|right)$", "turn $1"},
      {" (?:at the next junction|at the next light)$", ""},
      {"^(?:make that|change it to|set (?:my |the )?speed to|set cruise control to|increase (?:the )?speed to|get up to|take it up to|bring it up to|go up to) ", "accelerate to "},
      {"^(?:slow to|reduce speed to|drop to|bring it down to) ", "down to "},
      {"^(?:add to the queue|add|queue up|queue|up next|afterwards|when you are done|and after that|followed by) ", "then "},
      {"^(?:now |actually |can we |could we |can you |could you |i want to |i would like to |let us |let's )", ""},
      {" (?:instead|from here|on my phone)$", ""},
      {"^(?:pull out|use|bring up) ", "open "},
      {"^(?:get (?:your|my) phone out)", "open phone"},
  };
  std::string phrase = text;
  for (auto& [p, to] : rewrites) phrase = replace(phrase, p, to);
  phrase = replaceAll(phrase, "\\b(?:your|my) (phone|gps|map)\\b", "the $1");
  phrase = replace(phrase, "^let me out", "get out");
  phrase = replace(phrase, "^(open (?:the )?(?:phone|gps|map)) (?:to |and )?(?:get to|guide me to|show me the way to|get directions to|navigate to) ", "$1 and find ");
  phrase = replace(phrase, "^(?:guide me to|get directions to|show me the way to|get to) ", "find ");
  if (phrase != text) return command(phrase);

  if (const auto follow = match(phrase, "^(?:and then|then|and|after that|when we arrive) (.+)$"))
    if (const auto action = command((*follow)[1])) return action->mode == "Then" ? *action : around("Then", *action);
  std::vector<std::string> parts;
  for (auto& part : split(replace(phrase, "^open (?:the )?(?:gps|phone|map) and (?=drive |go |navigate |take )", ""), " (?:and then|then|and after that|after that|followed by) "))
    util::append(parts, split(part,
                              " and (?=(?:steer|boost|brake|hold|slow|cruise|set|make|take|honk|horn|look|close|open|show|use|find|park|pull|turn|stop|get|go|drive|take|"
                              "walk|run|exit|navigate|speed|accelerate|head)\\b)"));
  if (parts.size() > 1) {
    Order all("Sequence");
    for (auto& part : parts) {
      const auto action = command(part);
      if (!action) return std::nullopt;
      if (action->mode == "Sequence")
        util::append(all.actions, action->actions);
      else
        all.actions.push_back(*action);
    }
    return all;
  }
  if (has(text, "^(?:cancel|never mind|no)$")) return "Cancel";
  if (has(text, "^(?:top|full|maximum) speed$")) return target(MAX_MPH, false);
  if (has(text, "^(?:drive|go|navigate|head|take me) to(?: the)?$")) return ask("destination");
  if (has(text, "^(?:turn|take the next turn)$")) return ask("turn");
  auto sided = [](const char* mode, const std::string& side) {
    Order o(mode);
    o.side = side;
    return o;
  };
  if (const auto turn = match(text, "^(?:turn |take (?:a |the next )?|make (?:a )?)(left|right)(?: turn)?(?: at (?:the )?(?:next )?(?:stop|intersection|stop sign))?$"))
    return sided("Turn", (*turn)[1]);
  if (const auto side = match(text, "^(?:(?:on |to )?(?:the |my )?)?(left|right)(?: side)?$")) return sided("Side", (*side)[1]);
  if (text != "stop" && has(text, "^(?:(?:drive to|go to|stop at|take me to|head to) )?(?:that |the |this |the next |next )?stop(?: sign)?$")) return "Landmark";
  if (has(text, "^(?:go|drive|take me) back there$")) return "RepeatPlace";
  if (has(text, "^(?:go|drive|take me) (?:to )?(?:there|that one|that place)$")) return ask("destination");
  if (const auto parking = match(text,
                                 "^(?:park|pull over|drive to|go to|take me to|stop)(?: (?:next to|beside|by|near|at))?(?: (?:that|the|this|a|the next|next))?(?: "
                                 "(building|one|there|here))?(?: (?:on )?(?:the |my )?(left|right)(?: side)?)?$")) {
    const auto& p = *parking;
    if (has(text, "^(park |pull over|park$)") || !p[1].empty() || !p[2].empty()) {
      if (has(text, "^(?:park|park here)$")) return "Stop";
      Order o = sided("Park", p[2]);
      o.building = p[1] == "building";
      return o;
    }
  }
  if (has(text, "^(?:that|the|this) building$")) {
    Order o("Park");
    o.building = true;
    return o;
  }
  if (has(text, "^(?:on foot|walk there|run there|drive there|by car|take me there|get there)$")) {
    Order o("ContinueTrip");
    o.travel = has(text, "drive|car") ? "drive" : has(text, "run") ? "run" : has(text, "walk|foot") ? "walk" : "auto";
    return o;
  }
  if (const auto travel = match(text, "^(walk|run|find) (?:to )?(?:the )?(.+)$"))
    if (const auto place = placeCalled((*travel)[2]); !place.empty()) return go(place, (*travel)[1] == "find" ? "auto" : (*travel)[1]);
  if (has(text, "^(?:walk to|run to|get directions|directions|find)$")) return ask("destination", split(text, " ")[0]);
  if (const auto place = placeCalled(replace(text, "^the ", "")); !place.empty()) return go(place, "auto");
  if (has(text, "^(?:open |show )?(?:the )?(gps|phone|map)$")) return "Phone";
  if (has(text, "^(?:close|hide) (?:the )?(gps|phone|map)$")) return "Hide";
  if (has(text, "^(cancel navigation|cancel route|stop navigation)$")) return "Cancel";
  if (const auto trip = match(text, "^(?:open (?:the )?(?:gps|phone|map) (?:and )?)?(?:drive|go|navigate|take me|head) (?:to )?(?:the )?(.+)$"))
    if (const auto place = placeCalled((*trip)[1] == "downtown" ? "city center" : (*trip)[1]); !place.empty()) return go(place);
  if (const auto order = explore(text)) return order;

  if (has(text, "^(stop|brake)$")) return "Stop";
  if (has(text, "^(boost|accelerate (immediately|now))$")) return "Boost";
  if (has(text, "^(accelerate|speed up|drive|go)$")) return "Drive";
  if (text == "slow down") return "Stop";
  if (text == "play again") return "Restart";
  if (text == "microphone off") return "Off";
  if (text == "pause") return "Pause";
  if (text == "resume") return "Resume";
  if (text == "restart") return "Restart";
  static const char* const prefix = "^(?:(?:go |slow )?down to |go to |set speed to |(?:accelerate|speed up|drive|cruise) (?:to |at )?|to )";
  if (!has(text, prefix) && !has(text, speedUnits)) return std::nullopt;
  const double mph = spokenNumber(replace(replace(text, prefix, ""), speedUnits, ""));
  if (!(mph <= MAX_MPH)) return std::nullopt;
  return target(mph, has(text, "\\bdown\\b"));
}
Paced stepVoice(double speed, const Order& order, double elapsed, double dt, double limit) {
  const bool stop = order.mode == "Stop", boost = order.mode == "Boost";
  const double goal = order.mode == "Target" ? order.mph * KM : stop ? 0 : boost ? MAX_SPEED : limit * KM, delta = goal - speed;
  // Soft braking ramps in, then tapers at the target. Each step ends there at
  // the latest, so the speed never swings around it.
  const double braking = stop ? std::min({30., 6 + elapsed * 22, 5 + speed * 1.25}) : std::min(45., 6 + std::abs(delta) * 1.5);
  const double rate = delta < 0 ? braking : boost ? 32 : order.mode == "Drive" ? 14 : std::max(15., 23 - speed * 0.02);
  const double next = speed + util::sign(delta) * std::min(std::abs(delta), dt * rate);
  return {next, next == goal ? goal == 0 ? "Stopped" : "Cruise" : delta < 0 ? "Brake" : boost ? "Boost" : "Drive"};
}
