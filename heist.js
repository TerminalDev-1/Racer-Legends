import { currency } from "./world.js";
import { FLATS, JEWELER, businesses, venue } from "./career.js";

const BAGGING = 2.8, // seconds to empty a register
  SMASH = 0.75, // and to break into a display case
  JEWELLERY_RESPONSE = 115,
  FLAT_RESPONSE = 100, // the neighbours take a moment to find the phone
  PICKING = 3.2, // and you, to open the lock
  RESPONSE = 75, // from the alarm until the police are on their way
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
    this.stage = ""; // "picking", "bagging", "smashing", "taking" or "alarm"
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
  emptied(shop) {
    return this.closed(shop) && !!this.robbed.get(shop).till;
  }
  broken(shop) {
    return this.closed(shop) ? this.robbed.get(shop).cases : [];
  }
  get busy() {
    return ["picking", "bagging", "smashing", "taking"].includes(this.stage);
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
    if (this.busy || !till || this.emptied(shop)) return false;
    this.begin(shop);
    this.robbed.get(shop).till = true;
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
  // Anything else that fits in the bag: a wallet, a television, a safe.
  take(shop, index, { value, seconds = 1, name }) {
    if (this.busy || this.broken(shop).includes(index)) return false;
    this.begin(shop);
    this.stage = "taking";
    this.case = index;
    this.item = { value, seconds, name };
    this.emit("reach", this.item);
    return true;
  }
  // Somebody's front door.
  pick(shop) {
    if (this.busy) return false;
    this.stage = "picking";
    this.shop = shop;
    this.t = 0;
    this.emit("lock", shop);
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
    else if (this.busy) this.stage = this.ringing || this.response !== Infinity ? "alarm" : "";
  }
  ring() {
    this.stage = "alarm";
    const quiet = this.shop.style === FLATS;
    this.ringing = quiet ? 0 : RINGING;
    const record = this.robbed.get(this.shop);
    record.at = this.clock;
    if (this.response === Infinity) {
      this.delay = quiet ? FLAT_RESPONSE : this.shop.style === JEWELER && record.cases.length ? JEWELLERY_RESPONSE : RESPONSE;
      this.response = this.delay;
    }
    this.emit(quiet ? "tipped" : "alarm", this.shop);
  }
  dispatch(recognized=false) {
    if(this.response===Infinity)return;
    this.response=Infinity;
    this.emit("raid",{name:venue(this.shop.style).name,burglary:this.shop.style===FLATS,shop:this.shop,recognized});
  }
  update(dt) {
    this.clock += dt;
    this.ringing = Math.max(0, this.ringing - dt);
    const pending = this.response !== Infinity;
    if (this.busy) {
      this.t += dt;
      const record = this.robbed.get(this.shop);
      if (this.stage === "bagging") {
        const { till } = businesses[this.shop.style];
        this.loot = this.before + Math.round(till * Math.min(1, this.t / BAGGING));
        if (this.t >= BAGGING) this.ring();
      } else if (this.stage === "picking") {
        if (this.t >= PICKING) {
          // Inside. Somebody heard that.
          this.begin(this.shop);
          this.ring();
          this.emit("open", this.shop);
        }
      } else if (this.stage === "taking") {
        if (this.t >= this.item.seconds) {
          record.cases.push(this.case);
          this.loot += this.item.value;
          this.stage = "alarm";
          this.emit("taken", { index: this.case, ...this.item });
          if (this.response === Infinity && !this.closed(this.shop)) this.ring();
        }
      } else if (this.t >= SMASH) {
        const first = !record.cases.length;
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
    if (this.stage === "picking") return "Picking the lock · " + Math.ceil(PICKING - this.t) + "s";
    if (this.stage === "taking") return "Taking " + this.item.name + " · " + currency + this.item.value;
    if (this.response !== Infinity) return "Police dispatch in " + Math.ceil(this.response) + "s";
    return "";
  }
}
