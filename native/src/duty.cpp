#include "duty.hpp"
#include "../engine/pattern.hpp"
#include "voices.hpp"
#include "world.hpp"

static const std::map<std::string, std::vector<const char*>> lines{
    {"ticket", {"There goes my weekend.", "Fine. I'll pay it.", "That much? For that?", "Alright, officer. I deserved that."}},
    {"court", {"Court? Seriously?", "I'll see you there, then.", "My lawyer will love this."}},
    {"warn", {"Thank you, officer. It won't happen again.", "Oh, thank God. Drive safe!", "Really? Thanks. I'll slow down."}},
    {"arrest", {"What? You can't be serious!", "Okay, okay! Easy on the arms.", "I want a lawyer."}},
    {"wrong", {"I did nothing wrong. I want your badge number!", "This is ridiculous. You'll hear from me."}},
};
static const char* const actions[] = {"check", "ticket", "court", "warn", "arrest"};

Duty::Duty(T::Scene& scene, const City& town, Traffic& traffic, Ledger& ledger, Sirens& sound, Beat::Setup setup, Hands hands)
    : beat(ledger,
           [&] {
             setup.emit = [this](const std::string& what, const SuspectRef& c) { heard(what, c); };
             return setup;
           }()),
      on(std::move(hands)),
      sound(sound),
      marks(scene, [&traffic](const Car& c) { return traffic.shellOf(c); }),
      map(town),
      root(scene.root) {
  const auto body = arrow();
  for (int i = 0; i < 4; i++) {
    Arrow a{T::Mesh(body, T::MeshStandardMaterial({.roughness = 0.5, .fog = false})),
            // The far side of a block is no reason to lose the arrow.
            T::Mesh(body, T::MeshBasicMaterial({.opacity = 0.26, .transparent = true, .depthWrite = false, .depthTest = false, .fog = false}))};
    a.ghost->renderOrder = 8;
    a.pin->visible = a.ghost->visible = false;
    a.pin->noReflection = a.ghost->noReflection = true;
    scene.add(a.pin), scene.add(a.ghost);
    pins.push_back(std::move(a));
  }
  panel.field = false;
}
int Duty::colorOf(const Suspect& c) { return c.kind == "wanted" || c.fled || c.state == Suspect::State::flee ? RED : AMBER; }
void Duty::heard(const std::string& what, const SuspectRef& c) {
  if (what == "flee" || what == "bail") sound.radio();
  if (what == "door" || what == "arrested") sound.door(c->at());
  if (what == "cuffed") {
    sound.cuffs();
    if (!busy) voices.speak("Alright, alright! You got me.", c->woman ? "stoppedWoman" : "stoppedMan", {.variant = c->n});
  }
}

// ---- At the roadside ---------------------------------------------------------------
void Duty::speak(const std::string& text) {
  panel.line = text;
  voices.speak(text, talking->woman ? "stoppedWoman" : "stoppedMan", {.variant = talking->n});
}
void Duty::begin(const SuspectRef& c) {
  panel.close();
  panel.field = false;
  panel.open = true;
  talking = c;
  busy = false;
  panel.name = c->name;
  panel.place = c->kind == "check" ? "Traffic stop" : Beat::label(*c) + (c->fled ? " · ran from the police" : "");
  panel.answer = [this](const std::string& text) {
    for (size_t i = 0; i < panel.chips.size(); i++)
      if (panel.chips[i] == text) return void(choose(int(i)));
  };
  speak(c->excuse);
  offer();
}
void Duty::offer() {
  const Suspect& c = *talking;
  panel.chips = {c.checked ? "Licence checked" : "Check the licence", "Ticket" + (c.over ? " · " + money(40 + std::max(0, c.over)) : ""), "Send to court", "Let off with a warning",
                 "Arrest"};
  panel.barred = c.checked ? 0 : -1;
  panel.alarm = 4;
}
bool Duty::choose(int i) {
  if (!talking || busy || !beat.canTalk(on.walker())) return false;
  const std::string id = actions[i];
  if (id == "check") {
    if (talking->checked) return true;
    panel.facts = beat.check();
    sound.radio();
    offer();
    return true;
  }
  busy = true;
  const auto v = beat.decide(id);
  if (!v) return false;
  const auto& list = lines.at(v->right || id == "warn" ? id : "wrong");
  on.say(!v->right ? v->why : id == "ticket" ? "Ticket written" : id == "court" ? "Summons served" : id == "warn" ? "Warning given" : "Under arrest");
  speak(list[said++ % list.size()]);
  if (id != "arrest") sound.paper();
  closing = 2.6;
  panel.chips.clear();
  return true;
}

// ---- What the player does ------------------------------------------------------------
void Duty::toggle(bool to) {
  beat.siren = to;
  sound.radio(!to);
  on.say(to ? "Siren on" : "Siren off");
}
void Duty::next() {
  const auto c = beat.next();
  on.say(c ? "Target · " + Beat::label(*c) : "Nobody on the list");
}
bool Duty::act() {
  const Walker* w = on.walker();
  if (!w) return false;
  if (beat.cuff(w)) return true;
  if (beat.canLoad(w)) return beat.load();
  if (beat.runner || distance(w->at(), on.car()) >= 3.6 || beat.canTalk(w)) return false;
  on.board();
  return true;
}
std::string Duty::hint() const {
  const Walker* w = on.walker();
  if (!w) return "";
  if (beat.canCuff(w)) return "Handcuff them";
  if (beat.canLoad(w)) return "Put them in your car";
  return !beat.runner && distance(w->at(), on.car()) < 3.6 && !beat.canTalk(w) ? "Get in" : "";
}
bool Duty::key(Key k) {
  if (k == Key::Q) return toggle(), true;
  if (k == Key::Z) return next(), true;
  return k >= Key::D1 && k <= Key::D5 && panel.open && choose(int(k) - int(Key::D1));
}
bool Duty::hear(const std::string& said) {
  const std::string text = util::lower(said);
  const auto has = [&](const char* p) { return pattern::has(text, p); };
  if (has("\\bsirens?\\b|\\bblue lights?\\b")) return toggle(!has("\\b(?:off|stop|kill|silence)\\b")), true;
  if (has("\\bnext (?:target|suspect|one)\\b")) return next(), true;
  if (!panel.open) return false;
  const int id = has("\\barrest|handcuff|under arrest\\b")               ? 4
                 : has("\\bcourt|judge\\b")                              ? 2
                 : has("\\bticket|fine\\b")                              ? 1
                 : has("\\bwarning|let you (?:go|off)|free to go\\b")    ? 3
                 : has("\\blicen[cs]e|papers|documents|registration\\b") ? 0
                                                                         : -1;
  return id >= 0 && choose(id);
}
bool Duty::click(double x, double y) {
  if (panel.click(x, y)) return true;
  for (int i = 0; i < 2; i++)
    if (visible && !panel.open && x >= keys[i].left && x < keys[i].right && y >= keys[i].top && y < keys[i].bottom) return i ? next() : toggle(), true;
  return false;
}
void Duty::reset() {
  beat.reset();
  talking.reset();
  panel.close();
  panel.field = false;
  closing = 0;
}

// ---- In the street ------------------------------------------------------------
void Duty::cast(double time, bool outdoors) {
  Person* who = nullptr;
  int look = 0;
  if (beat.runner)
    who = &*beat.runner, look = beat.runner->car->look;
  else if (beat.stop && beat.stop->driver)
    who = &*beat.stop->driver, look = beat.stop->look;
  for (auto& [i, p] : people)
    if (!who || i != look) p->draw(nullptr, false, time);
  if (!who) return;
  auto& p = people[look];
  if (!p) p = std::make_unique<Pedestrian>(root, "passenger" + std::to_string(look));
  p->draw(who, outdoors, time);
}
// Everybody who is wanted or running, and whoever the player is after.
std::vector<Sought> Duty::pick(P me) const {
  const auto target = beat.target();
  std::vector<Sought> list;
  auto all = beat.suspects();
  std::stable_sort(all.begin(), all.end(), [&](auto& a, auto& b) { return (a == target) > (b == target); });
  for (auto& c : all) {
    const bool foot = beat.runner && beat.runner->car == c;
    if ((c != target && colorOf(*c) != RED) || (foot ? beat.runner->cuffed : c == beat.stop) || list.size() == 4) continue;
    const bool runs = c->state == Suspect::State::flee;
    const P at = foot ? beat.runner->at() : c->at();
    list.push_back({at, foot ? nullptr : c.get(), colorOf(*c), c == target && (runs || foot),
                    foot                                ? "Running away"
                    : c->state == Suspect::State::yield ? "Pulling over"
                    : c->kind == "wanted"               ? "Wanted"
                    : runs                              ? "Running"
                                                        : "Speeding",
                    distance(at, me)});
  }
  return list;
}
void Duty::update(double dt, double time, const Body& car, double mph, double day, bool outdoors, bool hidden, const T::Camera& cam) {
  Walker* w = on.walker();
  if (outdoors) beat.update(dt, car, mph, time, w);
  cast(time, outdoors);
  // The panel opens by itself when the two of them stand together.
  closing = std::max(0., closing - dt);
  const bool can = outdoors && beat.canTalk(w);
  if (can && talking != beat.stop) {
    begin(beat.stop);
    w->stop();
  }
  if (!can && !closing) talking.reset();
  panel.open = talking && outdoors && (can || closing > 0) && !hidden;
  visible = outdoors && !hidden;
  chosen = visible ? pick(w ? w->at() : P{car.x, car.z}) : std::vector<Sought>();
  marks.update(chosen, time, day, cam.position);
  const auto all = beat.suspects();
  for (size_t i = 0; i < pins.size(); i++) {
    auto& [pin, ghost] = pins[i];
    pin->visible = ghost->visible = false;
    if (i >= all.size() || !outdoors) continue;
    const Suspect& c = *all[i];
    const bool foot = beat.runner && beat.runner->car == all[i], aim = all[i] == beat.target(), red = colorOf(c) == RED;
    const P at = foot ? beat.runner->at() : c.at();
    if ((foot && beat.runner->cuffed) || (w && all[i] == beat.stop && c.range < 11) || util::some(chosen, [&](auto& o) { return distance(o.at, at) < 0.01; })) continue;
    pin->visible = ghost->visible = true;
    const double away = std::hypot(at.x - cam.position.x, at.z - cam.position.z), size = std::max(foot ? 0.4 : 0.85, away / 34) * (aim ? 1.25 : 1),
                 y = (foot ? 2.15 : 2.1) + (aim ? 0.22 * size * (1 + std::sin(time * 4)) : 0);
    for (auto& m : {pin, ghost}) {
      m->position.set(at.x, y, at.z);
      m->scale.set(size, size, size);
      m->rotation.y = std::atan2(cam.position.x - at.x, cam.position.z - at.z);
      m->materials[0]->color = T::Color(colorOf(c));
      m->materials[0]->emissive = T::Color(red ? 0xff0a1c : 0xff7a00).multiplyScalar((0.14 + 0.55 * day) * (aim ? 1.1 : 0.6));
    }
  }
}
std::optional<P> Duty::meeting() const {
  const Walker* w = on.walker();
  if (!panel.open || !w || !beat.stop || !beat.stop->driver) return std::nullopt;
  const Person& d = *beat.stop->driver;
  return P{(w->x + d.x) / 2, (w->z + d.z) / 2, beat.stop->yaw};
}

// ---- On the screen ------------------------------------------------------------------
void Duty::tags(const T::Camera& cam, double yaw, Spotlight::Panels cards, double gap) const {
  cards.radar = radar;
  if (panel.open) cards.talk = {screen.w - gap - panel.width(), screen.h - gap - 4 - panel.height(), screen.w - gap, screen.h - gap - 4};
  if (visible) marks.tags(chosen, cam, yaw, cards);
}
void Duty::draw(double dt, double time, double yaw, double gap, double top) {
  radar = {};
  const double w = screen.h <= 690 ? 210 : util::clamp(screen.w * 0.22, 230, 330), x = screen.w - gap - w;
  if (visible && !panel.open) {
    const double wide = w - 14, high = wide / (screen.h <= 530 ? 2.8 : screen.h <= 690 ? 2.2 : 1.28), under = top + high + 25;
    const bool keyed = screen.h > 530;
    radar = {x, top - 7, screen.w - gap, under + 62 + (keyed ? 16 + 42 + 5 : 0)};
  }
  panel.draw(dt, gap + 4, gap);
  if (!radar.there()) return;

  const char* const ink = "#14191c";
  const double wide = w - 14, high = radar.bottom - top - 25 - 62 - (screen.h > 530 ? 63 : 0), left = x + 7;
  const Walker* walker = on.walker();
  const P me = walker ? walker->at() : on.car();
  const auto target = beat.target();
  std::vector<Minimap::Pin> list;
  for (auto& c : beat.suspects()) {
    if (list.size() == 4) break;
    const bool foot = beat.runner && beat.runner->car == c;
    const P at = foot ? beat.runner->at() : c->at();
    list.push_back({at, colorOf(*c),
                    c->kind == "wanted"                   ? "WANTED"
                    : c->state == Suspect::State::stopped ? "STOPPED"
                    : c->kind == "speeding"               ? std::to_string(int(util::round(c->state == Suspect::State::cruise ? c->clocked : c->speed / 0.447))) + " MPH"
                                                          : "STOP",
                    c == target});
  }
  // The frame around the map, with the map in the hole.
  const std::string size = std::to_string(int(wide)) + "x" + std::to_string(int(high));
  frame.w = w, frame.h = high + 14;
  frame.draw(size,
             [&](Canvas& c) { box(c, 0, 0, w, high + 14, 17, "#f3f6f7", {{false, 0, 15, 24, -2, "#0b121652"}, {false, 0, 6, 0, 0, "#8f9ba2"}, {false, 0, 4, 0, 0, "#b9c2c7"}}); });
  frame.show(x, top - 7);
  map.draw(me, list, time, beat.siren ? std::sin(time * 9) > 0 ? 1 : 0.35 : 0, left, top, wide, high);
  rim.w = wide, rim.h = high;
  rim.draw(size, [&](Canvas& c) { box(c, 0, 0, wide, high, 10, "#0000", {{true, 0, 0, 0, 1, "#0b121633"}, {true, 0, 3, 7, 0, "#0b121673"}}); });
  rim.show(left, top);

  // Who to go after.
  double y = top + high + 25;
  const SuspectRef c = beat.runner ? beat.runner->car : beat.stop ? beat.stop : target;
  std::string what = "Nobody on the list", where = "Dispatch is looking";
  const bool red = c && colorOf(*c) == RED, runs = c && c->state == Suspect::State::flee;
  const char* const tone = red ? "#e5232f" : "#ffa51f";
  if (c) {
    const bool foot = beat.runner.has_value();
    const P at = foot ? beat.runner->at() : c->at();
    what = foot ? c->name + (beat.runner->cuffed ? " · in handcuffs" : " · on foot") : Beat::label(*c);
    where = std::to_string(int(util::round(distance(at, me)))) + " m";
    if (!foot) {
      where += runs ? " · running" : c->state == Suspect::State::yield ? " · pulling over" : c->state == Suspect::State::stopped ? " · stopped" : "";
      if (c->state != Suspect::State::stopped) where += " · " + std::to_string(int(util::round(c->speed / 0.447))) + " mph";
    }
  }
  card.w = w, card.h = 62;
  card.draw(what + "|" + where + std::to_string(int(w)), [&](Canvas& k) {
    box(k, 0, 0, w, 62, 13, slabPaint(0, 62), slabLift);
    const double in = c ? 60 : 15;
    k.fillStyle = ink;
    k.font = "700 25px \"Barlow Condensed\"";
    k.fillText(what, in, 31, w - in - 14);
    k.fillStyle = "#4d585f";
    k.font = "600 15px Barlow";
    k.fillText(where, in, 50, w - in - 14);
  });
  card.show(x, y);
  if (c) {
    const P at = beat.runner ? beat.runner->at() : c->at();
    needle.draw(tone, [&](Canvas& k) {
      k.translate(17, 17);
      k.beginPath();
      k.moveTo(0, -13.3), k.lineTo(12, 10.7), k.lineTo(0, 4), k.lineTo(-12, 10.7);
      k.closePath();
      k.fillStyle = tone;
      k.fill();
      k.strokeStyle = "#0b121659";
      k.lineWidth = 1.3;
      k.stroke();
    });
    // Which way to look, seen from the camera.
    needle.show(x + 14, y + 13, 1, -(std::atan2(me.x - at.x, me.z - at.z) - yaw), 17, 17);
  }
  if (runs) {
    // How close they are to giving up, along the bottom of the card.
    bar.w = w;
    bar.draw(std::to_string(int(c->pressure * 100)) + tone + std::to_string(int(w)), [&](Canvas& k) {
      k.save();
      k.beginPath();
      k.roundRect(0, -56, w, 62, 13);
      k.clip();
      k.fillStyle = "#0b121626";
      k.fillRect(0, 0, w, 6);
      k.fillStyle = tone;
      k.fillRect(0, 0, w * c->pressure, 6);
      k.restore();
    });
    bar.show(x, y + 56);
  }
  if (screen.h <= 530) return;
  y += 62 + 16;
  const double half = (w - 10) / 2;
  const auto button = [&](Piece& piece, double at, const char* key, const char* text, const char* lit) {
    piece.w = half;
    piece.draw(std::string(text) + (lit ? lit : "") + std::to_string(int(half)), [&](Canvas& k) {
      if (lit)
        box(k, 0, 2, half, 42, 11, lit, {{true, 0, 3, 7, 0, "#00000066"}, {true, 0, 0, 0, 1, "#00000033"}});
      else
        box(k, 0, 0, half, 42, 11, slabPaint(0, 42), slabSmall);
      const double down = lit ? 2 : 0;
      k.font = "600 15px Barlow";
      double words = k.measureText(text);
      const double all = 24 + 8 + words, from = (half - std::min(all, half - 14)) / 2, cap = keycap(k, from, 9 + down, key, lit);
      k.font = "600 15px Barlow";
      k.fillStyle = lit ? "#ffffff" : ink;
      k.fillText(text, from + cap + 8, 26.5 + down, half - from - cap - 14);
    });
    piece.show(at, y);
  };
  button(siren, x, "Q", "Siren", beat.siren ? std::fmod(time, 0.7) < 0.35 ? "#2f74ff" : "#e0243b" : nullptr);
  button(other, x + half + 10, "Z", "Next target", nullptr);
  keys[0] = {x, y, x + half, y + 44};
  keys[1] = {x + half + 10, y, x + w, y + 44};
}
