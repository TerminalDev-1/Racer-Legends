import { world } from "./world.js";
import { COURT, venue } from "./career.js";
import * as T from "three";
import { pedestrian } from "./pedestrian.js";
import { motorbikes } from "./motorbike.js";
import { pullover } from "./pullover.js";
import { sirens } from "./sirens.js";
import { station } from "./station.js";
import { jail } from "./jail.js";
import { hearing } from "./hearing.js";
import { endings, nightsIn } from "./interview.js";

// Radio traffic. Lines take turns instead of being drawn at random.
const radio = {
  chase: [
    "All units, vehicle failing to stop. Pursuit authorized.",
    "We have a runner. Second unit, move up.",
    "Suspect is not stopping. Units in pursuit.",
  ],
  spike_strip: [
    "Spikes going down ahead of the suspect.",
    "Stop sticks in position. Let the car come to us.",
  ],
  roadblock: [
    "Roadblock up ahead. Close the avenue.",
    "Two units across the road. Nowhere to go.",
  ],
  pit_maneuver: ["Cleared for a PIT. Take it.", "Nudge the rear, spin it out."],
  box_in: ["Box the suspect in. I'm going in front.", "Get ahead and slow it down."],
  failed: ["That didn't work. Trying something else.", "Suspect got around it. Stay on it."],
  flat: ["Good hit. Tyres are gone."],
  flee: ["Suspect is driving off! Back in the cars."],
  foot: ["Suspect bailed out. On foot, on foot!"],
  wrecked: ["Unit down, unit down! Car's wrecked, we're on foot.", "We've been rammed. Vehicle is out of action."],
  radio: ["Lost the suspect on foot. Need a pickup at the wreck.", "Suspect got away from us. Requesting a lift and backup."],
  backup: ["Copy. Backup on the way, picking up the crew.", "Another unit is rolling. Hold position.", "More units joining the pursuit."],
  collision: [
    "Road traffic collision reported. Unit on the way.",
    "We have a crash in the road. Sending a car.",
  ],
  officer_hit: ["Patrol car has been hit. Any unit, respond."],
  ambulance: [
    "Ambulance is on the way to the collision.",
    "Paramedics are rolling. Keep that road clear.",
  ],
  leaving: ["Driver is leaving the scene of a crash. Stop that car."],
  bust: ["Suspect stopped. Officers moving in."],
  arrest: ["One in custody. Bringing them in."],
  robbery: [
    "Robbery alarm. All units, suspect is armed with a duffel bag and bad ideas.",
    "Two eleven in progress. Units responding.",
    "Alarm confirmed. Suspect still in the area.",
  ],
  lost: ["Lost visual. All units, stand down."],
  river: [
    "Car in the river. Repeat, the car is in the river, and it is still going. Marine unit, respond.",
    "Vehicle through the railing and afloat. Launch the boats.",
  ],
  boats: ["Marine unit on the water. Two boats, closing in.", "We see the car. Boat. Whatever that is."],
  backup: ["Officers down. Every unit in the area, go, go, go.", "We need more people down here. Now."],
  shots: ["Shots fired! Suspect has a gun. Keep your distance."],
  fire: ["Suspect is not stopping. Rifles up, aim for the engine.", "You were warned. Open fire on that engine."],
  bump: ["Contact, contact. Suspect's hull took a hit."],
  ashore: ["Suspect has come up a slipway. Cars, it is yours again."],
};

// Puts the police into the scene: officers, spikes, sirens, radio and the
// talk at the window. Patrol decides what happens, this shows and plays it.
export function cops(scene, police, api) {
  // Enough for two crews at a stop and the crews of a few wrecked cars.
  const officers = Array.from({ length: 10 }, () => pedestrian(scene, "police"));
  const sentries = [0,1].map(()=>pedestrian(scene,"police"));
  const bikes = motorbikes(scene);
  const spikes = new T.Group();
  const steel = new T.MeshStandardMaterial({ color: 0xc8ccd2, metalness: 0.8, roughness: 0.35 }),
    strap = new T.MeshStandardMaterial({ color: 0x15181c, roughness: 0.9 }),
    warn = new T.MeshBasicMaterial({ color: new T.Color(3, 1.1, 0.1) });
  const belt = new T.Mesh(new T.BoxGeometry(5.2, 0.035, 0.42), strap);
  belt.position.y = 0.03;
  spikes.add(belt);
  const teeth = new T.InstancedMesh(new T.ConeGeometry(0.035, 0.12, 5), steel, 78);
  const at = new T.Matrix4();
  for (let i = 0; i < 78; i++)
    teeth.setMatrixAt(i, at.makeTranslation(-2.5 + (i % 26) * 0.2, 0.1, -0.13 + Math.floor(i / 26) * 0.13));
  teeth.frustumCulled = false;
  spikes.add(teeth);
  for (const x of [-2.75, 2.75]) {
    const lamp = new T.Mesh(new T.BoxGeometry(0.16, 0.16, 0.3), warn);
    lamp.position.set(x, 0.1, 0);
    spikes.add(lamp);
  }
  spikes.visible = false;
  scene.add(spikes);
  let shown = null,
    shownFor = 0;

  let sound = null;
  const turn = {};
  let onAir = Promise.resolve();
  function transmit(key) {
    const lines = radio[key];
    if (!lines) return;
    const text = lines[(turn[key] = ((turn[key] ?? -1) + 1) % lines.length)];
    // One message at a time, and nothing over the talk at the window.
    onAir = onAir.then(async () => {
      if (talk.open) return;
      sound?.radio();
      const stop = sound?.carrier(12);
      await api.speak(text, "dispatch");
      stop?.();
      sound?.radio(true);
    });
  }
  const $ = (id) => document.getElementById(id);
  const dark = $("blackout");
  let room = null,
    block = null,
    seated = null,
    rights = null,
    hum = null;
  // Fade to black with a caption, and back.
  function blackout(title, detail = "") {
    if (title) {
      $("blackoutTitle").textContent = title;
      $("blackoutDetail").textContent = detail;
    }
    dark.classList.toggle("on", !!title);
  }
  const officer = () => (police.custody === "cell" ? room?.reyes : police.officers[0]);
  const talk = pullover({
    police,
    // The officer moves while speaking, at the window or behind the table.
    async speak(text, who) {
      const o = who === "officer" ? officer() : null;
      if (o) o.talking = true;
      await api.speak(text, who);
      if (o) o.talking = false;
    },
    facts: () => ({ ...police.facts, ...api.facts() }),
    cue: (name, data) => cues[name]?.(data),
  });
  const trial = hearing({
    room: () => api.courtroom(),
    speak: api.speak,
    audio: () => (api.muted() ? null : sound),
    finish: (result) => police.sentenced(result),
  });
  // The same form answers the officer and the judge.
  const toOfficer = $("officerForm").onsubmit;
  $("officerForm").onsubmit = (e) => {
    if (!trial.open) return toOfficer(e);
    e.preventDefault();
    const said = $("officerText").value.trim();
    if (said) trial.answer(said);
  };
  function leaveRoom() {
    hum?.();
    hum = null;
    trial.close();
    blackout();
    document.body.classList.remove("custody", "cell", "court", "jail");
  }
  const cues = {
    door: (o) => sound?.door(o),
    step: (o) => sound?.step(o),
    talk: (next) => talk.begin(next),
    siren: () => sound?.airhorn(police.unit),
    chase() {
      sound?.airhorn(police.unit);
      transmit(police.robbed ? "robbery" : "chase");
    },
    storm: () => api.storm(),
    wrecked() {
      sound?.crash();
      transmit("wrecked");
    },
    radio: () => transmit("radio"),
    backup: () => transmit("backup"),
    tactic: transmit,
    failed: () => transmit("failed"),
    flat() {
      sound?.burst();
      api.shake(0.5);
      transmit("flat");
    },
    pit() {
      sound?.crash();
      api.spin();
    },
    flee() {
      talk.close();
      transmit("flee");
    },
    foot: () => transmit("foot"),
    radio: () => sound?.radio(),
    radioOff: () => sound?.radio(true),
    paper: () => sound?.paper(),
    caught: () => sound?.paper(),
    // Insulting the officer gets a physical answer as well.
    strike(count) {
      if (police.custody === "cell") {
        room.slam();
        sound?.slam();
      } else if (officer()) officer().point = 1.4;
    },
    arrest() {
      document.body.classList.add("custody");
      api.arrest();
    },
    cuffs() {
      sound?.cuffs();
      rights = api.speak(endings.rights, "officer");
    },
    ride() {
      // Out on the water there is no cruiser to be walked to.
      dark.style.transition = police.scene?.water ? "none" : "";
      blackout("Under arrest", world.city+" Police Station");
      // Dispatch waits for the last word of the rights.
      const { scene } = police;
      Promise.resolve(rights).then(() => police.scene === scene && transmit("arrest"));
    },
    cell(next) {
      room ??= station();
      document.body.classList.add("cell");
      api.seated();
      sound?.cell();
      hum = sound?.hum();
      dark.style.transition = "";
      blackout();
      seated = next;
    },
    summons() {
      sound?.cell();
      document.body.classList.add("custody");
      globalThis.speechSynthesis?.cancel();
      blackout(venue(COURT).name, { hearing: "Traffic court", surrender: "You asked for a hearing" }[police.scene?.reason] ?? "The next morning");
    },
    court(scene) {
      hum?.();
      hum = null;
      document.body.classList.remove("cell");
      document.body.classList.add("court");
      api.seated();
      const { charges } = police.docket;
      trial.begin({ charges, extra: scene.extra, number: police.cases.book.trials ?? 0, record: police.cases.book.trials ? "known" : "" });
      blackout();
    },
    verdict(nights) {
      sound?.cell();
      blackout(nightsIn(nights) + " in jail", world.city+" · Cell block A");
      // Nobody on the radio or at the table has anything left to say.
      globalThis.speechSynthesis?.cancel();
    },
    jail() {
      block ??= jail();
      document.body.classList.remove("cell", "court");
      document.body.classList.add("jail");
      sound?.cell();
      api.jailed(block);
      blackout();
    },
    unlock(how) {
      sound?.cell();
      blackout(how, police.scene?.water ? "They fished your car out of the river" : how === "Not guilty" ? "Acquitted on every count" : "Your car is where you left it");
    },
    free(hour) {
      leaveRoom();
      api.freed(hour);
    },
    collision: (wreck) => transmit(wreck.police ? "officer_hit" : "collision"),
    leaving: () => transmit("leaving"),
    ambulance: () => transmit("ambulance"),
    bust: () => transmit("bust"),
    lost: () => transmit("lost"),
    backup: () => transmit("backup"),
    shots: () => transmit("shots"),
    river: () => transmit("river"),
    boats() {
      sound?.airhorn(api.marine().boats[0]);
      transmit("boats");
    },
    fire: () => transmit("fire"),
    bump: () => transmit("bump"),
    ashore: () => transmit("ashore"),
    clear: () => talk.close(),
  };
  return {
    cue: (name, data) => cues[name]?.(data),
    blackout,
    get sound() {
      return sound;
    },
    hear: (text) => trial.hear(text) || talk.hear(text),
    trial,
    silence() {
      sound?.update(api.ear(), [], { dt: 0, quiet: true });
    },
    reset() {
      talk.close();
      leaveRoom();
    },
    get room() {
      const { custody } = police;
      if (custody === "court") return api.courtroom();
      if (custody === "cell" || custody === "summons") return room;
      // After a trial it stays dark until the cell door.
      if (custody === "booked") return police.court ? api.courtroom() : room;
      return custody === "jail" || custody === "free" ? block : null;
    },
    update(dt, time, outdoors) {
      const ctx = api.audio();
      if (ctx && !sound) sound = sirens(ctx);
      talk.tick(dt);
      // The first question comes once the room can be seen.
      if (seated && seated.t > 1.4) {
        if (police.scene === seated) talk.begin(seated);
        seated = null;
      }
      const { fleet, phase: afloat } = api.marine();
      const siren = afloat === "chase" ? "chase" : !police.unit || police.scene ? "" : police.phase;
      const van = api.ambulance();
      sound?.update(api.ear(), this.room ? [] : [...(api.siren?.() ? [api.siren()] : []), ...(van ? [van] : []), ...fleet, ...police.cruisers], {
        dt,
        siren,
        quiet: api.muted(),
        // Make room for the microphone and for anyone speaking.
        duck:
          api.listening() ||
          (!outdoors && !police.custody) ||
          !!globalThis.speechSynthesis?.speaking,
      });
      const focus=police.walker??police.car;
      const nearby=police.standby.filter(({officer:o})=>focus && Math.hypot(o.x-focus.x,o.z-focus.z)<120);
      sentries.forEach((draw,i)=>draw(nearby[i]?.officer,outdoors,time));
      const { agents } = police;
      // Motorcycle riders are drawn with their bikes, helmets and all.
      const walking = agents.filter((o) => !o.unit?.bike);
      officers.forEach((draw, i) => draw(walking[i], outdoors, time));
      bikes(police.cruisers, time, outdoors, dt, (u) => agents.find((o) => o.unit === u) ?? null);
      // Leave the strip on the road for a moment after it has been used.
      if (police.strip && police.strip !== shown) {
        shown = police.strip;
        shownFor = 0;
        spikes.position.set(shown.x, 0, shown.z);
        spikes.rotation.y = shown.yaw;
      }
      if (shown && police.plan?.name !== "spike_strip" && (shownFor += dt) > 4) shown = police.strip = null;
      spikes.visible = !!shown && outdoors;
      warn.color.setRGB(3, 1.1, 0.1).multiplyScalar(Math.sin(time * 12) > 0 ? 1.4 : 0.25);
    },
  };
}
