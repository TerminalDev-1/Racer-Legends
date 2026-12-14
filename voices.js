// System voices for everyone who talks. Nova, the officer and dispatch each
// get their own, in order of preference, and the microphone ignores all of them.
const casts = {
  nova: { pick: ["Aria", "Jenny", "Sonia", "Hazel", "Zira"], rate: 1.07, pitch: 1 },
  officer: { pick: ["Guy", "David", "George", "Ryan", "Mark"], rate: 1.02, pitch: 0.86 },
  judge: { pick: ["George", "Ryan", "Susan", "David", "Mark"], rate: 0.96, pitch: 0.78 },
  clerk: { pick: ["Jenny", "Zira", "Libby", "Hazel", "Susan"], rate: 1.3, pitch: 1.25 },
  guard: { pick: ["Mark", "George", "Ryan", "David"], rate: 0.98, pitch: 0.7 },
  driver: { pick: ["Ryan", "George", "Susan", "Hazel", "Libby"], rate: 1.16, pitch: 1.08 },
  stoppedMan: { pick: ["Mark", "Ryan", "David", "George", "Guy"], rate: 1.14, pitch: 1.06 },
  stoppedWoman: { pick: ["Zira", "Susan", "Hazel", "Libby", "Sonia"], rate: 1.14, pitch: 1.06 },
  medic: { pick: ["Libby", "Hazel", "Susan", "Jenny", "Zira"], rate: 1.04, pitch: 1.08 },
  anchor0: { pick: ["George", "Guy", "David", "Ryan", "Mark"], rate: 1.1, pitch: 0.95 },
  anchor1: { pick: ["Hazel", "Aria", "Susan", "Zira", "Jenny"], rate: 1.1, pitch: 1.02 },
  anchor2: { pick: ["Ryan", "Mark", "Susan", "David"], rate: 1.2, pitch: 1.08 },
  dispatch: { pick: ["Susan", "Zira", "Libby", "Mark", "Hazel"], rate: 1.22, pitch: 1.08 },
  smuggler: { pick: ["Mark", "David", "George", "Ryan"], rate: 0.98, pitch: 0.78 },
  brother: { pick: ["Ryan", "Guy", "George", "David"], rate: 1.06, pitch: 0.94 },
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
      .filter((v) => v.localService && v.lang.startsWith("en"));
    const cast = casts[who];
    const voice =
      cast.pick
        .map((name) => english.find((v) => v.name.includes(name)))
        .find(Boolean) ?? english[0];
    if (!voice) return silent();
    // The police talk over Nova. Nova waits until they are done.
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
