import { cityEast, links } from "./network.js";
import { circuit, estate, yards } from "./districts.js";
import { world } from "./world.js";
import { bridges, wick } from "./river.js";
import { apps } from "./apps.js";
import { HOME, JEWELER, nearestShop, venues } from "./career.js";
import { siteAt } from "./sites.js";
import { grids, places, parkAt, block } from "./navigation.js";
export function phone(act, life, api) {
  const get = (id) => document.getElementById(id),
    panel = get("phone"),
    canvas = get("map"),
    c = canvas.getContext("2d");
  let pins = [],
    last = 0;
  const os = apps(act, life, api, show);
  get("gps").onclick = () => act({ mode: panel.hidden ? "Phone" : "Hide" });
  get("novaButton").onclick = () => act({ mode: !panel.hidden && !get("nova").hidden ? "Hide" : "Ara" });
  get("hidePhone").onclick = () => act({ mode: "Hide" });
  get("speak").onclick = () => get("voice").click();
  get("cancelRoute").onclick = () => act({ mode: "Cancel" });
  // Doors that are not places on the road: home, the closest jeweler, the
  // dealership, the court and the news station.
  const doors = { Home: HOME, "Crown Jewelers": JEWELER, ...Object.fromEntries(venues.map((v) => [v.name, v.style])) };
  function select(destination) {
    get("directory").open = false;
    if (destination === "Alley") {
      act({ mode: "Hide" });
      return life.guideAlley();
    }
    if (destination in doors) {
      act({ mode: "Hide" });
      return life.travel(doors[destination]);
    }
    act({ mode: "Navigate", destination });
  }
  for (const destination of [...Object.keys(doors), ...Object.keys(places)]) {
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
      (p) => Math.abs(x - p.x) < p.width / 2 && Math.abs(y - p.y) < (p.width === 28 ? 14 : 22),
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
    get("localTime").textContent = api.clock();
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
      ? Math.min(1.25, 355 / (Math.abs(pos.x - goal.x) + 25), 385 / (Math.abs(pos.z - goal.z) + 25))
      : 0.79;
    const cx = nav ? (goal.x + pos.x) / 2 : wick ? pos.x : Math.max(205, pos.x);
    const cz = nav ? (goal.z + pos.z) / 2 : pos.z - 95;
    const X = (x) => 260 + (x - cx) * scale,
      Z = (z) => 354 + (z - cz) * scale;
    c.fillStyle = "#99d7f4";
    c.fillRect(0, 0, 520, 700);
    c.fillStyle = "#b4d8ac";
    c.fillRect(X(cityEast), 0, Math.max(520, 520 - X(cityEast)), 700);
    // The countryside south of town, with the Speedway in it.
    c.fillRect(X(0), Z(estate.north), 1400, 1400);
    // Home Park and beyond, on the far side of the river.
    if (wick) c.fillRect(0, 0, X(-225), 700);
    for (const { west, east, north, south } of grids) {
      c.fillStyle = "#e6e9e9";
      c.fillRect(X(west - 15), Z(north - 10), (east - west + 25) * scale, (south - north + 20) * scale);
      for (let x = west; x < east; x += block)
        for (let z = north; z < south; z += block) {
          if (X(x) > 520 || Z(z) > 700 || X(x + block) < 0 || Z(z + block) < 0) continue;
          if (siteAt(x + block / 2, z + block / 2)) {
            c.fillStyle = "#ead7b0";
            c.fillRect(X(x + 12), Z(z + 12), 96 * scale, 96 * scale);
            continue;
          }
          if (parkAt(x + block / 2, z + block / 2)) {
            c.fillStyle = "#a2dcb5";
            c.fillRect(X(x), Z(z), block * scale, block * scale);
            continue;
          }
          c.fillStyle = "#d4dadf";
          for (let i = 14; i < 104; i += 32)
            for (let j = 14; j < 104; j += 32) c.fillRect(X(x + i), Z(z + j), 26 * scale, 25 * scale);
        }
    }
    // Yards you can drive into.
    c.fillStyle = "#f4f5f5";
    for (const y of yards) c.fillRect(X(y.x - 46), Z(y.z - 46), 92 * scale, 92 * scale);
    c.lineJoin = c.lineCap = "round";
    c.beginPath();
    for (const edge of links) {
      edge.nodes.forEach(({ x, z }, i) => (i ? c.lineTo(X(x), Z(z)) : c.moveTo(X(x), Z(z))));
    }
    for (const { west, east, north, south } of grids)
      for (let x = west; x <= east; x += block) {
        c.moveTo(X(x), Z(north));
        c.lineTo(X(x), Z(south));
      }
    for (const { west, east, north, south } of grids)
      for (let z = north; z <= south; z += block) {
        c.moveTo(X(west), Z(z));
        c.lineTo(X(east), Z(z));
      }
    for (const { z } of bridges) {
      c.moveTo(X(-240), Z(z));
      c.lineTo(X(0), Z(z));
    }
    const stroke = (color, w) => {
      c.strokeStyle = color;
      c.lineWidth = w;
      c.stroke();
    };
    stroke("#cbd1d6", Math.max(5, 18 * scale));
    stroke("white", Math.max(3, 15 * scale));
    c.beginPath();
    for (let s = 0; s <= circuit.length; s += 12) {
      const p = circuit.at(s);
      c[s ? "lineTo" : "moveTo"](X(p.x), Z(p.z));
    }
    c.closePath();
    stroke("#c8323a", Math.max(5, 20 * scale));
    stroke("#4b535b", Math.max(3, 15 * scale));
    for (const edge of links) {
      if (edge.dir) continue;
      const x = Math.max(edge.start + 100, Math.min(edge.end - 100, cx));
      const y = Z(edge.at(x)) + (nav && Math.abs(Z(goal.z) - Z(edge.at(x))) < 65 ? 40 : -26);
      if (X(x) < 0 || X(x) > 520 || y < 100 || y > 650) continue;
      c.font = "bold 18px Arial";
      c.textAlign = "center";
      const fullName = edge.name ?? world.road;
      const text = scale < 0.25 ? fullName.split(" ")[0] : fullName;
      const width = c.measureText(text).width + 20;
      c.fillStyle = text.startsWith("A") ? "#006249" : "#124687";
      c.beginPath();
      c.roundRect(X(x) - width / 2, y - 19, width, 28, 5);
      c.fill();
      c.fillStyle = "white";
      c.fillText(text, X(x), y + 2);
    }
    c.save();
    c.translate(X(wick ? -120 : -48), 355);
    c.rotate(-Math.PI / 2);
    c.fillStyle = "#3985ac";
    c.font = "bold 17px Arial";
    c.textAlign = "center";
    c.fillText(world.river.toUpperCase(), 0, 0);
    c.restore();
    for (const car of [...life.cars, ...life.marine.fleet]) {
      const x = X(car.x),
        z = Z(car.z);
      if (x >= 0 && x <= 520 && z >= 0 && z <= 700) {
        c.fillStyle = car.police ? "#344fd9" : "#788897";
        c.fillRect(x - 2, z - 2, car.police ? 6 : 4, car.police ? 6 : 4);
      }
    }
    // Where the crash was, until the police are done with it.
    const { wreck } = life.police;
    if (wreck) {
      const x = X(wreck.x),
        y = Z(wreck.z);
      c.beginPath();
      c.moveTo(x, y - 19);
      c.lineTo(x + 20, y + 15);
      c.lineTo(x - 20, y + 15);
      c.closePath();
      c.fillStyle = "#ffce2b";
      c.fill();
      c.lineJoin = "round";
      stroke("#d9241c", 5);
      c.fillStyle = "#1b1b1b";
      c.font = "bold 22px Arial";
      c.textAlign = "center";
      c.fillText("!", x, y + 11);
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
    const labels = [{ x: X(pos.x), y: Z(pos.z), width: 68 }],
      onMap = (x, y) => x >= 0 && x <= 520 && y >= 24 && y <= 640;
    const spots = Object.entries(
      nav ? { [nav.name]: nav.goal } : { ...(life.alleyPin ? { Alley: life.alleyPin } : {}), Home: nearestShop(life.doors, pos, HOME), ...Object.fromEntries(venues.map((v) => [v.name, v])), ...places },
    ).filter(([, p]) => onMap(X(p.x), Z(p.z)));
    for (const [name, p] of spots) {
      const x = X(p.x),
        y = Z(p.z);
      if (!onMap(x, y)) continue;
      c.font = "bold 23px Arial";
      c.textAlign = "center";
      const width = c.measureText(name).width + 32;
      const inside = (u) => Math.max(width / 2 + 7, Math.min(513 - width / 2, u)),
        beside = width / 2 + 22;
      // Leave every pin tappable, even when several names compete for space.
      const free = [[0, -37], [0, 37], [beside, 0], [-beside, 0], [0, -86], [0, 86]]
        .map(([right, down]) => ({ u: inside(x + right), v: y + down }))
        .filter(
          ({ u, v }) =>
            v > 26 &&
            v < 590 &&
            !labels.some((b) => Math.abs(b.x - u) < (b.width + width) / 2 + 6 && Math.abs(b.y - v) < 46),
        );
      // A name never covers a pin, its own included.
      const covers = ({ u, v }) => spots.some(([, o]) => Math.abs(X(o.x) - u) < width / 2 + 13 && Math.abs(Z(o.z) - v) < 33);
      const { u, v: labelY } = free.find((at) => !covers(at)) ?? {};
      pins.push({ x, y, width: 28, name });
      if (labelY !== undefined) {
        c.strokeStyle = "#8496a8";
        c.lineWidth = 2;
        c.beginPath();
        c.moveTo(x, y);
        c.lineTo(u, labelY);
        c.stroke();
      }
      dot(x, y, 13, "#fff");
      dot(x, y, 9, name === "Alley" ? "#27c76f" : "#f44e51");
      if (labelY === undefined) continue;
      labels.push({ x: u, y: labelY, width });
      c.shadowColor = "#223c5633";
      c.shadowBlur = 10;
      c.beginPath();
      c.roundRect(u - width / 2, labelY - 21, width, 42, 21);
      c.fillStyle = name === "Alley" ? "#0f7a42" : "white";
      c.fill();
      c.shadowBlur = 0;
      c.fillStyle = name === "Alley" ? "white" : "#17324a";
      c.fillText(name, u, labelY + 8);
      pins.push({ x: u, y: labelY, width, name });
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
