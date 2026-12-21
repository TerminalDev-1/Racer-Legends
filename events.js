import { SOUTH, circuit, names, blockOf, newPlaces } from "./districts.js";
import { distance, followRoad, places, streetNodes } from "./navigation.js";
import { currency, region } from "./world.js";

// Things to do at the places on the map: races, time trials, taxi fares,
// deliveries, stolen-to-order cars, night cargo and blue-light runs. Every life
// gets its own list at every place. This file is only the rules; eventsview.js
// draws it and main.js drives the car.
//
// Nothing here is left to chance. The same start always gives the same rivals,
// the same passengers and the same targets, and every target is worked out from
// the road and from the car you turn up in, so a slow car is never hopeless.
export const MEDALS = ["gold", "silver", "bronze"];

// ---- Roads to race on --------------------------------------------------------
const STEP = 4;
// Even samples along a path with how sharply it bends at each of them.
export function survey(path, loop = false) {
  const n = Math.max(2, Math.round(path.length / STEP)),
    step = path.length / n,
    pts = [];
  for (let i = 0; i < n + (loop ? 0 : 1); i++) pts.push({ ...path.at(i * step), s: i * step });
  const count = pts.length,
    pick = (i) => (loop ? pts[((i % count) + count) % count] : pts[Math.max(0, Math.min(count - 1, i))]);
  const head = (a, b) => Math.atan2(a.x - b.x, a.z - b.z);
  pts.forEach((p, i) => {
    const a = head(pick(i - 2), pick(i)),
      b = head(pick(i), pick(i + 2)),
      flat = !loop && (i < 2 || i > count - 3);
    p.k = flat ? 0 : Math.atan2(Math.sin(b - a), Math.cos(b - a)) / (2 * step);
    p.yaw = head(pick(i - (loop || i ? 1 : 0)), pick(i + 1));
  });
  return { pts, step, loop, length: path.length, pick };
}
// How fast a car can be at every sample: as quick as the bend allows, and slow
// enough to make the next one. Metres and seconds throughout.
export function pace(road, { top = 60, grip = 15, go = 7.5, stop = 9 } = {}) {
  const { pts, step, loop } = road,
    n = pts.length,
    v = pts.map((p) => Math.min(top, Math.sqrt(grip / Math.max(1e-5, Math.abs(p.k)))));
  for (let pass = 0; pass < (loop ? 2 : 1); pass++) {
    for (let i = n - 2 + (loop ? 1 : 0); i >= 0; i--) v[i] = Math.min(v[i], Math.sqrt(v[(i + 1) % n] ** 2 + 2 * stop * step));
    for (let i = loop ? 0 : 1; i < n; i++) v[i] = Math.min(v[i], Math.sqrt(v[(i - 1 + n) % n] ** 2 + 2 * go * step));
  }
  return { v, time: v.reduce((t, x) => t + step / Math.max(4, x), 0) };
}
// One road through a list of junctions, the way the satnav would drive it.
export function through(start, stops, name = "Course") {
  let at = { ...start };
  const nodes = [{ x: at.x, z: at.z }];
  for (const stop of stops) {
    const leg = streetNodes(at, stop);
    nodes.push(...leg.slice(1));
    const a = nodes.at(-2) ?? at;
    at = { ...stop, yaw: Math.atan2(a.x - stop.x, a.z - stop.z) };
  }
  return followRoad(name, nodes);
}
const track = { length: circuit.length, at: circuit.at };
let lapRoad = null;
export const lap = () => (lapRoad ??= survey(track, true));
const LINE = circuit.nearest(300, SOUTH + 130).s;
// Where each car waits on the grid: two by two behind the line.
const slot = (i) => {
  const s = LINE - 6 - i * 7,
    p = circuit.at(s),
    off = i % 2 ? 3 : -3;
  return { x: p.x + Math.cos(p.yaw) * off, z: p.z - Math.sin(p.yaw) * off, yaw: p.yaw, s: -6 - i * 7, lane: off };
};

// ---- What there is to do -----------------------------------------------------
const S = (row) => SOUTH - 720 + 120 * row; // the cross streets of the new quarter
const stop = (name) => ({ ...newPlaces[name], name });
const place = (name) => (places[name] ? { ...places[name], name } : null);
const known = (...list) => list.map(place).filter(Boolean);
const N = names;
// Junctions of a lap round the South Quarter, and of a longer run north.
const block = { sprint: [[240, S(4)], [240, S(2)], [480, S(2)], [480, S(5)], [240, S(5)], [240, S(4)]], long: [[360, S(6)], [360, S(3)], [120, S(3)], [120, S(0)], [480, S(0)], [480, S(3)], [600, S(3)], [600, S(6)], [360, S(6)]] };
const xz = ([x, z]) => ({ x, z });
// Beside the pavement, halfway down the block south of a cross street.
const kerb = (x, row) => ({ x: x - 4.6, z: S(row) + 60 });

const work = { pay: [140, 100, 70] },
  risk = { pay: [260, 190, 130] };
// kind: race, trial, fare, drops, order, cargo, blue, smash or slalom. Then two
// for when you are on foot: strike and ride.
function catalogue(mode) {
  const c = mode === "criminal",
    p = mode === "police",
    a = mode === "anthropic",
    far = known(region === "uk" ? "Kingston Eye" : "City Center", "Old Town", "Marina", "City Center");
  const list = [];
  const add = (where, id, kind, title, line, more) => list.push({ where, id, kind, title, line, ...work, ...more });
  // The Speedway has something for everybody.
  if (p) add(N.speedway, "track-pursuit", "trial", "Pursuit course", "One flying lap in the patrol car. The instructor has a stopwatch and no mercy.", { laps: 1 });
  else {
    add(N.speedway, "track-race", "race", c ? "No-plates race" : a ? "Benchmark race" : "Club race", c ? "Two laps, five cars, nobody asks whose they are." : a ? "Two laps against five rivals who all claim state of the art." : "Two laps against five cars like yours.", { laps: 2, rivals: 5, pay: c ? [340, 220, 140] : [260, 170, 110] });
    add(N.speedway, "track-lap", "trial", a ? "Eval lap" : "Hot lap", a ? "One lap, no rivals, a number you can post about." : "One lap against the clock. Your best time stays on the board.", { laps: 1 });
  }
  // The docks.
  if (c) add(N.docks, "cargo", "cargo", "Night cargo", "Three crates, three drops. Somebody always tips off the police after the first one.", { ...risk, drops: known("Old Town", "Marina", "City Center") });
  if (p) add(N.docks, "slalom", "slalom", "Skills pan", "Thread the cones. Every one you touch costs two seconds.", {});
  else add(N.docks, "smash", "smash", "Crate smash", "Twenty crates of recalled toasters. Flatten them all.", { pay: [90, 65, 45] });
  if (!c && !p) add(N.docks, "freight", "drops", a ? "GPU run" : "Dock to door", a ? "Three racks of very expensive heaters. The training run is waiting." : "Three pallets that should have been there yesterday.", { drops: known("Old Town", "Marina", "City Center") });
  // The market.
  if (p) add(N.market, "market-call", "blue", "Pickpocket calls", "Three traders, three empty tills. Get to each of them fast.", { drops: [kerb(480, 2), kerb(240, 5), kerb(600, 4)] });
  else add(N.market, "food", "drops", c ? "Under the counter" : "Hot food run", c ? "It is not samosas. Do not ask, just drive." : "Five orders, one car, and it goes cold.", { drops: [kerb(480, 0), stop(N.bus), stop(N.hospital), kerb(600, 5), stop(N.fair)], ...(c ? risk : {}) });
  // Buses and taxis.
  if (p) add(N.bus, "fare-dodge", "blue", "Trouble on the 65", "A driver needs help at three stops along the route.", { drops: [kerb(240, 3), kerb(360, 5), kerb(600, 2)] });
  else
    add(N.bus, "taxi", "fare", c ? "Unlicensed cab" : a ? "Robotaxi supervisor" : "Taxi shift", c ? "Three fares, no meter, no badge." : a ? "The car drives itself. You are here for the lawsuits." : "Three passengers. Quick is good, smooth is better.", {
      fares: [
        { from: kerb(360, 2), to: stop(N.fair), who: "A dad with two kids and a goldfish" },
        { from: kerb(240, 4), to: stop(N.hospital), who: "A nurse who is late for a shift" },
        { from: kerb(600, 2), to: far[0], who: "A tourist with a very old map" },
      ],
    });
  // The emergency services.
  add(N.hospital, "blood", p ? "blue" : "drops", p ? "Organ escort" : c ? "Quiet patient" : "Blood run", p ? "One cooler, right across town, and the clock is a person." : c ? "He fell down some stairs. Drop him at two addresses, no names." : "Two units of O negative, two clinics, no traffic excuses.", { drops: known("City Center", region === "uk" ? "Kingston University" : "Old Town"), pay: c ? risk.pay : [170, 120, 80] });
  if (p) add(N.police, "shout", "blue", "Blue-light run", "Four calls across the quarter. Sirens on.", { drops: [stop(N.market), kerb(120, 3), stop(N.stadium), stop(N.fire)], pay: [200, 150, 100] });
  else if (!c) add(N.police, "clinic", "slalom", "Advanced driving", "The police run a course for the public. Touch nothing.", { yard: true });
  else add(N.police, "nerve", "trial", "Nerve test", "Start outside the station. Lap the quarter before anybody looks up.", { street: block.sprint, ...risk });
  add(N.fire, "fire", p ? "blue" : "drops", p ? "Kitchen fires" : c ? "Hot goods" : "Kit run", p ? "Clear the way for the engines. Three addresses." : c ? "The hoses fell off a truck. Buyers in three places." : "The engine left without half its kit. Catch up with it.", { drops: [kerb(720, 1), kerb(480, 4), kerb(240, 1)] });
  // The rest of the quarter.
  if (c) add(N.scrap, "order", "order", "Stolen to order", "The boss wants one particular car. In one piece.", { pay: [320, 230, 150] });
  else if (p) add(N.scrap, "plates", "blue", "Cloned plates", "Three suspicious cars reported near the yard.", { drops: [kerb(120, 4), kerb(360, 1), kerb(480, 5)] });
  else add(N.scrap, "parts", "drops", a ? "Legacy code" : "Parts run", a ? "Take these old parts out back, and to two other places." : "Two gearboxes and a door. Drop them where they fit.", { drops: [{ ...places.Garage, name: "Garage" }, place("Old Town")] });
  if (!p) add(N.stadium, "street", "race", c ? "Pink-slip sprint" : "Match-day sprint", c ? "Three cars, closed streets, cash on the bonnet." : "The streets are closed for the match. Somebody should use them.", { street: block.long, rivals: 3, pay: c ? [360, 230, 140] : [240, 160, 100] });
  else add(N.stadium, "match", "blue", "Match-day patrol", "Three gates, three arguments.", { drops: [kerb(240, 5), kerb(120, 4), kerb(360, 5)] });
  add(N.fair, "strike", "strike", "Strongman", "Hit the pad when the light is at the top. Three punches.", { pay: [40, 25, 15] });
  add(N.coaster, "ride", "ride", "Ride the " + N.coaster, "Front seat. Hold on to your hat.", { price: 5, pay: [0, 0, 0] });
  return list.filter((e) => !(e.drops ?? []).includes(null));
}

// ---- Cones and crates ----------------------------------------------------------
const pan = blockOf("docks");
// Twenty crates in rings on the open ground between the containers.
export const crates = [
  [-30, -28], [-20, -30], [-8, -28], [6, -30], [18, -28], [30, -32], [-34, -14], [-22, -12], [-10, -14], [4, -10], [18, -14], [30, -2],
  [-32, 6], [-18, 8], [-4, 10], [12, 12], [26, 14], [-30, 24], [-12, 26], [10, 28],
].map(([u, v]) => ({ x: pan.x + u, z: pan.z + v }));
// Gates to weave through: `x, z` is the middle, cones stand either side.
const weave = [[28, -4], [16, -18], [2, -26], [-14, -22], [-28, -14], [-30, 4], [-18, 14], [-4, 6], [8, -4], [18, 8], [10, 24], [-8, 28], [-26, 26]].map(([u, v]) => ({ x: pan.x + u, z: pan.z + v }));

const rounded = (t) => Math.round(t * 10) / 10;
const NAMES = {
  uk: ["Halsey", "Okafor", "Brandt", "Mistry", "Pike"],
  pk: ["Chaudhry", "Bhatti", "Qureshi", "Malik", "Durrani"],
  in: ["Shetty", "D’Souza", "Kapoor", "Rane", "Iyer"],
  us: ["Moreno", "Kowalski", "Tate", "Nguyen", "Russo"],
}[region];
const RIDES = [["apex", 0], ["pike", 1], ["brute", 2], ["legend", 1], ["bramley", 0]];
const KINDS = [["hatch", "hatchback"], ["suv", "SUV"], ["sedan", "saloon"], ["van", "van"]];
export const NEAR = 13; // metres from the ring that still count as being there

export class Events {
  // `car` gives the car being driven: { top (mph), go, grip, stop }.
  constructor({ mode = "civilian", storage, emit = () => {}, car = () => ({ top: 150, go: 1, grip: 1, stop: 1 }) } = {}) {
    Object.assign(this, { mode, storage, emit, car, run: null });
    this.list = mode === "chase" ? [] : catalogue(mode);
    let saved;
    try {
      saved = JSON.parse(storage?.getItem("racer-events-v1"));
    } catch {}
    this.best = saved && typeof saved === "object" ? saved : {};
    // The ring on the ground at each place, with everything on offer there.
    this.nodes = [...new Set(this.list.map((e) => e.where))].map((name) => ({ name, ...places[name], list: this.list.filter((e) => e.where === name) }));
  }
  save() {
    try {
      this.storage?.setItem("racer-events-v1", JSON.stringify(this.best));
    } catch {}
  }
  get medals() {
    const count = { gold: 0, silver: 0, bronze: 0 };
    for (const { medal } of Object.values(this.best)) if (medal in count) count[medal]++;
    return { ...count, of: this.list.filter((e) => e.kind !== "ride").length };
  }
  near(p, r = NEAR) {
    let best = null;
    for (const n of this.nodes) if (distance(n, p) < (best ? distance(best, p) : r)) best = n;
    return best;
  }
  // The streets are cleared for these, and nobody minds the speed.
  get closed() {
    return !!this.run && ["race", "trial"].includes(this.run.event.kind) && this.run.stage !== "over";
  }
  get holding() {
    return !!this.run && (this.run.stage === "count" || (this.run.stage === "over" && this.run.event.kind !== "ride" && this.run.still));
  }
  get active() {
    return !!this.run && this.run.stage !== "over";
  }

  // ---- Setting off ---------------------------------------------------------------
  begin(event, me) {
    const model = this.car(),
      perf = {
        top: Math.min(75, model.top * 0.447),
        go: 7.6 * model.go,
        stop: 8.8 * model.stop,
        grip: 14.5 * Math.min(1.15, model.grip),
      };
    const run = (this.run = {
      event, perf, stage: "run", time: 0, t: 0, gate: 0, gates: [], hits: 0, props: [], rivals: [], place: 0, lap: 1, laps: 1, left: null, grid: null, still: false,
    });
    const timed = (gold, silver, bronze) => (run.targets = [gold, silver, bronze].map(rounded));
    if (event.kind === "race" || event.kind === "trial") this.course(run, event, perf, timed);
    else if (event.kind === "smash") {
      run.props = crates.map((p, i) => ({ ...p, i, down: false }));
      run.grid = { x: pan.x + 42, z: pan.z, yaw: Math.PI / 2 };
      timed(45, 62, 85);
    } else if (event.kind === "slalom") {
      run.gates = weave.map((p, i) => {
        const a = weave[i - 1] ?? { x: pan.x + 42, z: pan.z },
          b = weave[i + 1] ?? p,
          yaw = Math.atan2(a.x - b.x, a.z - b.z);
        return { ...p, yaw, r: 3.6 };
      });
      run.props = run.gates.flatMap((g) => [-1, 1].map((s) => ({ x: g.x + Math.cos(g.yaw) * s * 3.1, z: g.z - Math.sin(g.yaw) * s * 3.1, down: false })));
      run.grid = { x: pan.x + 42, z: pan.z, yaw: Math.PI / 2 };
      timed(27, 36, 50);
    } else if (event.kind === "fare") {
      run.gates = event.fares.flatMap(({ from, to, who }, i) => [
        { ...from, r: 9, stop: true, label: "Pick up " + (i + 1) + " of " + event.fares.length, say: who },
        { ...to, r: 9, stop: true, label: "Drop off at " + (to.name ?? "the corner"), say: "Paid" },
      ]);
    } else if (event.kind === "order") {
      const [kind, word] = KINDS[(this.best[event.id]?.runs ?? 0) % KINDS.length];
      run.wants = kind;
      run.word = word;
      run.stage = "find";
      run.gates = [{ ...stop(N.scrap), r: 10, stop: true, label: "Back to " + N.scrap }];
      run.left = 240;
    } else if (event.kind === "strike" || event.kind === "ride") {
      run.stage = event.kind;
      run.swings = [];
    } else {
      run.gates = event.drops.map((d, i) => ({ ...d, r: 9, stop: true, label: (event.kind === "blue" ? "Call " : "Drop ") + (i + 1) + " of " + event.drops.length + (d.name ? " · " + d.name : "") }));
    }
    // Drives through town: so many seconds for the road there is to cover.
    if (["fare", "drops", "cargo", "blue"].includes(event.kind)) {
      let at = me,
        metres = 0;
      for (const g of run.gates) {
        metres += through({ ...at }, [g]).length;
        at = g;
      }
      run.metres = metres;
      const [fast, fair, slow] = event.kind === "blue" ? [23, 17, 12] : event.kind === "cargo" ? [18, 13, 9] : [14.5, 11.5, 8.5],
        wait = 6 * run.gates.length;
      timed(metres / fast + wait, metres / fair + wait, metres / slow + wait);
      run.left = rounded((metres / slow + wait) * 1.5);
    }
    if (run.grid) {
      run.stage = "count";
      run.t = 3.6;
    }
    this.emit("begin", run);
    return run;
  }
  course(run, event, perf, timed) {
    const street = event.street?.map(xz);
    const road = street ? survey(through({ ...street[0], yaw: 0 }, street.slice(1), event.title)) : lap();
    run.road = road;
    run.laps = event.laps ?? 1;
    // In town the line is well before the end of the road, to leave room to stop.
    run.total = street ? road.length - 90 : road.length * run.laps;
    run.index = 0;
    run.origin = street ? 0 : LINE;
    const own = pace(road, perf);
    run.plan = own.v;
    if (street) {
      const first = road.pick(3);
      run.grid = { x: first.x + Math.cos(first.yaw) * 2.4, z: first.z - Math.sin(first.yaw) * 2.4, yaw: first.yaw, lane: 2.4, s: first.s };
      const line = road.pick(Math.round(run.total / road.step));
      run.gates = [...street.slice(1, -1).map((p) => ({ ...p, r: 13 })), { x: line.x, z: line.z, r: 13, line: true }];
      for (const g of run.gates) g.yaw = road.pts.reduce((a, p) => (distance(p, g) < distance(a, g) ? p : a)).yaw;
    } else {
      run.grid = slot(event.rivals ?? 0);
      const quarter = circuit.length / 4;
      for (let k = 1; k <= run.laps * 4; k++) {
        const p = circuit.at(LINE + k * quarter);
        run.gates.push({ x: p.x, z: p.z, yaw: p.yaw, r: 15, line: k % 4 === 0 });
      }
    }
    // Position along the road, counted on from the start line.
    run.s = run.grid.s;
    const lapTime = own.time * (run.total / (road.length * run.laps));
    timed(lapTime * run.laps * 1.12 + 2, lapTime * run.laps * 1.27 + 3, lapTime * run.laps * 1.5 + 4);
    for (let i = 0; i < (event.rivals ?? 0); i++) {
      const at = street ? null : slot(i),
        skill = 0.88 - i * 0.045,
        [ride, tint] = RIDES[i];
      const r = {
        id: -900 - i, rival: true, name: NAMES[i], ride, tint, skill,
        s: street ? run.grid.s + 9 + i * 8 : at.s, lane: street ? (i % 2 ? 2.4 : -2.4) : at.lane, speed: 0, x: 0, z: 0, yaw: 0, done: 0,
        plan: pace(road, { top: perf.top * skill, grip: perf.grip * skill * skill, go: perf.go * (0.86 + 0.03 * (4 - i)), stop: perf.stop * skill }).v,
      };
      r.want = r.lane;
      this.seat(r, run);
      run.rivals.push(r);
    }
    run.room = street ? 3.4 : 5;
  }
  seat(r, run) {
    const { road } = run,
      t = (r.s + run.origin) / road.step,
      i = Math.floor(t),
      a = road.pick(i),
      b = road.pick(i + 1),
      f = t - i,
      turn = Math.atan2(Math.sin(b.yaw - a.yaw), Math.cos(b.yaw - a.yaw));
    r.yaw = a.yaw + turn * f;
    r.x = a.x + (b.x - a.x) * f + Math.cos(r.yaw) * r.lane;
    r.z = a.z + (b.z - a.z) * f - Math.sin(r.yaw) * r.lane;
  }

  // ---- Every frame ---------------------------------------------------------------
  // `me` is { x, z, yaw, v (m/s), driving, stolen (kind of car), chased, busted }.
  update(dt, me) {
    const { run } = this;
    if (!run || dt <= 0) return;
    const { event } = run;
    if (me.busted && run.stage !== "over") return this.fail("Arrested");
    if (run.stage === "count") {
      const before = Math.ceil(run.t);
      run.t -= dt;
      const now = Math.ceil(run.t);
      if (now !== before && now > 0 && now <= 3) this.emit("count", now);
      if (run.t <= 0) {
        run.stage = "run";
        this.emit("go", run);
      }
      return;
    }
    if (run.stage === "over") {
      run.t += dt;
      for (const r of run.rivals) this.drive(r, run, dt);
      return;
    }
    if (run.stage === "strike" || run.stage === "ride") {
      run.t += dt;
      return;
    }
    run.time += dt;
    if (run.left !== null && (run.left -= dt) <= 0) return this.fail("Out of time");
    if (run.stage === "find") {
      if (me.driving && me.stolen === run.wants) {
        run.stage = "run";
        run.time = run.bumps = 0;
        const way = through({ x: me.x, z: me.z, yaw: me.yaw }, [run.gates[0]]).length;
        run.targets = [way / 19 + 8, way / 14 + 10, way / 10 + 14].map(rounded);
        run.left = rounded(run.targets[2] * 1.5);
        this.emit("found", run);
      }
      return;
    }
    if (run.road) {
      this.follow(run, me);
      for (const r of run.rivals) this.drive(r, run, dt);
      run.place = 1 + run.rivals.filter((r) => r.done || r.s > run.s).length;
    }
    for (const p of run.props) {
      if (p.down || !me.driving) continue;
      const dx = p.x - me.x,
        dz = p.z - me.z,
        across = Math.abs(dx * Math.cos(me.yaw) - dz * Math.sin(me.yaw)),
        along = Math.abs(-dx * Math.sin(me.yaw) - dz * Math.cos(me.yaw));
      if (across < (event.kind === "slalom" ? 1.12 : 1.9) && along < (event.kind === "slalom" ? 2.4 : 2.9) && me.v > 0.5) {
        p.down = { x: me.v * -Math.sin(me.yaw), z: me.v * -Math.cos(me.yaw), side: Math.sign(dx * Math.cos(me.yaw) - dz * Math.sin(me.yaw)) || 1 };
        run.hits++;
        if (event.kind === "slalom") run.time += 2;
        this.emit("prop", p);
      }
    }
    if (event.kind === "smash") {
      if (run.hits === run.props.length) return this.finish();
      if (run.time > run.targets[2] * 1.6) return this.fail("Out of time");
      return;
    }
    const gate = run.gates[run.gate];
    if (!gate) return;
    const d = distance(gate, me);
    if (gate.stop) {
      const here = d < gate.r && me.driving && me.v < 1.2;
      // Nobody unloads with the police looking on.
      if (here && ["cargo", "order"].includes(event.kind) && me.chased) {
        run.note = "Lose the police first";
        run.t = 0;
        return;
      }
      run.note = "";
      run.t = here ? run.t + dt : 0;
      if (run.t < 1.4) return;
      run.t = 0;
    } else if (d > gate.r) {
      if (event.kind === "slalom" && run.time > run.targets[2] * 1.8) return this.fail("Out of time");
      return;
    }
    run.gate++;
    run.lap = Math.min(run.laps, 1 + Math.floor(run.gate / 4));
    if (event.kind === "cargo" && run.gate === 1) this.emit("tipoff");
    if (run.gate === run.gates.length) return this.finish();
    this.emit("gate", { gate, next: run.gates[run.gate], run });
  }
  // Where the player is along the course, looking only a little way round the
  // last known spot so that nobody can cut across the middle.
  follow(run, me) {
    const { road } = run,
      base = Math.round((run.s + run.origin) / road.step);
    let best = base,
      least = Infinity;
    for (let i = base - 8; i <= base + 14; i++) {
      const p = road.pick(i),
        d = (p.x - me.x) ** 2 + (p.z - me.z) ** 2;
      if (d < least) {
        least = d;
        best = i;
      }
    }
    if (least < 40 ** 2) run.s = best * road.step - run.origin;
    run.off = Math.sqrt(least);
  }
  drive(r, run, dt) {
    const { road } = run,
      n = road.pts.length,
      i = Math.floor((r.s + run.origin) / road.step),
      at = (k) => (road.loop ? ((k % n) + n) % n : Math.max(0, Math.min(n - 1, k)));
    let goal = r.plan[at(i + 1)];
    if (r.done) {
      // Once past the line they pull up one behind the other.
      const room = road.loop ? 60 : Math.max(0, road.length - 6 - (r.finish - 1) * 8 - r.s);
      goal = Math.min(goal, road.loop ? 16 : Math.sqrt(12 * room));
    }
    // Anybody in front in the same lane: go round, and only then slow down.
    const others = [...run.rivals.filter((o) => o !== r).map((o) => ({ s: o.s, lane: o.lane, v: o.speed })), ...(run.lane === undefined || run.off > 9 ? [] : [{ s: run.s, lane: run.lane, v: run.v }])];
    const ahead = others.filter((o) => o.s > r.s && o.s - r.s < 8 + r.speed * 0.6 + Math.max(0, r.speed - o.v) * 0.8 && Math.abs(o.lane - r.want) < 2.5).sort((a, b) => a.s - b.s)[0];
    if (ahead) {
      const free = [-run.room * 0.8, 0, run.room * 0.8].filter((lane) => others.every((o) => Math.abs(o.lane - lane) > 2.5 || o.s - r.s > 9 + r.speed * 0.8 || r.s - o.s > 6));
      const pick = free.sort((a, b) => Math.abs(a - r.lane) - Math.abs(b - r.lane))[0];
      if (pick !== undefined) r.want = pick;
      else if (ahead.s - r.s < 9) goal = Math.min(goal, Math.max(0, ahead.v - 1.5));
    } else {
      // Cut towards the inside of the next bend.
      const k = road.pick(i + 6).k;
      if (Math.abs(k) > 0.008) r.want += (Math.max(-run.room, Math.min(run.room, -Math.sign(k) * run.room * 0.7)) - r.want) * Math.min(1, dt * 1.2);
    }
    r.lane += Math.max(-2.6 * dt, Math.min(2.6 * dt, r.want - r.lane)) * Math.max(0.3, Math.min(1, r.speed / 6));
    const { go, stop: brake } = run.perf;
    r.speed = r.speed < goal ? Math.min(goal, r.speed + go * r.skill * dt * (1 - 0.35 * (r.speed / 75))) : Math.max(goal, r.speed - brake * 1.25 * dt);
    if (r.stun > 0) {
      r.stun -= dt;
      r.speed = Math.max(0, r.speed - 6 * dt);
    }
    r.s += r.speed * dt;
    // Never through the back of anybody.
    for (const o of others)
      if (r.s < o.s && o.s - r.s < 5.1 && Math.abs(r.lane - o.lane) < 2.25) {
        r.s = o.s - 5.1;
        r.speed = Math.min(r.speed, Math.max(0, o.v));
      }
    if (!r.done && r.s >= run.total) {
      r.done = run.time;
      run.crossed = (run.crossed ?? 0) + 1;
      r.finish = run.crossed;
    }
    this.seat(r, run);
  }
  // The player's lane and speed, so that rivals see them coming.
  sense(me) {
    const { run } = this;
    if (!run?.road) return;
    const p = run.road.pick(Math.round((run.s + run.origin) / run.road.step));
    run.lane = (me.x - p.x) * Math.cos(p.yaw) - (me.z - p.z) * Math.sin(p.yaw);
    run.v = me.v;
  }
  // Another car was hit, or a wall: racers shrug, passengers do not.
  bump(rival, closing = 5) {
    const { run } = this;
    if (!run) return;
    if (rival) {
      // A push from behind sends them on. Anything else costs them a moment, but
      // leaning on somebody all the way round does not stop them.
      if (rival.s > run.s) rival.speed += Math.min(4, closing * 0.35);
      else if (!(rival.stun > 0) && closing > 2) rival.stun = Math.min(1, closing * 0.07);
      return;
    }
    run.bumps = (run.bumps ?? 0) + 1;
  }
  // One swing of the hammer. The light runs up and down once every 1.1 s.
  swing() {
    const { run } = this;
    if (run?.stage !== "strike" || run.t < 0.6) return null;
    const power = this.light;
    run.swings.push(power);
    run.t = 0;
    if (run.swings.length === 3) {
      const best = Math.max(...run.swings);
      run.score = Math.round(best * 100);
      this.finish(best > 0.95 ? 0 : best > 0.85 ? 1 : best > 0.7 ? 2 : 3);
    }
    return power;
  }
  get light() {
    const t = this.run?.t ?? 0;
    return 0.5 - 0.5 * Math.cos((t * Math.PI * 2) / 1.1);
  }

  // ---- The end -------------------------------------------------------------------
  finish(forced) {
    const { run } = this,
      { event } = run,
      old = this.best[event.id] ?? {};
    let grade = forced;
    if (grade === undefined) {
      if (event.kind === "race") {
        run.place = 1 + run.rivals.filter((r) => r.done || r.s >= run.s).length;
        grade = run.place - 1;
      } else grade = run.targets.findIndex((t) => run.time <= t);
      if (grade < 0) grade = 3;
      // A rough ride costs a taxi driver the top medal, then the next, and
      // nobody pays full price for a dented car.
      if (event.kind === "fare" || event.kind === "order") grade = Math.min(3, grade + Math.min(2, run.bumps ?? 0));
    }
    const medal = MEDALS[grade] ?? null,
      improved = medal && (!old.medal || MEDALS.indexOf(medal) < MEDALS.indexOf(old.medal));
    const full = event.pay[grade] ?? 0,
      // A medal you already have still pays, but less.
      pay = improved ? full : Math.round(full * 0.4);
    const timed = !["strike", "ride", "race"].includes(event.kind),
      record = event.kind === "strike" ? run.score > (old.score ?? 0) : timed && (!old.time || run.time < old.time);
    this.best[event.id] = {
      runs: (old.runs ?? 0) + 1,
      medal: improved ? medal : old.medal ?? null,
      ...(timed ? { time: rounded(Math.min(run.time, old.time ?? Infinity)) } : {}),
      ...(event.kind === "race" ? { place: Math.min(run.place, old.place ?? 99) } : {}),
      ...(event.kind === "strike" ? { score: Math.max(run.score, old.score ?? 0) } : {}),
    };
    this.save();
    run.stage = "over";
    run.t = 0;
    run.result = { medal, pay, improved: !!improved, record, time: run.time, place: run.place, won: true };
    this.emit("finish", run);
  }
  fail(reason) {
    const { run } = this;
    if (!run) return;
    run.stage = "over";
    run.t = 0;
    run.result = { medal: null, pay: 0, reason, won: false, time: run.time };
    this.emit("finish", run);
  }
  quit() {
    if (!this.run) return;
    const { run } = this;
    this.run = null;
    this.emit("clear", run);
  }
}

// ---- What the screen says ------------------------------------------------------
export const clock = (t) => {
  const s = Math.max(0, t);
  return Math.floor(s / 60) + ":" + String(Math.floor(s % 60)).padStart(2, "0") + "." + Math.floor((s * 10) % 10);
};
const ordinal = (n) => n + (["th", "st", "nd", "rd"][n % 100 > 10 && n % 100 < 14 ? 0 : n % 10] ?? "th");
export { ordinal };
export function headline(run) {
  const { event } = run;
  if (run.stage === "find") return "Steal a " + run.word + " · any street";
  if (run.note) return run.note;
  if (event.kind === "race") return run.laps > 1 ? "Lap " + run.lap + " of " + run.laps : "Checkpoint " + Math.min(run.gate + 1, run.gates.length) + " of " + run.gates.length;
  if (event.kind === "trial") return run.gates.length ? "Sector " + Math.min(run.gate + 1, run.gates.length) + " of " + run.gates.length : "";
  if (event.kind === "smash") return run.hits + " of " + run.props.length + " crates";
  if (event.kind === "slalom") return "Gate " + Math.min(run.gate + 1, run.gates.length) + " of " + run.gates.length + (run.hits ? " · +" + run.hits * 2 + " s" : "");
  return run.gates[run.gate]?.label ?? "";
}
export const reward = (event) => (event.price ? currency + event.price : currency + event.pay[0]);
export const target = (event) => (event.kind === "race" ? "First past the line" : event.kind === "strike" ? "95 or more for gold" : event.kind === "ride" ? "" : event.kind === "order" ? "No damage, no police" : "Beat the clock");

// ---- City Chase: help on the way ------------------------------------------------
// Five places that do you one favour each and then need a while to get ready.
export const REST = 90;
export class Supplies {
  constructor(emit = () => {}) {
    this.emit = emit;
    this.list = [
      { name: N.scrap, effect: "repair", title: "New bodywork", colour: 0x35c46a },
      { name: N.docks, effect: "stun", title: "Jammer · Cruisers cut out", colour: 0x4aa3ff },
      { name: N.market, effect: "heat", title: "New plates · Heat down", colour: 0xffb53a },
      { name: N.speedway, effect: "boost", title: "Race fuel · 10 seconds", colour: 0xff5a4a },
      { name: N.fair, effect: "lose", title: "Lost in the crowd", colour: 0xd66bff },
    ].map((s) => ({ ...s, ...places[s.name], wait: 0 }));
  }
  restart() {
    for (const s of this.list) s.wait = 0;
  }
  update(dt, me, open = true) {
    for (const s of this.list) {
      s.wait = Math.max(0, s.wait - dt);
      if (!open || s.wait || distance(s, me) > 9) continue;
      s.wait = REST;
      this.emit(s);
    }
  }
}
