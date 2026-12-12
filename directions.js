import { laneSign, region, world } from "./world.js";
import { block, followRoad, road, snap } from "./navigation.js";

// Express the next junction and curb in the car's local street coordinates.
const onStreet = (p) => road(p.x, p.z);
export function nearby(car, request, buildings, speed = 0) {
  const yaw = (Math.round(car.yaw / (Math.PI / 2)) * Math.PI) / 2;
  const fx = -Math.round(Math.sin(yaw)),
    fz = -Math.round(Math.cos(yaw));
  const rx = -fz,
    rz = fx;
  const side = request.side === "right" ? 1 : -1;
  const center = fx ? snap(car.z) * rz : snap(car.x) * rx;
  const start = fx * car.x + fz * car.z;
  const point = (advance, lateral) => ({
    x: fx * (start + advance) + rx * (center + lateral),
    z: fz * (start + advance) + rz * (center + lateral),
  });
  const clearance = (speed / 3.6) ** 2 / 12;
  if (request.mode === "Turn") {
    const junction =
      Math.ceil((start + Math.max(8, clearance + 8)) / block) * block - start;
    const end = point(junction - side * laneSign * 2.2, side * 24);
    if (!onStreet(end)) return;
    const via = junction > 55 ? [point(junction - 34, laneSign * 2.2)] : [];
    const nav = followRoad("Turn " + request.side, [
      car,
      ...via,
      point(junction - side * laneSign * 2.2, laneSign * 2.2),
      end,
    ]);
    nav.through = true;
    nav.limit = Math.max(8, Math.min(19, speed / 3.6));
    return nav;
  }
  if (request.mode === "Landmark") {
    const stop =
      Math.ceil((start + clearance + 16) / block) * block - start - 14;
    const goal = point(stop, laneSign * 2.2);
    if (!onStreet(goal) || !onStreet(point(stop + 14, 0))) return;
    return followRoad("Stop sign", [car, goal]);
  }
  let advance = 20 + clearance;
  if (request.building) {
    const candidates = buildings
      .map((b) => ({
        along: fx * b.x + fz * b.z - start,
        across: side * (rx * b.x + rz * b.z - center),
      }))
      .filter(
        (b) =>
          b.along > clearance + 6 &&
          b.along <= 180 &&
          b.across > 9 &&
          b.across < 48,
      )
      .sort((a, b) => a.along - b.along);
    if (!candidates.length) return;
    advance = candidates[0].along;
  } else if (Math.abs(start + advance - snap(start + advance)) < 16)
    advance += 32;
  const goal = point(advance, side * 7);
  if (!onStreet(goal)) return;
  const approach = Math.min(18, advance * 0.65);
  const via = advance > 42 ? [point(advance - 30, laneSign * 2.2)] : [];
  return followRoad("Parking · " + request.side, [
    car,
    ...via,
    point(advance - approach, side * 4),
    point(advance - 3, side * 7),
    goal,
  ]);
}

export function describe(action) {
  if (!action) return "Nothing queued";
  const { mode, side, destination, mph, count, delta } = action;
  if (mode === "Navigate")
    return (
      (action.travel === "walk"
        ? "Walk to "
        : action.travel === "run"
          ? "Run to "
          : "Go to ") + destination
    );
  if (mode === "Turn" || mode === "Side") return "Turn " + side;
  if (mode === "Adjust") return (delta > 0 ? "+" : "") + delta + " mph";
  if (mode === "Target" || mode === "Number") return mph + " mph";
  if (mode === "Steps")
    return (action.run ? "Run " : "Walk ") + count + " steps";
  if (mode === "Park") return "Park" + (side ? " " + side : "");
  return (
    {
      Exit: "Get out",
      Enter: "Get in",
      Phone: "Open GPS",
      Hide: "Hide GPS",
      Landmark: "Stop sign",
      Hold: "Hold speed",
      Ask: "Clarify " + action.topic,
    }[mode] ?? mode
  );
}

export class Conversation {
  constructor() {
    this.clear();
  }
  clear() {
    this.queue = [];
    this.question = null;
  }
  // Resolve references at execution time, so "there" can use a queued destination.
  contextual(action) {
    const question = this.question;
    if (action.mode === "Number") {
      if (question?.topic !== "speed") return { mode: "Unconfirmed" };
      this.question = null;
      return { mode: "Target", mph: action.mph, down: false };
    }
    if (action.mode === "Side") {
      this.question = null;
      return {
        ...(question?.mode === "Park" ? question : { mode: "Turn" }),
        side: action.side,
      };
    }
    if (action.mode === "ContinueTrip" || action.mode === "RepeatPlace") {
      if (!this.last)
        return { mode: "Ask", topic: "destination", travel: action.travel };
      action = {
        mode: "Navigate",
        destination: this.last,
        travel: action.travel,
      };
    }
    if (
      action.mode === "Navigate" &&
      action.travel === "auto" &&
      question?.topic === "destination"
    )
      action = { ...action, travel: question.travel ?? "auto" };
    return action;
  }
  next() {
    if (this.queue.length) return this.contextual(this.queue.shift());
  }
  resolve(action, busy) {
    if (action.mode === "Replace") {
      this.clear();
      action = action.action;
      if (action.mode === "Number")
        action = { mode: "Target", mph: action.mph, down: false };
    }
    if (action.mode === "Then") {
      if (busy || this.queue.length) {
        this.queue.push(...(action.action.actions ?? [action.action]));
        return { mode: "Queued" };
      }
      action = action.action;
    }
    if (action.mode === "Sequence") {
      this.clear();
      this.queue = [...action.actions];
      return this.next();
    }
    const answering =
      (this.question?.topic === "speed" &&
        ["Number", "Target"].includes(action.mode)) ||
      (this.question?.topic === "destination" && action.mode === "Navigate") ||
      (this.question && action.mode === "Side");
    action = this.contextual(action);
    if (
      [
        "Cancel",
        "Stop",
        "Clear",
        "Restart",
        "Exit",
        "Enter",
        "Navigate",
        "Turn",
        "Park",
        "Landmark",
        "Steps",
        "Walk",
        "Run",
        "Back",
        "Ask",
        "Boost",
        "Drive",
        "Target",
        "Adjust",
        "Hold",
      ].includes(action.mode)
    ) {
      // Answering a question continues its existing sequence.
      if (answering) this.question = null;
      else this.clear();
    }
    return action;
  }
}
