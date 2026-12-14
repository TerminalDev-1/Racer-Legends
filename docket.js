// Every offence on a driver's record that no court has dealt with yet. A fine
// on the spot does not take it off the list, only a trial does.
// `traffic` is what a traffic court deals with: a judge, no jury and no prison.
export const offences = {
  light: { name: "running a red light", weight: 1, fine: 80, traffic: true, match: /red light/i },
  sign: { name: "ignoring a stop sign", weight: 1, fine: 60, traffic: true, match: /stop sign/i },
  wrong: { name: "driving on the wrong side of the road", weight: 1, fine: 80, traffic: true, match: /wrong side/i },
  absent: { name: "not turning up in court", weight: 2, fine: 70, traffic: true, match: /failure to appear/i },
  speeding: { name: "speeding", weight: 1, fine: 60, traffic: true, match: /speeding|\bmph in\b/i },
  careless: { name: "careless driving", weight: 1, fine: 80, traffic: true, match: /careless|collision/i },
  cruiser: { name: "ramming a police car", weight: 3, fine: 90, match: /hitting a police car/i },
  leaving: { name: "leaving the scene of a crash", weight: 3, fine: 80, match: /leaving the scene|hit and run/i },
  railing: { name: "criminal damage to the river railing", weight: 2, fine: 80, match: /criminal damage/i },
  fleeing: { name: "failing to stop for the police", weight: 2, fine: 60, match: /failure to stop|evading|busted/i },
  abuse: { name: "abusing an officer", weight: 1, fine: 40, match: /extra ticket|abus|threat/i },
  robbery: { name: "robbery", weight: 6, fine: 150, match: /robbery/i },
  burglary: { name: "burglary", weight: 5, fine: 120, match: /burglary/i },
  shooting: { name: "shooting at police officers", weight: 8, fine: 250, match: /shooting/i },
  identity: { name: "entering the country without papers", weight: 4, fine: 120, match: /without papers/i },
};
// From this much on, an officer who looks you up does not let you go.
export const ENOUGH = 8;

export function docket(book, save) {
  book.docket ??= [];
  return {
    get list() {
      return book.docket;
    },
    // `title` is whatever the police called it when it happened, and `paid`
    // the fine that was taken for it on the spot.
    add(title, detail = "", paid = 0) {
      const kind = Object.keys(offences).find((k) => offences[k].match.test(title));
      if (!kind) return;
      const same = book.docket.find((o) => o.kind === kind);
      if (same) {
        same.times++;
        same.detail = detail || same.detail;
        if (paid) same.paid = (same.paid ?? 0) + paid;
      } else book.docket.push({ kind, times: 1, detail, ...(paid ? { paid } : {}) });
      save();
    },
    // An officer took one back, so it never was an offence.
    drop(kind, paid = 0) {
      const same = book.docket.find((o) => o.kind === kind);
      if (!same) return;
      if (paid) same.paid = Math.max(0, (same.paid ?? 0) - paid);
      if (--same.times < 1) book.docket = book.docket.filter((o) => o !== same);
      save();
    },
    get weight() {
      return book.docket.reduce((n, o) => n + offences[o.kind].weight * o.times, 0);
    },
    get count() {
      return book.docket.reduce((n, o) => n + o.times, 0);
    },
    get enough() {
      return this.weight >= ENOUGH;
    },
    // The worst of it first.
    get charges() {
      return [...book.docket].sort((a, b) => offences[b.kind].weight * b.times - offences[a.kind].weight * a.times);
    },
    clear() {
      book.docket = [];
      save();
    },
  };
}
