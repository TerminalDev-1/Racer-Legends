import {world} from "./world.js";
import { places } from "./navigation.js";
import { businesses, venues } from "./career.js";

export function meters(distance) {
  return distance >= 1000
    ? (distance / 1000).toFixed(1) + " km"
    : Math.ceil(distance) + " m";
}
export function duration(seconds) {
  if (seconds < 55) return "about " + Math.max(5, Math.ceil(seconds / 5) * 5) + " seconds";
  const minutes = Math.round(seconds / 60);
  return "about " + minutes + (minutes === 1 ? " minute" : " minutes");
}
const named = (name) =>
  /^(Marina|Garage|City Center|North Pier)$/.test(name) ? "the " + name : name;

export function routeRequest(text) {
  if (
    !/\b(take|go|going|bring|drive|head|guide|navigate|route|ride|travel|visit|walk|run|directions|drop me|let's|get)\b/.test(
      text,
    )
  )
    return;
  const term = text.replace("ocean drive", world.river.toLowerCase())
    .replace(/\b(?:the )?coffee shop\b|\bcaf[eé]\b|\bpacific coffee\b/, "station coffee")
    .replace(/\b(?:the )?(?:beach|seaside|ocean|coast)\b(?! drive)/, world.river.toLowerCase())
    .replace(/\b(?:the )?(?:harbou?r|boats)\b/, "marina")
    .replace(/\b(?:the )?bank\b/, "north bank")
    .replace("north north", "north")
    .replace(/\bdowntown\b/, "city center")
    .replace("centre", "center")
    .replace(/\b(?:the |a )?(?:jewel(?:le)?ry (?:store|shop|stop)|jewel(?:l)?ers?)\b(?<!crown jewelers)/, "crown jewelers");
  if (/\b(?:home(?! park)|my (?:place|apartment|flat|room|crib)|bayview|the apartments?)\b/.test(term)) return { tool: "go to home" };
  const found = Object.keys(places).filter((name) =>
    term.includes(name.toLowerCase()),
  );
  const work = [...venues, ...businesses].filter((b) => term.includes(b.name.toLowerCase()) || b.also?.test(term));
  if (found.length + work.length !== 1) return;
  if (work.length) return { tool: "go to " + work[0].name.toLowerCase() };
  return {
    order: {
      mode: "Navigate",
      destination: found[0],
      travel: /\brun\b/.test(text)
        ? "run"
        : /\bwalk\b/.test(text)
          ? "walk"
          : undefined,
    },
  };
}

// Ara rides along on every trip, however it was started: voice, chat, the
// map or a job. Updates read the live route, so a cancelled or replaced trip
// cannot leave a stale message behind.
export function tripReporter(report, scout = () => "") {
  let trip = null;
  const eligible = (plan) =>
    plan && !plan.through && !plan.board && !/^(?:Parking|Stop sign)/.test(plan.name);
  function start(state) {
    const speed = state.onFoot ? 2.5 : 14;
    trip = {
      plan: state.routeId,
      half: state.routeId.length / 2,
      time: 0,
      door: !!state.routeId.door,
    };
    if (state.remaining < 12) return;
    report(
      (state.onFoot ? "Walking to " : "You're on the way to ") +
        named(state.route) +
        ". " +
        meters(state.remaining) +
        " to go, " +
        duration(state.remaining / speed) +
        ".",
    );
  }
  function tick(state, police, dt = 0) {
    if (state.paused) return;
    if (trip && state.routeId !== trip.plan) {
      const { plan } = trip;
      trip = null;
      // Already through the door, so there is nothing left to say.
      if (state.indoors) return;
      if (plan.s >= plan.length - 0.01) {
        if (plan.door)
          report("You're at " + plan.name + ". Press F to step inside.");
        else if (!state.routeId && !plan.destinationShop)
          report("You've arrived at " + named(plan.name) + ".");
      } else if (!state.routeId)
        report("Trip to " + named(plan.name) + " ended." + (state.onFoot ? "" : " You have the wheel."));
    }
    if (!trip) {
      if (eligible(state.routeId)) start(state);
      return;
    }
    if (police && !state.onFoot) {
      if (!trip.stopped)
        report("Police behind you. Pulling over now, then back to the trip.");
      trip.stopped = true;
      return;
    }
    if (trip.stopped) {
      trip.stopped = false;
      report(
        "All clear. Back on the way to " +
          named(state.route) +
          ", " +
          meters(state.remaining) +
          " left.",
      );
      return;
    }
    trip.time += dt;
    const { plan } = trip;
    if (state.onFoot) return;
    // Something useful to hear while the car drives itself.
    if (!trip.scouted && trip.time > 6 && state.remaining > 70) {
      trip.scouted = true;
      const tip = scout(plan);
      if (tip) report(tip);
    } else if (!trip.near && state.remaining <= 45 && plan.length > 110) {
      trip.near = true;
      report(
        "Nearly there. " +
          state.route +
          " is " +
          meters(state.remaining) +
          " ahead.",
      );
    } else if (
      !trip.halfway &&
      plan.length > 260 &&
      state.remaining <= trip.half
    ) {
      trip.halfway = true;
      report(
        "Halfway. " +
          meters(state.remaining) +
          " left, " +
          duration(state.remaining / 17) +
          ".",
      );
    }
  }
  return { tick };
}
