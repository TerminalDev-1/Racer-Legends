import test from "node:test";
import assert from "node:assert/strict";

// A storage whose keys show up in Object.keys, like the browser's.
function storage(entries) {
  const store = Object.create({
    getItem(key) {
      return Object.hasOwn(this, key) ? this[key] : null;
    },
    setItem(key, value) {
      this[key] = String(value);
    },
    removeItem(key) {
      delete this[key];
    },
  });
  return Object.assign(store, entries);
}

test("resetting progress wipes every life and keeps the chosen life", async () => {
  globalThis.localStorage = storage({
    "racer-mode": "criminal",
    "pacific-career-v1": "{}",
    "criminal-pacific-career-v1": "{}",
    "police-pacific-police-v1": "{}",
    "anthropic-pacific-damage-v1-vantor": "{}",
    "racer-gossip": "{}",
    "racer-news": "{}",
    "someone-elses-key": "keep",
  });
  globalThis.sessionStorage = storage({ "racer-world": "us", "racer-landing": "1", "racer-go": "1" });
  const { wipe, progress } = await import("./mode.js");
  wipe();
  assert.deepEqual(Object.keys(localStorage).sort(), ["racer-mode", "someone-elses-key"]);
  assert.deepEqual(Object.keys(sessionStorage), []);
  assert.equal(progress("racer-mode"), false);
  delete globalThis.localStorage;
  delete globalThis.sessionStorage;
});
