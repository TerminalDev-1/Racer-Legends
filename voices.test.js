import { test } from "node:test";
import assert from "node:assert/strict";
import { sentences, spoken } from "./voices.js";
import { wav, KOKORO } from "./voice-server.js";

test("a line is read out in whole sentences, with short bits kept together", () => {
  assert.deepEqual(sentences("Hi. Is it me, or are there more police about today? Right, I'm off."), [
    "Hi. Is it me, or are there more police about today?",
    "Right, I'm off.",
  ]);
  assert.deepEqual(sentences("One line only"), ["One line only"]);
  assert.deepEqual(sentences("Don't stand in the road, mate. Seriously."), ["Don't stand in the road, mate. Seriously."]);
  assert.equal(spoken("Go 300 m · 30 mph"), "Go 300 meters, 30 miles an hour");
});

test("Kokoro audio goes out as a playable 16-bit WAV", () => {
  const out = wav(Float32Array.from([0, 0.5, -1, 2]));
  assert.equal(out.toString("ascii", 0, 4), "RIFF");
  assert.equal(out.readUInt32LE(24), 24000);
  assert.equal(out.length, 44 + 8);
  assert.equal(out.readInt16LE(44 + 4), -32767);
  assert.equal(out.readInt16LE(44 + 6), 32767);
});

test("every character has a Kokoro voice that exists", async () => {
  const source = (await import("node:fs")).readFileSync("voices.js", "utf8");
  const named = [...source.matchAll(/kokoro: \[([^\]]+)\]/g)].flatMap((m) => m[1].match(/[ab][fm]_\w+/g));
  assert.ok(named.length > 15);
  for (const v of named) assert.ok(KOKORO.has(v), v);
});

test("quiet Kokoro lines are brought up to one loudness without clipping", async () => {
  const { loud } = await import("./voice-server.js");
  const rate = 24000,
    soft = new Float32Array(rate);
  // Half a second of quiet speech-like tone with a sharp peak, then silence.
  for (let i = 0; i < rate / 2; i++) soft[i] = 0.05 * Math.sin(i * 0.07) * Math.sin(i * 0.0011);
  soft[3000] = 0.6;
  const out = loud(soft);
  let peak = 0,
    sum = 0;
  for (let i = 0; i < rate / 2; i++) {
    peak = Math.max(peak, Math.abs(out[i]));
    sum += out[i] * out[i];
  }
  assert.ok(peak <= 0.97 + 1e-6, "peak " + peak);
  assert.ok(Math.sqrt(sum / (rate / 2)) > 0.1, "loud enough");
  assert.equal(out[rate - 1], 0);
});
