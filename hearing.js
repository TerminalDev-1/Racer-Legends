import { Trial, closest, manner, plea } from "./trial.js";
import { currency } from "./world.js";

// Runs a trial: the cast says its lines, the camera cuts to whoever speaks,
// and the defendant answers with a button, by typing or out loud.
export function hearing({ room, speak, say, finish, audio }) {
  const $ = (id) => document.getElementById(id);
  const names = { judge: "Judge", clerk: "Court clerk", prosecutor: "Prosecutor", defender: "Your lawyer", foreman: "Jury foreman" };
  let run = 0,
    trial = null,
    next = null, // ends the line that is being spoken
    wait = null; // { options, take } while the defendant has the word
  const panel = $("officer"),
    chips = $("officerChips"),
    field = $("officerText");
  function buttons(list, act) {
    chips.replaceChildren(...list.map((text) => Object.assign(document.createElement("button"), { textContent: text, onclick: () => act(text) })));
  }
  async function line(who, text, shot = who) {
    const mine = run;
    $("officerName").textContent = names[who];
    $("officerPlace").textContent = trial.minor ? "Traffic court" : "Court Two";
    $("officerLine").textContent = text;
    $("officerHeard").textContent = "";
    $("officerReply").classList.remove("busy");
    field.hidden = true;
    panel.hidden = false;
    room().cut(shot);
    room().say(who, true);
    buttons(["Next"], () => next?.());
    await Promise.race([speak(text, who === "defender" ? "clerk" : who === "prosecutor" ? "driver" : who === "judge" ? "judge" : "dispatch"), new Promise((done) => (next = done))]);
    next = null;
    globalThis.speechSynthesis?.cancel();
    room().say(who, false);
    if (run !== mine) throw "over";
  }
  function reply(options, take) {
    const mine = run;
    $("officerName").textContent = "You";
    field.hidden = false;
    field.value = "";
    room().cut("pov");
    buttons(options, answer);
    return new Promise((done, fail) => {
      wait = { take, done: (value, said) => {
        wait = null;
        if (run !== mine) return fail("over");
        $("officerHeard").textContent = "You: “" + said + "”";
        done(value);
      } };
    });
  }
  // Anything that is not an answer gets a word from the bench.
  function answer(said) {
    if (!wait) return;
    const value = wait.take(said);
    if (value === null || value === undefined) {
      $("officerLine").textContent = "“Answer the question, please.”";
      field.value = "";
      return;
    }
    wait.done(value, said);
  }
  async function hold(info) {
    trial = new Trial({ ...info, title: "Your Honour" });
    const t = trial,
      traffic = t.minor;
    room().begin(traffic);
    await line("clerk", traffic ? "All rise. The traffic court is now in session." : "All rise. Court is now in session.", "wide");
    audio()?.gavel();
    room().gavel();
    await line("judge", "Be seated. " + (info.record ? "I see we have met before. " : "") + (traffic ? "This is a traffic matter, so there is no jury today. I decide." : "Let us hear what this is about."));
    do {
      const c = t.count;
      await line("clerk", "Count " + (t.at + 1) + ": " + c.name + ". How do you plead?", t.at ? "clerk" : "me");
      const said = await reply(["Guilty", "Not guilty"], plea);
      t.plead(said === "Guilty");
      if (c.plea === "guilty") {
        await line("judge", "Noted. The court gives credit for a guilty plea.");
        continue;
      }
      await line("prosecutor", c.evidence);
      await line("defender", "That is their whole case. Listen to what they just said. What do we answer?");
      const chosen = await reply(c.options, (s) => (c.options.includes(s) ? s : closest(s, c.options)));
      const good = t.argue(chosen);
      await line("defender", good ? "Exactly. “" + chosen + ".” " + t.title + ", that evidence does not hold." : "“" + chosen + ".” That is our argument, " + t.title + ".");
      await line(good ? "prosecutor" : "judge", good ? "I … have nothing to add to that." : "That does not answer the evidence, counsel.");
    } while (t.next());
    await line("judge", "Before I hear the verdict, is there anything you want to say to this court?");
    const last = await reply(["I'm sorry. It won't happen again", "Nothing to say", "This court is a joke"], (s) => s.trim() || null);
    t.speak(manner(last));
    if (t.manner > 0) {
      audio()?.gavel();
      room().gavel();
      await line("judge", "Order! One more word like that and it gets a lot longer.");
    }
    const tried = t.counts.filter((c) => c.plea !== "guilty");
    if (traffic) {
      for (const c of tried) await line("judge", "On the count of " + c.name + (c.guilty ? ", I find against you." : ", the evidence does not hold. Not guilty."));
    } else if (tried.length) {
      await line("judge", "Members of the jury, have you reached a verdict?", "jury");
      for (const c of tried) await line("foreman", "On the count of " + c.name + ", we find the defendant … " + (c.guilty ? "guilty." : "not guilty."));
    }
    await line("judge", t.remark.replace(/(fine of|The) (\d+)/g, "$1 " + currency + "$2"));
    audio()?.gavel();
    room().gavel();
    const result = t.sentence();
    close();
    finish(result);
  }
  function close() {
    run++;
    trial = wait = null;
    next?.();
    next = null;
    panel.hidden = true;
    field.hidden = false;
    field.value = "";
    chips.replaceChildren();
    room()?.end();
  }
  return {
    begin(info) {
      run++;
      hold(info).catch((e) => {
        if (e !== "over") throw e;
      });
    },
    close,
    answer,
    skip: () => next?.(),
    get open() {
      return !!trial;
    },
    hear(text) {
      if (!trial) return false;
      if (wait) answer(text);
      else if (/\b(?:next|skip|go on|continue)\b/i.test(text)) next?.();
      return true;
    },
  };
}
