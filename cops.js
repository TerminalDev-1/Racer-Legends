import * as T from "three";
import { pedestrian } from "./pedestrian.js";
import { pullover } from "./pullover.js";
import { sirens } from "./sirens.js";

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
  bust: ["Suspect stopped. Officers moving in."],
  lost: ["Lost visual. All units, stand down."],
};

// Puts the police into the scene: officers, spikes, sirens, radio and the
// talk at the window. Patrol decides what happens, this shows and plays it.
export function cops(scene, police, api) {
  const officers = [0, 1].map(() => pedestrian(scene, "police"));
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
  const talk = pullover({ police, speak: api.speak });
  const cues = {
    door: (o) => sound?.door(o),
    step: (o) => sound?.step(o),
    talk: (next) => talk.begin(next),
    siren: () => sound?.airhorn(police.unit),
    chase() {
      sound?.airhorn(police.unit);
      transmit("chase");
    },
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
    bust: () => transmit("bust"),
    lost: () => transmit("lost"),
    clear: () => talk.close(),
  };
  return {
    cue: (name, data) => cues[name]?.(data),
    hear: talk.hear,
    silence() {
      sound?.update(api.ear(), [], { dt: 0, quiet: true });
    },
    reset: () => talk.close(),
    update(dt, time, outdoors) {
      const ctx = api.audio();
      if (ctx && !sound) sound = sirens(ctx);
      const siren = !police.unit || police.scene ? "" : police.phase;
      sound?.update(api.ear(), police.cruisers, {
        dt,
        siren,
        quiet: api.muted(),
        // Make room for the microphone and for anyone speaking.
        duck:
          api.listening() ||
          !outdoors ||
          !!globalThis.speechSynthesis?.speaking,
      });
      const { agents } = police;
      officers.forEach((draw, i) => draw(agents[i], outdoors, time));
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
