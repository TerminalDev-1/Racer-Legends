import * as T from "three";
import { MODE, mode, wipe } from "./mode.js";
import { pedestrian } from "./pedestrian.js";
import { models } from "./models.js";
import { worlds } from "./world.js";
import { ready } from "./people.js";
import { clock } from "./citychase.js";

const GO = "racer-go"; // set while the page reloads into another life
const peek = (key) => {
  try {
    return JSON.parse(localStorage.getItem(key)) ?? {};
  } catch {
    return {};
  }
};
const lives = [
  {
    id: "civilian",
    name: "Civilian",
    line: "Find a job, buy cars, drive wherever you like. The police only care if you give them a reason.",
    save: "pacific-career-v1",
  },
  {
    id: "criminal",
    name: "Criminal",
    line: "Black mask, no face. Rob the bar, break into flats, outrun everyone. Every police car knows you on sight.",
    save: "criminal-pacific-career-v1",
  },
  {
    id: "police",
    name: "Police",
    line: "Uniform, siren and a map of who is speeding and who is wanted. Pull them over, write tickets, make arrests.",
    save: "police-pacific-career-v1",
  },
  {
    id: "anthropic",
    name: "Anthropic",
    line: "Faces removed for safety. Every stranger is a roast, every billboard is a roast, and your phone will not shut the fuck up about it.",
    save: "anthropic-pacific-career-v1",
  },
  {
    id: "chase",
    name: "City Chase",
    line: "Every cop in the city is after you, and it only gets worse. Ram them, lose them, survive as long as you can.",
    save: "chase-pacific-career-v1",
  },
];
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

// Portraits, taken with the game's own renderer. Their shaders compile in the
// background first; `shoot` then takes the picture.
function portrait(renderer, who, canvas) {
  const scene = new T.Scene(),
    bad = who === "criminal",
    duty = who === "police",
    roast = who === "anthropic",
    hunted = who === "chase";
  const back = Object.assign(document.createElement("canvas"), { width: 64, height: 256 }),
    c = back.getContext("2d"),
    g = c.createLinearGradient(0, 0, 0, 256);
  for (const [at, color] of hunted ? [[0, "#06080f"], [0.55, "#1d1030"], [1, "#4a0f1c"]] : roast ? [[0, "#1c1410"], [0.6, "#7a3b22"], [1, "#e0a27a"]] : bad ? [[0, "#05060a"], [0.62, "#141522"], [1, "#2a0d18"]] : duty ? [[0, "#173a78"], [0.6, "#5d8fd0"], [1, "#d5dfe9"]] : [[0, "#5fa9d8"], [0.6, "#bfe0ea"], [1, "#e9d9b0"]]) g.addColorStop(at, color);
  c.fillStyle = g;
  c.fillRect(0, 0, 64, 256);
  scene.background = new T.CanvasTexture(back);
  scene.background.colorSpace = T.SRGBColorSpace;
  const draw = pedestrian(scene, duty ? "officer" : hunted ? "civilian" : who, { keen: 0 });
  draw({ x: 0, z: 0, yaw: Math.PI - (bad ? -0.42 : duty ? -0.2 : roast ? 0.3 : hunted ? -0.55 : 0.42), steps: 0, progress: 0, remaining: 0, offset: 0, bob: 0, pose: who === "civilian" ? "waiting" : roast ? "phone" : "" }, true, 1.2);
  const light = (color, power, x, y, z) => {
    const l = new T.DirectionalLight(color, power);
    l.position.set(x, y, z);
    scene.add(l);
  };
  if (bad || hunted) {
    // A police car somewhere behind, red on one side and blue on the other.
    light(0x3f72ff, 34, -3, 1.6, -1.6);
    light(0xff2740, 30, 3, 1.4, -1.4);
    light(0xcfdcff, 5, 0.6, 2.4, 4);
    scene.add(new T.AmbientLight(0x7886b8, 3));
  } else {
    light(0xfff0d4, 3.4, 2.4, 3.4, 3);
    light(0xbfe2ff, 1.6, -3, 2, -1);
    scene.add(new T.HemisphereLight(0xdff0ff, 0xb99a72, 1.7));
  }
  const size = renderer.getSize(new T.Vector2()),
    cam = new T.PerspectiveCamera(20, size.x / size.y, 0.1, 20);
  cam.position.set(0, 1.45, 4.1);
  cam.lookAt(0, 1.3, 0);
  const lens = (go) => {
    const tone = renderer.toneMapping,
      target = renderer.getRenderTarget();
    renderer.toneMapping = T.ACESFilmicToneMapping;
    renderer.setRenderTarget(null);
    const done = go();
    renderer.toneMapping = tone;
    renderer.setRenderTarget(target);
    return done;
  };
  return {
    ready: lens(() => renderer.compileAsync(scene, cam)),
    shoot() {
      // The window may have changed shape since the portrait was set up.
      renderer.getSize(size);
      cam.aspect = size.x / size.y;
      cam.updateProjectionMatrix();
      lens(() => renderer.render(scene, cam));
      const from = renderer.domElement,
        h = from.height,
        w = Math.min(from.width, (h * canvas.width) / canvas.height);
      canvas.getContext("2d").drawImage(from, (from.width - w) / 2, 0, w, h, 0, 0, canvas.width, canvas.height);
    },
  };
}

export function menu({ renderer, opened, closed, leaving }) {
  const root = document.getElementById("menu"),
    row = root.querySelector(".lives");
  let on = 0;
  const cards = lives.map((life, i) => {
    const card = document.createElement("button"),
      canvas = Object.assign(document.createElement("canvas"), { width: 560, height: 620 }),
      text = document.createElement("div");
    card.className = "life " + life.id;
    const add = (tag, value) => text.append(Object.assign(document.createElement(tag), { textContent: value }));
    const saved = peek(life.save),
      place = worlds[saved.region ?? "uk"];
    add("h2", life.name);
    add("p", life.line);
    const run = life.id === "chase" && peek("chase-pacific-chase-v1");
    add("small", run ? place.city + " · Best " + clock(run.best ?? 0) + " · " + (run.runs ?? 0) + (run.runs === 1 ? " run" : " runs") : place.city + " · " + place.money + (saved.cash ?? 120).toLocaleString("en") + " · " + (life.id === "police" ? (saved.duty?.arrests ?? 0) + (saved.duty?.arrests === 1 ? " arrest" : " arrests") : (models.find((m) => m.id === saved.drives) ?? models[0]).name));
    card.append(canvas, text);
    card.onclick = () => pick(i);
    card.onpointerenter = () => mark(i);
    row.append(card);
    return { card, canvas };
  });
  function mark(i) {
    on = i;
    cards.forEach(({ card }, k) => card.classList.toggle("on", k === i));
  }
  function pick(i) {
    const { id } = lives[i];
    if (id === mode) return close();
    try {
      localStorage.setItem(MODE, id);
      sessionStorage.setItem(GO, "1");
    } catch {}
    root.classList.add("leaving");
    leaving?.();
    location.reload();
  }
  function close() {
    root.hidden = true;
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
    reset.textContent = on ? "Erase every life? Press again" : "Reset progress";
  }
  function erase() {
    if (!armed || performance.now() - armed > 4000) return arm(true);
    wipe();
    root.classList.add("leaving");
    leaving?.();
    // The loading screen's picture of the old city goes with everything else.
    try {
      sessionStorage.removeItem("racer-shot");
    } catch {}
    location.reload();
  }
  reset.onclick = erase;
  // The portraits are set up once, and their shaders compiled in the
  // background. Nobody has a face yet while people.bin is still on its way.
  let shots = null;
  const prepare = () =>
    (shots ??= ready.then(async () => {
      const list = cards.map(({ canvas }, i) => portrait(renderer, lives[i].id, canvas));
      await Promise.all(list.map((s) => s.ready));
      return list;
    }));
  return {
    get open() {
      return !root.hidden;
    },
    show() {
      mark(lives.findIndex((life) => life.id === mode));
      root.hidden = false;
      opened();
      // Settles once every portrait is in.
      return prepare().then((list) => list.forEach((s) => s.shoot()));
    },
    // Get the portraits ready while nobody is looking, so the menu opens with
    // every face already there.
    prime() {
      prepare();
    },
    // The whole menu works from the keyboard as well.
    key(code) {
      const digit = /^(?:Digit|Numpad)([1-9])$/.exec(code)?.[1];
      if (code === "ArrowLeft" || code === "KeyA") mark(Math.max(0, on - 1));
      else if (code === "ArrowRight" || code === "KeyD") mark(Math.min(lives.length - 1, on + 1));
      else if (digit <= lives.length) mark(digit - 1);
      else if (code === "Enter" || code === "Space") pick(on);
      else if (code === "Escape") armed ? arm(false) : close();
      else if (code === "Delete" || code === "Backspace") erase();
    },
  };
}
