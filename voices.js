// Everybody who talks. Kokoro, the neural voice in voice-server.js, speaks
// for all of them when it is installed: Ara, the officer, dispatch, the judge
// and whoever you stop on the street each get a voice of their own. Without
// it the browser's voices stand in: the neural "Natural" ones where the
// browser has them (Edge has them built in, Chrome has Google's), else the old
// desktop voices, only nudged in pitch. The microphone ignores all of them.
const casts = {
  nova: { kokoro: ["af_heart"], speed: 1.02, pick: ["Sonia Online", "Libby Online", "Ava Online", "Emma Online", "Aria Online", "Jenny Online", "Google UK English Female", "Hazel", "Zira"], rate: 1.04, pitch: 1 },
  officer: { kokoro: ["bm_george"], speed: 1, pick: ["Ryan Online", "Thomas Online", "Guy Online", "Google UK English Male", "George", "David", "Mark"], rate: 1.02, pitch: 0.96 },
  judge: { kokoro: ["bm_fable"], speed: 0.92, pick: ["Thomas Online", "Brian Online", "Christopher Online", "George", "David", "Mark"], rate: 0.95, pitch: 0.92 },
  clerk: { kokoro: ["bf_isabella"], speed: 1.08, pick: ["Maisie Online", "Libby Online", "Jenny Online", "Susan", "Zira", "Hazel"], rate: 1.12, pitch: 1.04 },
  guard: { kokoro: ["am_fenrir"], speed: 0.95, pick: ["Eric Online", "Guy Online", "Ryan Online", "Mark", "George", "David"], rate: 0.97, pitch: 0.92 },
  driver: { kokoro: ["am_puck"], speed: 1.06, pick: ["Andrew Online", "Ryan Online", "Google UK English Male", "Mark", "George", "David"], rate: 1.1, pitch: 1.03 },
  stoppedMan: { kokoro: ["am_michael", "am_puck", "bm_daniel", "am_fenrir", "bm_george", "am_echo", "bm_lewis", "am_liam"], speed: 1.04, pick: ["Andrew Online", "Brian Online", "Eric Online", "Google UK English Male", "Mark", "David", "George"], rate: 1.08, pitch: 1.02 },
  stoppedWoman: { kokoro: ["bf_emma", "af_bella", "af_nicole", "bf_isabella", "af_sarah", "bf_alice", "af_kore", "bf_lily"], speed: 1.04, pick: ["Maisie Online", "Emma Online", "Ava Online", "Google UK English Female", "Susan", "Zira", "Hazel"], rate: 1.08, pitch: 1.03 },
  medic: { kokoro: ["af_sarah"], speed: 1.02, pick: ["Libby Online", "Michelle Online", "Jenny Online", "Hazel", "Susan", "Zira"], rate: 1.03, pitch: 1.02 },
  anchor0: { kokoro: ["bm_fable"], speed: 1.04, volume: 0.75, pick: ["Thomas Online", "Christopher Online", "Guy Online", "George", "David", "Mark"], rate: 1.06, pitch: 0.98 },
  anchor1: { kokoro: ["bf_emma"], speed: 1.04, volume: 0.75, pick: ["Sonia Online", "Aria Online", "Michelle Online", "Hazel", "Susan", "Zira"], rate: 1.06, pitch: 1 },
  anchor2: { kokoro: ["am_echo"], speed: 1.06, volume: 0.75, pick: ["Ryan Online", "Steffan Online", "Eric Online", "Mark", "David", "George"], rate: 1.1, pitch: 1.02 },
  dispatch: { kokoro: ["af_nicole"], speed: 1.08, pick: ["Libby Online", "Michelle Online", "Susan", "Zira", "Hazel"], rate: 1.12, pitch: 1.02 },
  smuggler: { kokoro: ["am_onyx"], speed: 0.94, pick: ["Eric Online", "Christopher Online", "Guy Online", "Mark", "David", "George"], rate: 0.96, pitch: 0.92 },
  brother: { kokoro: ["am_michael"], speed: 1.02, pick: ["Ryan Online", "Andrew Online", "Guy Online", "George", "David", "Mark"], rate: 1.04, pitch: 0.98 },
};
// Firefox loads its voices only after the first request for them.
globalThis.speechSynthesis?.getVoices();

// Words read out the way a person would say them.
export const spoken = (text) =>
  text
    .replaceAll(" · ", ", ")
    .replace(/(\d) m\b/g, "$1 meters")
    .replace(/ km\b/g, " kilometers")
    .replace(/ mph\b/g, " miles an hour");

// A line in sentences, so the first one can play while the next is made.
// Short bits ride along with the sentence next to them.
export function sentences(text) {
  const parts = text.split(/(?<=[.!?…])\s+/).map((s) => s.trim()).filter(Boolean),
    out = [];
  for (const part of parts) {
    if (out.length && (out.at(-1).length < 14 || part.length < 14)) out[out.length - 1] += " " + part;
    else out.push(part);
  }
  return out;
}

// Kokoro, made to look like speechSynthesis: a queue of lines with speak,
// cancel, speaking and pending, so the rules below work the same for both.
function kokoro() {
  let up = false,
    down = 0;
  const queue = [];
  let current = null;
  // The model loads in the background as soon as the game starts.
  const check = () =>
    fetch("/api/voice")
      .then((r) => r.json())
      .then((s) => (up = !!s.ready))
      .catch(() => (up = false));
  if (globalThis.fetch && globalThis.Audio) check();
  function fetchSentence(text, voice, speed, signal) {
    return fetch("/api/voice", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ text, voice, speed }),
      signal,
    }).then((r) => {
      if (!r.ok) throw Error("Voice " + r.status);
      return r.blob();
    });
  }
  async function run(line) {
    current = line;
    const parts = sentences(line.text),
      // Ask for every sentence at once; the server makes them in order.
      clips = parts.map((s) => fetchSentence(s, line.voice, line.speed, line.abort.signal));
    clips.forEach((c) => c.catch(() => {}));
    let failed = false;
    try {
      for (const [i, clip] of clips.entries()) {
        const blob = await clip;
        if (line.cancelled) break;
        await new Promise((done, fail) => {
          const url = URL.createObjectURL(blob),
            audio = new Audio(url),
            over = () => {
              URL.revokeObjectURL(url);
              done();
            };
          line.audio = audio;
          line.skip = over;
          audio.volume = line.volume;
          audio.onloadedmetadata = () => line.onsentence?.(audio.duration * 1000, i === 0);
          audio.onended = audio.onerror = over;
          audio.play().catch(fail);
        });
      }
    } catch {
      failed = !line.cancelled;
    }
    if (line.cancelled) return;
    current = null;
    if (failed) {
      // Kokoro let us down: say it with the browser's voice instead, and
      // leave Kokoro alone for a little while.
      down = performance.now() + 30000;
      up = false;
      line.fallback?.();
    } else line.end();
    if (queue.length) run(queue.shift());
  }
  return {
    get ready() {
      if (!up && down && performance.now() > down) {
        down = 0;
        check();
      }
      return up;
    },
    get speaking() {
      return !!current;
    },
    get pending() {
      return queue.length > 0;
    },
    speak(line) {
      line.abort = new AbortController();
      if (current) queue.push(line);
      else run(line);
    },
    cancel() {
      for (const line of [current, ...queue.splice(0)].filter(Boolean)) {
        line.cancelled = true;
        line.abort.abort();
        line.audio?.pause();
        line.skip?.();
        line.end();
      }
      current = null;
    },
  };
}

// Whether anybody is talking through Kokoro right now.
let neuralTalking = () => false;
export const voiceBusy = () => neuralTalking();

export function voices({ muted, hush }) {
  let holder = "";
  const neural = kokoro();
  neuralTalking = () => neural.speaking;
  // Resolves when the line has been spoken, or would have been.
  // `more` adds a sentence to the line that is already being spoken.
  // `variant` picks between the voices of a crowd, so one person keeps theirs.
  function speak(text, who = "nova", { onstart, more, variant = 0 } = {}) {
    const length = 900 + text.length * 62;
    const silent = () =>
      new Promise((done) => {
        onstart?.(length);
        setTimeout(done, length);
      });
    if (muted()) return silent();
    const cast = casts[who] ?? casts.nova;
    const engine = neural.ready ? neural : globalThis.speechSynthesis;
    if (!engine) return silent();
    let voice = null;
    if (engine !== neural) {
      const english = speechSynthesis
        .getVoices()
        .filter((v) => v.lang.startsWith("en") && (v.localService || /Natural|Online|Google/.test(v.name)));
      voice = cast.pick.map((name) => english.find((v) => v.name.includes(name))).find(Boolean) ?? english[0];
      if (!voice) return silent();
    }
    // The police talk over Ara. Ara waits until they are done.
    if (who === "nova") {
      if (holder && holder !== "nova" && engine.speaking) return silent();
      if (engine.pending && !more) engine.cancel();
    } else if (who.startsWith("anchor")) {
      // The TV is never louder than somebody who is really there.
      if (!holder.startsWith("anchor") && engine.speaking) return silent();
      if (holder.startsWith("anchor")) engine.cancel();
    } else if (holder.startsWith("anchor") || holder === "nova" || who === "officer" || who === "clerk" || who.startsWith("stopped")) engine.cancel();
    holder = who;
    return new Promise((done) => {
      let over = false,
        started = false;
      const finish = () => {
        if (over) return;
        over = true;
        clearTimeout(guard);
        hush(300);
        done();
      };
      const begin = (ms) => {
        hush(ms);
        if (!started) onstart?.(length);
        started = true;
      };
      // Some browsers never report the end of a line, and a voice can hang.
      let guard = setTimeout(finish, 2500 + text.length * 110);
      const system = () => {
        clearTimeout(guard);
        guard = setTimeout(finish, 2500 + text.length * 110);
        const english = globalThis.speechSynthesis?.getVoices().filter((v) => v.lang.startsWith("en") && (v.localService || /Natural|Online|Google/.test(v.name))) ?? [];
        const fallback = cast.pick.map((name) => english.find((v) => v.name.includes(name))).find(Boolean) ?? english[0];
        if (!fallback) return finish();
        const line = new SpeechSynthesisUtterance(spoken(text));
        Object.assign(line, { voice: fallback, rate: cast.rate, pitch: cast.pitch });
        line.onstart = () => begin(1500 + text.length * 85);
        line.onend = line.onerror = finish;
        speechSynthesis.speak(line);
      };
      if (engine === neural) {
        // Generating takes a moment before the first word, so the guard
        // allows for it.
        clearTimeout(guard);
        guard = setTimeout(finish, 9000 + text.length * 140);
        const voices = cast.kokoro;
        neural.speak({
          text: spoken(text),
          voice: voices[Math.abs(variant | 0) % voices.length],
          speed: cast.speed ?? 1,
          volume: cast.volume ?? 1,
          onsentence: (ms) => begin(ms + 500),
          end: finish,
          fallback: system,
        });
      } else system();
    });
  }
  return {
    speak,
    // Switch one of them off in the middle of a sentence.
    quiet(who) {
      if (!holder.startsWith(who)) return;
      neural.cancel();
      globalThis.speechSynthesis?.cancel();
    },
  };
}
