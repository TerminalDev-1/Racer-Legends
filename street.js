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
