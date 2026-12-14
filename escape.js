import { depth, ARRIVAL, PULL } from "./alley.js";

// Getting out of the country. There are two ways: by boat across the open sea,
// or with somebody who texts you from a number you do not know. Both end at
// your older brother's place, with a new name and a gun.
//
//   ""      nobody has written yet        taxi    landed, the taxi is waiting
//   asked   "want to migrate?"            ride    on the way to the brother
//   where   pick a country                brother at his place, to be talked to
//   alley   find an alley, alone          papers  passport and gun on the table
//   coming  the van is on its way         armed   car at the door, police coming
//   hangar  at the plane                  free    they lost you, you live here now
//   flight  in the air
//   sea     crossing the open sea         landing the boat is close to the shore
export const STRANGER = "Unknown number",
  BROTHER = "Big bro";
// The name on the new passport, per country, taken in turn.
export const names = {
  uk: ["Tom Ashdown", "Jack Penrose", "Harry Fenwick"],
  pk: ["Bilal Qureshi", "Hamza Sheikh", "Usman Tariq"],
  in: ["Arjun Mehta", "Kabir Anand", "Rohan Desai"],
  us: ["Danny Russo", "Nick Calloway", "Ray Delgado"],
};
const MID = ["coming", "pickup", "hangar", "flight", "sea", "ride"]; // not worth keeping through a reload
const KEEP = 40;
export const PICKUP_ARRIVAL = 2.6,
  PICKUP_WINDOW = 50;

export class Escape {
  constructor(ledger, region, worlds, emit = () => {}) {
    Object.assign(this, { ledger, region, worlds, emit });
    const { state } = ledger;
    this.state = state.escape ??= { stage: "", log: [], to: null, from: null, by: "", trips: 0 };
    this.queue = []; // texts that are still being typed
    this.clock = 0;
    this.t = 0;
    this.van = -1; // seconds since it was called
    if (MID.includes(this.stage)) this.stage = { ride: "taxi", sea: "free" }[this.stage] ?? "alley";
    if (this.stage === "free" && !this.state.trips) this.stage = "";
  }
  get stage() {
    return this.state.stage;
  }
  set stage(stage) {
    this.state.stage = stage;
    this.t = 0;
    this.ledger.save();
    this.emit?.("stage", stage);
  }
  get places() {
    return Object.keys(this.worlds).filter((k) => k !== this.region);
  }
  get city() {
    return this.worlds[this.state.to]?.city ?? "";
  }
  // Already on the way out, or just arrived: no second way out at the same time.
  get busy() {
    return ["coming", "pickup", "hangar", "flight", "sea", "landing", "taxi", "ride", "brother", "papers", "armed"].includes(this.stage);
  }
  // From the taxi to the shootout, the police at home no longer matter.
  get arriving() {
    return ["landing", "taxi", "ride", "brother", "papers"].includes(this.stage);
  }

  // ---- Texts --------------------------------------------------------------------
  text(from, text, wait = 1.1 + text.length * 0.022) {
    this.queue.push({ from, text, t: wait });
  }
  note(from, text) {
    this.state.log.push({ from, text });
    this.state.log.splice(0, this.state.log.length - KEEP);
    this.ledger.save();
    this.emit("text", { from, text });
  }
  get typing() {
    return this.queue[0]?.from ?? "";
  }
  get log() {
    return this.state.log;
  }
  // What can be sent back right now.
  get replies() {
    if (this.queue.length) return [];
    return (
      {
        "": [["hey", "Hey bro, get me out of here"]],
        free: [["hey", "Hey bro, get me out of here"]],
        asked: [["yes", "Yeah"], ["no", "Not now"]],
        where: this.places.map((k) => ["go " + k, this.worlds[k].city]),
        alley: [["pickup", "Pick me up here"], ["show", "Where’s an alley?"], ["off", "Forget it"]],
      }[this.stage] ?? []
    );
  }
  send(id) {
    const reply = this.replies.find(([k]) => k === id);
    if (!reply) return false;
    this.note("", reply[1]);
    const [what, where] = id.split(" ");
    if (what === "hey" || what === "yes") {
      this.stage = "where";
      this.text(STRANGER, what === "yes" ? "good. where to?" : "I know who you are. I can get you out. where to?");
    } else if (what === "no" || what === "off") {
      this.stage = this.state.trips ? "free" : "";
      this.told = true;
      this.text(STRANGER, "up to you. you have my number.");
    } else if (what === "go") {
      this.state.to = where;
      this.stage = "alley";
      this.text(STRANGER, this.worlds[where].city + ". ok.");
      this.text(STRANGER, "you have to be discreet. go into one of the alleys and I'll meet you there. on foot. no police behind you.");
    } else if (what === "pickup") {
      this.stage = "pickup";
      this.van = 0;
      this.text(STRANGER, "alright, stay put. cab's coming to you with my guy inside. jump in quick.", 0.5);
      this.emit("pickup");
    } else if (what === "show") this.emit("guide");
    return true;
  }
  // Call the pickup cab straight to the player (on spawn or from Texts).
  callPickup() {
    if (this.busy) return false;
    this.stage = "pickup";
    this.van = 0;
    this.emit("pickup");
    return true;
  }
  // He writes first, once the police have had a proper go at somebody.
  tempt() {
    if (this.stage || this.told) return;
    this.told = true;
    this.text(STRANGER, "hey", 4);
    this.text(STRANGER, "saw what you did. too hot for you here now? want to migrate?", 2.6);
    this.stage = "asked";
  }

  // ---- Every frame ----------------------------------------------------------------
  // `walker` is the player on foot and outdoors, `hunted` whether the police
  // are after them, `alley` the closest one.
  update(dt, { walker = null, hunted = false, alley = null } = {}) {
    this.clock += dt;
    this.t += dt;
    if (this.queue.length && (this.queue[0].t -= dt) <= 0) {
      const { from, text } = this.queue.shift();
      this.note(from, text);
    }
    if (!this.stage && !this.told && this.clock > 70) this.tempt();
    if (this.stage === "alley") {
      const inside = walker && alley ? depth(alley, walker) : -1;
      this.deep = inside;
      if (inside < PULL || this.queue.length) return void (this.warned = inside > 0 && this.warned);
      if (hunted) {
        if (!this.warned) this.text(STRANGER, "you've brought the police. lose them first.", 0.6);
        this.warned = true;
        return;
      }
      this.alley = alley;
      this.stage = "coming";
      this.van = 0;
      this.text(STRANGER, "I see you. backing in.", 0.5);
    } else if (this.stage === "coming") {
      const was = this.van;
      this.van += dt;
      if (was < ARRIVAL && this.van >= ARRIVAL) this.emit("van");
    } else if (this.stage === "pickup") {
      const was = this.van;
      this.van += dt;
      if (was < PICKUP_ARRIVAL && this.van >= PICKUP_ARRIVAL) this.emit("pickupReady");
      else if (this.van >= PICKUP_ARRIVAL + PICKUP_WINDOW) {
        this.van = -1;
        this.stage = "alley";
        this.text(STRANGER, "too slow. cab had to bounce. text me when you're ready.", 0.6);
        this.emit("pickupMissed");
      }
    }
  }
  get pickupLeft() {
    return this.stage === "pickup" && this.van >= PICKUP_ARRIVAL ? Math.max(0, PICKUP_ARRIVAL + PICKUP_WINDOW - this.van) : 0;
  }
  get ready() {
    return (this.stage === "coming" && this.van >= ARRIVAL) || (this.stage === "pickup" && this.van >= PICKUP_ARRIVAL && this.pickupLeft > 0);
  }
  get instruction() {
    const { stage, deep = -1 } = this;
    if (stage === "alley") return deep > 0 ? "Deeper into the alley" : "";
    if (stage === "coming") return this.ready ? "Get in the van" : "Wait for the van";
    if (stage === "pickup") return this.ready ? "Jump in the cab · " + Math.ceil(this.pickupLeft) + "s" : "Pickup cab on its way";
    return { landing: "Take the slipway ashore · A taxi is waiting", taxi: "Get in the taxi", papers: this.armed && this.renamed ? "Outside · The car is running" : "Take what is on the table" }[stage] ?? "";
  }

  // ---- The way out ------------------------------------------------------------------
  // The van never shows up for somebody who gets arrested or starts over.
  abort() {
    this.van = -1;
    this.queue = [];
    if (["coming", "pickup", "hangar"].includes(this.stage)) this.stage = "alley";
    else if (this.stage === "armed") this.settled();
  }
  board() {
    if (this.stage !== "coming" && this.stage !== "pickup") return;
    this.van = -1;
    this.stage = "hangar";
  }
  fly() {
    if (this.stage === "hangar") this.stage = "flight";
  }
  // Straight out to sea. Nobody needs a smuggler for that.
  sail(to) {
    if (this.busy || !this.places.includes(to)) return false;
    this.state.to = to;
    this.queue = [];
    this.stage = "sea";
    return true;
  }
  // The next page load is in the other country.
  land(by) {
    const { state } = this.ledger;
    Object.assign(this.state, { from: this.region, by, trips: this.state.trips + 1 });
    state.region = this.state.to;
    state.job = null;
    delete state.flight;
    this.note(BROTHER, "it's your brother. whole world is watching you on tv 😂 there's a taxi waiting where you land. get in, he knows the way.");
    this.stage = by === "sea" ? "landing" : "taxi";
  }
  ashore() {
    if (this.stage === "landing") this.stage = "taxi";
  }
  ride() {
    if (this.stage === "taxi") this.stage = "ride";
  }
  arrived() {
    if (this.stage === "ride") this.stage = "brother";
  }
  // He has said what he had to say. The papers are on the table.
  briefed() {
    if (this.stage === "brother") this.stage = "papers";
  }
  passport() {
    const list = names[this.region],
      { state } = this.ledger;
    if (this.stage !== "papers" || this.renamed) return;
    this.renamed = true;
    state.alias = list[(this.state.trips - 1) % list.length];
    this.ledger.save();
    this.emit("identity", state.alias);
  }
  pistol() {
    const { state } = this.ledger;
    if (this.stage !== "papers") return;
    this.armed = state.gun = true;
    this.ledger.save();
    this.emit("gun");
  }
  // Out of the door. A car waits at the kerb and the police are on their way.
  go() {
    if (this.stage === "papers" && this.armed && this.renamed) this.stage = "armed";
  }
  settled() {
    if (this.stage !== "armed") return;
    this.stage = "free";
    this.text(BROTHER, "heard it from here. you lost them. you're free. live your life. but they won't stop looking for you, so keep that thing on you.", 5);
  }
}
