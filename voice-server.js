import { Worker } from "node:worker_threads";
import { createHash } from "node:crypto";
import { existsSync } from "node:fs";
import { mkdir, readFile, rename, writeFile } from "node:fs/promises";
import { resolve } from "node:path";

// The voices everybody in the game speaks with: Kokoro, a small neural voice
// model, run offline in a worker thread. Every sentence it has said is kept in
// data/voices, so a line it has spoken before comes back at once.
export const CACHE = resolve("data/models/kokoro");
export const MODEL = resolve(CACHE, "onnx-community/Kokoro-82M-v1.0-ONNX/onnx/model.onnx");
const SAID = resolve("data/voices");
export const KOKORO = new Set([
  "af_heart", "af_alloy", "af_aoede", "af_bella", "af_jessica", "af_kore", "af_nicole", "af_nova", "af_river", "af_sarah", "af_sky",
  "am_adam", "am_echo", "am_eric", "am_fenrir", "am_liam", "am_michael", "am_onyx", "am_puck", "am_santa",
  "bf_emma", "bf_isabella", "bf_alice", "bf_lily", "bm_george", "bm_lewis", "bm_daniel", "bm_fable",
]);

// Kokoro speaks softly, well under the engine, the sirens and the old system
// voices. Every line is brought up to the same loudness, measured on the
// speech and not the pauses, and a limiter that looks a few milliseconds ahead
// keeps the peaks from clipping.
export function loud(samples, { target = 0.2, ceiling = 0.97, rate = 24000 } = {}) {
  const frame = Math.round(rate * 0.02);
  let sum = 0,
    count = 0,
    floor = 0;
  for (let i = 0; i < samples.length; i++) floor = Math.max(floor, Math.abs(samples[i]));
  floor *= 0.05;
  for (let start = 0; start < samples.length; start += frame) {
    let energy = 0,
      peak = 0;
    const end = Math.min(samples.length, start + frame);
    for (let i = start; i < end; i++) {
      energy += samples[i] * samples[i];
      peak = Math.max(peak, Math.abs(samples[i]));
    }
    if (peak > floor) {
      sum += energy;
      count += end - start;
    }
  }
  const out = new Float32Array(samples.length);
  if (!count) return out;
  const gain = Math.min(12, target / Math.sqrt(sum / count));
  // How far each sample must come down to stay under the ceiling...
  const need = new Float32Array(samples.length);
  for (let i = 0; i < samples.length; i++) need[i] = Math.min(1, ceiling / (Math.abs(samples[i] * gain) || 1e-9));
  // ...reached a moment early and let go slowly, so it never clicks.
  const ahead = Math.round(rate * 0.005),
    release = Math.exp(-1 / (rate * 0.06));
  let held = 1;
  for (let i = 0; i < samples.length; i++) {
    let want = 1;
    for (let j = Math.max(0, i - ahead); j <= Math.min(samples.length - 1, i + ahead); j++) want = Math.min(want, need[j]);
    held = want < held ? want : 1 - (1 - held) * release;
    held = Math.min(held, 1);
    out[i] = Math.max(-ceiling, Math.min(ceiling, samples[i] * gain * held));
  }
  return out;
}

// 16-bit mono WAV, which every browser plays.
export function wav(samples, rate = 24000) {
  const out = Buffer.alloc(44 + samples.length * 2);
  out.write("RIFF", 0);
  out.writeUInt32LE(36 + samples.length * 2, 4);
  out.write("WAVEfmt ", 8);
  out.writeUInt32LE(16, 16);
  out.writeUInt16LE(1, 20);
  out.writeUInt16LE(1, 22);
  out.writeUInt32LE(rate, 24);
  out.writeUInt32LE(rate * 2, 28);
  out.writeUInt16LE(2, 32);
  out.writeUInt16LE(16, 34);
  out.write("data", 36);
  out.writeUInt32LE(samples.length * 2, 40);
  for (let i = 0; i < samples.length; i++) out.writeInt16LE(Math.round(Math.max(-1, Math.min(1, samples[i])) * 32767), 44 + i * 2);
  return out;
}

export function voiceServer(server) {
  let worker = null,
    ready = null,
    failed = "",
    idle = null,
    busy = false,
    next = 1;
  const queue = [],
    waiting = new Map();
  function shutdown() {
    clearTimeout(idle);
    worker?.terminate();
    worker = ready = null;
    busy = false;
    for (const job of [...waiting.values(), ...queue.splice(0)]) job.fail?.(Error("Voice stopped"));
    waiting.clear();
  }
  // The model takes a few seconds to load, so the game asks for it early.
  function warm() {
    clearTimeout(idle);
    idle = setTimeout(shutdown, 15 * 60 * 1000);
    if (ready) return ready;
    if (!existsSync(MODEL)) return Promise.reject(Error("Run npm run voice to install Kokoro"));
    ready = new Promise((ok, fail) => {
      const thread = (worker = new Worker(new URL("./kokoro-worker.js", import.meta.url), { workerData: { cache: CACHE, threads: 4 } }));
      thread.on("message", (data) => {
        if (data.ready) return ok();
        if (data.failed) {
          failed = data.failed;
          fail(Error(data.failed));
          return shutdown();
        }
        const job = waiting.get(data.job);
        waiting.delete(data.job);
        busy = false;
        if (data.error) job?.fail(Error(data.error));
        else job?.done(data.audio);
        pump();
      });
      thread.on("error", (e) => {
        failed = e.message;
        fail(e);
        shutdown();
      });
    });
    ready.catch(() => {});
    return ready;
  }
  // One sentence at a time. A sentence nobody waits for any more is skipped.
  function pump() {
    if (busy || !worker) return;
    let job;
    while ((job = queue.shift()) && job.gone()) job.fail(Error("Nobody is listening"));
    if (!job) return;
    busy = true;
    const id = next++;
    waiting.set(id, job);
    worker.postMessage({ job: id, text: job.text, voice: job.voice, speed: job.speed });
  }
  server.httpServer?.once("close", shutdown);
  server.middlewares.use("/api/voice", async (req, res) => {
    const send = (status, data) => {
      res.writeHead(status, { "Content-Type": "application/json", "Cache-Control": "no-store" });
      res.end(JSON.stringify(data));
    };
    if (req.headers.origin && req.headers.origin !== "http://" + req.headers.host) return send(403, {});
    if (req.method === "GET") {
      if (!existsSync(MODEL)) return send(200, { ready: false, installed: false });
      try {
        await warm();
        return send(200, { ready: true, installed: true });
      } catch (e) {
        return send(200, { ready: false, installed: true, error: failed || e.message });
      }
    }
    if (req.method !== "POST") return send(405, {});
    let body = "";
    for await (const part of req) {
      body += part;
      if (body.length > 4000) return send(413, {});
    }
    let ask;
    try {
      ask = JSON.parse(body);
    } catch {
      return send(400, {});
    }
    const text = String(ask.text ?? "").trim().slice(0, 500),
      voice = KOKORO.has(ask.voice) ? ask.voice : "af_heart",
      speed = Math.max(0.7, Math.min(1.4, +ask.speed || 1));
    if (!text) return send(400, {});
    const file = resolve(SAID, createHash("sha1").update("loud|" + voice + "|" + speed.toFixed(2) + "|" + text).digest("hex") + ".wav");
    const reply = (audio) => {
      res.writeHead(200, { "Content-Type": "audio/wav", "Cache-Control": "no-store" });
      res.end(audio);
    };
    if (existsSync(file)) return reply(await readFile(file));
    try {
      await warm();
      let closed = false;
      res.on("close", () => (closed = true));
      const samples = await new Promise((done, fail) => {
        queue.push({ text, voice, speed, done, fail, gone: () => closed });
        pump();
      });
      const audio = wav(loud(samples));
      await mkdir(SAID, { recursive: true });
      const part = file + "." + process.pid + ".part";
      await writeFile(part, audio);
      await rename(part, file).catch(() => {});
      if (!closed) reply(audio);
    } catch (e) {
      if (!res.headersSent) send(503, { error: e.message });
    }
  });
}
