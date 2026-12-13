import { offences } from "./docket.js";
import { speechOrder } from "./speech.js";
import { phrase } from "./minds.js";
import { Interview, brief, closes, endings, fits, nightsIn, read, unclear } from "./interview.js";

// Orders that still reach the car or the game while an officer is talking.
const allowed = {
  road: ["Drive", "Boost", "Pause", "Resume", "Quiet", "Sound", "Off"],
  cell: ["Pause", "Resume", "Quiet", "Sound", "Off"],
};

// Runs a conversation with the police, at the window or in the interrogation
// room: shows it, speaks it, listens, and asks LFM3 for the officer's words.
export function pullover({ police, speak, facts, cue }) {
  const $ = (id) => document.getElementById(id);
  const panel = $("officer"),
    line = $("officerLine"),
    heard = $("officerHeard"),
    reply = $("officerReply"),
    chips = $("officerChips"),
    field = $("officerText");
  let scene = null,
    talk = null,
    turns = [],
    asked = "",
    quiet = 0,
    waiting = false, // for the driver to answer
    queued = "", // said while the officer was still talking
    tone = "", // how the driver came across at the window
    run = 0; // goes up whenever what is being said becomes outdated
  const live = () =>
    scene && police.scene === scene && ["talk", "cell"].includes(scene.stage);

  function close() {
    run++;
    scene = talk = null;
    waiting = false;
    queued = "";
    panel.hidden = true;
    field.value = "";
    field.blur();
  }
  async function say(text) {
    line.textContent = text;
    panel.hidden = false;
    scene.t = 0;
    await speak(text, "officer");
  }
  async function ask(body, url = "/api/officer", patience = 7000) {
    try {
      const res = await fetch(url, {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify(body),
        signal: AbortSignal.timeout(patience),
      });
      if (res.ok) return await res.json();
    } catch {}
    return {};
  }
  // A long talk forgets its oldest turns, except how it started.
  const memory = () => (turns.length > 9 ? [turns[0], ...turns.slice(-8)] : turns);

  function listen() {
    if (!live()) return close();
    waiting = true;
    quiet = 0;
    scene.t = 0;
    chips.replaceChildren(
      ...talk.chips().map((text) => {
        const button = document.createElement("button");
        button.textContent = text;
        button.onclick = () => answer(text);
        return button;
      }),
    );
    reply.classList.remove("busy");
    if (queued) {
      const text = queued;
      queued = "";
      answer(text);
    }
  }
  async function begin(next) {
    close();
    scene = next;
    const cell = next.stage === "cell";
    talk = new Interview({ ...facts(), tone: cell ? tone : "" }, cell ? "cell" : "road");
    turns = [];
    heard.textContent = "";
    $("officerPlace").textContent = next.stage === "cell" ? "Interrogation" : "";
    reply.classList.add("busy");
    chips.replaceChildren();
    const mine = ++run;
    asked = talk.open();
    await say(asked);
    if (run === mine) listen();
  }
  async function answer(said) {
    if (!live()) return;
    if (!waiting) {
      queued = said;
      field.value = "";
      heard.textContent = "You: “" + said + "”";
      return;
    }
    waiting = false;
    const mine = ++run;
    const on = () => run === mine && live();
    reply.classList.add("busy");
    field.value = "";
    heard.textContent = said.startsWith("(") ? "You say nothing." : "You: “" + said + "”";
    line.textContent = "…";
    // Words like “scared” speak for themselves. For the rest, the model listens.
    const feeling = unclear(read(said)) ? (await ask({ asked: asked.slice(-280), said: said.slice(0, 280) }, "/api/tone", 3000)).tone : "";
    if (!on()) return;
    const beat = talk.hear(said, feeling);
    tone = talk.gentle ? "gentle" : "";
    if (beat.mood.startsWith("strike")) cue("strike");
    if (beat.mood === "caught") cue("paper");

    const question = {
      open: turns.length ? undefined : talk.summary,
      asked: asked.slice(-280),
      said: said.slice(0, 280),
      note: beat.note,
    };
    const before = memory();
    if (beat.lookup) {
      // The officer really looks you up, and you hear what comes back.
      const cell = talk.place === "cell";
      await say(cell ? "Let's see what your file says." : "Let's see what the computer says.");
      if (!on()) return;
      if (cell) cue("paper");
      else {
        cue("radio");
        await speak("Record shows " + talk.facts.record + ".", "dispatch");
        cue("radioOff");
        if (!on()) return;
      }
    }
    let react = beat.line;
    if (!react && !["decide", "lawyer"].includes(beat.ending)) {
      const { say: raw } = await ask({ turns: before, ...question });
      if (!on()) return;
      const short = brief(raw, ["panic", "mistake"].includes(beat.mood) ? 2 : 1);
      react = fits(short, beat.mood, said, talk.facts) ? short : talk.fallback(beat);
    }
    if (beat.ending) return finish(beat.ending, react, { before, question, on });
    // Remember this turn, and let the model read it while the officer speaks.
    turns.push([phrase.officer(question), react]);
    asked = beat.next;
    ask({ turns: memory(), ahead: true });
    await say((react + " " + beat.next).trim());
    if (on()) listen();
  }
  // The computer has the whole list, and it is too long for a ticket.
  async function booked(react, on) {
    await say((react + " Hold on. Let me run your name.").trim());
    if (!on()) return;
    cue("radio");
    const { docket } = police;
    await speak(docket.count + " open offences on that driver. " + docket.charges.slice(0, 3).map(({ kind, times }) => offences[kind].name + (times > 1 ? ", " + times + " times" : "")).join(". ") + ". Bring them in.", "dispatch");
    cue("radioOff");
    if (!on()) return;
    const text = endings.arrest.record;
    await say(police.walker ? endings.foot(text) : text);
    if (!on()) return;
    close();
    police.arrest("record");
  }
  async function finish(ending, react, { before, question, on }) {
    if (talk.place === "cell") {
      const { say: bill, ...result } = talk.verdict();
      // With a lawyer there is nothing to add: no fine, only the arrest itself.
      const { amount, nights } = ending === "lawyer" ? { amount: 0, nights: police.court ? 1 : talk.sentence(true) } : result;
      await say(
        police.court ? (ending === "lawyer" ? endings.counsel : react + " " + (ending === "strikes" ? endings.courtStrikes : talk.summons)) : ending === "lawyer" ? endings.lawyer + " " + nightsIn(nights) + "." : ending === "strikes" ? react + " " + endings.cellStrikes : react + " " + bill,
      );
      if (!on()) return;
      close();
      police.discharge(amount, nights);
      return;
    }
    if (ending === "decide" && police.docket.enough) return booked(talk.kindly ? "" : react ?? "", on);
    if (ending !== "decide") {
      const text = endings.arrest[ending];
      await say(react + " " + (police.walker ? endings.foot(text) : text));
      if (!on()) return;
      close();
      police.arrest(ending);
      return;
    }
    const options = talk.options();
    if (talk.kindly) {
      await say(((react ?? "") + " " + talk.kindly).trim());
      if (!on()) return;
      const { charge, forgives } = talk;
      close();
      police.decide(options.includes("give_warning") ? "give_warning" : options[0], charge, forgives);
      return;
    }
    const result = await ask({ turns: before, ...question, note: "The talk is over.", options });
    if (!on()) return;
    const action = options.includes(result.action) ? result.action : options[0];
    const short = brief(result.say);
    const good = action === result.action && closes(action, short);
    await say(((react ?? "") + " " + (good ? short : talk.facts.crash && action === "give_warning" ? endings.crash : endings.decide[action])).trim());
    if (!on()) return;
    const { charge } = talk;
    close();
    police.decide(action, charge);
  }

  $("officerForm").onsubmit = (e) => {
    e.preventDefault();
    if (field.value.trim()) answer(field.value.trim());
  };
  return {
    begin,
    close,
    get open() {
      return !!live();
    },
    // Counts game time, so pausing the game also pauses the officer.
    tick(dt) {
      if (!scene) return;
      if (!live()) return close();
      if (!waiting) return;
      // Somebody typing is not ignoring the question.
      quiet = field.value ? 0 : quiet + dt;
      if (quiet > 16) answer("(says nothing)");
    },
    // Speech goes to the officer, apart from a few short orders.
    hear(text) {
      // In a cell there is nobody to talk to, but walking still works by voice.
      if (!live()) return !!police.custody && police.custody !== "jail";
      const order = speechOrder(text);
      if (order && allowed[talk.place].includes(order.mode) && text.trim().split(/\s+/).length < 4) return false;
      answer(text);
      return true;
    },
  };
}
