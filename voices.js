// System voices for everyone who talks. Ara, the officer and dispatch each
// get their own, in order of preference, and the microphone ignores all of them.
// The neural "Natural" voices come first wherever the browser has them (Edge
// has them built in, Chrome has Google's); the old desktop voices are the
// fallback. Pitch only moves a little: bending an old voice far makes it
// sound broken, not like somebody else.
const casts = {
  nova: { pick: ["Sonia Online", "Libby Online", "Ava Online", "Emma Online", "Aria Online", "Jenny Online", "Google UK English Female", "Hazel", "Zira"], rate: 1.04, pitch: 1 },
  officer: { pick: ["Ryan Online", "Thomas Online", "Guy Online", "Google UK English Male", "George", "David", "Mark"], rate: 1.02, pitch: 0.96 },
  judge: { pick: ["Thomas Online", "Brian Online", "Christopher Online", "George", "David", "Mark"], rate: 0.95, pitch: 0.92 },
  clerk: { pick: ["Maisie Online", "Libby Online", "Jenny Online", "Susan", "Zira", "Hazel"], rate: 1.12, pitch: 1.04 },
  guard: { pick: ["Eric Online", "Guy Online", "Ryan Online", "Mark", "George", "David"], rate: 0.97, pitch: 0.92 },
  driver: { pick: ["Andrew Online", "Ryan Online", "Google UK English Male", "Mark", "George", "David"], rate: 1.1, pitch: 1.03 },
  stoppedMan: { pick: ["Andrew Online", "Brian Online", "Eric Online", "Google UK English Male", "Mark", "David", "George"], rate: 1.08, pitch: 1.02 },
  stoppedWoman: { pick: ["Maisie Online", "Emma Online", "Ava Online", "Google UK English Female", "Susan", "Zira", "Hazel"], rate: 1.08, pitch: 1.03 },
  medic: { pick: ["Libby Online", "Michelle Online", "Jenny Online", "Hazel", "Susan", "Zira"], rate: 1.03, pitch: 1.02 },
  anchor0: { pick: ["Thomas Online", "Christopher Online", "Guy Online", "George", "David", "Mark"], rate: 1.06, pitch: 0.98 },
  anchor1: { pick: ["Sonia Online", "Aria Online", "Michelle Online", "Hazel", "Susan", "Zira"], rate: 1.06, pitch: 1 },
  anchor2: { pick: ["Ryan Online", "Steffan Online", "Eric Online", "Mark", "David", "George"], rate: 1.1, pitch: 1.02 },
  dispatch: { pick: ["Libby Online", "Michelle Online", "Susan", "Zira", "Hazel"], rate: 1.12, pitch: 1.02 },
  smuggler: { pick: ["Eric Online", "Christopher Online", "Guy Online", "Mark", "David", "George"], rate: 0.96, pitch: 0.92 },
  brother: { pick: ["Ryan Online", "Andrew Online", "Guy Online", "George", "David", "Mark"], rate: 1.04, pitch: 0.98 },
};
// Firefox loads its voices only after the first request for them.
globalThis.speechSynthesis?.getVoices();

export function voices({ muted, hush }) {
  let holder = "";
  // Resolves when the line has been spoken, or would have been.
  // `more` adds a sentence to the line that is already being spoken.
  function speak(text, who = "nova", { onstart, more } = {}) {
    const length = 900 + text.length * 62;
    const silent = () =>
      new Promise((done) => {
        onstart?.(length);
        setTimeout(done, length);
      });
    if (muted() || !globalThis.speechSynthesis) return silent();
    const english = speechSynthesis
      .getVoices()
      .filter((v) => v.lang.startsWith("en") && (v.localService || /Natural|Online|Google/.test(v.name)));
    const cast = casts[who];
    const voice =
      cast.pick
        .map((name) => english.find((v) => v.name.includes(name)))
        .find(Boolean) ?? english[0];
    if (!voice) return silent();
    // The police talk over Ara. Ara waits until they are done.
    if (who === "nova") {
      if (holder && holder !== "nova" && speechSynthesis.speaking) return silent();
      if (speechSynthesis.pending && !more) speechSynthesis.cancel();
    } else if (who.startsWith("anchor")) {
      // The TV is never louder than somebody who is really there.
      if (!holder.startsWith("anchor") && speechSynthesis.speaking) return silent();
      if (holder.startsWith("anchor")) speechSynthesis.cancel();
    } else if (holder.startsWith("anchor") || holder === "nova" || who === "officer" || who === "clerk" || who.startsWith("stopped")) speechSynthesis.cancel();
    holder = who;
    return new Promise((done) => {
      const line = new SpeechSynthesisUtterance(
        text
          .replaceAll(" · ", ", ")
          .replace(/(\d) m\b/g, "$1 meters")
          .replace(/ km\b/g, " kilometers")
          .replace(/ mph\b/g, " miles an hour"),
      );
      Object.assign(line, { voice, rate: cast.rate, pitch: cast.pitch });
      let over = false;
      const finish = () => {
        if (over) return;
        over = true;
        clearTimeout(guard);
        hush(300);
        done();
      };
      // Some browsers never report the end of a line.
      const guard = setTimeout(finish, 2500 + text.length * 110);
      line.onstart = () => {
        hush(1500 + text.length * 85);
        onstart?.(length);
      };
      line.onend = line.onerror = finish;
      speechSynthesis.speak(line);
    });
  }
  return {
    speak,
    // Switch one of them off in the middle of a sentence.
    quiet(who) {
      if (holder.startsWith(who)) globalThis.speechSynthesis?.cancel();
    },
  };
}
