import { currency } from "./world.js";
import { businesses } from "./career.js";

const BAGGING = 2.8, // seconds to empty a register
  SMASH = 0.75, // and to break into a display case
  JEWELLERY_RESPONSE = 60,
  RESPONSE = 30, // from the alarm until the police are on their way
  RINGING = 45,
  REFILL = 300; // until there is something to take again
export const CASES = 4,
  CASE_VALUE = 350;

// One robbery from start to finish. Nothing is left to chance: the money is
// what the sign says, the alarm always rings and the police always come. The
// loot only reaches the wallet once they have lost you.
export class Heist {
  constructor(emit = () => {}) {
    this.emit = emit;
    this.robbed = new Map();
    this.clock = 0;
    this.reset();
  }
  reset() {
    this.stage = ""; // "bagging", "smashing" or "alarm"
    this.shop = null;
    this.loot = 0;
    this.t = this.ringing = 0;
    this.response = Infinity;
    this.repeat = false;
  }
  // The register or the cases were emptied a short while ago.
  closed(shop) {
    return this.clock - (this.robbed.get(shop)?.at ?? -Infinity) < REFILL;
  }
  broken(shop) {
    return this.closed(shop) ? this.robbed.get(shop).cases : [];
  }
  get busy() {
    return this.stage === "bagging" || this.stage === "smashing";
  }
  get alarm() {
    return this.ringing > 0 ? this.shop : null;
  }
  // From the alarm until the police have either lost or caught you.
  get hot() {
    return !this.busy && (this.loot > 0 || this.response !== Infinity);
  }
  register(shop) {
    const { till } = businesses[shop.style];
    if (this.busy || !till || this.closed(shop)) return false;
    this.begin(shop);
    this.stage = "bagging";
    this.before = this.loot;
    this.emit("holdup", shop);
    return true;
  }
  smash(shop, index) {
    if (this.busy || this.broken(shop).includes(index)) return false;
    this.begin(shop);
    this.stage = "smashing";
    this.case = index;
    this.emit("swing", index);
    return true;
  }
  begin(shop) {
    this.shop = shop;
    this.t = 0;
    if (!this.closed(shop)) this.robbed.set(shop, { at: Infinity, cases: [] });
  }
  // Walking away from the counter before the bag is full still counts.
  interrupt() {
    if (this.stage === "bagging") this.ring();
    else if (this.busy) this.stage = "";
  }
  ring() {
    this.stage = "alarm";
    this.ringing = RINGING;
    const record = this.robbed.get(this.shop);
    record.at = this.clock;
    if (this.response === Infinity) {
      this.delay = record.cases.length ? JEWELLERY_RESPONSE : RESPONSE;
      this.response = this.delay;
    }
    this.emit("alarm", this.shop);
  }
  dispatch(recognized=false) {
    if(this.response===Infinity)return;
    this.response=Infinity;
    this.emit("raid",{name:businesses[this.shop.style].name,shop:this.shop,recognized});
  }
  update(dt) {
    this.clock += dt;
    this.ringing = Math.max(0, this.ringing - dt);
    const pending = this.response !== Infinity;
    if (this.busy) {
      this.t += dt;
      if (this.stage === "bagging") {
        const { till } = businesses[this.shop.style];
        this.loot = this.before + Math.round(till * Math.min(1, this.t / BAGGING));
        if (this.t >= BAGGING) this.ring();
      } else if (this.t >= SMASH) {
        const record = this.robbed.get(this.shop),
          first = !record.cases.length;
        record.cases.push(this.case);
        this.loot += CASE_VALUE;
        this.stage = "alarm";
        this.emit("glass", this.case);
        if (first) this.ring();
        if (record.cases.length === CASES) this.emit("cleared", this.shop);
      }
    }
    if (pending && (this.response -= dt) <= 1e-9) {
      this.dispatch();
    }
  }
  // Away clean, or caught with the bag. Returns what was in it.
  settle() {
    const { loot } = this;
    this.reset();
    return loot;
  }
  get instruction() {
    if (this.stage === "bagging") return "Emptying the register · " + currency + this.loot;
    if (this.response !== Infinity) return "Police dispatch in " + Math.ceil(this.response) + "s";
    return "";
  }
}
