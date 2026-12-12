import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import vm from "node:vm";

// Run the real worklet source at common hardware rates.
function worklet(sampleRate) {
  let Processor;
  const blocks = [];
  vm.runInNewContext(fs.readFileSync(new URL("./public/voice-input.js", import.meta.url), "utf8"), {
    sampleRate,
    Float32Array,
    AudioWorkletProcessor: class {
      port = { postMessage: (b) => blocks.push(Float32Array.from(b)) };
    },
    registerProcessor: (_, c) => (Processor = c),
  });
  return { node: new Processor(), blocks };
}
for (const rate of [16000, 44100, 48000, 96000])
  test("microphone audio at " + rate + " Hz reaches Whisper at 16 kHz", () => {
    const { node, blocks } = worklet(rate);
    const tone = (i, r) => 0.5 * Math.sin((2 * Math.PI * 440 * i) / r);
    for (let i = 0; i < rate; i += 128)
      node.process([[Float32Array.from({ length: 128 }, (_, j) => tone(i + j, rate))]]);
    assert.ok(Math.abs(blocks.length - 50) <= 1, "one second of 20 ms blocks");
    const out = blocks.flatMap((b) => [...b]);
    let crossings = 0;
    for (let i = 1; i < out.length; i++) if (out[i - 1] < 0 && out[i] >= 0) crossings++;
    assert.ok(Math.abs(crossings - 440) < 5, "pitch is unchanged, got " + crossings);
    assert.ok(Math.abs(Math.max(...out) - 0.5) < 0.01);
  });
