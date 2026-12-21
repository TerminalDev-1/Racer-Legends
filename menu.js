import { MODE, mode, wipe } from "./mode.js";
import { modelOf } from "./models.js";
import { patrolcar } from "./patrolcar.js";
import { worlds } from "./world.js";
import { clock } from "./citychase.js";

const GO = "racer-go"; // set while the page reloads into another life
const peek = (key) => {
  try {
    return JSON.parse(localStorage.getItem(key)) ?? {};
  } catch {
    return {};
  }
};
export const lives = [
  { id: "civilian", name: "Civilian", line: "Find a job, buy cars, race at the Speedway, drive wherever you like. The police only care if you give them a reason." },
  { id: "criminal", name: "Criminal", line: "Black mask, no face. Rob the bar, steal cars to order, run cargo at night. Every police car knows you on sight." },
  { id: "police", name: "Police", line: "Uniform, siren and a map of who is speeding and who is wanted. Pull them over, write tickets, make arrests." },
  { id: "anthropic", name: "Anthropic", line: "Faces removed for safety. Every stranger is a roast, every billboard is a roast, and your phone will not shut the fuck up about it." },
  { id: "chase", name: "City Chase", line: "Every cop in the city is after you, and it only gets worse. Ram them, lose them, survive as long as you can." },
];
// What the saves say about a life right now.
function record(life) {
  const own = life.id === "civilian" ? "" : life.id + "-",
    saved = peek(own + "pacific-career-v1"),
    events = peek(own + "racer-events-v1"),
    { city, money } = worlds[saved.region ?? "uk"];
  const car = modelOf(life.id === "police" ? patrolcar.id : (saved.drives ?? (life.id === "chase" ? "legend" : "vantor"))),
    paint = car.colors[saved.paints?.[car.id] ?? 0] ?? car.colors[0],
    many = (n, one) => n + " " + one + (n === 1 ? "" : "s");
  const run = life.id === "chase" ? peek("chase-pacific-chase-v1") : null,
    medals = Object.values(events).filter((e) => e?.medal).length;
  const fresh = !Object.keys(saved).length;
  return Object.assign(life, {
    car,
    paint: paint[1],
    city,
    // What it is worth, on the yellow plate.
    plate: run ? (run.best ? "Best " + clock(run.best) : "No runs yet") : life.id === "police" ? many(saved.duty?.arrests ?? 0, "arrest") : money + (saved.cash ?? 120).toLocaleString("en"),
    facts: fresh ? [city, "New"] : [city, car.name, ...(run ? [many(run.runs ?? 0, "run")] : medals ? [many(medals, "medal")] : [])],
  });
}
lives.forEach(record);
// Straight into the game: after picking another life, a flight or a landing.
export const skipMenu = () => {
  try {
    const go = sessionStorage.getItem(GO) || sessionStorage.getItem("racer-arrival") || sessionStorage.getItem("racer-landing");
    sessionStorage.removeItem(GO);
    return !!go;
  } catch {
    return false;
  }
};
const el = (tag, name, text) => {
  const e = document.createElement(tag);
  if (name) e.className = name;
  if (text !== undefined) e.textContent = text;
  return e;
};

// The menu is a road sign: five places to go, and the city behind it shows
// where each of them leads.
export function menu({ opened, closed, leaving, look }) {
  const root = document.getElementById("menu"),
    list = root.querySelector(".lives"),
    sign = root.querySelector(".gantry");
  let on = -1;
  const rows = lives.map((life, i) => {
    const row = el("button", "life " + life.id),
      more = el("div", "more"),
      facts = el("span", "facts");
    row.type = "button";
    more.append(el("p", "", life.line), facts);
    const go = el("span", "go", life.id === mode ? "Continue" : "Play");
    go.append(el("kbd", "", "Enter"));
    more.append(go);
    row.append(el("b", "", life.name), el("span", "worth"), more);
    // The first press on another life shows it, the second one starts it.
    row.onclick = () => (i === on ? pick(i) : mark(i));
    list.append(row);
    return row;
  });
  function fill() {
    lives.forEach((life, i) => {
      record(life);
      rows[i].querySelector(".worth").textContent = life.plate;
      rows[i].querySelector(".facts").replaceChildren(...life.facts.map((text) => el("span", "", text)));
    });
  }
  function mark(i) {
    if (i === on) return;
    on = i;
    rows.forEach((row, k) => {
      row.classList.toggle("on", k === i);
      row.setAttribute("aria-current", k === i);
    });
    // A blink of black hides the jump to another part of the city.
    root.classList.remove("cut");
    void root.offsetWidth;
    root.classList.add("cut");
    look(lives[i]);
  }
  function pick(i) {
    const { id } = lives[i];
    if (id === mode) return close();
    try {
      localStorage.setItem(MODE, id);
      sessionStorage.setItem(GO, "1");
    } catch {}
    root.classList.add("leaving");
    leaving();
    location.reload();
  }
  function close() {
    root.hidden = true;
    on = -1;
    closed();
    arm(false);
  }
  // Wiping every life takes two presses, so nobody does it by accident.
  const reset = root.querySelector(".reset");
  let armed = 0,
    timer = 0;
  function arm(on) {
    clearTimeout(timer);
    armed = on ? performance.now() : 0;
    if (on) timer = setTimeout(() => arm(false), 4000);
    reset.classList.toggle("armed", on);
    reset.lastChild.textContent = on ? "Erase every life? Press again" : "Reset progress";
  }
  function erase() {
    if (!armed || performance.now() - armed > 4000) return arm(true);
    wipe();
    root.classList.add("leaving");
    leaving();
    // The loading screen's picture of the old city goes with everything else.
    try {
      sessionStorage.removeItem("racer-shot");
    } catch {}
    location.reload();
  }
  reset.onclick = erase;
  return {
    get open() {
      return !root.hidden;
    },
    // The share of the window the sign covers, counted from the left.
    get taken() {
      const share = sign.getBoundingClientRect().right / innerWidth;
      return share > 0.75 ? 0 : share;
    },
    show() {
      root.hidden = false;
      fill();
      opened();
      mark(lives.findIndex((life) => life.id === mode));
    },
    // The whole menu works from the keyboard as well.
    key(code) {
      const digit = /^(?:Digit|Numpad)([1-9])$/.exec(code)?.[1],
        n = lives.length;
      if (["ArrowUp", "KeyW", "ArrowLeft", "KeyA"].includes(code)) mark((on + n - 1) % n);
      else if (["ArrowDown", "KeyS", "ArrowRight", "KeyD"].includes(code)) mark((on + 1) % n);
      else if (digit <= n) mark(digit - 1);
      else if (["Enter", "NumpadEnter", "Space"].includes(code)) pick(on);
      else if (code === "Escape") armed ? arm(false) : close();
      else if (code === "Delete" || code === "Backspace") erase();
    },
  };
}
