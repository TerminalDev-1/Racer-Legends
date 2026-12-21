// Development only: shortcuts for looking at the game from the console.
//   const h = await import("/tests/helpers.js"); h.go("Docks", 1)
import { drive, tap } from "./driver.js";
export { drive, tap };
// Straight to a place with events, and into one of them.
export function go(name, i = 1) {
  const { game } = window;
  game.act({ mode: "Restart" });
  const n = game.games.events.nodes.find((n) => n.name.includes(name));
  Object.assign(game.vehicle, { x: n.x, z: n.z, yaw: 0 });
  game.step(0.5);
  tap("KeyF");
  if (!i) return n.list.map((e) => e.id);
  tap("Digit" + i);
  game.step(1);
  return n.list.map((e) => e.id);
}
// Long drives take longer than the console waits: look at window.R afterwards.
export function later(promise) {
  window.R = "…";
  promise.then((r) => (window.R = JSON.stringify(r)), (e) => (window.R = "ERR " + e.stack));
}
