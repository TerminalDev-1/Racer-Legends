import * as T from "three";
import { Beat } from "./beat.js";
import { AMBER, RED, arrow, minimap } from "./minimap.js";
import { pedestrian } from "./pedestrian.js";
import { spotlight } from "./spotlight.js";
import { currency } from "./world.js";

// Puts a shift with the police on the screen: the people being chased and
// stopped, arrows over their cars, the dashboard map, the target card and what
// is said at the roadside. The rules are in beat.js.
const lines = {
  ticket: ["There goes my weekend.", "Fine. I'll pay it.", "That much? For that?", "Alright, officer. I deserved that."],
  court: ["Court? Seriously?", "I'll see you there, then.", "My lawyer will love this."],
  warn: ["Thank you, officer. It won't happen again.", "Oh, thank God. Drive safe!", "Really? Thanks. I'll slow down."],
  arrest: ["What? You can't be serious!", "Okay, okay! Easy on the arms.", "I want a lawyer."],
  wrong: ["I did nothing wrong. I want your badge number!", "This is ridiculous. You'll hear from me."],
};
export function duty(scene, town, api, options) {
  const $ = (id) => document.getElementById(id);
  const beat = new Beat(options.ledger, { ...options, emit: heard });
  const hexOf = (c) => (c.kind === "wanted" || c.fled || c.state === "flee" ? RED : AMBER);

  // ---- In the street ------------------------------------------------------------
  const body = arrow(),
    pins = [0, 1, 2, 3].map(() => {
      const pin = new T.Mesh(body, new T.MeshStandardMaterial({ roughness: 0.5, fog: false }));
      // The far side of a block is no reason to lose the arrow.
      const ghost = new T.Mesh(body, new T.MeshBasicMaterial({ transparent: true, opacity: 0.26, depthTest: false, depthWrite: false, fog: false }));
      ghost.renderOrder = 8;
      scene.add(pin, ghost);
      return [pin, ghost];
    });
  const marks = spotlight(scene, api.camera, options.shellOf);
  const people = [];
  let person = null,
    drawn = null;
  function cast(who, time, outdoors) {
    if (who && who.look !== person?.look) {
      const i = who.look;
      drawn?.(person, false, time);
      drawn = people[i] ??= pedestrian(scene, "passenger" + i);
    }
    if (who) person = who;
    drawn?.(person, !!who && outdoors, time);
  }

  // ---- At the roadside ---------------------------------------------------------------
  const desk = $("roadside"),
    chips = $("roadsideChips");
  let talking = null,
    busy = false,
    n = 0;
  function speak(text) {
    $("roadsideLine").textContent = text;
    api.speak(text, talking.woman ? "stoppedWoman" : "stoppedMan");
  }
  const fine = (c) => 40 + Math.max(0, c.over);
  function open(c) {
    talking = c;
    busy = false;
    $("roadsideName").textContent = c.name;
    $("roadsideWhy").textContent = c.kind === "check" ? "Traffic stop" : beat.label(c) + (c.fled ? " · ran from the police" : "");
    $("roadsideFacts").textContent = "";
    speak(c.excuse);
    offer();
  }
  function offer() {
    const c = talking;
    const list = [
      ["check", c.checked ? "Licence checked" : "Check the licence"],
      ["ticket", "Ticket" + (c.over ? " · " + currency + fine(c) : "")],
      ["court", "Send to court"],
      ["warn", "Let off with a warning"],
      ["arrest", "Arrest"],
    ];
    chips.replaceChildren(
      ...list.map(([id, text], i) => {
        const b = document.createElement("button");
        b.append(Object.assign(document.createElement("kbd"), { textContent: i + 1 }), text);
        b.className = id;
        b.disabled = id === "check" && c.checked;
        b.onclick = () => choose(id);
        return b;
      }),
    );
  }
  function choose(id) {
    if (!talking || busy || !beat.canTalk(api.walker())) return false;
    if (id === "check") {
      if (talking.checked) return true;
      $("roadsideFacts").textContent = beat.check();
      api.sound()?.radio();
      offer();
      return true;
    }
    const was = talking;
    busy = true;
    const result = beat.decide(id),
      list = lines[result.right || id === "warn" ? id : "wrong"];
    api.say(result.right ? { ticket: "Ticket written", court: "Summons served", warn: "Warning given", arrest: "Under arrest" }[id] : result.why);
    was.said = list[n++ % list.length];
    talking = was;
    speak(was.said);
    if (id !== "arrest") api.sound()?.paper?.();
    closing = 2.6;
    chips.replaceChildren();
    return true;
  }
  let closing = 0;
  function heard(name, data) {
    if (name === "flee" || name === "bail") api.sound()?.radio();
    else if (name === "door" || name === "arrested") api.sound()?.door(data.car ?? data);
    else if (name === "cuffed") {
      api.sound()?.cuffs?.();
      if (!busy) api.speak("Alright, alright! You got me.", data.car.woman ? "stoppedWoman" : "stoppedMan");
    }
    if (name === "arrested") options.ledger.save();
  }

  // ---- The target card ------------------------------------------------------------------
  const card = $("target"),
    needle = $("targetArrow");
  const write = (id, text) => {
    const el = $(id);
    if (el.textContent !== text) el.textContent = text;
  };
  function show(me, view) {
    const { runner } = beat,
      c = runner?.car ?? beat.stop ?? beat.target,
      at = runner ?? c;
    card.classList.toggle("none", !c);
    if (!c) {
      write("targetWhat", "Nobody on the list");
      write("targetWhere", "Dispatch is looking");
      return;
    }
    const red = hexOf(c) === RED;
    card.classList.toggle("red", red);
    write("targetWhat", runner ? (runner.cuffed ? runner.name + " · in handcuffs" : runner.name + " · on foot") : beat.label(c));
    const away = Math.hypot(at.x - me.x, at.z - me.z);
    const doing = { cruise: "", flee: "running", yield: "pulling over", stopped: "stopped" }[c.state] ?? "";
    write("targetWhere", Math.round(away) + " m" + (doing && !runner ? " · " + doing : "") + (c.state !== "stopped" && !runner ? " · " + Math.round(c.speed / 0.447) + " mph" : ""));
    // Which way to look, seen from the camera.
    const way = Math.atan2(me.x - at.x, me.z - at.z) - view;
    needle.style.transform = "rotate(" + -way + "rad)";
    const push = $("targetPush");
    push.parentElement.hidden = c.state !== "flee";
    push.style.width = Math.round(c.pressure * 100) + "%";
  }

  const radar = $("radar"),
    map = minimap(api.renderer, town, $("radarMap"));
  for (const id of ["siren", "nextTarget"]) $(id).onclick = () => (id === "siren" ? toggle() : next());
  function toggle(on = !beat.siren) {
    if (api.paused()) return;
    beat.siren = on;
    $("siren").setAttribute("aria-pressed", on);
    api.sound()?.radio(!on);
    api.say(on ? "Siren on" : "Siren off");
  }
  function next() {
    const c = beat.next();
    api.say(c ? "Target · " + beat.label(c) : "Nobody on the list");
  }
  document.body.classList.add("duty");
  // Everybody who is wanted or running, and whoever the player is after.
  let chosen = [];
  function pick(me) {
    const { runner, target, stop } = beat;
    return beat.suspects
        .filter((c) => (c === target || hexOf(c) === RED) && (runner?.car === c ? !runner.cuffed : c !== stop))
        .sort((a, b) => (b === target) - (a === target))
        .slice(0, 4)
        .map((c) => {
          const at = runner?.car === c ? runner : c;
          return {
            at, car: at === c ? c : null, color: hexOf(c), main: c === target && (c.state === "flee" || at === runner),
            text: at === runner ? "Running away" : c.state === "yield" ? "Pulling over" : c.kind === "wanted" ? "Wanted" : c.state === "flee" ? "Running" : "Speeding",
            away: Math.hypot(at.x - me.x, at.z - me.z),
          };
        });
  }
  let visible = false;
  return {
    beat,
    toggle,
    next,
    get cars() {
      return beat.cars;
    },
    // The car as everybody hears it.
    get unit() {
      const { x, z, yaw } = api.car;
      return beat.siren ? { x, z, yaw, speed: 0, active: true, siren: true, own: true } : null;
    },
    // F: whatever is closest to what an officer would do now.
    act(walker) {
      if (!walker) return false;
      if (beat.cuff(walker)) return true;
      if (beat.canLoad(walker, api.car)) return beat.load();
      if (!beat.runner && Math.hypot(walker.x - api.car.x, walker.z - api.car.z) < 3.6 && !beat.canTalk(walker)) return api.board(), true;
      return false;
    },
    hint(walker) {
      if (!walker) return "";
      if (beat.canCuff(walker)) return "Handcuff them";
      if (beat.canLoad(walker, api.car)) return "Put them in your car";
      if (!beat.runner && Math.hypot(walker.x - api.car.x, walker.z - api.car.z) < 3.6 && !beat.canTalk(walker)) return "Get in";
      return "";
    },
    key(code) {
      if (code === "KeyQ") return toggle(), true;
      if (code === "KeyZ") return next(), true;
      const digit = /^(?:Digit|Numpad)([1-5])$/.exec(code);
      return !!digit && !desk.hidden && choose(["check", "ticket", "court", "warn", "arrest"][digit[1] - 1]);
    },
    hear(text) {
      if (/\bsirens?\b|\bblue lights?\b/.test(text)) return toggle(!/\b(?:off|stop|kill|silence)\b/.test(text)), true;
      if (/\bnext (?:target|suspect|one)\b/.test(text)) return next(), true;
      if (desk.hidden) return false;
      const id = /\barrest|handcuff|under arrest\b/.test(text) ? "arrest" : /\bcourt|judge\b/.test(text) ? "court" : /\bticket|fine\b/.test(text) ? "ticket" : /\bwarning|let you (?:go|off)|free to go\b/.test(text) ? "warn" : /\blicen[cs]e|papers|documents|registration\b/.test(text) ? "check" : "";
      return !!id && choose(id);
    },
    rammed: (c, closing) => beat.rammed(c, closing),
    reset() {
      beat.reset();
      talking = null;
      desk.hidden = true;
      $("siren").setAttribute("aria-pressed", false);
    },
    update(dt, time, mph, walker, outdoors, day = 1) {
      const me = walker ?? api.car;
      if (outdoors) beat.update(dt, api.car, mph, walker, time);
      const who = beat.runner ?? beat.stop?.driver ?? null;
      cast(who, time, outdoors);
      // The panel opens by itself when the two of them stand together.
      closing = Math.max(0, closing - dt);
      const can = outdoors && beat.canTalk(walker);
      if (can && talking !== beat.stop) {
        open(beat.stop);
        walker.stop();
      }
      if (!can && !closing) talking = null;
      desk.hidden = !(outdoors && (can || closing > 0)) || !$("phone").hidden;
      visible = outdoors && $("phone").hidden;
      chosen = visible ? pick(me) : [];
      if (visible) marks.update(chosen, time, day);
      else marks.hide();
      radar.hidden = !visible || !desk.hidden; // the talk needs that corner
      const { camera } = api;
      pins.forEach(([pin, ghost], i) => {
        const c = beat.suspects[i],
          at = c && beat.runner?.car === c ? beat.runner : c;
        pin.visible = ghost.visible = !!c && outdoors && !(beat.runner?.car === c && beat.runner.cuffed) && !(walker && c === beat.stop && c.away < 11) && !chosen.some((o) => o.at === at);
        if (!pin.visible) return;
        const away = Math.hypot(at.x - camera.position.x, at.z - camera.position.z),
          size = Math.max(at === c ? 0.85 : 0.4, away / 34) * (c === beat.target ? 1.25 : 1);
        const y = (at === c ? 2.1 : 2.15) + (c === beat.target ? 0.22 * size * (1 + Math.sin(time * 4)) : 0);
        for (const m of [pin, ghost]) {
          m.position.set(at.x, y, at.z);
          m.scale.setScalar(size);
          m.rotation.y = Math.atan2(camera.position.x - at.x, camera.position.z - at.z);
          m.material.color.setHex(hexOf(c));
          m.material.emissive?.setHex(hexOf(c) === RED ? 0xff0a1c : 0xff7a00).multiplyScalar((0.14 + 0.55 * day) * (c === beat.target ? 1.1 : 0.6));
        }
      });
      show(me, camera.rotation.y);
    },
    // After the picture of the street, the map on top of it.
    draw(me, time) {
      if (!visible) return;
      marks.tags(chosen);
      const list = beat.suspects.slice(0, 4).map((c) => {
        const at = beat.runner?.car === c ? beat.runner : c;
        return {
          x: at.x, z: at.z, yaw: at.yaw ?? c.yaw, color: hexOf(c), on: c === beat.target,
          text: c.kind === "wanted" ? "WANTED" : c.state === "stopped" ? "STOPPED" : c.kind === "speeding" ? Math.round(c.state === "cruise" ? c.clocked : c.speed / 0.447) + " MPH" : "STOP",
        };
      });
      if (!radar.hidden) map.draw(me, list, time, beat.siren ? (Math.sin(time * 9) > 0 ? 1 : 0.35) : 0);
    },
    // For everybody who should make way.
    get lead() {
      return !api.walker() && beat.urgent;
    },
    get chase() {
      return beat.suspects.some((c) => c.state === "flee" && c.away < 200);
    },
    // The two people at the roadside, for the camera.
    get meeting() {
      const w = api.walker(),
        d = beat.stop?.driver;
      return !desk.hidden && w && d ? { x: (w.x + d.x) / 2, z: (w.z + d.z) / 2, yaw: beat.stop.yaw } : null;
    },
    say: () => beat.instruction(api.walker()),
  };
}
