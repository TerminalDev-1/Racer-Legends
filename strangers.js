import { farewell, hostile, persona, reason, reply } from "./street.js";

// People who come up to the player on foot and talk. Every so often somebody
// walking past has a reason to stop: they are lost, like the jacket, saw the
// car, heard about the police. They walk over, say it, and then it is a real
// conversation: the player answers by voice, by typing or with a button, and
// LFM3 answers in character. Without the model they answer from street.js.
// Walk off, say goodbye or turn nasty, and they go back to their route.
export function strangers({ crowd, speak, facts, free }) {
  const $ = (id) => document.getElementById(id);
  const panel = $("stranger"),
    title = $("strangerName"),
    line = $("strangerLine"),
    heard = $("strangerHeard"),
    reply$ = $("strangerReply"),
    chips = $("strangerChips"),
    field = $("strangerText");
  let talk = null, // the conversation going on now
    coming = null, // somebody on the way over
    wait = 25 + Math.random() * 20, // seconds until somebody might come over
    model = null; // whether LFM3 is there to talk for them
  const met = new Set(); // nobody comes over twice

  fetch("/api/stranger")
    .then((r) => r.json())
    .then((s) => (model = !!s.available))
    .catch(() => (model = false));

  async function ask(body) {
    if (!model) return null;
    try {
      const res = await fetch("/api/stranger", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify(body),
        signal: AbortSignal.timeout(8000),
      });
      if (res.ok) {
        const out = await res.json();
        if (out.say) return out;
      }
    } catch {}
    return null;
  }

  const context = () => {
    const f = facts();
    return { ...f, now: f.city + ", " + f.time + ", " + f.weather + (f.wanted ? ", the player is wanted by the police" : "") };
  };
  function show(text) {
    line.textContent = text;
    panel.hidden = false;
  }
  function buttons(list) {
    const f = facts();
    chips.replaceChildren(
      ...list.map((text) => {
        const button = document.createElement("button");
        button.textContent = text.replace("{time}", f.time);
        button.onclick = () => answer(button.textContent);
        return button;
      }),
    );
  }
  async function voice(text) {
    if (!talk) return;
    const { meet, who } = talk;
    meet.talking = true;
    await speak(text, who.woman ? "stoppedWoman" : "stoppedMan", { variant: who.id });
    meet.talking = false;
  }
  function close() {
    if (talk) crowd.release(talk.who.id);
    talk = null;
    panel.hidden = true;
    field.value = "";
    field.blur();
  }
  // They have had their say and walk on.
  async function part(text) {
    const was = talk;
    was.busy = was.leaving = true;
    reply$.classList.add("busy");
    show(text);
    await voice(text);
    if (talk === was) close();
  }

  // Start a conversation with `who`, who has just stopped in front of the player.
  // `opener` is what they say first; `why` tells the model what they wanted.
  async function begin(who, meet, { opener, why, choices = [] }) {
    close();
    const me = persona(who.id, who.woman),
      c = context();
    talk = { who, meet, me, why, turns: [], turn: 0, busy: true, quiet: 0, reason: "" };
    title.textContent = me.name;
    heard.textContent = "";
    reply$.classList.add("busy");
    buttons(choices);
    show(opener);
    // The model hears their opening line as its own.
    talk.turns.push(["[You: " + me.who + ". You came over to " + why + ". Now: " + c.now + "]\n(You walk up to the player. Speak first.)", opener]);
    const mine = talk;
    meet.left = 120;
    await voice(opener);
    if (talk !== mine) return;
    ready();
  }

  // Once they are done talking, anything said in the meantime gets its answer.
  function ready() {
    talk.busy = false;
    reply$.classList.remove("busy");
    if (talk.queued) {
      const said = talk.queued;
      talk.queued = "";
      answer(said);
    }
  }
  async function answer(said) {
    if (!talk) return;
    if (talk.busy) {
      // Said while they were still talking: it waits its turn.
      if (talk.turn < 6 && !talk.leaving) {
        talk.queued = said;
        field.value = "";
        heard.textContent = "You: “" + said + "”";
      }
      return;
    }
    const mine = talk;
    talk.busy = true;
    talk.quiet = 0;
    field.value = "";
    field.blur();
    heard.textContent = said.startsWith("(") ? "You say nothing." : "You: “" + said + "”";
    reply$.classList.add("busy");
    line.textContent = "…";
    const c = context();
    const backup = () => reply(said, { reason: mine.reason, name: mine.me.name, turn: mine.turn, time: c.time, place: c.place });
    // A goodbye or an insult needs no thought, only the right words.
    const out =
      farewell.test(said) || hostile.test(said)
        ? backup()
        : (await ask({ who: mine.me.who, why: mine.why, now: c.now, said: said.slice(0, 280), turns: mine.turns.slice(-6) })) ?? backup();
    if (talk !== mine) return;
    // Whatever the model thinks, a goodbye or an insult ends it.
    const leave = out.leave || farewell.test(said) || hostile.test(said) || mine.turn >= 5;
    mine.turns.push(["[You: " + mine.me.who + ". You came over to " + mine.why + ". Now: " + c.now + "]\nPlayer: " + said, out.say]);
    mine.turn++;
    if (leave) {
      mine.leaving = true;
      return part(out.say);
    }
    chips.replaceChildren();
    show(out.say);
    await voice(out.say);
    if (talk !== mine) return;
    ready();
  }

  $("strangerForm").onsubmit = (e) => {
    e.preventDefault();
    if (field.value.trim()) answer(field.value.trim());
  };
  $("strangerClose").onclick = () => talk && !talk.busy && answer("bye");

  return {
    get open() {
      return !!talk;
    },
    // Somebody the player stopped with F gets a conversation too.
    start(who, meet, opener) {
      met.add(who.id);
      begin(who, meet, { opener, why: "answer the player, who stopped you in the street", choices: ["How's your day going?", "What do you do?", "See you around"] });
    },
    close,
    // Where whoever is talking to you stands, for the camera.
    get meeting() {
      return talk?.meet.at ?? null;
    },
    // Everything said out loud goes to whoever is talking to you.
    hear(text) {
      if (!talk) return false;
      answer(text);
      return true;
    },
    tick(dt, w) {
      // A conversation lasts while the player stays to have it.
      if (talk) {
        const { at } = talk.meet,
          away = w ? Math.hypot(w.x - at.x, w.z - at.z) : Infinity;
        // Saying goodbye: done once they have said it, or once you are gone.
        if (talk.leaving) return away > 14 || !w || !free(w) ? close() : undefined;
        if (!w || !free(w) || away > 5) {
          if (talk.busy || !w || !free(w)) return close();
          return part("Rude.");
        }
        if (!talk.busy) {
          talk.quiet = field.value ? 0 : talk.quiet + dt;
          if (talk.quiet > 25) answer("(says nothing)");
        }
        return;
      }
      // On the way over: once they are in front of the player, they speak.
      if (coming) {
        const { who, meet, plan } = coming;
        if (!w || !free(w) || crowd.meeting(who.id) !== meet || meet.kind === "return") {
          crowd.release(who.id);
          coming = null;
          return;
        }
        if (meet.kind === "talk" && meet.arrived) {
          coming = null;
          if (w.remaining) w.stop?.();
          w.yaw = Math.atan2(w.x - meet.at.x, w.z - meet.at.z);
          const c = context();
          talk = null;
          begin(who, meet, { opener: plan.open(c), why: plan.why(c), choices: plan.chips });
          talk.reason = plan.id;
        }
        return;
      }
      if (!w || !free(w)) return;
      wait -= dt;
      if (wait > 0) return;
      wait = 50 + Math.random() * 50;
      const c = context();
      for (const who of crowd.around(w.x, w.z, 2.5, 18)) {
        if (met.has(who.id)) continue;
        const plan = reason(who.id, c);
        if (!plan) continue;
        const meet = crowd.approach(who, w);
        if (!meet) continue;
        met.add(who.id);
        coming = { who, meet, plan };
        return;
      }
      // Nobody suitable right now; look again a bit sooner.
      wait = 12;
    },
    // For testing: send somebody over now.
    soon() {
      wait = 0;
    },
  };
}
