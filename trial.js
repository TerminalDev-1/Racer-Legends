import { offences } from "./docket.js";

// A day in court. Every count has evidence, and every piece of evidence has
// exactly one thing wrong with it. Whoever listens and argues that point is
// acquitted on that count, and any other argument is not enough. Nothing in
// here is left to luck.
const any = {
  light: [
    { says: "The camera at {detail} took its picture four tenths of a second after the light changed. The amber there is one second shorter than the rules ask for.", gap: "The amber light at that junction is too short", wrong: ["I was colour blind that day", "Red means hurry up"] },
    { says: "The officer says the light was red. The officer was parked around the corner and saw the light from behind.", gap: "Nobody can see which light is on from behind", wrong: ["It was nearly green", "Nobody else was coming"] },
  ],
  sign: [
    { says: "The defendant drove straight past the stop sign at {detail}. In the photograph, the sign is completely covered by a tree.", gap: "That sign was hidden behind a tree", wrong: ["I slowed down a little", "Stop signs are only advice"] },
    { says: "Our witness counted one second between braking and driving on. The witness also says the wheels were not turning.", gap: "If the wheels were not turning, I had stopped", wrong: ["I always do it like that", "There was nobody around"] },
  ],
  wrong: [
    { says: "The defendant drove on the wrong side for several seconds. The council's log has a lorry unloading in the other lane at that time.", gap: "There was a lorry unloading in my lane", wrong: ["That side was empty", "I like the view from there"] },
  ],
  absent: [
    { says: "The defendant did not come to the hearing. The letter was sent to Bayview Apartments, number 12, and came back unopened. They live at 12B.", gap: "The letter went to the wrong door", wrong: ["I had better things to do", "I don't open letters"] },
  ],
  speeding: [
    { says: "Your Honour, the speed gun reads {detail}. It was last calibrated in two thousand and nineteen.", gap: "That gun hasn't been calibrated in years", wrong: ["Everybody drives that fast there", "The road was empty"] },
    { says: "The officer held the speed meter by hand, from behind a parked estate car, and read {detail}.", gap: "Nobody reads a speed right through a parked car", wrong: ["I was late for work", "My car is built to go fast"] },
  ],
  careless: [
    { says: "The other driver says the defendant came out of nowhere. They also told the paramedic that they were looking at their phone.", gap: "The other driver was on their phone", wrong: ["It was only a small bump", "Their car was old anyway"] },
    { says: "There are dents on both cars, and a witness who heard the crash from inside a shop.", gap: "The witness heard it, they never saw it", wrong: ["Accidents happen", "I said sorry to them"] },
  ],
  cruiser: [
    { says: "The patrol car was hit while it was driving backwards towards the defendant, without lights.", gap: "The police car reversed into me without lights", wrong: ["It was in my way", "Police cars are tough, it's fine"] },
  ],
  leaving: [
    { says: "The defendant drove away from a crash. The first call they made, according to the phone records, was to the emergency services.", gap: "I left to call for help, the records show it", wrong: ["Nobody was really hurt", "I was scared of the fine"] },
  ],
  railing: [
    { says: "A whole section of the railing is at the bottom of the river. The council's own inspector had marked that section as rusted through.", gap: "The council knew that railing was rusted through", wrong: ["It's only a fence", "The car turned out fine"] },
  ],
  fleeing: [
    { says: "Officers followed for {detail}. The second unit's log says their siren was switched on one minute before the end.", gap: "Their siren was off until the last minute", wrong: ["I didn't feel like stopping", "I thought it was a race"] },
    { says: "The defendant did not pull over. The officer agrees there was no hard shoulder anywhere on that stretch.", gap: "There was nowhere safe to pull over", wrong: ["I had better things to do", "They should drive faster"] },
  ],
  abuse: [
    { says: "The officer was insulted. The body camera was running, but there is no sound on the recording.", gap: "There is no sound on that recording", wrong: ["They deserved it", "It was just a joke"] },
  ],
  robbery: [
    { says: "The clerk at {detail} describes somebody in an orange jacket, about six foot five, with a full beard.", gap: "I don't look anything like that description", wrong: ["I gave the money back", "They are insured for that"] },
    { says: "We found a fingerprint on the counter of {detail}. It is a shop, open to the public, seven days a week.", gap: "I'm a customer there, of course my prints are on the counter", wrong: ["I needed the money", "The till was already open"] },
  ],
  burglary: [
    { says: "The neighbour saw a figure on the stairs at night. The light on those stairs has been broken since spring.", gap: "Nobody recognises a face on dark stairs", wrong: ["The door was practically open", "They had two televisions"] },
  ],
  shooting: [
    { says: "Shots were fired at officers. No gun was ever found, and the officer who saw it was two hundred metres away.", gap: "Nobody can tell who fired from two hundred metres", wrong: ["They shot first", "I missed on purpose"] },
  ],
  identity: [
    { says: "The defendant came ashore without a passport. The border post at that landing was closed for lunch.", gap: "Your border post was closed, I had nobody to show it to", wrong: ["Borders are just lines", "My brother told me to"] },
  ],
};
const count = (n) => ["", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten"][n] ?? String(n);
const nightsIn = (n) => count(n) + (n === 1 ? " night" : " nights");

export class Trial {
  // `charges` from the docket, `extra` what the interrogation added.
  constructor({ charges, extra = { amount: 0, nights: 1 }, record = "", number = 0, title = "Your Honour" }) {
    this.extra = extra;
    // Only traffic offences: one judge decides, and nobody goes to prison.
    this.minor = charges.length > 0 && charges.every(({ kind }) => offences[kind].traffic);
    this.record = record;
    this.title = title;
    const shown = charges.length ? charges : [{ kind: "fleeing", times: 1, detail: "" }];
    // Four counts are argued. Anything smaller is dropped by the prosecution.
    this.counts = shown.slice(0, 4).map(({ kind, times, detail, paid = 0 }, i) => {
      const cases = any[kind],
        proof = cases[(number + i) % cases.length];
      const { name } = offences[kind];
      const options = [proof.gap, ...proof.wrong];
      // Not always the first button, and always the same one for this trial.
      const turn = (number + i * 2 + kind.length) % 3;
      return {
        kind, times, paid,
        name: times > 1 ? name + ", " + count(times) + " times" : kind === "robbery" && detail ? name + " of " + detail : name,
        evidence: proof.says.replace(/Your Honour/g, title).replace("{detail}", place(kind, detail) || (kind === "speeding" ? "well over the limit" : kind === "robbery" ? "the shop" : ["light", "sign"].includes(kind) ? "that junction" : "several minutes")),
        gap: proof.gap,
        options: [...options.slice(turn), ...options.slice(0, turn)],
        plea: "", guilty: null,
      };
    });
    this.at = 0;
    this.manner = 0; // a night less for remorse, one more for contempt
    this.warnings = 0;
  }
  get count() {
    return this.counts[this.at];
  }
  plead(guilty) {
    this.count.plea = guilty ? "guilty" : "not guilty";
    if (guilty) this.count.guilty = true;
  }
  argue(text) {
    this.count.guilty = text !== this.count.gap;
    return !this.count.guilty;
  }
  next() {
    return ++this.at < this.counts.length;
  }
  // Last words: "sorry", "silent" or "insult".
  speak(tone) {
    this.manner = tone === "sorry" ? -1 : tone === "insult" ? 2 : 0;
  }
  get convicted() {
    return this.counts.filter((c) => c.guilty);
  }
  // Pleading guilty takes a third off that count.
  sentence() {
    const found = this.convicted;
    // Whoever is cleared of something gets the fine for it back.
    const refund = this.counts.reduce((n, c) => n + (c.guilty ? 0 : c.paid), 0);
    if (!found.length) return { nights: 0, amount: 0, free: true, ...(refund ? { refund } : {}) };
    let weight = 0,
      amount = 0;
    for (const { kind, times, plea, paid } of found) {
      const off = plea === "guilty" ? 2 / 3 : 1,
        more = Math.min(3, times);
      weight += offences[kind].weight * more * off;
      // What was paid at the roadside counts.
      amount += Math.max(0, offences[kind].fine * more * off - paid);
    }
    // Small things cost money. From a robbery up, or a pile of small ones,
    // it is prison.
    let nights = weight < 2 || this.minor ? 0 : Math.ceil(weight / 4);
    nights += nights ? Math.max(0, this.extra.nights - 1) : 0;
    nights += this.manner;
    return { nights: Math.max(this.manner > 0 ? 1 : 0, Math.min(7, nights)), amount: Math.round(amount / 5) * 5 + this.extra.amount, free: false, ...(refund ? { refund } : {}) };
  }
  get remark() {
    const { nights, amount, free, refund = 0 } = this.sentence(),
      back = refund ? " The " + refund + " you already paid goes back to you." : "";
    if (free) return (this.minor ? "The charge is not proven, on any count. You are free to go." : "The jury finds you not guilty on every count. You are free to go. Do not let me see you here again.") + back;
    const admitted = this.counts.every((c) => c.plea === "guilty");
    return (
      (admitted ? "You admitted what you did, and that counts for something. " : this.convicted.length < this.counts.length ? "You were cleared of part of this, but not of all of it. " : this.minor ? "That was no defence. " : "The jury did not believe a word of it, and neither did I. ") +
      (this.manner < 0 ? "I have heard your apology. " : this.manner > 0 ? "And for what you just said to this court, you can have two more nights. " : "") +
      (nights ? "I sentence you to " + nightsIn(nights) + " in prison" + (amount ? ", and a fine of " + amount + "." : ".") : !amount ? "You have paid your fine already, and that settles it. Drive like somebody is watching." : "You will pay a fine of " + amount + (this.minor ? ". Next time, read the signs." : ". No prison. Not this time.")) + back +
      (nights ? " Take the prisoner down." : "")
    );
  }
}

// "Ignoring a stop sign on High Street" happened on High Street.
const place = (kind, detail) => (["light", "sign"].includes(kind) ? detail?.match(/ on (.+)$/)?.[1] : detail);

// Which of the answers on offer somebody meant, said in their own words.
export function closest(said, options) {
  const words = (t) => new Set(t.toLowerCase().replace(/[^a-z' ]/g, " ").split(/\s+/).filter((w) => w.length > 3));
  const mine = words(said);
  let best = null,
    most = 0;
  for (const option of options) {
    let same = 0;
    for (const w of words(option)) if ([...mine].some((m) => m === w || (m.length > 4 && w.startsWith(m.slice(0, 5))))) same++;
    if (same > most) {
      most = same;
      best = option;
    }
  }
  return best;
}
export function plea(said) {
  const t = said.toLowerCase();
  if (/\bnot guilty\b|\binnocent\b|didn.?t do|wasn.?t me|never did/.test(t)) return "Not guilty";
  if (/\bguilty\b|\bi did it\b|\bi admit\b|\byes\b/.test(t)) return "Guilty";
  return null;
}
export function manner(said) {
  const t = said.toLowerCase();
  if (/\bsorry\b|apolog|regret|won.?t happen again|my fault|ashamed/.test(t)) return "sorry";
  if (/\b(?:fuck\w*|shit\w*|idiot|stupid|joke|clown|corrupt|bitch|ass(?:hole)?|wig|screw|bastard|wanker)\b/.test(t)) return "insult";
  return "silent";
}
