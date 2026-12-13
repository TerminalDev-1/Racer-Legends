import { currency, world } from "./world.js";
import { meters } from "./copilot.js";

const FIRST = 16, // seconds until Nova says something for the first time
  EVERY = 38, // quiet seconds between two of her messages
  DRIVING = 9, // the same at the wheel, where she is better company
  AGAIN = 300; // before the same subject may come back
const sights = {
  Marina: "sailboats and wooden docks",
  "North Pier": "a long pier over the water",
  "Old Town": "brick houses and red roofs",
  "City Center": "the tallest towers in town",
  "Central Park": "trees everywhere",
  [world.river]: "a waterfront promenade",
  Airport: "flights from Terminal 1",
  ...Object.fromEntries(world.sights.map(name=>[name,"a stop on the "+world.city+" map"])),
};

// Conversation starters for the road. Nova asks in her own words.
const questions = [
  "What music fits this drive?",
  "How is your day going so far?",
  "Does the city look better by day or at night?",
  "What would you buy first with a million?",
  "What food are you craving right now?",
  "What is your dream car?",
  "Do you prefer the sea or the mountains?",
  "Who taught you how to drive?",
  "Do you sing in the car?",
  "Where would you go on a long road trip?",
  "Which superpower would help most behind the wheel?",
  "Are you an early bird or a night owl?",
];

export const hiring = (job) =>
  job.name + " is looking for a " + job.role + ". The shift pays " + currency + job.pay + " and is " + meters(job.meters) + " away.";

// Everything worth bringing up at the moment, most useful first. `fact` is
// what is true in the game, and `offer` is what Nova can do about it.
export function ideas(s) {
  const list = [];
  const add = (key, fact, label, offer) => list.push({ key, fact, offer: label && { label, ...offer } });
  const night = s.hour >= 21 || s.hour < 5;
  const [near] = s.jobs;
  const best = s.jobs.filter((j) => j.meters < 700).sort((a, b) => b.pay - a.pay)[0] ?? near;
  if (s.job) add("shift", "The " + s.job.role + " shift at " + s.job.name + " is still open and pays " + currency + s.job.pay + ".", "Go to work", { go: "go to work" });
  else if (best)
    add(
      "job",
      (s.cash < 60 ? "You only have " + currency + s.cash + " left. " : "") +
        hiring(best),
      "Take the shift",
      { job: best },
    );
  if (night && !s.indoors)
    add("home", "It is late. Home is " + meters(s.home) + " away, and sleeping there skips to 8 in the morning.", "Take me home", { go: "go to home" });
  if (s.hour >= 17.5 && s.hour < 20 && !["Rain", "Fog", "Tornado"].includes(s.sky))
    add("sunset", "The sun is going down. " + world.river + " is " + meters(s.places[world.river]) + " away.", world.river, { go: "go to "+world.river.toLowerCase() });
  if (["Rain", "Fog", "Tornado"].includes(s.sky))
    add(s.sky, { Rain: "It is raining in town.", Fog: "Fog is covering the city.", Tornado: "There is a tornado near town. It throws any car that drives into it." }[s.sky], "Clear the sky", { go: "make it clear" });
  if (s.tickets > 2)
    add("tickets", "You have " + s.tickets + " tickets so far. Every ticket starts at " + currency + "25.");
  const [spot] = Object.entries(s.places)
    .filter(([name, d]) => sights[name] && d > 150 && !s.seen.has(name))
    .sort((a, b) => a[1] - b[1]);
  if (spot) add("sight " + spot[0], spot[0] + " is " + meters(spot[1]) + " away. It has " + sights[spot[0]] + ".", "Take me there", { go: "go to " + spot[0].toLowerCase(), place: spot[0] });
  if (!s.robbed)
    add("cases", "Crown Jewelers is " + meters(s.jeweler) + " away. It has four display cases with " + currency + "350 in each, and the alarm always rings.", "Drive there", { go: "go to crown jewelers" });
  if (s.driving) {
    const road = [];
    const say = (key, fact) => road.push({ key, fact });
    if (s.zone) say("zone " + s.zone.name, (s.zone.name.startsWith("the ") ? "This is one of " : "This is ") + s.zone.name + ". The limit here is " + s.zone.limit + " mph" + (s.mph <= s.zone.limit ? ", and you are within it." : "."));
    if (s.shop) say("shop " + s.shop.name, s.shop.name + " is coming up, " + meters(s.shop.meters) + " away. It has " + s.shop.items.join(", ").toLowerCase() + ".");
    if (s.clean >= 1000) say("clean " + Math.floor(s.clean / 1000), "You have driven " + Math.floor(s.clean / 1000) + " km without a ticket.");
    if (night) say("night", "It is night and the city lights are on.");
    const talk = questions.map((q, i) => ({ key: "ask " + i, fact: "Ask: " + q }));
    const offers = list.splice(0).filter((i) => !s.trip || !i.offer);
    for (let i = 0; i < Math.max(road.length, talk.length, offers.length); i++)
      for (const group of [road, offers, talk]) if (group[i]) list.push(group[i]);
  }
  if (s.parked) add("speed", "The " + s.car.name + " does " + s.car.top + " mph flat out, and it is standing still.");
  // The next car up, once there is money for it.
  if (s.next) add("car " + s.next.id, "Legends Motors has the " + s.next.name + " for " + currency + s.next.price + ", and you have " + currency + s.cash + ".", "Go and see it", { go: "go to legends motors" });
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
    record = 0, // a speed she has not seen before
    milestone = 100,
    last = "",
    receipt;
  return {
    seen,
    // Somebody said something, so the silence starts over.
    heard() {
      quiet = 0;
    },
    tick(dt, free, history = [], mph = 0) {
      clock += dt;
      const [latest] = history;
      if (receipt === undefined) receipt = latest ?? null;
      else if (latest !== receipt) {
        // A cancelled fine only takes the newest entry away.
        const fresh = latest && (!receipt || history.includes(receipt));
        receipt = latest ?? null;
        if (fresh && latest.amount > 0)
          news = latest.title === "Robbery"
            ? "You got away from the police with " + currency + latest.amount + " from a robbery."
            : "You just finished a " + latest.title + " shift and earned " + currency + latest.amount + ".";
      }
      if (!free) return false;
      quiet += dt;
      if (mph >= milestone) {
        const top = Math.min(300, Math.floor(mph / 50) * 50);
        record = top;
        milestone = top + 50;
      }
      return quiet >= (mph > 8 ? DRIVING : EVERY) || ((!!news || !!record) && quiet > 4);
    },
    next(state) {
      quiet = 0;
      if (news) {
        const fact = news;
        news = null;
        return { key: "news", fact };
      }
      if (record) {
        const fact = "You just went past " + record + " mph" + (state.zone?.limit >= record ? ", and this road allows it." : ".");
        record = 0;
        return { key: "record", fact };
      }
      // A question every other time. Two in a row would feel like a police stop.
      const kind = (idea) => (idea.key.startsWith("ask") === last.startsWith("ask") ? 1 : 0);
      const age = (idea) => clock - (told.get(idea.key) ?? -Infinity);
      const idea = ideas({ ...state, seen })
        .filter((i) => age(i) > AGAIN)
        .sort((a, b) => (age(a) === age(b) ? 0 : age(b) - age(a)))
        .sort((a, b) => kind(a) - kind(b))[0];
      if (!idea) return null;
      last = idea.key;
      told.set(idea.key, clock);
      if (idea.offer?.place) seen.add(idea.offer.place);
      return idea;
    },
    // The model was busy, so try again in a moment.
    retry(idea) {
      if (idea.key === "news") news ??= idea.fact;
      else if (idea.key === "record") return;
      else told.delete(idea.key);
      if (idea.offer?.place) seen.delete(idea.offer.place);
      quiet = EVERY - 8;
    },
  };
}
