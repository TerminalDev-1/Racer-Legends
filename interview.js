// A police interview as a real conversation: a list of questions, answers that
// get checked against what the game knows, follow-ups, and a limit to how much
// the officer will take. LFM3 writes the reactions. Everything that decides
// the outcome happens here, so it is always fair and never random.

// ---- What the driver said ---------------------------------------------------
const threat =
  /\b(?:kill|shoot|stab|punch|hit|beat|smack|slap|fight|hurt|choke|swing on|knock|run over|run) (?:the (?:shit|hell) out of )?(?:you|your|u|y'all)\b(?! (?:up|for|about|a question))|\bcatch (?:these|my) hands\b/i;
// Aimed at the officer whatever the rest of the sentence says.
const insult =
  /\b(?:(?:fuck|f[*#@-]+k?|eff|screw|forget)(?:ing|in)? (?:you|u|off|yourself|y'all|pigs?|cops?|this cop|the (?:police|cops)|all of you)|suck (?:my|it|a|on)|go to hell|go fuck|kiss my|eat (?:shit|a|my)|piss off|get (?:lost|fucked|bent)|get out (?:of )?my face|shut (?:the (?:\S+ ))?(?:up|your)|bitch(?:es|ass)?|b[*#@]+h?|ass ?holes?|a[*#@]+holes?|jack ?ass|dick ?heads?|pricks?|mother ?f\S*|bastards?|pigs?|bacon|donuts?|doughnuts?|acab|your (?:mom|mama|momma|mother|wife|daddy)|hate (?:you|cops|the police|pigs)|power trip|(?:get|got) a (?:real|actual) job|rent a cop|you(?:'re| are)? (?:\w+ ){0,3}(?:suck|stink|joke|worthless|useless|pathetic|annoying|corrupt|dirty|crooked|weak|soft|broke))\b/i;
// Insults unless the driver is talking about themselves or the situation.
const name =
  /\b(?:idiots?|morons?|stupid|dumb(?:ass)?|losers?|clowns?|bozos?|fat(?:ass|so)?|ugly|punks?|trash|garbage|hoes?|pussy|pussies|cowards?|dicks?|creep|weirdo|fool)\b/i;
const aside =
  /\b(?:i'm|i am|i was|i feel|i've been|that was|that's|it was|it's|this is|me being|my|such an?)\b[^.,!?;]*/gi;
const curse =
  /\b(?:\w*fuck\w*|f[*#@]+\w*|\w*shit\w*|s[*#@]+t?|damn\w*|god ?damn\w*|ass|\w+ass|crap|wtf|what the hell|hell no|hell yeah|bitch\w*|bull ?shit)\b|\bf\*+|\bs\*+/i;
const sorry =
  /\b(?:sorry|apolog\w+|my bad|my fault|my mistake|won't happen|you're right|you are right|i messed up|i screwed up|i was wrong|forgive)\b/i;
const thanks = /\b(?:officer|sir|ma'am|thank you|thanks|understood|appreciate)\b/i;
const lawyer = /\b(?:lawyers?|attorney|legal (?:aid|counsel))\b/i;
const refuse =
  /\b(?:no comment|plead the fifth|the fifth|remain silent|none of your|not your business|not (?:saying|answering|talking|telling)|(?:won't|ain't|don't have to) (?:say|answer|talk|tell)|why should i|make me)\b/i;
const asks =
  /\?\s*$|^(?:what|why|who|how|when|am i|are you|can i|can you|did i|is (?:this|that|there)|do you|for what)\b/i;
const yes =
  /^(?:yes|yeah|yea|yep|yup|sure|of course|correct|right|true|uh huh|mhm|guilty|it is|i do|i am|i did|i have|i will|fine|okay|ok|maybe|a few|once|twice|couple)\b/i;
const no =
  /^(?:no|nope|nah|never|not|negative|i don't|i didn't|i haven't|i won't|i wasn't|i've never|nothing|none|nobody|hell no)\b/i;

const tens = { twenty: 20, thirty: 30, forty: 40, fifty: 50, sixty: 60, seventy: 70, eighty: 80, ninety: 90 };
const ones = { one: 1, two: 2, three: 3, four: 4, five: 5, six: 6, seven: 7, eight: 8, nine: 9 };
export function spokenNumber(said) {
  const t = said.toLowerCase().replace(/-/g, " ");
  const digits = t.match(/\b(\d{1,3})\b/);
  if (digits) return Number(digits[1]);
  const m = t.match(/\b(?:(a|one|two) )?(hundred)?(?: and)? ?(twenty|thirty|forty|fifty|sixty|seventy|eighty|ninety)?(?: (one|two|three|four|five|six|seven|eight|nine))?\b(?=.*)/g);
  for (const part of m ?? []) {
    const words = part.trim().split(/\s+/);
    if (!words.some((w) => w in tens || w === "hundred")) continue;
    let n = 0;
    for (const w of words) {
      if (w === "hundred") n = (n || 1) * 100;
      else if (w === "a") n = 1;
      else n += tens[w] ?? ones[w] ?? 0;
    }
    return n;
  }
}

export function read(raw) {
  const said = raw.trim().replaceAll("’", "'");
  const apology = sorry.test(said);
  // What is left is about somebody else.
  const aimed = said.replace(aside, " ");
  const rude = insult.test(said) || (!apology && name.test(aimed));
  return {
    said,
    silent: said.startsWith("("),
    threat: threat.test(said),
    // "That was stupid, sorry" is an apology. "Sorry you're a pig" is not.
    rude: rude || threat.test(said),
    curse: curse.test(said),
    sorry: apology && !rude,
    polite: (apology || thanks.test(said)) && !rude,
    lawyer: lawyer.test(said),
    refuse: refuse.test(said),
    asks: asks.test(said),
    yes: yes.test(said),
    no: no.test(said),
  };
}

// ---- The questions ----------------------------------------------------------
// `judge` compares an answer with the facts: "lie" comes with the evidence,
// "true" and "admit" count for the driver, "vague" gets pressed again.
const lie = (line) => ({ verdict: "lie", line }),
  honest = (line) => ({ verdict: "true", line }),
  plain = { verdict: "plain" },
  vague = { verdict: "vague" },
  admit = { verdict: "admit" };
const mentions = (said, list) =>
  list.find((item) => said.toLowerCase().includes(item.toLowerCase()));
const tactic = { spike_strip: "a spike strip", roadblock: "a roadblock", pit_maneuver: "a ram to the back end", box_in: "a cruiser across your nose" };

export const bank = {
  hurry: {
    ask: () => "Where's the fire?",
    press: () => "I asked you something. What's the hurry?",
    chips: () => ["Sorry, I wasn't paying attention", "I'm late for work", "Mind your own business"],
    judge: (a) =>
      /wasn't speeding|not speeding|didn't speed/i.test(a.said)
        ? lie("The radar disagrees. So does everybody you passed.")
        : a.sorry ? admit : plain,
  },
  anything: {
    ask: () => "Anything in the car I should know about?",
    press: () => "Simple question. Anything in the car I should know about?",
    chips: () => ["No, nothing in here", "Just my groceries", "Why, you want some?"],
    judge: (a) =>
      /\b(?:drugs?|weed|coke|gun|weapon|knife|body|bodies|bomb|stolen|cash|money)\b/i.test(a.said) && !a.no
        ? { verdict: "odd", line: "That is not a thing you say to a police officer as a joke.", follow: "explain" }
        : plain,
  },
  explain: {
    ask: () => "You want to explain that one?",
    press: () => "I'm not laughing. Explain it.",
    chips: () => ["It was a joke, sorry", "You heard me", "Forget I said it"],
    judge: (a) => (a.sorry || /jok|kidding|forget/i.test(a.said) ? admit : plain),
  },
  speed: {
    ask: () => "How fast do you think you were going?",
    press: () => "Give me a number. How fast?",
    chips: (f) => ["About " + f.mph, "I was doing 55", "Fast enough"],
    judge(a, f) {
      const n = spokenNumber(a.said);
      if (n === undefined) {
        if (/limit|legal|normal|not (?:that )?fast|slow|wasn't speeding/i.test(a.said))
          return lie("I clocked you at " + f.mph + " in a 55.");
        return /fast|speeding|over|too much/i.test(a.said) ? admit : vague;
      }
      if (n < f.mph - 6)
        return lie("Radar says " + f.mph + ". You're " + (f.mph - n) + " short.");
      return honest("That's about right. I've got you at " + f.mph + ".");
    },
  },
  trip: {
    ask: (f) => (f.cell ? "Where were you headed?" : "Where are you headed?"),
    press: () => "It's not a trick question. Where are you going?",
    chips: (f) => [f.trip ? "To " + f.trip : "Nowhere, just driving", f.trip === "Marina" ? "Old Town" : "The Marina", "None of your business"],
    judge(a, f) {
      const place = mentions(a.said, f.places);
      if (f.trip) {
        if (place === f.trip) return honest("Matches the GPS on your dash.");
        if (place || /nowhere|around|cruis|just driving|home|work/i.test(a.said))
          return lie("Your GPS says " + f.trip + ". I can read it from here.");
        return a.asks ? vague : plain;
      }
      if (f.job && /\bhome\b|nowhere/i.test(a.said))
        return lie("You've got an open " + f.job + " shift. Somebody's waiting on you.");
      return plain;
    },
  },
  record: {
    ask: () => "Ever been pulled over before?",
    press: () => "Yes or no. Have we met before?",
    chips: (f) => [f.seen ? "Yeah, a few times" : "No, first time", f.seen ? "Never, I've got a clean record" : "Plenty of times", "Look it up yourself"],
    lookup: true,
    judge(a, f) {
      const denies = a.no || /never|clean|first time|no tickets/i.test(a.said);
      const admits = a.yes || /\b(?:few|once|twice|times|couple|lots?|plenty|many|before)\b/i.test(a.said) || spokenNumber(a.said);
      if (!denies && !admits) return vague;
      if (denies)
        return f.seen
          ? lie("Computer shows " + f.record + ". That's not clean.")
          : honest(f.cell ? "First time. Hell of a way to start." : "Clean. That checks out.");
      return f.seen
        ? honest("Yeah, " + f.record + ". At least you said it.")
        : honest(f.cell ? "Your file was empty. Until today." : "Computer's got nothing on you, so relax.");
    },
  },
  work: {
    ask: () => "What do you do for work?",
    press: () => "Work. What do you do for a living?",
    chips: (f) => [f.job ? "I'm a " + f.job : "Nothing right now", f.job === "Teller" ? "I'm a barista" : "I work at the bank", "What do you do, eat donuts?"],
    judge(a, f) {
      const role = mentions(a.said, f.roles);
      if (f.job) {
        if (role === f.job) return honest("That's what your file says too.");
        if (role || a.no || /nothing|unemployed|no job/i.test(a.said))
          return lie("Your file says " + f.job + ".");
        return plain;
      }
      return role ? lie("There's no " + role + " shift under your name.") : plain;
    },
  },
  car: {
    ask: () => "Is this your car?",
    press: () => "The car. Is it yours?",
    chips: () => ["Yes, it's mine", "It's a friend's", "It is now"],
    judge: (a) =>
      a.no || /friend|borrow|stole|cousin|brother|not mine|rent|now\b/i.test(a.said)
        ? { verdict: "odd", line: "Not yours, then. Noted.", follow: "owner" }
        : plain,
  },
  owner: {
    ask: () => "So whose is it, and do they know you have it?",
    press: () => "Whose car is it?",
    chips: () => ["I'm kidding, it's mine", "My friend lent it to me", "No idea"],
    judge: (a) => (/kidding|jok|mine/i.test(a.said) ? admit : plain),
  },
  run: {
    ask: () => "Why did you run?",
    press: () => "You ran. I want to know why.",
    chips: () => ["I panicked, I'm sorry", "I didn't see you", "Because you're slow"],
    judge: (a, f) =>
      /didn't (?:run|see|hear|know|notice)|never (?:ran|saw)|wasn't running|not running|no idea/i.test(a.said) || (a.no && !a.sorry)
        ? lie(f.seconds + " seconds of lights and sirens, two cruisers. You saw us.")
        : a.sorry || /scared|panic|afraid|nervous|freaked|ticket|stupid/i.test(a.said) ? admit : plain,
  },
  dodge: {
    ask: (f) => "We put down " + tactic[f.tactic] + " and you kept going. What was the plan?",
    press: () => "What were you thinking out there?",
    chips: () => ["I wasn't thinking", "I never saw it", "It almost worked"],
    judge: (a) =>
      /didn't see|never saw|what (?:spike|road|cruiser)|no idea/i.test(a.said)
        ? lie("You looked right at it. We have it on the dash camera.")
        : a.sorry || /wasn't thinking|stupid|no plan/i.test(a.said) ? admit : plain,
  },
  heist: {
    ask: (f) => "Let's talk about " + f.robbed.name + ". Whose idea was that?",
    press: (f) => "You walked into " + f.robbed.name + " and walked out with a bag. Talk.",
    chips: () => ["Mine. I needed the money", "I wasn't there", "Your mom's"],
    judge: (a) =>
      /wasn't (?:me|there)|not me|didn't|never|no idea|don't know|what robbery|wrong (?:guy|person)/i.test(a.said) || (a.no && !a.sorry)
        ? lie("There are four cameras in there. You looked into every one of them.")
        : a.sorry || a.yes || /mine|needed|broke|my idea|money|bills|rent/i.test(a.said) ? admit : plain,
  },
  bag: {
    ask: () => "How much did you think was in the bag?",
    press: () => "The bag. How much was in it?",
    chips: (f) => ["About $" + f.robbed.amount, "What bag?", "Not enough"],
    judge(a, f) {
      if (/what (?:bag|money)|no bag|no idea|don't know|nothing|didn't take/i.test(a.said))
        return lie("The one we took off you. " + f.robbed.amount + " dollars, all of it counted.");
      return Number(a.said.replace(/,/g, "").match(/\d{2,5}/)?.[0]) === f.robbed.amount
        ? honest("To the dollar. You counted it.")
        : plain;
    },
  },
  foot: {
    ask: () => "Then you got out and ran. Where were you going on foot?",
    press: () => "Running down the street. What was that?",
    chips: () => ["I panicked", "I didn't run", "Cardio"],
    judge: (a) =>
      /didn't run|wasn't running|never ran/i.test(a.said)
        ? lie("My partner is still out of breath. You ran.")
        : a.sorry || /panic|scared|stupid/i.test(a.said) ? admit : plain,
  },
  attitude: {
    ask: () => "You talk to everybody like that, or just the police?",
    press: () => "I'm waiting. What's the problem here?",
    chips: () => ["Sorry, rough day", "Just the police", "Only pigs"],
    judge: (a) => (a.sorry || /rough|bad day|stress/i.test(a.said) ? admit : plain),
  },
  alone: {
    ask: () => "Was anybody else in on this?",
    press: () => "Anybody else involved? Yes or no.",
    chips: () => ["No, just me", "My co-pilot Nova", "I want a name for yours"],
    judge: (a) =>
      /nova|co.?pilot|passenger|friend/i.test(a.said)
        ? { verdict: "odd", line: "Nobody else was in that car. I checked." }
        : plain,
  },
  own: {
    ask: () => "Last chance. Are you going to own what you did today?",
    press: () => "Own it or don't. Which one is it?",
    chips: () => ["Yes. I did it, and I'm sorry", "No, I did nothing wrong", "Prove it"],
    judge: (a) =>
      a.no || /prove|nothing wrong|innocent|didn't do/i.test(a.said)
        ? { verdict: "deny", line: "Two cruisers and a dash camera say different." }
        : a.yes || a.sorry || /i did|i own|my fault/i.test(a.said) ? { verdict: "confess", line: "There it is. That wasn't so hard." } : vague,
  },
};

// ---- Reactions --------------------------------------------------------------
// The note tells the model what just happened. The lines are for when it is
// unavailable or writes something that does not fit. They take turns.
const reactions = {
  strike1: ["an insult, the first one. Cold, not shouting. Warn them once", [
    "Excuse me? Say that to my face again and see how this goes. That's one.",
    "Wow. Okay. You get exactly one of those for free.",
    "Careful. I was having a decent day until you opened your mouth.",
  ]],
  strike2: ["a second insult. Patience almost gone. One more and it's handcuffs", [
    "That's two. One more and you're wearing handcuffs.",
    "Strike two. You do not want to find out what three looks like.",
    "Keep going. The cuffs are right here on my belt.",
  ]],
  curse: ["swearing, but not at the officer. Dry remark about the language", [
    "Watch the language. I'm standing right here.",
    "Colorful. Try it again without the swearing.",
    "I've heard worse, but not from somebody in your position.",
  ]],
  sorry: ["an apology. Warm up a little", [
    "Alright. I appreciate that.",
    "Good. That's how this goes easier.",
    "Okay. We can work with that.",
  ]],
  polite: ["a polite answer. Stay professional", ["Alright, thank you.", "Okay. Fair enough.", "Good. Keep it like that."]],
  admit: ["an honest admission. Give them some credit", [
    "Honest. I don't get a lot of that.",
    "At least you're not lying to me.",
    "Okay. I respect that more than a story.",
  ]],
  plain: ["an ordinary answer. Acknowledge it in a few dry words", ["Uh huh. I'm writing that down.", "Okay. Moving on.", "Alright. Let's keep going."]],
  vague: ["not really an answer. Point that out", ["That's not an answer.", "You're dancing around it.", "Try that again, with an actual answer."]],
  silent: ["no answer at all, just staring. Point that out", ["Nothing? The silent treatment, then.", "I've got all day. You don't.", "Cat got your tongue."]],
  refuse: ["a refusal to answer. That's their right, but it doesn't help them", [
    "That's your right. It also goes in my notes.",
    "You can do that. It just makes me curious.",
    "Suit yourself. I'm still asking.",
  ]],
  asks: ["a question for the officer. Answer it plainly from the case", ["I ask the questions here.", "We'll get to that.", "You know why we're talking."]],
};
// What the officer says back to an insult depends on the insult.
const comebacks = [
  [/\bpigs?\b|bacon/i, ["Pig. Haven't heard that one since breakfast.", "Oink. Very original."]],
  [/donuts?|doughnuts?/i, ["Donut jokes. My kid tells better ones."]],
  [/your (?:mom|mama|momma|mother|wife|daddy)/i, ["Leave my family out of it.", "You want to bring my family into this? Bad idea."]],
  [/shut (?:the |up|your)/i, ["No, see, I'm the one who gets to talk.", "I'll stop talking when I have my answers."]],
  [/suck|kiss my|eat (?:shit|a|my)|dick/i, ["Keep it in your pants.", "That's a no from me, and from the body camera."]],
  [/real job|rent a cop/i, ["This is the job. Right now the job is you."]],
  [/hate (?:you|cops|the police)|acab/i, ["You don't have to like me. You have to answer me."]],
  [/fat|ugly/i, ["And yet you're the one sitting there sweating."]],
  [/idiots?|morons?|stupid|dumb|clown|loser|fool/i, ["One of us got caught today, and it wasn't me.", "Says the one getting questioned by the police."]],
  [/bitch|ass ?hole|bastard|prick/i, ["My mother calls me worse, and she likes me.", "I've been called that by better people."]],
  [/fuck|f[*#@-]|screw|piss off|go to hell|get (?:lost|bent)/i, [
    "Wow. You kiss your mother with that mouth?",
    "That's a bold thing to say to somebody with a badge.",
    "I get that a lot. Usually right before somebody's day gets worse.",
  ]],
];
const threatened = ["Did you just threaten a police officer? On camera?"];
export function comeback(said, count, isThreat) {
  const set = isThreat
    ? threatened
    : (comebacks.find(([pattern]) => pattern.test(said))?.[1] ?? reactions.strike1[1].map((l) => l.replace(/ That's one\.$/, "")));
  const tally = isThreat || count > 2 ? "" : count === 2 ? pick("two", ["That's two. One more and you're in handcuffs.", "Strike two. The next one comes with handcuffs."]) : pick("one", ["That's one.", "You get one of those. That was it.", "That's strike one."]);
  return (pick("back:" + set[0], set) + " " + tally).trim();
}
// Straight answers to the questions drivers actually ask.
function explain(said, f) {
  if (/(?:free to|can i|may i|let me) (?:go|leave)/i.test(said)) return "Not yet. We're not finished.";
  if (/arrest/i.test(said)) return f.cell ? "You're in an interrogation room. Take a guess." : "That depends on the next couple of minutes.";
  if (/\b(?:phone|call)\b/i.test(said)) return f.cell ? "You get one call, when we're finished." : "You can call whoever you like after this.";
  if (/\b(?:water|drink|bathroom|toilet|pee|smoke|cigarette|food|eat)\b/i.test(said)) return "When we're finished. The faster you talk, the faster that happens.";
  if (/\b(?:cuffs?|handcuffs)\b/i.test(said) && f.cell) return "The cuffs stay on until I'm done.";
  if (/your name|badge|who are you/i.test(said)) return "Officer Reyes, badge 2217. Write it down if you like.";
  if (/^(?:what|why|for what|how come|did i)\b/i.test(said) && /\b(?:stop\w*|pull\w*|do|did|wrong|problem|about|here|for|want)\b/i.test(said))
    return f.chased
      ? "Because you ran from two cruisers for " + f.seconds + " seconds."
      : f.mph
        ? "Because you did " + f.mph + " in a 55."
        : "Nothing yet. It's a random check, and your number came up.";
}
// A small model makes its point first and then rambles. Keep the point: stop
// after the first full sentence, where "Tacos." alone is not one yet.
export function brief(line = "") {
  const parts = line.match(/[^.!?]+[.!?]+["']?/g) ?? [];
  let out = "";
  for (const part of parts) {
    out += part;
    if (!/\?["']?$/.test(part) && out.trim().split(/\s+/).length > 3) break;
  }
  return out.trim();
}
// Anything the model writes has to pass this before it is spoken.
export function fits(line, mood, said = "", facts = {}) {
  if (!line || line.length < 6 || line.length > 170 || /\?\s*$/.test(line)) return false;
  if (/\b(?:driver|reyes|note|notes say|options?|the case)\b|[[\]<>{}]/i.test(line)) return false;
  const words = (t) => t.toLowerCase().replace(/[^a-z' ]/g, "").trim();
  if (said.length > 5 && words(line).startsWith(words(said).slice(0, 24))) return false;
  if (/\d/.test(line) && mood !== "asks") return false;
  // Details that come from the examples in the prompt, not from this driver.
  for (const word of line.toLowerCase().match(/\b(?:nurse|pizza|gym|fries|girlfriend|shift|dad|boss|hospital|gift)\b/g) ?? [])
    if (!said.toLowerCase().includes(word)) return false;
  // No accusing somebody of a chase that never happened.
  if (!facts.chased && /\b(?:ran|running|floored|racing|chase\w*|fled)\b/i.test(line)) return false;
  // Only strikes may threaten, and nothing may promise how the stop ends.
  if (/\b(?:free to go|good to go|all set|we're done|let you go|you can go|drive safe|have a (?:nice|good))\b/i.test(line)) return false;
  return /^strike/.test(mood) || !/\b(?:tickets?|arrest\w*|jail|cuffs|handcuffs|station|warning)\b/i.test(line);
}

const turns = {};
const pick = (key, list) => list[(turns[key] = ((turns[key] ?? -1) + 1) % list.length)];

export class Interview {
  constructor(facts, place = "road") {
    this.facts = {
      mph: 0, hour: 14, trip: "", job: "", record: "first stop, no tickets", seconds: 0, dodged: [],
      onFoot: false, chased: false, long: false, robbed: null, rude: false, places: [], roles: [], reason: "Random check",
      ...facts,
    };
    const f = this.facts;
    f.seen = !/^first stop/.test(f.record);
    f.tactic = f.dodged[0];
    f.cell = place === "cell";
    this.place = place;
    this.strikes = this.lies = this.curses = this.refusals = this.count = this.pressed = 0;
    this.insults = this.honesty = 0;
    this.apologised = this.confessed = this.denied = false;
    this.asked = [];
    this.plan =
      place === "cell"
        ? [
            ...(f.robbed ? ["heist", "bag"] : []),
            ...(f.chased ? ["run"] : f.robbed ? [] : ["attitude"]),
            ...(f.tactic ? ["dodge"] : []),
            ...(f.onFoot ? ["foot"] : []),
            ...(f.robbed ? [] : ["trip"]), "work", "record", "alone", "own",
          ]
        : f.robbed
          ? ["heist", "bag", "record"]
        : f.chased
          ? ["run", "trip", "record"]
          : f.mph
            ? ["hurry", "speed", "trip", "record"]
            : ["anything", "trip", "car", "record"];
  }
  // A short summary the model reads at the start of every case.
  get summary() {
    const f = this.facts;
    return (
      (this.place === "cell" ? "Interrogation room at the station, driver in handcuffs. " : "Roadside, at the driver's window. ") +
      "Stopped for: " + f.reason + "." +
      (f.chased ? " Ran from the police for " + f.seconds + " seconds." : "") +
      (f.onFoot ? " Then ran on foot." : "")
    );
  }
  get question() {
    return bank[this.topic];
  }
  next() {
    this.topic = this.plan.shift();
    this.pressed = 0;
    if (this.topic) this.asked.push(this.topic);
    return this.topic ? this.question.ask(this.facts) : "";
  }
  chips() {
    return this.topic ? this.question.chips(this.facts) : [];
  }
  open() {
    const f = this.facts,
      first = this.next();
    if (this.place === "cell")
      return (f.robbed
        ? "Take a seat. You're going to like this chair, you'll be in it a while. "
        : f.chased
        ? "Comfortable? Good, because you and me are going to be here a while. Let's start at the beginning. "
        : "You had a lot to say out there. Now you get to say it on tape. ") + first;
    if (f.robbed) return "Drop the bag! Hands where I can see them! " + first;
    if (f.chased)
      return (/wanted/i.test(f.reason)
        ? "Hands where I can see them! Your car matches one we're looking for. "
        : "Hands where I can see them! ") + first;
    const hello = f.hour < 5 || f.hour >= 18 ? "Evening. " : f.hour < 12 ? "Morning. " : "Afternoon. ";
    return hello + (f.mph ? f.mph + " in a 55. " : "Just a routine check. ") + first;
  }
  // Take an answer and work out how the officer responds to it.
  hear(raw) {
    const a = read(raw),
      f = this.facts,
      { question } = this;
    this.count++;
    const beat = { a, mood: "plain", line: "", lookup: false, ending: "", again: false };
    let result = a.silent || a.lawyer || a.refuse ? vague : question.judge(a, f);

    if (a.rude) {
      this.strikes++;
      this.insults++;
      beat.mood = this.strikes > 1 ? "strike2" : "strike1";
      // Being rude earns more questions, not fewer.
      if (this.strikes === 1 && this.topic !== "own" && !this.asked.includes("attitude") && !this.plan.includes("attitude"))
        this.plan.unshift("attitude");
      if (a.threat || this.strikes >= 3) beat.ending = "strikes";
    } else if (a.curse && ++this.curses % 3 === 0) {
      this.strikes++;
      beat.mood = this.strikes > 1 ? "strike2" : "strike1";
      if (this.strikes >= 3) beat.ending = "strikes";
    } else if (a.lawyer) beat.mood = "refuse";
    else if (a.silent) beat.mood = "silent";
    else if (a.refuse) beat.mood = "refuse";
    else if (result.verdict === "lie") beat.mood = "caught";
    else if (a.curse) beat.mood = "curse";
    else if (a.sorry) beat.mood = "sorry";
    else if (a.asks && result.verdict !== "true") beat.mood = "asks";
    else if (result.verdict === "vague") beat.mood = "vague";
    else if (result.verdict === "admit") beat.mood = "admit";
    else if (a.polite) beat.mood = "polite";

    if (beat.mood.startsWith("strike")) beat.line = comeback(a.said, this.strikes, a.threat);
    else if (beat.mood === "asks") beat.line = explain(a.said, f) ?? "";
    if (a.sorry && this.strikes && !this.apologised) {
      this.apologised = true;
      this.strikes--;
    }
    // A lie is still a lie when it comes with an insult.
    if (result.verdict === "lie") {
      this.lies++;
      if (!a.rude) beat.line = result.line;
      beat.evidence = result.line;
    } else if (result.line && !a.rude) beat.line = result.line;
    if (["true", "admit", "confess"].includes(result.verdict)) this.honesty++;
    if (result.verdict === "confess") this.confessed = true;
    if (result.verdict === "deny") this.denied = true;
    if (question.lookup && ["lie", "true"].includes(result.verdict)) beat.lookup = true;

    // Lawyers end an interrogation. At the roadside there is nothing to end.
    if (a.lawyer && this.place === "cell") beat.ending = "lawyer";
    if (!beat.ending) this.follow(beat, result, a);
    if (!beat.ending) this.settle(beat);
    beat.note = this.note(beat);
    beat.lines = reactions[beat.mood]?.[1] ?? [];
    return beat;
  }
  // Press for a real answer, dig into something odd, or go to the next topic.
  follow(beat, result, a) {
    const open = result.verdict === "vague" || ((beat.mood === "asks" || a.rude) && result.verdict === "plain");
    if (open && this.pressed < (this.place === "cell" ? 2 : 1)) {
      this.pressed++;
      beat.again = true;
      beat.next = this.question.press(this.facts);
      return;
    }
    if (open && (a.silent || a.refuse || result.verdict === "vague")) this.refusals++;
    if (result.follow) this.plan.unshift(result.follow);
    beat.next = this.next();
  }
  settle(beat) {
    const f = this.facts;
    if (this.place === "cell") {
      if (!beat.next) beat.ending = "verdict";
      return;
    }
    // A long run ends in handcuffs whatever the story is. A short one does
    // when the driver makes it worse.
    if (f.robbed) {
      if (this.count >= 2) beat.ending = "robbery";
    } else if (f.long && this.count >= 2) beat.ending = "pursuit";
    else if (f.chased && (this.insults > 1 || this.lies > 1)) beat.ending = "pursuit";
    else if (this.lies >= 3) beat.ending = "lies";
    else if (!beat.next || (this.honesty >= 3 && !this.insults && !this.lies)) beat.ending = "decide";
  }
  note(beat) {
    if (beat.mood === "caught") return "a lie";
    return "That was " + reactions[beat.mood][0] + ".";
  }
  fallback(beat) {
    return beat.lines.length ? pick(beat.mood, beat.lines) : "";
  }
  // What the officer may do at the window, from how the talk went.
  options() {
    if (this.insults && !this.apologised) return ["write_ticket"];
    if (this.lies || this.refusals > 1) return ["write_ticket"];
    if (this.facts.chased || this.insults) return ["give_warning"];
    return this.facts.mph ? ["give_warning"] : ["let_go", "give_warning"];
  }
  get charge() {
    return this.insults && !this.apologised
      ? "Disrespecting an officer"
      : this.lies
        ? "Lying to an officer"
        : "Refusing to cooperate";
  }
  // Every arrest ends in a cell. Owning up keeps it to one night. A robbery,
  // lies, insults and showing no remorse each make it longer.
  sentence(quick = false) {
    const { robbed } = this.facts;
    const base = 1 + (robbed ? (robbed.amount >= 1000 ? 3 : 2) : 0);
    if (quick) return base;
    const extra = Math.min(2, this.lies) + Math.min(2, this.insults) + (this.denied ? 1 : 0);
    return Math.max(1, Math.min(7, base + extra - (this.confessed && !this.lies ? 1 : 0)));
  }
  // The bill after an interrogation, itemised so the player knows why.
  verdict() {
    const items = [];
    if (this.lies) items.push([this.lies + (this.lies > 1 ? " lies" : " lie"), 25 * this.lies]);
    if (this.insults) items.push([this.insults + (this.insults > 1 ? " insults" : " insult"), 30 * this.insults]);
    if (this.denied) items.push(["no remorse", 25]);
    if (this.confessed && this.apologised && this.insults) items.push(["apology", -30]);
    const amount = Math.max(0, Math.min(150, items.reduce((n, [, cost]) => n + cost, 0)));
    const nights = this.sentence(),
      cell = nightsIn(nights);
    const say = !amount
      ? this.confessed
        ? "You owned it and you were straight with me, and that counts. " + cell + " in a cell, then you go home."
        : "That's everything I need. " + cell + " in a cell. Think about it in there."
      : "Here's how it adds up. " +
        items.filter(([, c]) => c > 0).map(([what]) => what).join(", ").replace(/^./, (c) => c.toUpperCase()) +
        ". That's " + amount + " dollars and " + cell.toLowerCase() + " in a cell.";
    return { amount, nights, say };
  }
}

export const nightsIn = (n) =>
  ["", "One", "Two", "Three", "Four", "Five", "Six", "Seven"][n] + (n === 1 ? " night" : " nights");

export const endings = {
  arrest: {
    robbery: "Save the rest for the station. Step out of the car. You're under arrest for robbery.",
    strikes: "That's it, we're done here. Step out of the car. You're under arrest.",
    pursuit: "Yeah, we're not doing this on the street. Step out of the car. You're under arrest.",
    lies: "That's the third story in five minutes. Step out of the car. You're under arrest.",
  },
  // Already out of the car.
  foot: (line) => line.replace("Step out of the car.", "Turn around, hands behind your back."),
  rights: "You have the right to remain silent. Anything you say can and will be used against you. You have the right to an attorney.",
  decide: {
    write_ticket: "I gave you every chance to make this easy. That's an extra ticket.",
    give_warning: "Alright. I'm letting you off with a warning. Keep it under 55.",
    let_go: "Okay, that's all I needed. Drive safe.",
  },
  lawyer: "And there it is. Interview's over. Your lawyer can find you in a cell.",
  cellStrikes: "We're done! Put this one in a cell. Every word of that is going on the bill.",
};
// A closing line has to match what actually happens.
export function closes(action, line) {
  if (!line || line.length < 6 || line.length > 170 || /\?\s*$/.test(line)) return false;
  if (/\b(?:write|note) (?:it|this|that|the ticket|a ticket)\b|^fuck|\b(?:driver|reyes|note)\b|[[\]<>{}]/i.test(line)) return false;
  const threatens = /\b(?:tickets?|fined?|arrest\w*|jail|cuffs|station|lie|lies|lying|liar)\b/i.test(line);
  return action === "write_ticket"
    ? /\bticket|fine\b/i.test(line) && !/\b(?:warning|free to go|let you go)\b/i.test(line)
    : !threatens;
}
