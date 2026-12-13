// Two lives, two careers: the civilian and the criminal. Each keeps its own
// wallet, record, cars and dents. Everything that is saved goes through here.
const raw = () => {
  try {
    return globalThis.localStorage;
  } catch {}
};
export const MODE = "racer-mode";
export const mode = (() => {
  try {
    return raw()?.getItem(MODE) === "criminal" ? "criminal" : "civilian";
  } catch {
    return "civilian";
  }
})();
export const criminal = mode === "criminal";
const own = (key) => (criminal ? "criminal-" : "") + key;
export const save = {
  getItem: (key) => raw()?.getItem(own(key)) ?? null,
  setItem: (key, value) => raw()?.setItem(own(key), value),
  removeItem: (key) => raw()?.removeItem(own(key)),
};
