import { speechOrder } from "./speech.js";

// The conversation at the car window. LFM3 writes the officer's lines and
// picks a tool. Rules decide which outcomes are fair, so a stop never ends in
// a ticket the driver did nothing to earn.
// Swearing is fine here. Aiming it at the officer is not.
const rude =
  /\b(?:fuck(?:ing)? (?:you|off|yourself|pigs?|cops?|the (?:police|cops))|bull ?shit|bitch|asshole|dumbass|dickhead|pigs?|idiot|moron|loser|clown|stupid (?:ass )?(?:cop|pig)|shut (?:the fuck )?up|get lost|screw you|you (?:\w+ )?(?:suck|stink)|hate (?:you|cops)|bite me|piss off|(?:kill|punch|hit|fight) you)\b/i;
const sorry =
  /\b(?:sorry|apolog\w+|my bad|my fault|my mistake|won't happen|you're right|please|officer|sir|ma'am|thank|thanks|understood|slow down|didn't (?:mean|realize|notice|see))\b/i;
const boast =
  /\b(?:clean record|record is clean|never (?:been|got|had|gotten)|first time|no tickets|didn't do (?:anything|nothing|shit)|always drive)\b/i;

export function temper(said) {
  // "That was stupid, sorry" is an apology, not an insult.
  if (rude.test(said) && !/\bsorry\b|\bmy bad\b/i.test(said)) return "rude";
  if (boast.test(said)) return "boast";
  return sorry.test(said) ? "polite" : "plain";
}
// What the officer may do about it.
export function fair(said, { chased, record }) {
  const mood = temper(said);
  const marked = !/^first stop/.test(record);
  if (mood === "rude") return ["write_ticket"];
  if (mood === "boast" && marked) return ["write_ticket", "give_warning"];
  return chased ? ["give_warning"] : ["give_warning", "let_go"];
}
const scripts = {
  write_ticket: {
    rude: "That mouth just got you another ticket. Have a nice day.",
    boast: "The computer says otherwise. That's an extra ticket for lying.",
  },
  give_warning: {
    chased: "You're lucky nobody got hurt. Next time, pull over.",
    polite: "Appreciate the attitude. Consider this a warning.",
    plain: "Consider this a warning. Keep it under 55.",
  },
  let_go: { plain: "All good here. Drive safe." },
};
// A claim about the past gets looked up before anything else.
export function choices(said, stop) {
  const mood = temper(said);
  if (mood === "boast") return ["check_record", ...fair(said, stop)];
  // Questions get an answer, not a lookup.
  const asks = /\?|^(?:\(|what|why|who|how|am i|can i|did i|is )/i.test(said);
  return mood === "plain" && !asks
    ? ["check_record", ...fair(said, stop)]
    : fair(said, stop);
}
export function script(action, said, chased) {
  const set = scripts[action];
  return (chased && set.chased) || set[temper(said)] || set.plain || Object.values(set)[0];
}
const charges = {
  rude: "Disrespecting an officer",
  boast: "Lying to an officer",
};
// A line has to match what actually happens to the driver.
export function matches(action, say) {
  if (!say || say.length > 190) return false;
  // Orders to nobody, or the driver's own words repeated back.
  if (/\b(?:write|note) (?:it|this|that|the ticket|a ticket)\b|^fuck/i.test(say)) return false;
  const threat = /\b(?:tickets?|fined?|arrest\w*|jail|cuffs|station|lie|lying|liar)\b/i.test(say);
  return action === "write_ticket" ? !/\b(?:warning|free to go|let you go)\b/i.test(say) : !threat;
}

// Before the lookup, an officer can't know what the computer will say.
export const unsure = (say) =>
  !!say &&
  say.length < 150 &&
  /\b(?:check|see|look|computer|record|system|run)\b/i.test(say) &&
  !/\d|\b(?:one|two|three|four|five|stops?|tickets?|otherwise|warning)\b/i.test(say);

export function pullover({ police, speak, mute }) {
  const $ = (id) => document.getElementById(id);
  const panel = $("officer"),
    line = $("officerLine"),
    reply = $("officerReply"),
    field = $("officerText");
  let scene = null,
    earlier = "",
    timer,
    busy = false,
    turns = 0;
  const live = () => scene && police.scene === scene;
  function close() {
    scene = null;
    busy = false;
    clearTimeout(timer);
    panel.hidden = true;
    field.blur();
  }
  async function say(text) {
    line.textContent = text;
    panel.hidden = false;
    earlier = (earlier + ' You said: "' + text + '"').slice(-380).trim();
    await speak(text, "officer");
  }
  function listen() {
    if (!live()) return close();
    busy = false;
    reply.hidden = false;
    clearTimeout(timer);
    timer = setTimeout(() => answer("(says nothing)"), 12000);
  }
  function opening() {
    const { chased, reason } = scene;
    const mph = reason.match(/(\d+) mph/)?.[1];
    if (chased)
      return /wanted/.test(reason)
        ? "Hands where I can see them. Your car matches one we're looking for. Why did you run?"
        : "Hands where I can see them. You want to tell me what that was about?";
    if (mph)
      return "Afternoon. " + mph + " in a 55. Where's the fire?";
    return "Afternoon. Just a routine check. Anything I should know about?";
  }
  async function begin(next) {
    close();
    scene = next;
    earlier = "";
    turns = 0;
    busy = true;
    reply.hidden = true;
    const mine = scene;
    await say(opening());
    if (scene === mine) listen();
  }
  async function answer(said) {
    if (!live() || busy) return;
    const mine = scene;
    busy = true;
    turns++;
    clearTimeout(timer);
    reply.hidden = true;
    field.value = "";
    line.textContent = said.startsWith("(") ? "…" : "“" + said + "”";
    const { chased, reason } = mine,
      record = police.history;
    const allowed = fair(said, { chased, record });
    let result = {};
    try {
      const res = await fetch("/api/officer", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ reason, said: said.slice(0, 280), before: earlier, record, options: choices(said, { chased, record }) }),
        signal: AbortSignal.timeout(9000),
      });
      if (res.ok) result = await res.json();
    } catch {}
    if (scene !== mine || !live()) return;
    if (result.checked) {
      // The officer really looks you up before making up their mind.
      await say(unsure(result.first) ? result.first : "Let's see what the computer says.");
      if (scene !== mine || !live()) return;
      await speak("Record shows " + record + ".", "dispatch");
      if (scene !== mine || !live()) return;
    }
    // Keep talking once if the officer asked something back.
    if (!result.action && !result.checked && turns < 2 && allowed[0] !== "write_ticket" && result.say?.endsWith("?")) {
      await say(result.say);
      if (scene === mine) listen();
      return;
    }
    const action = allowed.includes(result.action) ? result.action : allowed[0];
    const good = action === result.action && matches(action, result.say);
    await say(good ? result.say : script(action, said, chased));
    if (scene !== mine || !live()) return;
    const event = police.decide(action, charges[temper(said)] ?? "Extra ticket");
    close();
    return event;
  }
  for (const button of reply.querySelectorAll("button[data-say]"))
    button.onclick = () => answer(button.dataset.say);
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
    // Speech goes to the officer, apart from short orders to the car itself.
    hear(text) {
      if (!live()) return false;
      const order = speechOrder(text);
      const driving = order && text.trim().split(/\s+/).length < 4 && !/sorry|thank|officer/i.test(text);
      if (driving) return false;
      if (!busy) answer(text);
      return true;
    },
  };
}
