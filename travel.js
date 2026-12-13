import { airport } from "./network.js";
import { worlds, world, region, laneSign } from "./world.js";
export const fare = 50;
export const entrance = airport.x + 8;
export const aisle = region === "uk" ? airport.z : laneSign * 4.4;
export const desk = entrance + 12,
  gate = entrance + 28;
export function terminalFloor(x, z) {
  const side = z - aisle,
    depth = x - entrance;
  if (depth < 0) return Math.abs(z - (region === "uk" ? aisle : 0)) < 12;
  if (depth > 31 || Math.abs(side) > 10) return false;
  if (depth < 1 && Math.abs(side) > 3) return false;
  if (Math.abs(x - desk) < 2.4 && side < -1.4 && side > -4.7) return false;
  if (depth > 17 && depth < 26 && Math.abs(side) > 5) return false;
  return true;
}
export function departures(ledger) {
  const ticket = () => ledger.state.flight;
  return {
    get destination() {
      return ticket()?.from === region ? worlds[ticket().to] : undefined;
    },
    buy(to, wanted) {
      if (wanted || ticket() || !Object.hasOwn(worlds, to) || to === region || ledger.state.cash < fare)
        return false;
      // Commit the boarding pass in the same save as its charge.
      ledger.state.flight = { from: region, to };
      return ledger.pay(world.code + " → " + worlds[to].code, fare);
    },
    board(wanted) {
      if (wanted || !this.destination) return;
      return ticket().to;
    },
    land(to) {
      if (this.board(false) !== to) return false;
      ledger.state.region = to;
      delete ledger.state.flight;
      ledger.save();
      return true;
    },
  };
}
