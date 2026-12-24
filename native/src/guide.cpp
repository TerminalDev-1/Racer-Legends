// The guide that H opens, from index.html. The keys are those of this version.
#include "guide.hpp"
#include "world.hpp"

static const char* const INK = "#14191c";
struct Page {
  const char *title, *text; // $ is the money of this country
};
static const Page pages[] = {
    {"Keys",
     "W drive · S or ↓ brake, hold to reverse · A/D steer · G phone · E get in/out · F exit · V camera · Drag to look · Esc or P pause · M sound · R back to the start · "
     "F11 whole screen · On foot: W/↑ forward, S/↓ back, you run by yourself outdoors, A/D or ←/→ turn the camera, F use, Space jump, Q punch, X rob"},
    {"Events",
     "The rings on the road and the dots on your map · Stop on one and press F to see what there is to do, different in every life · Races, hot laps, taxi fares, "
     "deliveries, crates, cargo, stolen-to-order cars, a strongman and a rollercoaster · Medals pay once in full, less after that · R starts over, Backspace leaves · "
     "Events on your phone lists them all and drives you there"},
    {"City Chase", "Five places in the south help you get away: new bodywork, a jammer, new plates, race fuel and a crowd to vanish in"},
    {"Flying",
     "Ask Ara to take you to the airport. F exits the car. Walk to desk 01, press F and buy a ticket for $50. Walk to Gate A1 and press F to board. Travel is suspended "
     "during police activity."},
    {"City life", "G opens the phone · Pick a shift in Jobs · F enters a storefront or works at the counter · Match three requests to earn your pay"},
    {"Ara",
     "B switches the microphone on, then just ask: Take me to the airport · Find me a job · Take that job · How far is it · Where are we · Ara drives, keeps you posted and "
     "speaks up with ideas by herself · Say yes or tap the button to take one · N opens the chat"},
    {"Home",
     "Your house in Elmwood, on Kingston's east side · Buy bigger ones in Homes on your phone · Say take me home · Sleep, change your jacket, watch TV, use your computer at "
     "the desk"},
    {"Robbery",
     "X robs the register at any counter · At Crown Jewelers, X smashes a display case · 60 seconds before jewellery dispatch, sprint after four cases, E gets you to your "
     "car · Lose the police to keep the bag"},
    {"Police",
     "Every road has its own limit, on the signs and next to your speed: 70 on the motorway, 20 in Old Town · At or under it nobody stops you · Over it for four seconds "
     "costs $25, or $60 from 30 over · A stop sign costs $30 and a red light $40 · Tickets come with a date in court: go, or a warrant goes out · Pull over and an officer "
     "questions you: talk, type or pick an answer · They check what you say and hear how you say it: an honest mistake or panic gets you a warning · Insult them three "
     "times and you get handcuffed · Ignore them and they chase you with spikes, roadblocks and rams · A long chase ends in the interrogation room, then in a cell until "
     "you served your nights or post bail · Get 170 m away to lose them"},
    {"Police mode",
     "Pick Police in the start menu · Amber arrows are speeding, red ones are wanted · Z picks the next one · Q turns the siren on: everybody makes way, you cannot "
     "crash, and whoever you get behind pulls over · Some run: stay close or push them and they give up · F gets you out, walk up to the driver · 1 checks the "
     "licence, 2 writes a ticket, 3 sends them to court, 4 is a warning, 5 an arrest · Hold W to sprint after anybody who runs, F for the handcuffs, then walk them to "
     "your car"},
    {"Crashes",
     "Hitting another car dents both and costs $40, a police car $80 · Stay at the scene and talk to the officer · Driving off starts a chase · Damage slows you down and "
     "pulls the steering to one side · Stop at the Garage for a repair"},
    {"Queue", "Boost, then turn right, then accelerate to 140 · Then take the next left · What's next? · Skip this · Remove the last command · Clear the queue"},
    {"Change plans", "Oh, actually turn right · Make that 65 · Go faster · Slow down by 10 · How fast are we going?"},
    {"Weather", "T changes time · Y changes weather · Make it rain · Clear skies · Cloudy · Fog · Thunderstorm · Sunrise · Day · Sunset · Night"},
    {"On foot", "Walk out and open your phone to get to the garage · Walk there · How far is it · Run there · First person · Third person"},
    {"Drive", "Turn right · Turn left · Speed up to about 40 miles per hour · Top speed · Hold speed · Stop · Get out"},
    {"Explore", "Walk · Walk 15 steps · Take five steps back · Run · Stop · Get in"},
    {"Directions", "Go to garage and then get out · Drive to that stop and park next to that building on the right · Park by that building, then answer “left” or “right”"},
    {"GPS", "Open GPS and drive to the city center · Take me to the airport · Close GPS · Cancel route"},
    {"Cars", "C opens your cars · Take me to the dealership · F beside a car to paint it, buy it or drive it away"},
    {"Look", "Look left · Turn right 45 degrees · Turn around · Look up · Look down · Look forward · Look at the car · Look at the sea"},
    {"View", "First person · Third person · Daytime · Sunset · Night · Lights on · Lights off · Horn"},
    {"Controls", "Pause · Resume · Restart · Mute · Sound on · Microphone off"},
};
constexpr double LEAD = 23;
void Guide::draw(double dt) {
  if (!open) return void(shown = seen = 0);
  shown = std::min(1., shown + dt * 5);
  const double w = std::min(660., screen.w * 0.92), wide = w - 40, tall = std::min(screen.h * 0.86, 900.), text = wide - 36 - 14, view = tall - 145;
  struct Line {
    double y;
    std::string text;
    bool title;
  };
  std::vector<Line> lines;
  Canvas ruler(1, 1);
  ruler.font = "600 15.5px Barlow";
  double at = 16;
  for (auto& p : pages) {
    lines.push_back({at + 20, p.title, true});
    at += 26;
    std::string words;
    for (const char* c = p.text; *c; c++) *c == '$' ? void(words += world->money) : words.push_back(*c);
    for (auto& l : wrapText(ruler, words, text)) lines.push_back({at + 16.5, l, false}), at += LEAD;
    at += 14;
  }
  most = std::max(0., at + 4 - view);
  down = util::clamp(down, 0, most);
  seen += (down - seen) * (1 - std::exp(-18 * dt));
  if (std::abs(down - seen) < 0.4) seen = down;
  slab.w = w, slab.h = tall;
  const std::string size = T::fixed(w) + "x" + T::fixed(tall);
  slab.draw(size, [&](Canvas& c) {
    box(c, 0, 0, w, tall, 16, slabPaint(0, tall), slabLift);
    c.font = "700 38px \"Barlow Condensed\"";
    c.fillStyle = INK;
    c.fillText("How to play", 24, 50);
  });
  well.w = wide, well.h = view;
  well.draw(size + "@" + T::fixed(seen, 1), [&](Canvas& c) {
    box(c, 0, 0, wide, view, 12, "#dce3e7", wellSink);
    c.save();
    c.beginPath();
    c.roundRect(0, 2, wide, view - 4, 11);
    c.clip();
    c.fillStyle = INK;
    for (auto& l : lines) {
      const double v = l.y - seen;
      if (v < -10 || v > view + 24) continue;
      c.font = l.title ? "700 21px \"Barlow Condensed\"" : "600 15.5px Barlow";
      c.fillText(l.text, 18, v);
    }
    if (most) {
      const double thumb = std::max(40., view * view / (view + most)), v = 6 + (view - 12 - thumb) * seen / most;
      box(c, wide - 13, v, 7, thumb, 3.5, "#8d9aa1");
    }
    c.restore();
  });
  button.w = wide;
  button.draw(size, [&](Canvas& c) {
    box(c, 0, 0, wide, 41, 9, vertical(0, 41, {{0, signs.lit}, {0.65, signs.sign}}), mainLift());
    c.font = "700 16px Barlow";
    const double word = c.measureText("Close"), cap = 14 + 22, from = (wide - word - 10 - cap) / 2;
    c.fillStyle = "#ffffff";
    c.fillText("Close", from, 26);
    keycap(c, from + word + 10, 9, "Esc", true);
  });
  x = (screen.w - w) / 2, y = (screen.h - tall) / 2;
  slab.show(x, y, shown);
  well.show(x + 20, y + 66, shown);
  button.show(x + 20, y + tall - 63, shown);
}
void Guide::wheel(double by) { down = util::clamp(down - by * 90, 0, most); }
bool Guide::click(double px, double py) {
  if (!open || px < x || py < y || px > x + slab.w || py > y + slab.h) return false;
  if (py > y + slab.h - 66) toggle(false);
  return true;
}
bool Guide::key(Key k) {
  if (!open) return false;
  if (k == Key::Escape || k == Key::H || k == Key::Enter)
    toggle(false);
  else if (k == Key::Down || k == Key::S)
    wheel(-1);
  else if (k == Key::Up || k == Key::W)
    wheel(1);
  else if (k == Key::Space)
    wheel(-5);
  return true;
}
