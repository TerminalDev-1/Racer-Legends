#include "cops.hpp"
#include "career.hpp"
#include "voices.hpp"
#include "world.hpp"

// Radio traffic. Lines take turns instead of being drawn at random.
static const std::map<std::string, std::vector<const char*>> radio{
    {"chase", {"All units, vehicle failing to stop. Pursuit authorized.", "We have a runner. Second unit, move up.", "Suspect is not stopping. Units in pursuit."}},
    {"spike_strip", {"Spikes going down ahead of the suspect.", "Stop sticks in position. Let the car come to us."}},
    {"roadblock", {"Roadblock up ahead. Close the avenue.", "Two units across the road. Nowhere to go."}},
    {"pit_maneuver", {"Cleared for a PIT. Take it.", "Nudge the rear, spin it out."}},
    {"box_in", {"Box the suspect in. I'm going in front.", "Get ahead and slow it down."}},
    {"failed", {"That didn't work. Trying something else.", "Suspect got around it. Stay on it."}},
    {"flat", {"Good hit. Tyres are gone."}},
    {"flee", {"Suspect is driving off! Back in the cars."}},
    {"foot", {"Suspect bailed out. On foot, on foot!"}},
    {"wrecked", {"Unit down, unit down! Car's wrecked, we're on foot.", "We've been rammed. Vehicle is out of action."}},
    {"radio", {"Lost the suspect on foot. Need a pickup at the wreck.", "Suspect got away from us. Requesting a lift and backup."}},
    {"backup", {"Copy. Backup on the way, picking up the crew.", "Another unit is rolling. Hold position.", "More units joining the pursuit."}},
    {"collision", {"Road traffic collision reported. Unit on the way.", "We have a crash in the road. Sending a car."}},
    {"officer_hit", {"Patrol car has been hit. Any unit, respond."}},
    {"ambulance", {"Ambulance is on the way to the collision.", "Paramedics are rolling. Keep that road clear."}},
    {"leaving", {"Driver is leaving the scene of a crash. Stop that car."}},
    {"bust", {"Suspect stopped. Officers moving in."}},
    {"arrest", {"One in custody. Bringing them in."}},
    {"robbery",
     {"Robbery alarm. All units, suspect is armed with a duffel bag and bad ideas.", "Two eleven in progress. Units responding.", "Alarm confirmed. Suspect still in the area."}},
    {"lost", {"Lost visual. All units, stand down."}},
    {"river", {"Car in the river. Repeat, the car is in the river, and it is still going. Marine unit, respond.", "Vehicle through the railing and afloat. Launch the boats."}},
    {"boats", {"Marine unit on the water. Two boats, closing in.", "We see the car. Boat. Whatever that is."}},
    {"down", {"Officers down. Every unit in the area, go, go, go.", "We need more people down here. Now."}},
    {"shots", {"Shots fired! Suspect has a gun. Keep your distance."}},
    {"fire", {"Suspect is not stopping. Rifles up, aim for the engine.", "You were warned. Open fire on that engine."}},
    {"bump", {"Contact, contact. Suspect's hull took a hit."}},
    {"ashore", {"Suspect has come up a slipway. Cars, it is yours again."}},
};
using Stage = Patrol::Stage;

Cops::Cops(T::Scene& scene, Patrol& p, Sirens& s, Hands h)
    : trial(
          panel,
          [this](const std::string& what, const std::string& who) {
            if (what == "gavel") sound.gavel();
            hands.courtroom().cue(what, who);
          },
          [this](const Patrol::Sentence& result) { police.sentenced(result); }),
      police(p),
      sound(s),
      hands(std::move(h)),
      talk(
          p, panel,
          [this] {
            Facts f = police.facts(), mine = hands.facts();
            f.hour = mine.hour, f.trip = mine.trip, f.job = mine.job, f.places = mine.places, f.roles = mine.roles;
            return f;
          },
          [this](const std::string& what) {
            if (what == "paper") sound.paper();
            if (what == "radio") sound.radio();
            if (what == "radioOff") sound.radio(true);
            if (what != "strike") return;
            // Insulting the officer gets a physical answer as well.
            if (police.stage() == Stage::cell && station_)
              station_->cue("slam", ""), sound.slam();
            else if (Person* o = officer())
              o->point = 1.4;
          }),
      bikes(scene) {
  // Enough for two crews at a stop and the crews of a few wrecked cars.
  for (int i = 0; i < 10; i++) officers.push_back(std::make_unique<Pedestrian>(scene.root, "police"));
  for (int i = 0; i < 2; i++) sentries.push_back(std::make_unique<Pedestrian>(scene.root, "police"));
  spikes = T::Group();
  const auto steel = T::MeshStandardMaterial({.color = 0xc8ccd2, .metalness = 0.8, .roughness = 0.35}), strap = T::MeshStandardMaterial({.color = 0x15181c, .roughness = 0.9});
  warn = T::MeshBasicMaterial({.color = T::Color(3, 1.1, 0.1)});
  auto belt = T::Mesh(T::BoxGeometry(5.2, 0.035, 0.42), strap);
  belt->position.y = 0.03;
  spikes->add(belt);
  std::vector<T::Geometry> teeth;
  for (int i = 0; i < 78; i++) teeth.push_back(T::ConeGeometry(0.035, 0.12, 5).translate(-2.5 + (i % 26) * 0.2, 0.1, -0.13 + (i / 26) * 0.13));
  spikes->add(T::Mesh(T::mergeGeometries(teeth), steel));
  for (const double x : Each{-2.75, 2.75}) {
    auto lamp = T::Mesh(T::BoxGeometry(0.16, 0.16, 0.3), warn);
    lamp->position.set(x, 0.1, 0);
    spikes->add(lamp);
  }
  for (auto& part : spikes->children) part->castShadow = part->receiveShadow = true;
  spikes->visible = false;
  scene.add(spikes);
}
void Cops::transmit(const std::string& key) {
  const auto it = radio.find(key);
  // One message at a time, and nothing over the talk at the window.
  if (it == radio.end() || talk.open()) return;
  Voices::Line line;
  line.started = [this, alive = std::weak_ptr(alive)](double seconds) {
    if (!alive.expired()) sound.radio(), sound.carrier(seconds + 1);
  };
  line.done = [this, alive = std::weak_ptr(alive)] {
    if (!alive.expired()) sound.endCarrier(), sound.radio(true);
  };
  voices.speak(it->second[turn[key]++ % it->second.size()], "dispatch", line);
}
void Cops::blackout(const std::string& a, const std::string& b) { dark = true, sudden = false, title = a, detail = b; }
void Cops::leaveRoom() {
  sound.hum(false);
  trial.close();
  dark = false;
  seated = 0;
}
void Cops::reset() {
  talk.close();
  leaveRoom();
  shown.reset();
}
Person* Cops::officer() const {
  if (police.stage() == Stage::cell) return station_ ? station_->speaker : nullptr;
  return police.officers.empty() ? nullptr : police.officers[0].get();
}
Room* Cops::room() const {
  switch (police.stage()) {
    case Stage::court:
      return &hands.courtroom();
    case Stage::cell:
    case Stage::summons:
      return station_.get();
    case Stage::booked: // after a trial it stays dark until the cell door
      return police.court() ? &hands.courtroom() : station_.get();
    case Stage::jail:
    case Stage::free:
      return block.get();
    default:
      return nullptr;
  }
}
void Cops::cue(const std::string& what, const News& news) {
  const std::optional<P> unit = police.units.empty() ? std::nullopt : std::optional(police.units[0]->at());
  if (what == "door")
    sound.door(news.at);
  else if (what == "step")
    sound.step(news.at.value_or(P{}));
  else if (what == "talk")
    talk.begin();
  else if (what == "siren")
    sound.airhorn(unit);
  else if (what == "chase")
    sound.airhorn(unit), transmit(police.robbed ? "robbery" : "chase");
  else if (what == "storm")
    hands.storm();
  else if (what == "wrecked")
    sound.crash(), transmit(what);
  else if (what == "backup")
    transmit(police.fighting > 0 ? "down" : what);
  else if (what == "tactic")
    transmit(news.text);
  else if (what == "flat")
    sound.burst(), hands.shake(0.5), transmit(what);
  else if (what == "pit")
    sound.crash(), hands.spin();
  else if (what == "flee")
    talk.close(), transmit(what);
  else if (what == "collision")
    transmit(news.special ? "officer_hit" : what);
  else if (what == "clear")
    talk.close();
  else if (what == "arrest")
    talk.close(), hands.arrest();
  else if (what == "cuffs") {
    sound.cuffs();
    Voices::Line line;
    // Dispatch waits for the last word of the rights.
    rights = std::make_shared<bool>(true);
    line.done = [reading = rights] { *reading = false; };
    voices.speak(endings::rights(), "officer", line);
  } else if (what == "ride") {
    // Out on the water there is no cruiser to be walked to.
    blackout("Under arrest", std::string(world->city) + " Police Station");
    sudden = police.scene && police.scene->water;
    transmit("arrest");
  } else if (what == "cell") {
    if (!station_) station_ = station(), station_->settle();
    hands.seated();
    sound.cell();
    sound.hum(true);
    dark = false;
    seated = police.scene->id;
  } else if (what == "summons") {
    sound.hum(false);
    sound.cell();
    voices.quiet("officer");
    const std::string& why = police.scene->reason;
    blackout(venueName(COURT), why == "hearing" ? "Traffic court" : why == "surrender" ? "You asked for a hearing" : "The next morning");
  } else if (what == "court") {
    hands.courtroom();
    hands.seated();
    const int trials = police.cases.trials;
    trial.begin({police.cases.charges(), police.scene->amount, police.scene->nights, trials ? "known" : "", trials});
    dark = false;
  } else if (what == "verdict") {
    sound.hum(false);
    sound.cell();
    blackout(nightsIn(int(news.value)) + " in jail", std::string(world->city) + " · Cell block A");
    // Nobody at the table has anything left to say.
    voices.quiet("officer");
  } else if (what == "jail") {
    if (!block) block = jail(), block->settle();
    sound.cell();
    hands.jailed(block->start);
    dark = false;
  } else if (what == "unlock") {
    sound.cell();
    blackout(news.text, police.scene && police.scene->water ? "They fished your car out of the river"
                        : news.text == "Not guilty"         ? "Acquitted on every count"
                                                            : "Your car is where you left it");
  } else if (what == "free") {
    leaveRoom();
    hands.freed(news.value);
  } else
    transmit(what); // for the rest there is only a line on the radio
}
void Cops::update(double dt) {
  talk.tick(dt);
  // The first question comes once the room can be seen.
  if (seated && police.scene && police.scene->id == seated && police.scene->t > 1.4) seated = 0, talk.begin();
  if (seated && !police.scene) seated = 0;
  // The officer moves while speaking, at the window or behind the table.
  if (Person* o = officer()) o->talking = talk.speaking || *rights;
}
void Cops::draw(double dt, double time, bool outdoors, P at) {
  const auto near = util::filter(police.sentries(), [&](auto* o) { return std::hypot(o->x - at.x, o->z - at.z) < 120; });
  for (size_t i = 0; i < sentries.size(); i++) sentries[i]->draw(i < near.size() ? near[i] : nullptr, outdoors && i < near.size(), time);
  const auto agents = police.agents();
  // Motorcycle riders are drawn with their bikes, helmets and all.
  const auto walking = util::filter(agents, [](auto* o) { return !o->unit || !o->unit->bike; });
  for (size_t i = 0; i < officers.size(); i++) officers[i]->draw(i < walking.size() ? walking[i] : nullptr, outdoors && i < walking.size(), time);
  bikes.draw(police.cruisers(), time, outdoors, dt, [&](const UnitRef& u) {
    auto* o = util::find(agents, [&](auto* o) { return o->unit == u; });
    return o ? *o : nullptr;
  });
  // Leave the strip on the road for a moment after it has been used.
  if (police.strip && (!shown || shown->x != police.strip->at.x || shown->z != police.strip->at.z)) {
    shown = police.strip->at;
    shownFor = 0;
    spikes->position.set(shown->x, 0, shown->z);
    spikes->rotation.y = shown->yaw;
  }
  if (shown && !(police.plan && police.plan->name == "spike_strip") && (shownFor += dt) > 4) shown.reset(), police.strip.reset();
  spikes->visible = shown && outdoors;
  warn->color.setRGB(3, 1.1, 0.1).multiplyScalar(std::sin(time * 12) > 0 ? 1.4 : 0.25);
}
