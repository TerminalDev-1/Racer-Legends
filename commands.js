import { places } from "./navigation.js";
import { vocabulary, exploreCommand } from "./explore.js";
export const KM = 1.609344;
export const MAX_MPH = 302;
export const MAX_SPEED = MAX_MPH * KM;
const small =
  "zero one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen eighteen nineteen".split(
    " ",
  );
const tens =
  "zero ten twenty thirty forty fifty sixty seventy eighty ninety".split(" ");
function words(n) {
  if (n < 20) return small[n];
  const unit = n >= 100 ? 100 : 10;
  const first =
    n >= 100
      ? small[Math.floor(n / 100)] + " hundred"
      : tens[Math.floor(n / 10)];
  return first + (n % unit ? " " + words(n % unit) : "");
}
const gpsWords = [
  "turn right",
  "turn left",
  "at the next intersection",
  "take the next",
  "make a",
  "turn",
  "straight",
  "drive to that stop",
  "stop sign",
  "stop at the next stop sign",
  "park next to that building on the right",
  "on the left",
  "by",
  "beside",
  "near",
  "this",
  "over there",
  "here",
  "pull over",
  "side",
  "my",
  "which",
  "one",
  "there",
  "the building",
  "the next building",
  "that one",
  "garage",
  "go to garage",
  "the garage",
  "to the garage",
  "and then get out",
  "when we arrive",
  "after that",
  "then",
  "cancel",
  "never mind",
  "where",
  "head to",
  "can you",
  "could you",
  "i want to",
  "let's",
  "speed up to about forty miles per hour",
  "around",
  "roughly",
  "approximately",
  "three hundred and two",
  "top speed",
  "full speed",
  "maximum speed",
  "mph",
  "yes",
  "no",
  "open gps",
  "open g p s",
  "open phone",
  "close gps",
  "close phone",
  "show map",
  "hide map",
  "open map",
  "stop navigation",
  "cancel navigation",
  "cancel route",
  "drive to the",
  "navigate to",
  "take me to",
  "downtown",
  ...Object.keys(places).map((k) => k.toLowerCase()),
];
const numbers = new Map();
for (let i = 0; i <= 999; i++) {
  numbers.set(words(i), i);
  if (i >= 100) numbers.set(words(i).replace("one hundred", "a hundred"), i);
}
export const grammar = JSON.stringify([
  ...gpsWords,
  "oh actually turn right",
  "oh actually turn left",
  "um",
  "uh",
  "okay",
  "well",
  "you know",
  "hang on",
  "wait",
  "no actually",
  "i mean",
  "scratch that",
  "change of plan",
  "forget that",
  "do that instead",
  "make that",
  "instead of that",
  "never mind",
  "steer right",
  "steer left",
  "go left",
  "go right",
  "take a right",
  "take the next left",
  "make a right turn",
  "at the next junction",
  "at the next light",
  "bear right",
  "bear left",
  "next right",
  "next left",
  "keep going",
  "go straight",
  "straight on",
  "go faster",
  "faster",
  "slower",
  "floor it",
  "hit the gas",
  "give it some gas",
  "hit the brakes",
  "come to a stop",
  "full stop",
  "hold this speed",
  "keep this speed",
  "put",
  "on the queue",
  "to the queue",
  "to my queue",
  "add this to the queue",
  "put this on the queue",
  "add this to the backlog",
  "queue",
  "queue up",
  "add",
  "add to the queue",
  "up next",
  "afterwards",
  "when you are done",
  "followed by",
  "and after that",
  "clear the queue",
  "clear the backlog",
  "cancel the last request",
  "remove the last command",
  "skip this",
  "skip ahead",
  "do the next one",
  "what is next",
  "what's next",
  "what is in the queue",
  "what's in the queue",
  "how fast am i going",
  "how fast are we going",
  "accelerate to",
  "accelerate to one hundred and forty miles per hour",
  "accelerate to one forty",
  "one four zero",
  "one hundred forty",
  "get up to",
  "bring it up to",
  "take it up to",
  "increase speed to",
  "increase the speed to",
  "set my speed to",
  "set the speed to",
  "set cruise control to",
  "cruise at",
  "slow to",
  "reduce speed to",
  "drop to",
  "bring it down to",
  "go up to",
  "miles per hour",
  "m p h",
  "speed up by",
  "slow down by",
  "increase by",
  "decrease by",
  "more",
  "less",
  "by",
  "about",
  "roughly",
  "like",

  "where are we going",
  "how far",
  "how far is it",
  "how much further",
  "how far away is it",
  "what time is it",
  "what is the weather",
  "what is the time",
  "where are we headed",
  "what's the weather",
  "what's the time",

  "walk out and open your phone to get to the garage",
  "open my phone",
  "pull out your phone",
  "get your phone out",
  "use your phone",
  "bring up the map",
  "get directions to",
  "guide me to",
  "walk to",
  "run to",
  "walk there",
  "run there",
  "drive there",
  "get there",
  "on foot",
  "by car",
  "instead",
  "actually",
  "let us",
  "directions",
  "show me the way to",
  "take me there",
  "get to",
  "the car",
  "go there",
  "from here",
  "on my phone",
  "please",
  "let me",
  "can we",
  "could we",
  "let me out",
  "i would like to",
  "now",
  "change it to",
  "weather",
  "time",
  "weather cycle",

  "accelerate to one hundred and sixty miles per hour",
  "accelerate to seventy",
  "speed up to",
  "drive at",
  "cruise at",
  "walk fifteen steps",
  "steps",
  "thousand",
  "accelerate",
  "accelerate immediately",
  "accelerate now",
  "go",
  "drive",
  "speed up",
  "boost",
  "stop",
  "brake",
  "slow down",
  "go down to",
  "go to",
  "slow down to",
  "set speed to",
  "down to",
  "miles per hour",
  "miles an hour",
  "pause",
  "resume",
  "restart",
  "play again",
  "microphone off",
  "and",
  "please",
  "[unk]",
  ...vocabulary,
  ...small,
  ...tens,
  "a hundred",
  "one hundred",
  "two hundred",
]);
const speedUnits = / (?:miles (?:per|an) hour|mph|miles)$/;
function spokenNumber(value) {
  const normalized = value
    .replace(/^(?:about|around|roughly|approximately|like) /, "")
    .replace("hundred and ", "hundred ")
    .replace(
      /^(one|two) (twenty|thirty|forty|fifty|sixty|seventy|eighty|ninety)/,
      "$1 hundred $2",
    );
  if (/^\d+$/.test(normalized)) return Number(normalized);
  if (numbers.has(normalized)) return numbers.get(normalized);
  const digits = normalized
    .split(" ")
    .map((word) => (word === "oh" ? 0 : small.indexOf(word)));
  if (digits.length <= 3 && digits.every((n) => n >= 0 && n < 10))
    return Number(digits.join(""));
}
const aliases = new Map([
  ["Boost", /^(floor it|hit the gas|give it some gas|boost now)$/],
  ["Stop", /^(hit the brakes|come to a stop|full stop|brakes)$/],
  ["Drive", /^(go straight|straight on|keep going|drive straight)$/],
  ["Hold", /^(hold this speed|keep this speed)$/],
  [
    "QueueStatus",
    /^(what(?: is|'s) (?:up )?next|what(?: is|'s) in (?:the )?(?:queue|backlog))$/,
  ],
  ["SpeedStatus", /^how fast (?:am i|are we) going$/],
  [
    "ClearQueue",
    /^(?:cancel|clear|empty) (?:the )?(?:queue|backlog|pending (?:commands|requests))$/,
  ],
  [
    "UndoQueue",
    /^(?:cancel|remove|drop|undo) (?:the )?last(?: (?:request|one|command|step))?$/,
  ],
  ["Skip", /^(?:skip(?: this| ahead| this one)?|do the next one)$/],
]);
export function command(raw, final = true) {
  const text = raw
    .toLowerCase()
    .replace(/\bm p h\b/g, "mph")
    .replace(/\bg p s\b/g, "gps")
    .replace(/\bcentre\b/g, "center")
    .replace(/[-.,!?]/g, " ")
    .replace(/\bplease\b/g, "")
    .replace(/\s+/g, " ")
    .trim();
  if (!text) return;
  if (final) {
    // Corrections apply to the latest instruction, even if the recognizer
    // grouped two utterances into one transcript.
    const clean = text.replace(
      /^(?:(?:um|uh|oh|well|okay|you know|like|hey|wait|hang on) )+/,
      "",
    );
    if (clean !== text) return command(clean);
    if (/^(?:scratch that|forget that)$/.test(text)) return { mode: "Cancel" };
    const correction = text.match(
      /^(?:.* )?(?:actually|scratch that|change of plan|forget that|instead of that|i mean|no instead|no) (.+)$/,
    );
    if (correction || text.endsWith(" instead")) {
      const revised = correction ? correction[1] : text.slice(0, -8);
      const action = command(revised);
      if (action) return { mode: "Replace", action };
      return;
    }
    for (const [mode, pattern] of aliases)
      if (pattern.test(text)) return { mode };
    if (
      /^(?:accelerate to|speed up to|set (?:the |my )?speed to|cruise at)$/.test(
        text,
      )
    )
      return { mode: "Ask", topic: "speed" };
    if (/^(go faster|faster|slower)$/.test(text))
      return { mode: "Adjust", delta: text === "slower" ? -10 : 10 };
    const relative = text.match(
      /^(speed up|slow down|increase|decrease) by (.+)$/,
    );
    if (relative) {
      const delta = spokenNumber(relative[2].replace(speedUnits, ""));
      if (delta > 0 && delta <= MAX_MPH)
        return {
          mode: "Adjust",
          delta: /down|decrease/.test(relative[1]) ? -delta : delta,
        };
      return;
    }
    const plain = spokenNumber(text);
    if (plain !== undefined && plain <= MAX_MPH)
      return { mode: "Number", mph: plain };

    if (
      /^(?:where are we (?:going|headed)|how far(?: away)?(?: is it)?|how much further)$/.test(
        text,
      )
    )
      return { mode: "TripStatus" };
    if (/^(?:what time is it|what(?: is|'s) the (?:time|weather))$/.test(text))
      return { mode: "Conditions" };
    const phrase = text
      .replace(
        /^(?:add|put) (.+?) (?:on|to) (?:my|the) (?:queue|backlog)$/,
        "then $1",
      )
      .replace(
        /^(?:add|put) (?:this )?(?:on|to) (?:my|the) (?:queue|backlog) /,
        "then ",
      )
      .replace(
        /^(?:turn|steer) (?:to )?(?:my |the )?(right|left) now$/,
        "turn $1",
      )
      .replace(
        /^(boost|drive|turn right|turn left) (?=(?:turn |steer |accelerate to |boost$))/,
        "$1 then ",
      )
      .replace(
        /^(?:at the next (?:intersection|junction|light) )?(?:steer|go|bear|take the|take the next|next|turn to the) (left|right)(?: turn)?$/,
        "turn $1",
      )
      .replace(
        /^(?:at the next (?:intersection|junction|light) )turn (left|right)$/,
        "turn $1",
      )
      .replace(/ (?:at the next junction|at the next light)$/, "")
      .replace(
        /^(?:make that|change it to|set (?:my |the )?speed to|set cruise control to|increase (?:the )?speed to|get up to|take it up to|bring it up to|go up to) /,
        "accelerate to ",
      )
      .replace(
        /^(?:slow to|reduce speed to|drop to|bring it down to) /,
        "down to ",
      )
      .replace(
        /^(?:add to the queue|add|queue up|queue|up next|afterwards|when you are done|and after that|followed by) /,
        "then ",
      )
      .replace(
        /^(?:now |actually |can we |could we |can you |could you |i want to |i would like to |let us |let's )/,
        "",
      )
      .replace(/ (?:instead|from here|on my phone)$/, "")
      .replace(/^(?:pull out|use|bring up) /, "open ")
      .replace(/^(?:get (?:your|my) phone out)/, "open phone")
      .replace(/\b(?:your|my) (phone|gps|map)\b/g, "the $1")
      .replace(/^let me out/, "get out")
      .replace(
        /^(open (?:the )?(?:phone|gps|map)) (?:to |and )?(?:get to|guide me to|show me the way to|get directions to|navigate to) /,
        "$1 and find ",
      )
      .replace(
        /^(?:guide me to|get directions to|show me the way to|get to) /,
        "find ",
      );

    if (phrase !== text) return command(phrase);
    const follow = phrase.match(
      /^(?:and then|then|and|after that|when we arrive) (.+)$/,
    );
    if (follow) {
      const action = command(follow[1]);
      if (action)
        return action.mode === "Then" ? action : { mode: "Then", action };
    }
    const parts = phrase
      .replace(
        /^open (?:the )?(?:gps|phone|map) and (?=drive |go |navigate |take )/,
        "",
      )
      .split(/ (?:and then|then|and after that|after that|followed by) /)
      .flatMap((part) =>
        part.split(
          / and (?=(?:steer|boost|brake|hold|slow|cruise|set|make|take|honk|horn|look|close|open|show|use|find|park|pull|turn|stop|get|go|drive|take|walk|run|exit|navigate|speed|accelerate|head)\b)/,
        ),
      );
    if (parts.length > 1) {
      const actions = parts
        .map((part) => command(part))
        .flatMap((a) => (a?.mode === "Sequence" ? a.actions : [a]));
      if (actions.every(Boolean)) return { mode: "Sequence", actions };
      return;
    }
    if (/^(?:cancel|never mind|no)$/.test(text)) return { mode: "Cancel" };
    if (/^(?:top|full|maximum) speed$/.test(text))
      return { mode: "Target", mph: MAX_MPH, down: false };
    if (/^(?:drive|go|navigate|head|take me) to(?: the)?$/.test(text))
      return { mode: "Ask", topic: "destination" };
    if (/^(?:turn|take the next turn)$/.test(text))
      return { mode: "Ask", topic: "turn" };
    const turn = text.match(
      /^(?:turn |take (?:a |the next )?|make (?:a )?)(left|right)(?: turn)?(?: at (?:the )?(?:next )?(?:stop|intersection|stop sign))?$/,
    );
    if (turn) return { mode: "Turn", side: turn[1] };
    const side = text.match(
      /^(?:(?:on |to )?(?:the |my )?)?(left|right)(?: side)?$/,
    );
    if (side) return { mode: "Side", side: side[1] };
    if (
      /^(?:(?:drive to|go to|stop at|take me to|head to) )?(?:that |the |this |the next |next )?stop(?: sign)?$/.test(
        text,
      ) &&
      text !== "stop"
    )
      return { mode: "Landmark" };
    if (/^(?:go|drive|take me) back there$/.test(text))
      return { mode: "RepeatPlace" };
    if (
      /^(?:go|drive|take me) (?:to )?(?:there|that one|that place)$/.test(text)
    )
      return { mode: "Ask", topic: "destination" };
    const parking = text.match(
      /^(?:park|pull over|drive to|go to|take me to|stop)(?: (?:next to|beside|by|near|at))?(?: (?:that|the|this|a|the next|next))?(?: (building|one|there|here))?(?: (?:on )?(?:the |my )?(left|right)(?: side)?)?$/,
    );
    if (
      parking &&
      (/^(park |pull over|park$)/.test(text) || parking[1] || parking[2])
    ) {
      if (/^(?:park|park here)$/.test(text)) return { mode: "Stop" };
      return {
        mode: "Park",
        side: parking[2],
        building: parking[1] === "building",
      };
    }
    if (/^(?:that|the|this) building$/.test(text))
      return { mode: "Park", building: true };
    if (
      /^(?:on foot|walk there|run there|drive there|by car|take me there|get there)$/.test(
        text,
      )
    )
      return {
        mode: "ContinueTrip",
        travel: /drive|car/.test(text)
          ? "drive"
          : text.includes("run")
            ? "run"
            : /walk|foot/.test(text)
              ? "walk"
              : "auto",
      };
    const travel = text.match(/^(walk|run|find) (?:to )?(?:the )?(.+)$/);
    if (travel) {
      const destination = Object.keys(places).find(
        (k) => k.toLowerCase() === travel[2],
      );
      if (destination)
        return {
          mode: "Navigate",
          destination,
          travel: travel[1] === "find" ? "auto" : travel[1],
        };
    }
    if (/^(?:walk to|run to|get directions|directions|find)$/.test(text))
      return { mode: "Ask", topic: "destination", travel: text.split(" ")[0] };
    const named = Object.keys(places).find(
      (name) => name.toLowerCase() === text.replace(/^the /, ""),
    );
    if (named) return { mode: "Navigate", destination: named, travel: "auto" };

    if (/^(?:open |show )?(?:the )?(gps|phone|map)$/.test(text))
      return { mode: "Phone" };
    if (/^(?:close|hide) (?:the )?(gps|phone|map)$/.test(text))
      return { mode: "Hide" };
    if (/^(cancel navigation|cancel route|stop navigation)$/.test(text))
      return { mode: "Cancel" };
    const trip = text.match(
      /^(?:open (?:the )?(?:gps|phone|map) (?:and )?)?(?:drive|go|navigate|take me|head) (?:to )?(?:the )?(.+)$/,
    );
    if (trip) {
      const destination = Object.keys(places).find(
        (name) =>
          name.toLowerCase() ===
          (trip[1] === "downtown" ? "city center" : trip[1]),
      );
      if (destination) return { mode: "Navigate", destination };
    }
    const explore = exploreCommand(text, numbers);
    if (explore) return explore;
  }
  // Respond to urgent commands as soon as the recognizer has the words.
  if (/^(stop|brake)$/.test(text)) return { mode: "Stop" };
  if (/^(boost|accelerate (immediately|now))$/.test(text))
    return { mode: "Boost" };
  if (final && /^(accelerate|speed up|drive)$/.test(text))
    return { mode: "Drive" };
  if (!final && !/ (?:miles (?:per|an) hour|mph)$/.test(text)) return;
  if (text === "go") return { mode: "Drive" };
  if (text === "slow down") return { mode: "Stop" };
  if (text === "play again") return { mode: "Restart" };
  if (text === "microphone off") return { mode: "Off" };
  if (["pause", "resume", "restart"].includes(text))
    return { mode: text[0].toUpperCase() + text.slice(1) };
  const prefix =
    /^(?:(?:go |slow )?down to |go to |set speed to |(?:accelerate|speed up|drive|cruise) (?:to |at )?|to )/;
  if (!prefix.test(text) && !speedUnits.test(text)) return;
  const mph = spokenNumber(text.replace(prefix, "").replace(speedUnits, ""));
  if (mph === undefined || mph > MAX_MPH) return;
  return { mode: "Target", mph, down: /\bdown\b/.test(text) };
}
// Plain “drive” follows `limit`, the sign on the road the car is on.
export function stepVoice(speed, order, dt, limit = 55) {
  const { mode, mph } = order;
  const target =
    mode === "Target"
      ? mph * KM
      : mode === "Stop"
        ? 0
        : mode === "Boost"
          ? MAX_SPEED
          : limit * KM;
  const delta = target - speed;
  // Soft braking ramps in, then tapers at the target. Clamp each step to prevent hunting.
  const braking =
    mode === "Stop"
      ? Math.min(30, 6 + order.elapsed * 22, 5 + speed * 1.25)
      : Math.min(45, 6 + Math.abs(delta) * 1.5);
  const rate =
    delta < 0
      ? braking
      : mode === "Boost"
        ? 32
        : mode === "Drive"
          ? 14
          : Math.max(15, 23 - speed * 0.02);
  const next = speed + Math.sign(delta) * Math.min(Math.abs(delta), dt * rate);
  const action =
    next === target
      ? target === 0
        ? "Stopped"
        : "Cruise"
      : delta < 0
        ? "Brake"
        : mode === "Boost"
          ? "Boost"
          : "Drive";
  return { speed: next, action };
}
