// Runs the original JavaScript and prints what it answers, so the C++ port can
// be held against it number by number.
//   node native/tests/golden.mjs <region> > golden.txt
const region = process.argv[2] ?? "uk";
const store = new Map([["pacific-career-v1", JSON.stringify({ region })]]);
globalThis.localStorage = { getItem: (k) => store.get(k) ?? null, setItem: (k, v) => store.set(k, v), removeItem: (k) => store.delete(k) };
globalThis.sessionStorage = { getItem: () => null, setItem() {}, removeItem() {} };
const N = await import("../../navigation.js"), D = await import("../../districts.js"), W = await import("../../network.js"), R = await import("../../river.js"), C = await import("../../collisions.js"), G = await import("../../terrain.js");
const out = [];
const put = (name, ...v) => out.push(name + " " + v.map((x) => (typeof x === "number" ? (Object.is(x, -0) ? 0 : x).toPrecision(12) : String(x ?? "").replaceAll(" ", "_") || "-")).join(" "));
// The same dice on both sides.
let seed = 12345;
const dice = () => ((seed = (Math.imul(seed, 1103515245) + 12345) >>> 0), seed / 4294967296);
const between = (a, b) => a + (b - a) * dice();

for (const [name, { x, z }] of Object.entries(N.places)) put("place", name, x, z);
for (const q of D.quarter) put("quarter", q.kind, q.x, q.z, q.stop?.x ?? 0, D.quarterAt(q.x, q.z));
put("circuit", D.circuit.length, D.circuit.step, D.circuit.nodes.length);
for (let s = -50; s < 1900; s += 37.3) { const p = D.circuit.at(s); put("track", p.x, p.z, p.yaw, D.circuit.bend(s)); }
for (const e of W.links) for (let x = e.start - 30; x < e.end + 60; x += 91.7) put("link", e.name, x, e.at(x));
for (const o of R.obstacles) put("pier", o.x, o.z, o.w, o.l);
for (let i = 0; i < 4000; i++) {
  const x = between(-1000, 5600), z = between(-2450, D.SOUTH + 600), yaw = between(-4, 4), k = i % 3;
  // Mostly on streets, where the answers are interesting.
  const px = k === 0 ? N.snap(x) + between(-12, 12) : x, pz = k === 1 ? N.snap(z) + between(-12, 12) : z;
  const zone = N.zone({ x: px, z: pz, yaw });
  put("spot", px, pz, zone.name, zone.limit, +N.road(px, pz), +N.inside(px, pz, 1), +N.stopSigned(N.snap(px), N.snap(pz)), +!!N.parkAt(N.snap(px) + 60, N.snap(pz) + 60), N.hoodBlock(px, pz)?.name);
  const slip = R.slipAt(px, pz);
  put("river", +R.afloat(px, pz), slip?.along ?? -99, R.surface(px, pz, i * 0.1, dice()).y);
  if (i % 8 === 0) put("land", G.clearance(px, pz), G.height(px, pz));
}
for (let i = 0; i < 400; i++) {
  const x = between(-260, 20), z = between(-1300, 700), yaw = between(-4, 4), v = between(0, 40), l = R.launch({ x, z, yaw }, v, i % 5 === 0);
  put("launch", l ? l.hit.x : 0, l ? l.hit.z : 0, l ? l.toward : 0, l ? l.normal.x : 0);
}
const spots = Object.keys(N.places);
for (let i = 0; i < 260; i++) {
  const from = N.places[spots[Math.floor(dice() * spots.length)]], to = spots[Math.floor(dice() * spots.length)], yaw = between(-3, 3);
  const start = { x: from.x + between(-3, 3), z: from.z + between(-3, 3), yaw }, nav = N.route(start, to), mid = nav.at(nav.length / 2);
  put("route", to, nav.length, nav.nodes.length, nav.path.length, nav.bends.length, mid.x, mid.z);
  const car = { ...start };
  let speed = 0;
  for (let k = 0; k < 900; k++) speed = N.autopilot(car, nav, speed, 1 / 30);
  put("drive", car.x, car.z, car.yaw, speed, nav.s);
}
for (let i = 0; i < 1200; i++) {
  const a = { x: 0, z: 0, yaw: between(-3, 3) }, o = { x: between(-8, 8), z: between(-8, 8), yaw: between(-3, 3), speed: between(0, 20) };
  const to = { x: between(-9, 9), z: between(-9, 9), yaw: i % 2 ? a.yaw : a.yaw + between(-1, 1) };
  put("gap", C.clearance(a, o));
  const hit = C.sweep(a, to, [o]), t = C.contact(a, o), v = C.velocity(a.yaw, 14), w = C.velocity(o.yaw, o.speed);
  put("sweep", hit ? hit.fraction : -1);
  const r = C.rebound(a, o, v, w, t), motion = { ...r.a }, next = C.slide(a, motion, 0.1), acc = C.accident(50, a, o, false, t.normal);
  put("hit", t.normal.x, t.normal.z, t.at.x, t.at.z, r.closing, r.a.vx, r.a.spin, r.b.vz, next.x, next.yaw, motion.vx, acc ? acc.shake : -1);
}
// Every event of every life, played the same way on both sides: straight for
// whatever comes next, and a bump now and then.
const V = await import("../../events.js");
for (const mode of ["civilian", "criminal", "police", "anthropic"]) {
  const car = { x: 0, z: 0, yaw: 0, v: 0, driving: true, stolen: "", chased: false, busted: false };
  const events = new V.Events({ mode, storage: { getItem: () => null, setItem() {} }, car: () => ({ top: 150, go: 1.1, grip: 1.05, stop: 1 }), emit: (what, data) => put("news", what, what === "count" ? data : 0) });
  for (const n of events.nodes) put("node", n.name, n.x, n.z, n.list.length);
  for (const event of events.list)
    for (let round = 0; round < 2; round++) {
      const at = V.through({ x: events.nodes[0].x, z: events.nodes[0].z, yaw: 1 }, [{ x: 240, z: 0 }]).at(20 * round);
      Object.assign(car, { x: at.x, z: at.z, yaw: 1, v: 0 });
      const run = events.begin(event, { ...car });
      put("begin", event.id, event.title, event.line, V.reward(event), V.target(event), run.targets?.[0] ?? 0, run.targets?.[1] ?? 0, run.targets?.[2] ?? 0, run.left ?? 0, run.gates.length, run.props.length, run.total ?? 0);
      if (run.grid) Object.assign(car, run.grid);
      for (let k = 0; k < 9000 && events.run.stage !== "over"; k++) {
        const { run } = events, dt = 1 / 30;
        let to = run.gates[run.gate], pace = 24 - round * 7;
        if (run.stage === "find") car.stolen = k > 60 ? run.wants : "";
        if (run.road) { const i = Math.round((run.s + run.origin) / run.road.step); to = run.road.pick(i + 4); pace = run.plan[((i % run.plan.length) + run.plan.length) % run.plan.length] * (0.92 - round * 0.12); }
        else if (run.event.kind === "smash") to = run.props.find((p) => !p.down) ?? to;
        else if (to?.stop && Math.hypot(to.x - car.x, to.z - car.z) < 5) pace = 0;
        if (to && run.stage !== "count") {
          car.v = pace;
          car.yaw = Math.atan2(car.x - to.x, car.z - to.z);
          car.x -= Math.sin(car.yaw) * pace * dt;
          car.z -= Math.cos(car.yaw) * pace * dt;
        }
        events.sense(car);
        events.update(dt, car);
        if (events.run.stage === "over") break;
        if (k % 400 === 399) events.bump(run.rivals[k % 3] ?? null, 6);
        if (run.stage === "strike" && k % 47 === 46) put("swing", events.swing() ?? -1);
        if (run.stage === "ride" && k === 300) events.finish(3);
        if (k % 90 === 0) { put("run", V.headline(run), run.time, V.clock(run.time), run.gate, run.hits, run.place, run.s ?? 0, run.left ?? 0); for (const r of run.rivals) put("rival", r.name, r.x, r.z, r.yaw, r.speed, r.lane); }
      }
      const { result } = events.run;
      put("end", result.medal, result.pay, +result.won, +!!result.record, result.time, result.place ?? 0, result.reason);
      events.quit();
    }
  put("medals", events.medals.gold, events.medals.silver, events.medals.bronze, events.medals.of);
}
for (let i = 0; i < 125; i += 7) put("ordinal", V.ordinal(i));
// Whoever is stopped on the street, and what they say to anything.
const S = await import("../../street.js");
const skies = ["Sunny", "Rain", "Storm", "Fog", "Cloudy"], sayings = ["hello there", "Who are you?", "how are you", "What do you do for a living?", "the police are everywhere", "want a lift in my car?", "cheers mate", "it's half past two", "no idea sorry", "yeah go on then", "Why is that?", "yes", "nah", "bye then", "you idiot", "well that is something", "Piss off", "here you go"];
for (let i = 0; i < 300; i++) {
  put("chat", S.chat({ id: i * 7, times: i % 5, city: "Kingston", weather: skies[i % 5], hour: i % 24, mode: ["", "criminal", "police", "anthropic", ""][(i >> 2) % 5], wanted: i % 11 === 3, scared: i % 13 === 4 }));
  const p = S.persona(i * 3, i % 2 === 1), c = { place: i % 4 ? "The Crown" : "", car: i % 3 ? "Vantor" : "", time: "10:20", weather: skies[i % 5], wanted: i % 6 === 5 }, r = S.reason(i * 3, c);
  put("persona", p.who, r.id, r.why(c), r.open(c), r.chips.join("|"));
  const said = sayings[i % sayings.length], turn = i % 4, back = S.reply(said, { reason: ["lost", "time", "bus", "tip"][i % 4], name: p.name, turn });
  put("reply", said, back.say, +back.leave, +S.farewell.test(said), +S.hostile.test(said));
}
process.stdout.write(out.join("\n") + "\n");
