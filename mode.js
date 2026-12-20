// Five lives: the civilian, the criminal, the police officer, the civilian
// in a city that is sick of Anthropic, and City Chase.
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
    return ["criminal", "police", "anthropic", "chase"].includes(picked) ? picked : "civilian";
  } catch {
    return "civilian";
  }
})();
export const criminal = mode === "criminal";
export const onDuty = mode === "police";
// Plays like the civilian life, with the roasts turned all the way up.
export const anthropic = mode === "anthropic";
// Every police car in the city is after you, and it only gets worse.
export const cityChase = mode === "chase";
const own = (key) => (mode === "civilian" ? "" : mode + "-") + key;
// A clean slate for every life: wallets, records, cars, dents, warrants, news
// and messages. Only the choice of life survives.
export const progress = (key) => key !== MODE && (key.startsWith("racer-") || key.includes("pacific-"));
export function wipe() {
  for (const store of [raw(), globalThis.sessionStorage]) {
    try {
      for (const key of Object.keys(store ?? {})) if (progress(key)) store.removeItem(key);
    } catch {}
  }
}
export const save = {
  getItem: (key) => raw()?.getItem(own(key)) ?? null,
  setItem: (key, value) => raw()?.setItem(own(key), value),
  removeItem: (key) => raw()?.removeItem(own(key)),
};
