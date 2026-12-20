// City Chase: the police come for you the moment you set off, and keep
// coming. Every half minute you stay free the heat goes up a level: more
// cars, faster cars, and dispatch tries harder. Lose them and you get a
// breather before they find you again; get caught and the run is over.
//
// Fair, not easy: cruisers are slower than a good car on a straight at low
// heat, a wrecked cruiser takes a few seconds to replace, nobody spawns in
// front of you out of nowhere, and the breather after an escape is real.

export const HEAT = 6; // the top level
const LEVEL = 35; // seconds of being chased per heat level
const START = 8; // head start, in seconds
const BREATHER = 18; // seconds of quiet after losing them

// How fast cruisers may go, in metres per second, at each heat level, before
// `catchUp` lets them chase a faster car.
export const topSpeed = (heat) => 36 + heat * 4.5;
// How many cruisers chase you at once.
export const crew = (heat) => Math.min(7, 1 + heat);
// The share of the player's speed they can match: 82% at one star, 95% at six.
// A faster car always pulls away, just slower as the heat goes up.
export const catchUp = (heat) => 0.795 + heat * 0.026;

export const clock = (seconds) => {
  const s = Math.max(0, Math.floor(seconds));
  return Math.floor(s / 60) + ":" + String(s % 60).padStart(2, "0");
};

export class CityChase {
  constructor(police, storage) {
    this.police = police;
    this.storage = storage;
    let saved = {};
    try {
      saved = JSON.parse(storage?.getItem("pacific-chase-v1")) ?? {};
    } catch {}
    this.best = saved.best ?? 0;
    this.runs = saved.runs ?? 0;
    this.restart();
  }
  restart() {
    Object.assign(this, { stage: "ready", t: START, time: 0, heat: 1, chased: 0, escapes: 0, wrecks: 0, over: 0 });
    const { police } = this;
    police.top = topSpeed(1);
    police.catchUp = catchUp(1);
    // A new run starts on clear streets, whatever was going on before.
    if (police.unit && !police.custody) police.finish();
    police.truce = true;
  }
  save() {
    try {
      this.storage?.setItem("pacific-chase-v1", JSON.stringify({ best: this.best, runs: this.runs }));
    } catch {}
  }
  // Called for what the police report: "lost", "bust", "wrecked".
  hear(name) {
    if (name === "wrecked") this.wrecks++;
    if (name === "lost" && this.stage === "chase") {
      this.escapes++;
      this.stage = "cool";
      this.t = BREATHER;
      return "Lost them · Heat " + this.heat + " · They will be back in " + BREATHER + "s";
    }
    if (name === "bust" && this.stage !== "over") {
      this.stage = "over";
      this.t = 6;
      this.runs++;
      const record = this.time > this.best;
      if (record) this.best = this.time;
      this.save();
      return "Busted · You lasted " + clock(this.time) + (record ? " · New best" : " · Best " + clock(this.best));
    }
    return "";
  }
  // `free` is false while the player is somewhere the police cannot follow
  // (a shop, a flight, the water): the clock stops, and so do they.
  update(dt, free) {
    const { police } = this;
    // Nothing starts a chase during the head start or the Busted screen.
    police.truce = this.stage === "ready" || this.stage === "over";
    if (this.stage === "over") {
      if ((this.t -= dt) <= 0 && !police.custody) {
        this.restart();
        return "City Chase · New run · Head start " + START + "s";
      }
      return "";
    }
    if (!free) return "";
    if (this.stage === "ready" || this.stage === "cool") {
      // Spotted by a cruiser on its rounds, the breather ends early.
      if (this.stage === "cool" && police.unit && police.phase === "chase") return this.go();
      if ((this.t -= dt) <= 0) {
        police.cooldown = 0;
        police.truce = false;
        police.start("Wanted", "City Chase", undefined, 80);
        return this.go();
      }
      return "";
    }
    if (this.stage !== "chase") return "";
    if (!police.unit && police.phase !== "chase") return "";
    this.time += dt;
    this.chased += dt;
    const heat = Math.min(HEAT, 1 + Math.floor(this.chased / LEVEL));
    let event = "";
    if (heat > this.heat) {
      this.heat = heat;
      event = "Heat " + heat + " · More units, faster cars";
    }
    police.top = topSpeed(this.heat);
    police.catchUp = catchUp(this.heat);
    // Keep the numbers up: wrecked or lost cars are replaced, a few seconds
    // apart, always from behind.
    const want = crew(this.heat),
      have = police.units.length + police.calls;
    if (have < want && !police.walker) police.call(1, police.units.length ? 5 : 3);
    return event;
  }
  go() {
    this.stage = "chase";
    return this.heat > 1 ? "Spotted · Heat " + this.heat : "City Chase · Police in pursuit · Survive";
  }
  // One line for the top of the screen.
  get banner() {
    const stars = "★".repeat(this.heat) + "☆".repeat(HEAT - this.heat);
    if (this.stage === "ready") return "CITY CHASE · Head start " + Math.ceil(this.t) + "s · Best " + clock(this.best);
    if (this.stage === "cool") return "CITY CHASE · " + stars + " · Lay low " + Math.ceil(this.t) + "s · " + clock(this.time);
    if (this.stage === "over") return "BUSTED · " + clock(this.time) + " · Best " + clock(this.best);
    return "CITY CHASE · " + stars + " · " + clock(this.time) + " · Best " + clock(this.best);
  }
}
