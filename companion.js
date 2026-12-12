import { meters } from "./copilot.js";

const FIRST = 16, // seconds until Nova says something for the first time
  EVERY = 38, // quiet seconds between two of her messages
  AGAIN = 300; // before the same subject may come back
const sights = {
  Marina: "sailboats and wooden docks",
  "North Pier": "a long pier over the water",
  "Old Town": "brick houses and red roofs",
  "City Center": "the tallest towers in town",
  "Central Park": "trees everywhere",
  "Ocean Drive": "a road right along the sea",
};

export const hiring = (job) =>
  job.name + " is looking for a " + job.role + ". The shift pays $" + job.pay + " and is " + meters(job.meters) + " away.";

// Everything worth bringing up at the moment, most useful first. `fact` is
// what is true in the game, and `offer` is what Nova can do about it.
export function ideas(s) {
  const list = [];
  const add = (key, fact, label, offer) => list.push({ key, fact, offer: label && { label, ...offer } });
  const night = s.hour >= 21 || s.hour < 5;
  const [near] = s.jobs;
  const best = s.jobs.filter((j) => j.meters < 700).sort((a, b) => b.pay - a.pay)[0] ?? near;
  if (s.job) add("shift", "The " + s.job.role + " shift at " + s.job.name + " is still open and pays $" + s.job.pay + ".", "Go to work", { go: "go to work" });
  else if (best)
    add(
      "job",
      (s.cash < 60 ? "You only have $" + s.cash + " left. " : "") +
        hiring(best),
      "Take the shift",
      { job: best },
    );
  if (night && !s.indoors)
    add("home", "It is late. Home is " + meters(s.home) + " away, and sleeping there skips to 8 in the morning.", "Take me home", { go: "go to home" });
  if (s.hour >= 17.5 && s.hour < 20 && s.sky !== "Rain" && s.sky !== "Fog")
    add("sunset", "The sun is going down. Ocean Drive runs along the sea, " + meters(s.places["Ocean Drive"]) + " away.", "Ocean Drive", { go: "go to ocean drive" });
  if (s.sky === "Rain" || s.sky === "Fog")
    add(s.sky, s.sky === "Rain" ? "It is raining on the coast." : "Fog is covering the coast.", "Clear the sky", { go: "make it clear" });
  if (s.tickets > 2)
    add("tickets", "You have " + s.tickets + " tickets so far. Every ticket starts at $25.");
  const [spot] = Object.entries(s.places)
    .filter(([name, d]) => sights[name] && d > 150 && !s.seen.has(name))
    .sort((a, b) => a[1] - b[1]);
  if (spot) add("sight " + spot[0], spot[0] + " is " + meters(spot[1]) + " away. It has " + sights[spot[0]] + ".", "Take me there", { go: "go to " + spot[0].toLowerCase(), place: spot[0] });
  if (!s.robbed)
    add("cases", "Crown Jewelers is " + meters(s.jeweler) + " away. It has four display cases with $350 in each, and the alarm always rings.", "Drive there", { go: "go to crown jewelers" });
  if (s.parked) add("speed", "The car does 302 mph flat out, and it is standing still.");
  return list;
}

// Decides when Nova speaks up by herself. Nothing is random: she reacts to
// what just happened, and otherwise goes through the subjects that fit, the
// one she has not mentioned for the longest time first.
export function companion() {
  const told = new Map(),
    seen = new Set();
  let clock = 0,
    quiet = EVERY - FIRST,
    news = null,
    receipt;
  return {
    seen,
    // Somebody said something, so the silence starts over.
    heard() {
      quiet = 0;
    },
    tick(dt, free, history = []) {
      clock += dt;
      const [latest] = history;
      if (receipt === undefined) receipt = latest ?? null;
      else if (latest && latest !== receipt) {
        receipt = latest;
        if (latest.amount > 0)
          news = latest.title === "Robbery"
            ? "You got away from the police with $" + latest.amount + " from a robbery."
            : "You just finished a " + latest.title + " shift and earned $" + latest.amount + ".";
      }
      if (!free) return false;
      quiet += dt;
      return quiet >= EVERY || (!!news && quiet > 4);
    },
    next(state) {
      quiet = 0;
      if (news) {
        const fact = news;
        news = null;
        return { key: "news", fact };
      }
      const age = (idea) => clock - (told.get(idea.key) ?? -Infinity);
      const idea = ideas({ ...state, seen })
        .filter((i) => age(i) > AGAIN)
        .sort((a, b) => (age(a) === age(b) ? 0 : age(b) - age(a)))[0];
      if (!idea) return null;
      told.set(idea.key, clock);
      if (idea.offer?.place) seen.add(idea.offer.place);
      return idea;
    },
    // The model was busy, so try again in a moment.
    retry(idea) {
      if (idea.key === "news") news ??= idea.fact;
      else told.delete(idea.key);
      if (idea.offer?.place) seen.delete(idea.offer.place);
      quiet = EVERY - 8;
    },
  };
}
