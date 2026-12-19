// Four lives: the civilian, the criminal, the police officer, and the civilian
// in a city that is sick of Anthropic.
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
    return ["criminal", "police", "anthropic"].includes(picked) ? picked : "civilian";
  } catch {
    return "civilian";
  }
})();
export const criminal = mode === "criminal";
export const onDuty = mode === "police";
// Plays like the civilian life, with the roasts turned all the way up.
export const anthropic = mode === "anthropic";
const own = (key) => (mode === "civilian" ? "" : mode + "-") + key;
export const save = {
  getItem: (key) => raw()?.getItem(own(key)) ?? null,
  setItem: (key, value) => raw()?.setItem(own(key), value),
  removeItem: (key) => raw()?.removeItem(own(key)),
};
