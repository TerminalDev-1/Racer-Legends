// What happens between the player and the people and cars on the street:
// what somebody says when you stop them, which car can be broken into, and
// who a punch lands on. Kept apart from the drawing so it can be tested.

const pick = (list, n) => list[((n % list.length) + list.length) % list.length];

const everyday = [
  "Mind how you go. The drivers round here are mental.",
  "I've lived in {city} my whole life and I still get lost.",
  "If you're after work, the shops are always hiring.",
  "Is it me, or are there more police about today?",
  "Sorry, can't stop, I'm late. Well, I can stop a bit.",
  "Just out for a walk. Doctor's orders.",
  "You're not from round here, are you?",
  "Nice car, by the way. Was that yours?",
  "Don't stand in the road, mate. Seriously.",
  "Somebody nicked my bike last week. Right outside the shop.",
  "Have you tried the bar? Proper pints, rubbish music.",
  "Lovely to meet you. Right, I'm off.",
  "I'd tell you a secret, but you look like you'd sell it.",
  "My cousin works at the dealership. Don't buy the Brute.",
];
const weathers = {
  rain: ["Absolutely chucking it down, isn't it?", "Forgot my umbrella. Again."],
  storm: ["Did you hear that thunder? Nearly dropped my phone.", "Should not be out in this. Neither should you."],
  fog: ["Can barely see my own hand in this.", "Fog like this, anything could be out there."],
  sunny: ["Lovely day for it, isn't it?", "Sun's out. Everyone's in a good mood for once."],
};
const late = ["Bit late to be wandering about, isn't it?", "I'm only out because I couldn't sleep."];
const early = ["Morning. Need a coffee before I talk to anyone, honestly."];
const again = [
  "Yes? Still me.",
  "We've done this bit already.",
  "Are you following me?",
  "Twice in one day. People will talk.",
];
const done = ["Alright, that's enough chatting. I've got things to do.", "Look, I really have to go."];
const officer = [
  "Evening, officer. I didn't see anything, honest.",
  "Officer! Someone's parked on the double yellows all week.",
  "Is everything alright, officer?",
  "Busy day? Saw a car fly past doing about a hundred.",
];
const masked = [
  "Why are you wearing a mask? Please don't hurt me.",
  "I don't want any trouble. I've got nothing on me.",
  "Get away from me!",
];
const hunted = ["You're the one off the news! Stay back.", "The police are looking for you, you know."];
const frightened = ["I saw what you did. Stay away from me.", "Don't touch me! I'll scream."];
const faceless = [
  "My face got flagged as pretraining research.",
  "They removed my face for safety. I feel very safe.",
  "I asked how a tokenizer works and woke up like this.",
  "Don't look at me. There's nothing to look at.",
];

// One line from somebody on the street. `times` counts how often this person
// has been stopped before, and the same person says the same thing in the same
// situation.
export function chat({ id, times = 0, city = "town", weather = "", hour = 12, mode = "", wanted = false, scared = false }) {
  let line;
  if (scared) line = pick(frightened, id);
  else if (mode === "criminal") line = pick(masked, id + times);
  else if (wanted) line = pick(hunted, id + times);
  else if (times >= 3) line = pick(done, id);
  else if (times > 0) line = pick(again, id + times);
  else if (mode === "police") line = pick(officer, id);
  else if (mode === "anthropic") line = pick(faceless, id);
  else {
    const sky = /storm|thunder/i.test(weather) ? "storm" : /rain/i.test(weather) ? "rain" : /fog/i.test(weather) ? "fog" : /sun|clear/i.test(weather) ? "sunny" : "";
    const moment = hour >= 22 || hour < 5 ? late : hour < 9 ? early : null;
    // About one in three talks about the hour or the weather.
    const topical = id % 3 === 0 ? moment ?? weathers[sky] : null;
    line = pick(topical ?? everyday, id);
  }
  return line.replace("{city}", city);
}

// The nearest car that can be broken into: an ordinary car, stopped or
// crawling, close enough to reach the door.
export function stealable(cars, w, reach = 3.4) {
  let best = null;
  for (const c of cars) {
    if (c.police || c.suspect || c.ambulance || c.taken || c.empty || c.id < 0 || c.motion) continue;
    if ((c.speed ?? 0) > 2.5) continue;
    const d = Math.hypot(c.x - w.x, c.z - w.z);
    if (d < reach && (!best || d < best.d)) best = { car: c, d };
  }
  return best;
}

// Where a fist ends up: a little in front of whoever throws it.
export function fist(w, reach = 0.75) {
  return { x: w.x - Math.sin(w.yaw) * reach, z: w.z - Math.cos(w.yaw) * reach };
}

// ---- People who come over to talk ------------------------------------------
const names = {
  woman: ["Priya", "Grace", "Leah", "Aisha", "Nadia", "Chloe", "Fatima", "Jess", "Maya", "Rosa", "Hannah", "Zara"],
  man: ["Dev", "Mo", "Tom", "Sam", "Ollie", "Jordan", "Kofi", "Callum", "Imran", "Luca", "Ray", "Ben"],
};
const lives = [
  ["a nurse on her way home", "a nurse on his way home"],
  ["a student", "a student"],
  ["a builder on a lunch break", "a builder on a lunch break"],
  ["a retired teacher", "a retired teacher"],
  ["a delivery rider", "a delivery rider"],
  ["a barista on a break", "a barista on a break"],
  ["an office worker", "an office worker"],
  ["a busker", "a busker"],
  ["a taxi driver off duty", "a taxi driver off duty"],
  ["a dog walker without the dog", "a dog walker without the dog"],
];
const moods = ["chatty", "tired", "blunt", "warm", "sarcastic", "in a hurry", "laid back", "nosy", "cheerful", "nervous"];
const hash = (n) => {
  const x = Math.sin(n * 127.1 + 311.7) * 43758.5453;
  return x - Math.floor(x);
};
// The same person is always the same person.
export function persona(id, woman) {
  const name = pick(names[woman ? "woman" : "man"], Math.floor(hash(id) * 997)),
    life = pick(lives, Math.floor(hash(id + 3) * 991))[woman ? 0 : 1],
    mood = pick(moods, Math.floor(hash(id + 7) * 983));
  return { name, who: name + ", " + life + ", " + mood };
}

// Why somebody came over, the first thing they say, and what the player might
// say back. `when` keeps each reason to the moments it makes sense in.
export const reasons = [
  { id: "lost", why: (c) => "ask the way to " + c.place, open: (c) => "Sorry, quick one. Do you know where " + c.place + " is? I'm completely lost.", chips: ["It's just round the corner", "No idea, sorry", "I'm not from here either"], when: (c) => !!c.place },
  { id: "jacket", why: () => "compliment the player's jacket", open: () => "Sorry, I have to ask. Where did you get that jacket? It's class.", chips: ["Thanks, picked it up ages ago", "It's one of a kind", "Why, you want it?"] },
  { id: "time", why: (c) => "ask the player for the time (it is " + c.time + ")", open: () => "Excuse me, have you got the time? My phone's died.", chips: ["It's " + "{time}", "No watch, sorry", "Time you got a new phone"] },
  { id: "weather", why: (c) => "moan about the weather (" + c.weather + ")", open: (c) => (/rain|storm/i.test(c.weather) ? "Unbelievable, this rain. I only came out for milk." : /fog/i.test(c.weather) ? "Can you even see where you're going in this fog?" : /sun|clear/i.test(c.weather) ? "Gorgeous out, isn't it? Makes a change." : "Grey again. Does the sun ever actually come out round here?"), chips: ["Tell me about it", "I like it", "It's alright"] },
  { id: "bus", why: () => "ask the player for a couple of quid for the bus", open: () => "Sorry to bother you. You couldn't spare a couple of quid for the bus, could you?", chips: ["Sorry, I'm skint", "Here you go", "Walk, it's good for you"] },
  { id: "survey", why: () => "ask the player three quick questions for a survey about how people drive round here", open: () => "Hi! Got one minute for a survey about the roads round here? Three questions, promise.", chips: ["Go on then", "Not today", "The drivers are mental"] },
  { id: "tip", why: (c) => "recommend " + c.place + " to the player", open: (c) => "You look like you need a break. Have you been to " + c.place + "? Honestly, it's the best thing round here.", chips: ["What's good there?", "Never heard of it", "Not my thing"], when: (c) => !!c.place },
  { id: "bored", why: () => "say hello, bored of waiting for a friend who is late", open: () => "Hiya. Sorry, I'm waiting for a mate who's twenty minutes late, and I'm bored out of my mind.", chips: ["Who are you waiting for?", "Ring them", "Good luck with that"] },
  { id: "car", why: (c) => "say they saw the player driving the " + c.car + " earlier", open: (c) => "Wait, was that you in the " + c.car + " earlier? I heard it from two streets away.", chips: ["Yeah, that was me", "Wasn't me", "Want a ride?"], when: (c) => !!c.car },
  { id: "warn", why: () => "warn the player that the police are looking for them", open: () => "Oi. Police were just round the corner asking about you. Thought you should know.", chips: ["What did they say?", "Thanks for the heads up", "Wasn't me"], when: (c) => c.wanted },
  { id: "news", why: () => "say they recognise the player from the news", open: () => "Hang on. Aren't you the one from the news? You are, aren't you?", chips: ["Never seen it", "Keep your voice down", "Yeah, and?"], when: (c) => c.wanted },
];
export function reason(id, context) {
  const fits = reasons.filter((r) => (r.when ? r.when(context) : true) && !(context.wanted && ["jacket", "survey", "bus"].includes(r.id)));
  // Somebody wanted by the police mostly hears about it.
  const pool = context.wanted ? fits.filter((r) => ["warn", "news", "lost", "time"].includes(r.id)) : fits.filter((r) => !["warn", "news"].includes(r.id));
  return pick(pool, Math.floor(hash(id + 11) * 977));
}

// Said to end a conversation, or to start a fight.
export const farewell = /\b(?:bye|goodbye|see (?:you|ya)|later|gotta go|got to go|i'm off|leave me alone|go away|get away|get lost|piss off|jog on|not interested|no thanks|stop talking|leave it there|take care|nice (?:chatting|talking|meeting)|good ?night|cheers then|i'?ll leave you)\b/i;
export const hostile = /\b(?:fuck (?:off|you)|piss off|shut up|i'?ll (?:kill|punch|hit|smack|stab|shoot) you|(?:kill|punch|hit|smack|stab|shoot) you|idiot|moron|loser|ugly|hag|prick|twat|wanker|weirdo|creep|freak)\b/i;

// What somebody says back when the local model is not there. It listens for
// the gist of the player's words and stays in character.
export function reply(said, { reason: r, name, turn = 0, time = "", place = "" }) {
  const s = said.toLowerCase(),
    n = Math.floor(hash(said.length * 7 + turn) * 997);
  if (hostile.test(s)) return { say: pick(["Whoa, alright. Forget I asked.", "Charming. Have a nice life.", "No need for that. I'm going."], n), leave: true };
  if (farewell.test(s)) return { say: pick(["Yeah, see you around.", "Alright, take care.", "Cheers, bye!"], n), leave: true };
  if (/\b(?:your name|who are you|what'?s your name)\b/.test(s)) return { say: name + ". Nice to meet you, I think.", leave: false };
  if (/\b(?:how are you|how'?s it going|you good|you alright)\b/.test(s)) return { say: pick(["Can't complain. Well, I can, but nobody listens.", "Not bad, ta. Better now I've had a moan."], n), leave: false };
  if (/\b(?:what do you do|your job|for work|for a living)\b/.test(s)) return { say: "Honestly? Whatever pays. Today, standing here talking to you.", leave: false };
  if (/\b(?:police|cops?|feds|officers?)\b/.test(s)) return { say: pick(["Keep your head down and they won't bother you.", "There's loads of them about today. Something's going on."], n), leave: false };
  if (/\b(?:car|ride|drive|lift)\b/.test(s)) return { say: pick(["I'll walk, thanks. I've seen how people drive round here.", "Nice try. My mum told me about people like you."], n), leave: false };
  if (/\b(?:thanks|thank you|cheers|ta)\b/.test(s)) return { say: pick(["No worries.", "Any time."], n), leave: turn >= 1 };
  if (r === "time" && /\d|o'?clock|half|quarter/.test(s)) return { say: "Already? I'm so late. Cheers, legend.", leave: true };
  if (r === "lost") return { say: /\b(?:no|dunno|don't know|not sure|no idea)\b/.test(s) ? "No worries, I'll ask someone else." : "Brilliant, thank you. I'd still be walking in circles.", leave: true };
  if (r === "bus") return /\b(?:here|sure|yeah|go on|take)\b/.test(s) ? { say: "You're a lifesaver. Seriously, thank you.", leave: true } : { say: "Fair enough. Worth a try.", leave: true };
  if (/\?\s*$/.test(s) || /^(?:what|why|who|where|when|how|do you|are you|is it|can you)\b/.test(s))
    return { say: pick(["Good question. No idea, honestly.", "Couldn't tell you. Ask me something easier.", "Depends who's asking. You, so maybe."], n), leave: false };
  if (/^(?:yes|yeah|yep|sure|ok|okay|go on)\b/.test(s)) return { say: pick(["Knew you'd say that.", "Love that. Right then."], n), leave: turn >= 2 };
  if (/^(?:no|nah|nope|not really)\b/.test(s)) return { say: pick(["Fair enough.", "Suit yourself."], n), leave: turn >= 1 };
  return { say: turn >= 2 ? "Right, I'd better get going. Nice chatting." : pick(["Ha, fair.", "Can't argue with that.", "That's one way of looking at it."], n), leave: turn >= 2 };
}
