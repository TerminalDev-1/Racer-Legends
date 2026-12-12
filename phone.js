import { links } from "./network.js";
import { world } from "./world.js";
import { apps } from "./apps.js";
import { HOME, JEWELER, nearestShop } from "./career.js";
import { places, parkAt, north, south, east, block } from "./navigation.js";
export function phone(act, life, api) {
  const get = (id) => document.getElementById(id),
    panel = get("phone"),
    canvas = get("map"),
    c = canvas.getContext("2d");
  let pins = [],
    last = 0;
  const os = apps(act, life, api, show);
  get("gps").onclick = () => act({ mode: panel.hidden ? "Phone" : "Hide" });
  get("novaButton").onclick = () => act({ mode: !panel.hidden && !get("nova").hidden ? "Hide" : "Nova" });
  get("hidePhone").onclick = () => act({ mode: "Hide" });
  get("speak").onclick = () => get("voice").click();
  get("cancelRoute").onclick = () => act({ mode: "Cancel" });
  // Two doors that are not places on the road: home and the closest jeweler.
  const doors = { Home: HOME, "Crown Jewelers": JEWELER };
  function select(destination) {
    get("directory").open = false;
    if (destination in doors) {
      act({ mode: "Hide" });
      return life.travel(doors[destination]);
    }
    act({ mode: "Navigate", destination });
  }
  for (const destination of ["Home", "Crown Jewelers", ...Object.keys(places)]) {
    const button = document.createElement("button");
    button.textContent = destination;
    button.onclick = () => select(destination);
    get("places").append(button);
  }
  canvas.onclick = (e) => {
    const b = canvas.getBoundingClientRect(),
      x = (e.offsetX * 520) / b.width,
      y = (e.offsetY * 700) / b.height;
    const pin = pins.find(
      (p) => Math.abs(x - p.x) < p.width / 2 && Math.abs(y - p.y) < 35,
    );
    if (pin) select(pin.name);
  };
  function show(open, screen = "home") {
    if (open) os.page(screen);
    else {
      api.mic.cancelAssistant();
      get("askText").blur();
    }
    panel.hidden = !open;
    get("gps").classList.toggle("active", open && screen !== "nova");
    get("novaButton").classList.toggle("active", open && screen === "nova");
    last = 0;
  }
  function update(pos, nav) {
    os.tick();
    const now = performance.now();
    if (panel.hidden || (last && now - last < 70)) return;
    last = now;
    const active = get("voice").getAttribute("aria-pressed") === "true";
    get("speak").classList.toggle("active", active);
    get("localTime").textContent = get("conditions").textContent.slice(0, 5);
    os.update();
    if (get("maps").hidden) return;
    get("trip").textContent = nav?.name ?? "Where to?";
    get("distance").textContent = nav
      ? Math.ceil(nav.length - nav.s) +
        " m · " +
        (nav.foot ? "On foot" : nav.through ? "Turning" : "Auto drive")
      : active
        ? "Listening…"
        : "Say “Go to garage”";
    get("cancelRoute").hidden = !nav;
    get("directory").hidden = !!nav;
    if (nav) get("directory").open = false;
    const goal = nav?.goal ?? pos;
    const scale = nav
      ? Math.min(
          1.25,
          355 / (Math.abs(pos.x - goal.x) + 25),
          385 / (Math.abs(pos.z - goal.z) + 25),
        )
      : 0.79;
    const cx = nav
      ? (goal.x + pos.x) / 2
      : Math.max(205, pos.x);
    const cz = nav ? (goal.z + pos.z) / 2 : pos.z - 95;
    const X = (x) => 260 + (x - cx) * scale,
      Z = (z) => 354 + (z - cz) * scale;
    c.fillStyle = "#99d7f4";
    c.fillRect(0, 0, 520, 700);
    c.fillStyle = "#b4d8ac";
    c.fillRect(X(720),0,520,700);
    c.fillStyle = "#e6e9e9";
    c.fillRect(
      X(-15),
      Z(north - 10),
      (east + 25) * scale,
      (south - north + 20) * scale,
    );
    for (let x = 0; x < east; x += block)
      for (let z = north; z < south; z += block) {
        if (X(x) > 520 || Z(z) > 700 || X(x + block) < 0 || Z(z + block) < 0)
          continue;
        if (parkAt(x+block/2,z+block/2)) {
          c.fillStyle = "#a2dcb5";
          c.fillRect(X(x), Z(z), block * scale, block * scale);
          continue;
        }
        c.fillStyle = "#d4dadf";
        for (let i = 14; i < 104; i += 32)
          for (let j = 14; j < 104; j += 32)
            c.fillRect(X(x + i), Z(z + j), 26 * scale, 25 * scale);
      }
    c.lineJoin = c.lineCap = "round";
    c.beginPath();
    for (const edge of links) {
      edge.nodes.forEach(({x,z},i)=>i?c.lineTo(X(x),Z(z)):c.moveTo(X(x),Z(z)));
    }
    for (let x = 0; x <= east; x += block) {
      c.moveTo(X(x), Z(north));
      c.lineTo(X(x), Z(south));
    }
    for (let z = north; z <= south; z += block) {
      c.moveTo(X(0), Z(z));
      c.lineTo(X(east), Z(z));
    }
    const stroke = (color, w) => {
      c.strokeStyle = color;
      c.lineWidth = w;
      c.stroke();
    };
    stroke("#cbd1d6", Math.max(5, 18 * scale));
    stroke("white", Math.max(3, 15 * scale));
    c.save();
    c.translate(X(-48), 355);
    c.rotate(-Math.PI / 2);
    c.fillStyle = "#3985ac";
    c.font = "bold 17px Arial";
    c.textAlign = "center";
    c.fillText(world.river.toUpperCase(), 0, 0);
    c.restore();
    for (const car of life.cars) {
      const x = X(car.x),
        z = Z(car.z);
      if (x >= 0 && x <= 520 && z >= 0 && z <= 700) {
        c.fillStyle = car.police ? "#344fd9" : "#788897";
        c.fillRect(x - 2, z - 2, car.police ? 6 : 4, car.police ? 6 : 4);
      }
    }
    if (nav) {
      c.beginPath();
      c.moveTo(X(pos.x), Z(pos.z));
      for (const p of nav.path) if (p.s > nav.s) c.lineTo(X(p.x), Z(p.z));
      stroke("#fff", 22);
      stroke("#1148cb", 16);
      stroke("#3085ff", 9);
    }
    pins = [];
    const dot = (x, y, r, color) => {
      c.beginPath();
      c.arc(x, y, r, 0, Math.PI * 2);
      c.fillStyle = color;
      c.fill();
    };
    for (const [name, p] of Object.entries(
      nav ? { [nav.name]: nav.goal } : { Home: nearestShop(life.doors, pos, HOME), ...places },
    )) {
      const x = X(p.x),
        y = Z(p.z);
      if (x < 0 || x > 520 || y < 121 || y > 640) continue;
      c.font = "bold 23px Arial";
      c.textAlign = "center";
      const width = c.measureText(name).width + 32;
      const u = Math.max(
        width / 2 + 7,
        Math.min((y < 223 ? 405 : 513) - width / 2, x),
      );
      dot(x, y, 13, "#fff");
      dot(x, y, 9, "#f44e51");
      c.shadowColor = "#223c5633";
      c.shadowBlur = 10;
      c.beginPath();
      c.roundRect(u - width / 2, y - 57, width, 42, 21);
      c.fillStyle = "white";
      c.fill();
      c.shadowBlur = 0;
      c.fillStyle = "#17324a";
      c.fillText(name, u, y - 28);
      pins.push({ x: u, y: y - 27, width, name });
    }
    c.save();
    c.translate(X(pos.x), Z(pos.z));
    c.rotate(-pos.yaw);
    dot(0, 0, 52, "#106bff24");
    dot(0, 0, 29, "white");
    dot(0, 0, 24, "#1665ec");
    c.beginPath();
    c.moveTo(0, -16);
    c.lineTo(12, 13);
    c.lineTo(0, 7);
    c.lineTo(-12, 13);
    c.closePath();
    c.fillStyle = "white";
    c.fill();
    c.restore();
  }
  return { show, update, hear: os.hear };
}
