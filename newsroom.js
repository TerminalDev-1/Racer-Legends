import { currency, world } from "./world.js";
import { stories as tech, more } from "./roast.js";
import { anthropic } from "./mode.js";

// What Racer Legends News reports. Every story is something that happened in
// the game, and when the police are after somebody it is on air live.
const KEEP = 8;
const pads = [
  tech[0],
  { id: "pad-motors", kicker: "BUSINESS", headline: "Legends Motors opens its doors in " + world.city, text: "The new showroom has seven cars on the floor. The fastest one costs two thousand, and the queue goes round the block." },
  { id: "pad-river", kicker: "CITY", headline: world.river + " busier than ever", text: "Slipways on both banks are open all day. The council asks drivers to use them, and not the railing." },
  { id: "pad-traffic", kicker: "TRAFFIC", headline: "Roads moving well across " + world.city, text: "No long queues this hour. Speed checks are out on the main avenues, so watch the signs." },
  tech[1],
];
// In Anthropic mode the quiet hours are all about one company.
if (anthropic) pads.splice(0, pads.length, more[0], tech[0], more[1], tech[1]);
// What to say about each kind of event. `d` is what is known about it.
const desk = {
  dive: () => ["BREAKING", "Car crashes through river railing", "A car has gone straight through the railing and into the " + world.river + ". Witnesses say it came back up as a boat. We are checking that."],
  boats: () => ["BREAKING", "Police boats chase car on the river", "Two armed police boats are chasing what appears to be a car. It has a hull. We do not know why it has a hull."],
  fire: () => ["BREAKING", "Shots fired on the " + world.river, "Officers have opened fire at the engine of the fleeing boat. People on both banks are told to stay away from the water."],
  chase: () => ["BREAKING", "Police chase through " + world.city, "Several police cars are after a driver who will not stop. If you are on the road, pull over and let them past."],
  robbery: (d) => ["CRIME", (d.name ?? "Shop") + " robbed", "The alarm went off at " + (d.name ?? "a shop in town") + " a few moments ago. Staff are shaken but unhurt. Police are looking for one person."],
  burglary: (d) => ["CRIME", "Flat burgled on " + (d.name ?? "a quiet street"), "Residents came home to a broken lock and an empty shelf. Police think the same person is behind several robberies."],
  lost: (d) => ["CRIME", d.sea ? "Suspect escapes by water" : "Suspect gets away from police", d.sea ? "The police boats have lost the suspect. They could be anywhere between here and the open sea." : "Officers have called off the chase. The driver is still out there, and so is the car."],
  arrest: () => ["CRIME", "One arrest after police chase", "A suspect is in custody tonight. Police say the streets are safe again. Until next time."],
  trial: (d) =>
    d.free
      ? ["COURTS", "Not guilty: defendant walks free", "The jury cleared the defendant of everything. The prosecutor left through the back door."]
      : d.nights
        ? ["COURTS", "Driver sentenced to " + d.nights + (d.nights === 1 ? " night" : " nights"), "The judge was not impressed. There is also a fine of " + currency + d.amount + "."]
        : ["COURTS", "Driver fined " + currency + d.amount, "No prison this time, but the judge made it clear that there will not be a next one."],
  crash: () => ["TRAFFIC", "Serious crash blocks road", "An ambulance is at the scene of a hard collision. Expect delays, and please do not stop to film it."],
  thunder: () => ["WEATHER", "Thunderstorm over " + world.city, "Heavy rain, strong gusts and lightning close to the city. Roads are slippery, so slow down and keep your distance."],
  abroad: (d) => ["WORLD", "Fugitive lands in " + d.city, "The suspect from last night's chase has turned up in " + d.city + ". Local police have been given a description. It says: all black, no face."],
  shootout: (d) => ["BREAKING", "Shootout in " + world.city, "Officers came under fire while trying to arrest a fugitive. " + (d.down ?? "Several") + " are being treated in hospital and will recover."],
};
// The reporter in the helicopter, in order, so it never repeats itself at once.
const commentary = {
  boat: [
    "We are right above the suspect. Yes, that is a car. Yes, it is floating. I have been doing this for twelve years and I have no words.",
    "The driver is weaving from side to side, and that is exactly why those shots keep missing.",
    "If they get far enough ahead, the police boats will run out of range, and then it is open water.",
    "You can see the spray coming off the hull. Whoever built that deserves a prize, or a prison cell.",
  ],
  car: [
    "We have the car in sight. The driver is not slowing down for anybody.",
    "Police are calling in more cars. They want to box this driver in.",
    "Look at the corners. This person knows these streets better than the officers do.",
    "If you can hear sirens near you right now, stay on the pavement.",
  ],
  foot: [
    "The suspect is out of the car and running. Officers are right behind.",
    "We are trying to keep them in the picture. They are keeping to the pavement.",
    "Nobody on the street should try to stop this person. Leave it to the police.",
  ],
  guns: [
    "Shots fired down there. We are climbing to a safe height, but we are staying on the story.",
    "Officers are taking cover behind their cars. The suspect is standing in the open.",
    "This is the most serious shooting this city has seen in years.",
  ],
};
const readable = (text) => Math.max(5.5, 1.4 + text.length * 0.066);

export class Newsroom {
  constructor(emit = () => {}, storage) {
    this.emit = emit;
    this.storage = storage;
    try {
      this.stories = JSON.parse(storage?.getItem("racer-news")) ?? [];
    } catch {
      this.stories = [];
    }
    this.live = null;
    this.t = 0;
    this.at = 0;
    this.now = 0;
    this.slot = null;
    this.spoken = 0;
  }
  // `data.at` is where the helicopter has to look for it.
  report(kind, data = {}, clock = "") {
    const [kicker, headline, text] = desk[kind](data);
    const old = this.stories.find((s) => s.kind === kind);
    // The same thing again within a minute is the same story.
    if (old && this.now - (old.now ?? -99) < 60 && old.headline === headline) return old;
    const story = { id: kind + "-" + Math.round(this.now * 10) + "-" + this.stories.length, kind, kicker, headline, text, clock, at: data.at, now: this.now };
    this.stories = [story, ...this.stories.filter((s) => s !== old)].slice(0, KEEP);
    this.store();
    // New things go straight to the desk.
    this.at = 0;
    this.slot = null;
    this.emit("story", story);
    return story;
  }
  store() {
    try {
      this.storage?.setItem("racer-news", JSON.stringify(this.stories.map(({ at, now, ...s }) => s)));
    } catch {}
  }
  // The helicopter is over whoever is running.
  follow(title, kind = "car") {
    if (title && !this.live) {
      this.live = { title, kind, t: 0 };
      this.slot = null;
      this.emit("live", this.live);
    } else if (title) Object.assign(this.live, { title, kind });
    else if (this.live) {
      this.live = null;
      this.slot = null;
      this.at = 0;
      this.emit("over");
    }
  }
  get rundown() {
    return [...this.stories, ...pads].slice(0, Math.max(5, this.stories.length));
  }
  // What is on air this second.
  get program() {
    return (this.slot ??= this.next());
  }
  next() {
    if (this.live) {
      // Mostly the helicopter, with a few words from the desk first.
      const first = this.live.t < 0.1;
      const story = this.stories[0] ?? pads[0];
      if (first) return { shot: "anchor", who: 0, story, says: "We interrupt this programme. " + story.text, length: readable(story.text) + 1.5, t: 0 };
      const lines = commentary[this.live.kind],
        says = lines[this.spoken++ % lines.length];
      return { shot: "live", who: 2, story, says, length: readable(says) + 3, t: 0 };
    }
    const list = this.rundown,
      n = this.at++ % (list.length * 2 + 1);
    if (n === list.length * 2) return { shot: "weather", who: 1, story: null, says: "And now the weather.", length: 7, t: 0 };
    const i = n >> 1,
      story = list[i];
    return n % 2
      ? { shot: "photo", who: i % 2, story, says: "", length: 4.5, t: 0 }
      : { shot: "anchor", who: i % 2, story, says: story.headline + ". " + story.text, length: readable(story.headline + story.text), t: 0 };
  }
  update(dt) {
    this.now += dt;
    if (this.live) this.live.t += dt;
    const slot = this.program;
    slot.t += dt;
    if (slot.t < slot.length) return;
    this.slot = this.next();
    this.emit("slot", this.slot);
  }
}
