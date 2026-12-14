// Three lives, three careers: the civilian, the criminal and the police officer.
// Each keeps its own wallet, record, cars and dents. Everything that is saved
// goes through here.
const raw = () => {
  try {
    return globalThis.localStorage;
  } catch {}
};
export const MODE = "racer-mode";
export const mode = (() => {
  try {
    const picked = raw()?.getItem(MODE);
    return ["criminal", "police"].includes(picked) ? picked : "civilian";
  } catch {
    return "civilian";
  }
})();
export const criminal = mode === "criminal";
export const onDuty = mode === "police";
const own = (key) => (mode === "civilian" ? "" : mode + "-") + key;
export const save = {
  getItem: (key) => raw()?.getItem(own(key)) ?? null,
  setItem: (key, value) => raw()?.setItem(own(key), value),
  removeItem: (key) => raw()?.removeItem(own(key)),
};
