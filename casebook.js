// What the police remember about this driver, across sessions.
export function casebook(storage) {
  const key = "pacific-police-v1";
  let saved;
  try {
    saved = JSON.parse(storage?.getItem(key));
  } catch {}
  const book = { stops: 0, alarms: 0, escapes: 0, busts: 0, crashes: 0, tactics: {}, ...saved };
  const tally = (name) => book.tactics[name] ?? [0, 0];
  return {
    book,
    save() {
      try {
        storage?.setItem(key, JSON.stringify(book));
      } catch {}
    },
    known(tickets) {
      return !!(tickets || book.stops || book.alarms || book.escapes || book.busts);
    },
    note(tactic, worked) {
      const t = (book.tactics[tactic] ??= [0, 0]);
      t[0]++;
      if (worked) t[1]++;
      this.save();
    },
    // Drop what keeps failing on this driver while something else is ready.
    sensible(options) {
      const kept = options.filter((name) => {
        const [used, worked] = tally(name);
        return used < 2 || worked / used > 0.25;
      });
      return kept.length ? kept : options;
    },
    // Best success rate first. An untried tactic beats a coin-flip one.
    best(options) {
      const score = (name) => {
        const [used, worked] = tally(name);
        return used ? worked / used : 0.6;
      };
      return [...options].sort((a, b) => score(b) - score(a))[0];
    },
    results(options) {
      return options
        .map((name) => {
          const [used, worked] = tally(name);
          return (
            name +
            (used ? " " + worked + " of " + used + " worked" : " never used")
          );
        })
        .join(", ");
    },
    history(tickets) {
      const { stops, escapes, busts, crashes } = book;
      if (stops <= 1 && !tickets) return "first stop, no tickets";
      const count = (n, word) => n + " " + word + (n === 1 ? "" : "s");
      return [
        count(stops, "stop"),
        count(tickets, "ticket"),
        crashes && crashes + (crashes === 1 ? " crash" : " crashes"),
        busts && count(busts, "arrest"),
        escapes && count(escapes, "escape"),
      ]
        .filter(Boolean)
        .join(", ");
    },
  };
}
