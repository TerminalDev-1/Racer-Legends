import { offences } from "./docket.js";

// A day in court. Every count has evidence, and every piece of evidence has
// exactly one thing wrong with it. Whoever listens and argues that point is
// acquitted on that count, and any other argument is not enough. Nothing in
// here is left to luck.
export const evidence = {
  light: [
    {
      says: "The camera at {detail} took its picture four tenths of a second after the light changed. The amber there is one second shorter than the rules ask for.",
      gap: "The amber light at that junction is too short",
      hint: "The camera gives us a time. What else matters about that junction?",
      argument: "Drivers lost a full second of warning. The camera caught my client only four tenths into red.",
      rebuttal: "Even a short amber ends in red. The photograph still shows a crossing.",
      doubt: "The missing second could have changed whether this driver had time to stop.",
      weak: [
        { option: "I was colour blind that day", argument: "My client had trouble distinguishing the colours that day.", counter: "Being colour blind for a day doesn't explain when the car crossed." },
        { option: "Red means hurry up", argument: "My client misunderstood the signal and hurried to clear the junction.", counter: "A red light requires a stop, however much of a hurry you're in." },
      ],
      standing: "The photograph puts the car across the line on red.",
      direction: "Decide whether the shortened amber gave the driver a fair chance to stop.",
    },
    {
      says: "The officer says the light was red. The officer was parked around the corner and saw the light from behind.",
      gap: "Nobody can see which light is on from behind",
      hint: "Picture the officer's parking spot. What could they actually see?",
      argument: "From behind the signal, the officer could watch the car but couldn't see the colour.",
      rebuttal: "The officer was close enough to see the car go through the junction.",
      doubt: "Seeing the car cross tells us nothing about the colour facing the driver.",
      weak: [
        { option: "It was nearly green", argument: "My client anticipated the change to green.", counter: "Nearly green means it hadn't turned green yet." },
        { option: "Nobody else was coming", argument: "There was no crossing traffic to put at risk.", counter: "The light still applies on an empty road." },
      ],
      standing: "The officer's account of a red light stands unchallenged.",
      direction: "Could the officer see the signal facing the driver from that position?",
    },
  ],
  sign: [
    {
      says: "The defendant drove straight past the stop sign at {detail}. In the photograph, the sign is completely covered by a tree.",
      gap: "That sign was hidden behind a tree",
      hint: "Put yourself back on that approach. What would a driver see?",
      argument: "Look at the photograph. A driver approaching that tree would have no warning to stop.",
      rebuttal: "The tree explains why the driver might miss the sign. It doesn't show that the car stopped.",
      doubt: "That photo leaves a real question about whether a driver could see the instruction.",
      weak: [
        { option: "I slowed down a little", argument: "My client did brake on the approach.", counter: "Slowing down still leaves the car moving." },
        { option: "Stop signs are only advice", argument: "My client understood the sign as guidance.", counter: "A stop sign gives an instruction, not a suggestion." },
      ],
      standing: "The driver went straight through without stopping.",
      direction: "Look at the photograph. Could a driver approaching that tree see the sign?",
    },
    {
      says: "Our witness counted one second between braking and driving on. The witness also says the wheels were not turning.",
      gap: "If the wheels were not turning, I had stopped",
      hint: "Forget the stopwatch for a moment. How would you know the car stopped?",
      argument: "Their own witness saw the wheels come to rest. That's a stop, however brief.",
      rebuttal: "That second includes braking and pulling away. There was barely a pause.",
      doubt: "Even a brief standstill would satisfy the sign.",
      weak: [
        { option: "I always do it like that", argument: "My client followed a familiar routine at that junction.", counter: "A habit of doing it proves nothing about this stop." },
        { option: "There was nobody around", argument: "There was no other traffic at the junction.", counter: "The duty to stop applies even when you're alone." },
      ],
      standing: "The defence hasn't challenged the witness's timing.",
      direction: "Decide whether the wheels came to rest, however briefly.",
    },
  ],
  wrong: [
    {
      says: "The defendant drove on the wrong side for several seconds. The council's log has a lorry unloading in the other lane at that time.",
      gap: "There was a lorry unloading in my lane",
      hint: "Think about why a careful driver might cross the centre line.",
      argument: "The council logged a delivery blocking the lane. Going round it explains those few seconds.",
      rebuttal: "The log puts a lorry there. It doesn't tell us how much room was left.",
      doubt: "That delivery gives a plausible reason for a short detour.",
      weak: [
        { option: "That side was empty", argument: "My client checked that the opposing lane was clear.", counter: "An empty lane doesn't explain why the driver had to cross over." },
        { option: "I like the view from there", argument: "My client moved over for a better view of the road.", counter: "A better view hardly calls for driving into oncoming traffic." },
      ],
      standing: "There's no explanation here for using the opposing lane.",
      direction: "Did the delivery leave enough space to stay in the correct lane?",
    },
  ],
  absent: [
    {
      says: "The defendant did not come to the hearing. The letter was sent to Bayview Apartments, number 12, and came back unopened. They live at 12B.",
      gap: "The letter went to the wrong door",
      hint: "Let's trace the summons from the court to your front door.",
      argument: "Number twelve and twelve B are different homes. The unopened letter came back here.",
      rebuttal: "The returned envelope doesn't rule out the defendant knowing the date another way.",
      doubt: "The court has no proof the date reached the right person.",
      weak: [
        { option: "I had better things to do", argument: "My client had a competing commitment that day.", counter: "Having other plans suggests the defendant knew about the hearing." },
        { option: "I don't open letters", argument: "My client routinely leaves correspondence unopened.", counter: "Refusing to open mail hardly excuses missing court." },
      ],
      standing: "The defence offers no good reason for missing the hearing.",
      direction: "What evidence shows the defendant actually knew the hearing date?",
    },
  ],
  speeding: [
    {
      says: "Your Honour, the speed gun reads {detail}. It was last calibrated in two thousand and nineteen.",
      gap: "That gun hasn't been calibrated in years",
      hint: "A precise number can still be wrong. How would we check it?",
      argument: "The last accuracy check was in 2019. Who can vouch for that reading today?",
      rebuttal: "An old calibration date alone doesn't prove the gun overreads.",
      doubt: "Without a recent check, there's no reliable way to confirm that speed.",
      weak: [
        { option: "Everybody drives that fast there", argument: "My client was keeping pace with the traffic.", counter: "Other drivers' speeds make no difference to this reading." },
        { option: "The road was empty", argument: "There were no other road users at risk.", counter: "An empty road has the same speed limit." },
      ],
      standing: "The speed gun reading hasn't been disputed.",
      direction: "How much weight can you give a reading with a check that old?",
    },
    {
      says: "The officer held the speed meter by hand, from behind a parked estate car, and read {detail}.",
      gap: "Nobody reads a speed right through a parked car",
      hint: "Trace a straight line from the meter to your car. What's in between?",
      argument: "The estate car stood between the officer and traffic. How do we know the meter picked up my client?",
      rebuttal: "Standing behind a car doesn't mean the officer couldn't aim past it.",
      doubt: "We need a clear line of sight to tie that reading to this car.",
      weak: [
        { option: "I was late for work", argument: "My client was rushing to get to work.", counter: "Running late explains a motive for speeding." },
        { option: "My car is built to go fast", argument: "The car was designed to handle that speed.", counter: "The car's top speed doesn't change the limit." },
      ],
      standing: "The officer's measurement still stands.",
      direction: "Consider whether the officer had a clear shot at the right car.",
    },
  ],
  careless: [
    {
      says: "The other driver says the defendant came out of nowhere. They also told the paramedic that they were looking at their phone.",
      gap: "The other driver was on their phone",
      hint: "Compare what the driver told the police with what they told the paramedic.",
      argument: "Of course the car seemed to appear from nowhere. The other driver was looking down at a phone.",
      rebuttal: "A distracted witness could still have seen the last few seconds.",
      doubt: "That distraction makes the account of the approach unreliable.",
      weak: [
        { option: "It was only a small bump", argument: "The impact was slight. I ask the court to consider its severity.", counter: "A small impact can still come from careless driving." },
        { option: "Their car was old anyway", argument: "The other vehicle's age matters when assessing the damage.", counter: "The age of the other car tells us nothing about how this one was driven." },
      ],
      standing: "The other driver's account of a sudden approach remains undisputed.",
      direction: "How much of the approach could the other driver have seen?",
    },
    {
      says: "There are dents on both cars, and a witness who heard the crash from inside a shop.",
      gap: "The witness heard it, they never saw it",
      hint: "Separate what that witness knows from what they're assuming.",
      argument: "A crash makes a noise. From inside the shop, who could tell which driver caused it?",
      rebuttal: "The dents on both vehicles back up what the witness heard.",
      doubt: "The sound and the dents establish a collision. Neither tells us who was at fault.",
      weak: [
        { option: "Accidents happen", argument: "Even careful drivers have accidents.", counter: "Calling it an accident doesn't tell us whether the driver took care." },
        { option: "I said sorry to them", argument: "My client apologised to the other driver at the scene.", counter: "An apology after the crash doesn't excuse the driving before it." },
      ],
      standing: "The defence hasn't offered an account of how the vehicles collided.",
      direction: "Which witness can tell you how the collision happened?",
    },
  ],
  cruiser: [
    {
      says: "The patrol car was hit while it was driving backwards towards the defendant, without lights.",
      gap: "The police car reversed into me without lights",
      hint: "Walk me through the patrol car's movements just before impact.",
      argument: "The cruiser reversed towards my client without lights. What warning did my client get?",
      rebuttal: "Drivers still have to watch for vehicles moving around them.",
      doubt: "An unlit car reversing towards the driver could have made contact unavoidable.",
      weak: [
        { option: "It was in my way", argument: "My client says the cruiser obstructed the route.", counter: "Being in the way is exactly why a driver should brake." },
        { option: "Police cars are tough, it's fine", argument: "A patrol vehicle is built to withstand a knock.", counter: "The strength of a police car is beside the point." },
      ],
      standing: "The defence hasn't explained why the impact couldn't be avoided.",
      direction: "Consider the cruiser's movement and visibility before you decide who caused the impact.",
    },
  ],
  leaving: [
    {
      says: "The defendant drove away from a crash. The first call they made, according to the phone records, was to the emergency services.",
      gap: "I left to call for help, the records show it",
      hint: "What did you do first after the crash that someone else can verify?",
      argument: "My client's first call was for emergency help. That's consistent with leaving to get assistance.",
      rebuttal: "A call tells us who was dialled. It doesn't prove the driver had to leave.",
      doubt: "That first call supports an innocent explanation for leaving.",
      weak: [
        { option: "Nobody was really hurt", argument: "My client understood there were no serious injuries.", counter: "Drivers still have duties at the scene of a minor crash." },
        { option: "I was scared of the fine", argument: "My client panicked at the prospect of a fine.", counter: "Fear of a fine is a reason to flee, hardly an excuse." },
      ],
      standing: "The driver left without giving a convincing reason.",
      direction: "Does the emergency call explain why the driver left the scene?",
    },
  ],
  railing: [
    {
      says: "A whole section of the railing is at the bottom of the river. The council's own inspector had marked that section as rusted through.",
      gap: "The council knew that railing was rusted through",
      hint: "Look at the inspection history. What shape was the barrier in beforehand?",
      argument: "The inspector found rust all the way through. How much force would that railing have taken to break?",
      rebuttal: "A weakened railing can still be damaged further by a driver.",
      doubt: "The inspection casts doubt on how much damage this driver caused.",
      weak: [
        { option: "It's only a fence", argument: "The damage was limited to a single barrier.", counter: "A fence is still public property." },
        { option: "The car turned out fine", argument: "My client's car came through intact. Consider how hard that impact could have been.", counter: "The car's condition doesn't cover the council's loss." },
      ],
      standing: "The damage to the railing remains unexplained.",
      direction: "Decide what damage the driver caused, allowing for the condition of the metal.",
    },
  ],
  fleeing: [
    {
      says: "Officers followed for {detail}. The second unit's log says their siren was switched on one minute before the end.",
      gap: "Their siren was off until the last minute",
      hint: "Compare the length of the pursuit with the second unit's log.",
      argument: "The siren only came on in the final minute. Following a car is different from telling it to stop.",
      rebuttal: "A minute of siren is still a warning. The driver could have responded then.",
      doubt: "The log leaves little time to recognise the signal and find a stopping place.",
      weak: [
        { option: "I didn't feel like stopping", argument: "My client admits being reluctant to pull over.", counter: "That sounds like a deliberate decision to ignore the officers." },
        { option: "I thought it was a race", argument: "My client mistook the pursuit for a race.", counter: "Treating a pursuit as a race makes the failure to stop more serious." },
      ],
      standing: "The driver gives no valid reason for carrying on.",
      direction: "When did the driver first have a clear signal and enough time to obey it?",
    },
    {
      says: "The defendant did not pull over. The officer agrees there was no hard shoulder anywhere on that stretch.",
      gap: "There was nowhere safe to pull over",
      hint: "Think about where you could have brought the car to a halt.",
      argument: "Without a shoulder, pulling over would have meant stopping in a live lane.",
      rebuttal: "The driver could still have slowed down to signal an intention to stop.",
      doubt: "The officer identified no safe place to stop along that stretch.",
      weak: [
        { option: "I had better things to do", argument: "My client was trying to keep an appointment.", counter: "Other plans can wait when police signal a stop." },
        { option: "They should drive faster", argument: "My client questions whether the officers kept up.", counter: "The officers' speed has nothing to do with obeying their signal." },
      ],
      standing: "The defence hasn't justified driving on past the signal.",
      direction: "Where could a careful driver have stopped safely on that stretch?",
    },
  ],
  abuse: [
    {
      says: "The officer was insulted. The body camera was running, but there is no sound on the recording.",
      gap: "There is no sound on that recording",
      hint: "What part of the officer's story can the camera actually confirm?",
      argument: "Play the recording. We won't hear a single word of the alleged insult.",
      rebuttal: "The officer heard the words in person. A microphone failure doesn't erase that.",
      doubt: "The recording can't settle which words were spoken.",
      weak: [
        { option: "They deserved it", argument: "My client felt provoked by the officer.", counter: "Saying the officer deserved it supports the complaint." },
        { option: "It was just a joke", argument: "The remark was meant in jest.", counter: "A joke can still be an insult." },
      ],
      standing: "The defence disputes the intention behind the words but accepts the exchange.",
      direction: "You have the officer's word. Does the silent footage add anything to it?",
    },
  ],
  robbery: [
    {
      says: "The clerk at {detail} describes somebody in an orange jacket, about six foot five, with a full beard.",
      gap: "I don't look anything like that description",
      hint: "Listen to the clerk's description. How well does it fit you?",
      argument: "Compare the person in the dock with that description. That's a different person.",
      rebuttal: "A witness under pressure can get details wrong and still recognise the robber.",
      doubt: "Those differences leave serious doubt about identity.",
      weak: [
        { option: "I gave the money back", argument: "My client says the money was returned.", counter: "Returning money doesn't undo taking it." },
        { option: "They are insured for that", argument: "The defence asks you to consider the shop's insurance cover.", counter: "Insurance doesn't excuse a robbery." },
      ],
      standing: "That answer leaves the clerk's identification unchallenged.",
      direction: "Compare the clerk's description with the defendant before you rely on it.",
    },
    {
      says: "We found a fingerprint on the counter of {detail}. It is a shop, open to the public, seven days a week.",
      gap: "I'm a customer there, of course my prints are on the counter",
      hint: "A print tells us where. What else would they need to know?",
      argument: "Customers touch that counter every day. The print could come from an ordinary visit.",
      rebuttal: "It still places the defendant at the very counter where the robbery happened.",
      doubt: "There's no way to date the print to the robbery.",
      weak: [
        { option: "I needed the money", argument: "My client was in financial difficulty.", counter: "Needing money gives a motive for taking it." },
        { option: "The till was already open", argument: "The till was already open when my client arrived.", counter: "An open till still belongs to the shop." },
      ],
      standing: "The defence gives no innocent explanation for the print.",
      direction: "Can you place that print at the time of the robbery?",
    },
  ],
  burglary: [
    {
      says: "The neighbour saw a figure on the stairs at night. The light on those stairs has been broken since spring.",
      gap: "Nobody recognises a face on dark stairs",
      hint: "Reconstruct the view from the neighbour's window that night.",
      argument: "The stair light had been out for months. Seeing a shape is a long way from recognising a face.",
      rebuttal: "People can recognise someone by build or gait even in poor light.",
      doubt: "The neighbour described only a figure. That's too little to identify anyone.",
      weak: [
        { option: "The door was practically open", argument: "There was no need to force the door.", counter: "An open door isn't permission to enter." },
        { option: "They had two televisions", argument: "My client points out that the household had a second television.", counter: "Owning two televisions doesn't entitle anyone else to one." },
      ],
      standing: "The defence leaves the neighbour's account unchallenged.",
      direction: "What could the neighbour distinguish in that light?",
    },
  ],
  shooting: [
    {
      says: "Shots were fired at officers. No gun was ever found, and the officer who saw it was two hundred metres away.",
      gap: "Nobody can tell who fired from two hundred metres",
      hint: "How could the officer connect the shots to one particular person?",
      argument: "Two hundred metres away, with no weapon recovered. What links my client to the gun?",
      rebuttal: "Distance alone doesn't make the officer's observation worthless.",
      doubt: "At that range, the identification needs support that the missing weapon can't give us.",
      weak: [
        { option: "They shot first", argument: "My client says the officers opened fire first.", counter: "Who fired first is a separate question from whether the defendant fired." },
        { option: "I missed on purpose", argument: "My client deliberately aimed away from the officers.", counter: "Missing on purpose still means pulling the trigger." },
      ],
      standing: "The defence hasn't challenged the officer's identification.",
      direction: "The shots are one question. Can you identify the shooter at that distance?",
    },
  ],
  identity: [
    {
      says: "The defendant came ashore without a passport. The border post at that landing was closed for lunch.",
      gap: "Your border post was closed, I had nobody to show it to",
      hint: "Think back to the landing. Who was there to check your papers?",
      argument: "The post was shut for lunch. My client had nobody to report to on arrival.",
      rebuttal: "A closed desk doesn't remove the requirement to carry a passport.",
      doubt: "With nobody there to inspect papers, failure to show them proves little about possession.",
      weak: [
        { option: "Borders are just lines", argument: "My client disputes the significance of that boundary.", counter: "A border still applies even if you disagree with it." },
        { option: "My brother told me to", argument: "My client relied on advice from a brother.", counter: "A relative can't waive a passport check." },
      ],
      standing: "The defence gives no explanation for arriving without papers.",
      direction: "Consider how anyone established what papers the defendant carried while the post was shut.",
    },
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
      const cases = evidence[kind],
        proof = cases[(number + i) % cases.length];
      const { name } = offences[kind];
      const options = [proof.gap, ...proof.weak.map((answer) => answer.option)];
      // Not always the first button, and always the same one for this trial.
      const turn = (number + i * 2 + kind.length) % 3;
      return {
        kind, times, paid,
        name: times > 1 ? name + ", " + count(times) + " times" : kind === "robbery" && detail ? name + " of " + detail : name,
        evidence: proof.says.replace(/Your Honour/g, title).replace("{detail}", place(kind, detail) || (kind === "speeding" ? "well over the limit" : kind === "robbery" ? "the shop" : ["light", "sign"].includes(kind) ? "that junction" : "several minutes")),
        gap: proof.gap, hint: proof.hint, proof,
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
    const c = this.count;
    c.guilty = text !== c.gap;
    c.answer = text;
    return !c.guilty;
  }
  get exchange() {
    const { proof, answer } = this.count;
    const weak = proof.weak.find((choice) => choice.option === answer);
    return {
      defender: weak ? weak.argument : proof.argument,
      prosecutor: weak ? weak.counter : proof.rebuttal,
      judge: this.minor ? (weak ? proof.standing : proof.doubt) : proof.direction,
    };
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
