import { worlds, world, region, laneSign } from "./world.js";
export const fare = 50;
export const aisle = laneSign * 4.4;
export const desk = 4340,
  gate = 4356;
export function terminalFloor(x, z) {
  const side = z - aisle;
  if (x < 4328) return Math.abs(z) < 12;
  if (x > 4359 || Math.abs(side) > 10) return false;
  if (x < 4329 && Math.abs(side) > 3) return false;
  if (Math.abs(x - desk) < 2.4 && side < -1.4 && side > -4.7) return false;
  if (x > 4345 && x < 4354 && Math.abs(side) > 5) return false;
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
