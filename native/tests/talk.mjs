// Runs the original JavaScript on many sentences and prints what it makes of
// them, so the C++ port can be held against it.
//   node native/tests/talk.mjs <region> > talk.txt
import { readFileSync } from "node:fs";
const region = process.argv[2] ?? "uk", root = new URL("../../", import.meta.url), from = (f) => import(new URL(f, root));
const store = new Map([["pacific-career-v1", JSON.stringify({ region })]]);
globalThis.localStorage = { getItem: (k) => store.get(k) ?? null, setItem: (k, v) => store.set(k, v), removeItem: (k) => store.delete(k) };
globalThis.sessionStorage = { getItem: () => null, setItem() {}, removeItem() {} };
const { command, stepVoice } = await from("commands.js"), I = await from("intent.js"), C = await from("copilot.js"), S = await from("speech.js"), D = await from("directions.js"), F = await from("footpath.js");
const M = await from("minds.js"), N = await from("navigation.js"), { companion } = await from("companion.js"), { businesses, venues } = await from("career.js"), { models } = await from("models.js"), { world } = await from("world.js");
const out = ["region\t" + region], esc = (s) => String(s).replaceAll("\\", "\\\\").replaceAll("\n", "\\n").replaceAll("\t", " ");
const put = (kind, input, answer) => out.push([kind, esc(input), esc(answer)].join("\t"));
const num = (v) => (Number.isFinite(v) ? (Object.is(v, -0) ? 0 : v).toPrecision(9) : "-");
const show = (o) => (o ? [o.mode, o.side ?? "", o.destination ?? "", o.travel ?? "", o.topic ?? "", o.direction ?? "", num(o.mph), num(o.delta ?? 0), num(o.count ?? 0), num(o.degrees ?? 0), +!!o.down, +!!o.run, +!!o.building].join("|") + (o.actions || o.action ? "[" + (o.actions ?? [o.action]).map(show).join(";") + "]" : "") : "-");

// Every sentence in the original's own tests and tables, and mixtures of them.
const said = new Set();
for (const f of ["commands", "intent", "copilot", "directions", "queue", "explore", "minds"]) for (const m of readFileSync(new URL(f + ".test.js", root), "utf8").matchAll(/"((?:[^"\\\n]|\\.){2,120})"/g)) if (!/[\\{}<>]|^\.\//.test(m[1])) said.add(m[1]);
for (const f of ["commands.js", "explore.js"]) for (const m of readFileSync(new URL(f, root), "utf8").matchAll(/^\s*"([a-z' ]+)",$/gm)) said.add(m[1]);
for (const name of [...Object.keys(N.places), ...venues.map((v) => v.name), ...businesses.map((b) => b.name)]) for (const start of ["", "go to ", "take me to the ", "walk to ", "run to ", "find ", "I wanna visit ", "Hey Ara, can you drive to "]) said.add(start + name);
for (const b of businesses) said.add("work as a " + b.role), said.add("i wanna work at the " + b.name);
for (const t of ["movie theater", "bank", "coffee shop", "cafe", "jewelry store"]) said.add("I want to work at a " + t), said.add("take me to the " + t);
for (const n of [0, 5, 17, 45, 90, 100, 121, 205, 302, 303, 950]) for (const s of ["accelerate to N", "N miles per hour", "slow down to N mph", "speed up by N", "walk N steps", "turn left N degrees", "N", "cruise at about N"]) said.add(s.replace("N", n));
for (const w of ["one forty", "one hundred and forty", "a hundred", "two oh five", "one four zero", "three hundred and two", "ninety nine", "twelve"]) for (const s of ["accelerate to W", "slow down to W miles per hour", "take W steps", "W", "set my speed to W"]) said.add(s.replace("W", w));
for (const s of ["I wish it was raining", "make it look like a storm", "let it be night", "it's too dark, can't see shit", "way too bright", "no more rain please", "make it rain and take me to the pier", "I want some sunshine", "set the weather to foggy and go to the marina", "Yo bro drive left.", "more per hour", "blow down", "ouch", "get rain", "don't stop", "do not turn left", "Aura, go home!", "take me to my crib", "drive me to the beach", "go to the bank", "get me a new car", "jewelry shop, let's go", "ride to downtown", "let's get a pint at the pub", "take three thousand and five steps", "take two thousand steps", "walk back five steps", "no actually turn right", "wait scratch that, go to the marina instead", "turn left and then go to the airport and get out", "add turn right to the queue", "open the map and find the garage", "park next to that building on the right", "pull over on the left", "boost then stop", "what's next", "remove the last one"]) said.add(s);
const list = [...said], glue = [" and ", " then ", " and then ", ", ", " actually "];
for (let i = 0; i < 700; i++) said.add(list[(i * 7919) % list.length] + glue[i % 5] + list[(i * 104729 + 13) % list.length]);
for (const s of said) {
  put("command", s, show(command(s)));
  put("speech", s, S.normalizedSpeech(s) + " > " + show(S.speechOrder(s)));
  const t = S.normalizedSpeech(s), r = C.routeRequest(t);
  put("wish", s, [I.shortcut(t) ?? "", I.sky(t) ?? "", I.wishes(t).join("+"), +!!I.compound(t), r ? r.tool ?? show(r.order) : "-"].join(" / "));
}
for (const m of [0, 3.2, 44, 999.2, 1000, 12345]) put("meters", m, C.meters(m) + " " + C.duration(m / 7));
for (const mode of ["Target", "Stop", "Boost", "Drive"]) for (const v of [0, 1, 40, 88.5, 200]) { const p = stepVoice(v, { mode, mph: 55, elapsed: 0.4 }, 0.02, 30); put("pace", mode + " " + v, num(p.speed) + " " + p.action); }

// Orders one after the other. "!" means the car is still busy.
for (const talk of ["turn left then turn right/go to marina/!add stop to the queue/where are we going", "go to/marina", "walk to/the airport", "go to marina/walk there", "park/left", "park next to that building/right", "turn/left", "accelerate to/50", "50", "drive there", "go to airport/!then get out/!then turn left/go back there", "!then go to marina/!no go to the airport", "accelerate to/90 miles per hour", "stop then honk then go to garage", "go to marina/!forty five instead", "drive/!then boost/what's next", "left", "accelerate to/go to garage/12"]) {
  const c = new D.Conversation(), steps = [];
  for (const raw of talk.split("/")) {
    const o = command(raw.replace("!", ""));
    if (!o) { steps.push("?"); continue; }
    const a = c.resolve(o, raw[0] === "!");
    if (a?.mode === "Navigate") c.last = a.destination;
    steps.push(show(a) + " {" + c.queue.map(D.describe).join(", ") + "} " + show(c.question));
  }
  while (c.queue.length) steps.push(show(c.next()));
  put("talk", talk, steps.join(" / "));
}
let seed = 12345;
const dice = () => ((seed = (Math.imul(seed, 1103515245) + 12345) >>> 0), seed / 4294967296), between = (a, b) => a + (b - a) * dice();
const blocks = [];
for (let i = 0; i < 4000; i++) blocks.push({ x: between(0, 1500), z: between(-2400, 900) });
for (const [i, o] of ["turn left", "turn right", "next stop sign", "park on the left", "park on the right", "park next to that building on the right"].flatMap((s) => Array(130).fill(s)).entries()) {
  const x = between(-200, i % 9 ? 1500 : 5000), z = between(-2400, 900), k = i % 2, yaw = (Math.floor(dice() * 4) * Math.PI) / 2 + between(-0.1, 0.1), speed = between(0, 150);
  const car = { x: k ? N.snap(x) + between(-4, 4) : x, z: k ? z : N.snap(z) + between(-4, 4), yaw }, r = D.nearby(car, command(o), blocks, speed);
  put("nearby", [car.x, car.z, yaw, speed].map((v) => v.toPrecision(17)).join(" ") + " " + o, r ? [r.name, num(r.length), r.path.length, num(r.limit), num(r.goal.x), num(r.goal.z), +!!r.through].join(" ") : "-");
}
const allowed = (x, z) => { const a = ((x % 40) + 40) % 40, b = ((z % 40) + 40) % 40; return !(a > 9 && a < 33 && b > 7 && b < 31); };
for (let i = 0; i < 60; i++) {
  const w = { x: between(-60, 0) * 1, z: between(-60, 60) }, goal = { x: between(20, 160), z: between(-80, 80) };
  if (!allowed(w.x, w.z) || !allowed(goal.x, goal.z)) continue;
  const r = F.footpath(w, "there", allowed, goal);
  put("path", [w.x, w.z, goal.x, goal.z].map((v) => v.toPrecision(17)).join(" "), r ? num(Math.round(r.length)) : "-");
}

// What the model wrote, and what is left of it.
const lines = Object.values(M.minds).flatMap((m) => m.examples.map((e) => e[1])).concat(["Hey — “nice” one 😂🔥. Two! Three? Four.", "Half a sent", "Go now! <tool_call>\n<function=drive_to>\n<parameter=place>\nmarina\n</parameter>\n</function>\n</tool_call> ok", "<function=set_speed>\n<parameter=mph>\n 88 mph\n</parameter>\n</function>", "<function=drive_to><parameter=place>Nowhere</parameter></function>", "It is 1,200 m to the Marina… at 14:02. Right?", "*Bold* #1 _x_ `y`", "</think>nothing", "Take me… home"]);
const facts = ["Ask: What is your dream car?", "North Bank is looking for a Teller. The shift pays $95 and is 310 m away.", "You have $210, 2 finished shifts and 3 tickets.", "It is raining in town.", "It is 1,200 m to the Marina."];
for (const [i, l] of lines.entries()) {
  for (const name of ["nova", "officer"]) { const p = M.parse(M.minds[name], l); put("parse", name + " " + l, p.calls.map((c) => c.name + JSON.stringify(Object.entries(c.args).sort())).join(";").replaceAll(/["\[\]]/g, "") + " | " + p.say); }
  for (const f of facts) put("line", l + " @ " + f, [M.spoken(l), M.spoken(l, true), +M.grounded(l, f), M.question(f), +M.answers(l, f), +M.answers(l, f, true)].join(" | "));
}

// Ara on her own for a while, in a few situations.
for (let scene = 0; scene < 6; scene++) {
  const agent = companion(), history = [], said = [];
  let clean = 0;
  for (let t = 0; t < 900; t++) {
    const mph = scene % 2 ? 30 + ((t * 7) % 140) : 0, onFoot = scene === 2;
    clean += mph * 0.447;
    if (t === 200) history.unshift({ title: "Barista", amount: 65 });
    if (t === 300) history.unshift({ title: "Speeding", amount: -25 });
    if (t === 330) history.shift();
    if (t === 400) history.unshift({ title: "Robbery", amount: 180 });
    if (!agent.tick(1, t % 50 > 3, history, mph)) continue;
    const jobs = businesses.map((b, style) => ({ ...b, style, meters: 60 + ((style * 137 + t) % 900) })).sort((a, b) => a.meters - b.meters || a.style - b.style);
    const idea = agent.next({ hour: (17 + scene * 3 + t / 200) % 24, sky: ["Sunny", "Rain", "Fog", "Cloudy", "Storm", "Clear"][scene], onFoot, parked: !onFoot && !mph, car: models[scene], next: scene === 4 ? models[5] : undefined, driving: mph > 8, trip: scene === 3 ? "Marina" : undefined, zone: scene === 5 ? { name: "the avenues", limit: 30 } : { name: "Old Town", limit: 20 }, mph, clean, shop: jobs.find((j) => j.meters > 100 && j.meters < 160), indoors: scene === 0, cash: 40 + scene * 90, tickets: scene, job: scene === 5 ? businesses[1] : null, jobs, home: 640 + scene, jeweler: 1200, robbed: scene === 1, places: Object.fromEntries(Object.entries(N.places).map(([n, p]) => [n, Math.round(Math.hypot(p.x - t, p.z + t))])) });
    if (idea) said.push(idea.key + ": " + idea.fact + " (" + (idea.offer?.label ?? "") + ", " + (idea.offer?.go ?? idea.offer?.job?.role ?? "") + ")");
    if (t % 5 === 0 && idea) agent.retry(idea);
  }
  put("company", scene, said.join(" ~ "));
}
// Police stops and interrogations: what an answer means, what the officer makes
// of it, and what it costs in the end. Then what the court makes of the same.
const V = await from("interview.js"), { Trial, closest, plea, manner } = await from("trial.js"), { offences, docket } = await from("docket.js"), { casebook } = await from("casebook.js");
const replies = new Set(["(says nothing)", "fuck you", "I want a lawyer", "no comment", "I panicked, I'm sorry", "I'm not scared of you", "you're scared", "Sorry you’re a pig", "i lied, sorry", "why did you stop me", "are the other people okay?", "can i go", "what's your badge number", "damn", "shit happens", "holy shit i just floored it", "uh", "seventy eight", "a hundred and twenty two", "two hundred", "about 60 i guess", "yes", "no", "never", "to the Marina", "old town", "i'm a barista", "officer, i wasn't looking at the speed", "I'll kill you", "it was an accident", "i have a gun in here", "a friend's", "she pulled out", "no i didn't", "maybe twice", "sorry, my bad", "i was not thinking", "350", "What bag?", "They jumped in front of me", "thank you officer", "unscared and panic"]);
for (const m of readFileSync(new URL("interview.test.js", root), "utf8").matchAll(/"((?:[^"\\\n]|\\.){2,120})"/g)) if (!/[\\{}<>]|^\.\//.test(m[1])) replies.add(m[1]);
for (const s of replies) {
  const a = V.read(s);
  put("reply", s, ["silent", "threat", "rude", "curse", "panic", "mistake", "unsure", "truth", "sorry", "polite", "lawyer", "refuse", "asks", "yes", "no"].map((k) => +a[k]).join("") + +V.unclear(a) + " " + (V.spokenNumber(s) ?? "-") + " " + V.brief(s) + " | " + V.brief(s, 2) + " | " + ["plain", "asks", "panic", "strike1"].map((m) => +V.fits(s, m, "i was going to the gym", {}) + "" + +V.fits(s, m, "", { chased: true })).join("") + ["write_ticket", "let_go"].map((k) => +V.closes(k, s)).join(""));
}
const police = { police: true, car: true, impact: 34 }, wall = { car: false, impact: 12 }, other = { car: true, impact: 28, hurt: true };
const cases = [{ reason: "Random check" }, { reason: "Speeding", mph: 78 }, { reason: "Speeding", mph: 97, limit: 80, trip: "Marina", job: "Teller", hour: 8, record: "3 stops, 2 tickets" }, { reason: "Failing to stop", chased: true, seconds: 41, dodged: ["roadblock"] }, { reason: "Failing to stop", chased: true, seconds: 9, trip: "Old Town" }, { reason: "Long chase", chased: true, long: true, seconds: 64, dodged: ["spike_strip", "roadblock"], onFoot: true, record: "2 stops, 1 ticket" }, { reason: "Long chase", chased: true, long: true, seconds: 38 }, { reason: "Robbing North Bank", chased: true, long: true, seconds: 50, robbed: { name: "North Bank", amount: 350 } }, { reason: "Robbing Jeweler", chased: true, long: true, seconds: 50, robbed: { name: "Jeweler", amount: 1450 }, water: true }, { reason: "Crash", crash: police }, { reason: "Crash", crash: wall, hour: 20 }, { reason: "Crash", crash: other, tone: "gentle" }];
const answers = [...replies];
for (const [i, c] of cases.entries()) for (const cell of [false, true]) for (let way = 0; way < 14; way++) {
  const talk = new V.Interview({ places: ["Marina", "Old Town", "North Pier"], roles: ["Teller", "Barista"], ...c }, cell ? "cell" : "road"), log = [talk.summary, talk.open()];
  for (let n = 0; n < 40; n++) {
    const said = way < 3 ? talk.chips()[way] : answers[(way * 31 + n * 17 + i * 5) % answers.length], tone = ["", "", "panic", "mistake"][(way + n) % 4], b = talk.hear(said, tone);
    log.push([said, b.mood, b.line, b.note, b.evidence ?? "", b.next ?? "", +b.lookup, +b.again, b.ending, V.Interview.prototype.fallback.call(talk, b), [talk.strikes, talk.lies, talk.refusals, talk.insults, talk.honesty, talk.sincere].join()].join("|"));
    if (b.ending) break;
  }
  const bill = talk.verdict();
  log.push([talk.options().join(), +talk.forgives, talk.kindly, talk.charge, talk.sentence(), talk.sentence(true), talk.summons, bill.amount, bill.nights, bill.say].join("|"));
  put("stop", [i, +cell, way].join(" "), log.join(" ~ "));
}
const kinds = Object.keys(offences);
put("offences", kinds.join(), "");
for (let i = 0; i < 160; i++) {
  const charges = [0, 1, 2, 3, 4].slice(0, 1 + (i % 5)).map((n) => ({ kind: kinds[(i * 5 + n * 3) % kinds.length], times: 1 + ((i + n) % 5), detail: ["", "Station Coffee", "Speeding on High Street", "61 mph in a 40 zone"][(i + n) % 4], paid: ((i + n) % 3) * 25 })).filter((c, n, l) => l.findIndex((o) => o.kind === c.kind) === n);
  const t = new Trial({ charges, extra: { amount: (i % 3) * 30, nights: 1 + (i % 4) }, number: i }), log = [+t.minor];
  do {
    t.plead((i + t.at) % 4 === 0);
    const c = t.count;
    log.push(c.name, c.evidence, c.options.join("; "));
    if (c.plea === "guilty") continue;
    t.argue(c.options[(i + t.at) % 3]);
    log.push(...Object.values(t.exchange));
  } while (t.next());
  t.speak(["sorry", "silent", "insult"][i % 3]);
  const s = t.sentence();
  log.push(s.nights, s.amount, +s.free, s.refund ?? 0, t.remark);
  put("trial", i, log.join(" ~ "));
}
const offered = new Trial({ charges: [{ kind: "railing", times: 1 }] }).count.options;
for (const s of [...replies, "the council knew it was rusted", "banana", "I'm not guilty, your honour", "yeah guilty", "nice wig, clown", "i'm really sorry"]) put("court", s, [closest(s, offered) ?? "", plea(s) ?? "", manner(s)].join(" | "));
// The record they keep.
const titles = ["Speeding fine", "Careless driving", "Hitting a police car", "Leaving the scene", "Failure to stop", "Criminal damage, railing", "Robbery", "Burglary", "Evading police", "Shooting at officers", "Failure to appear", "Disrespecting an officer", "Lying to an officer", "Extra ticket", "Something else", "Red light", "Ran a red light", "Ignored a stop sign", "Wrong side of the road"];
{
  const book = {}, d = docket(book, () => {}), log = [];
  for (let i = 0; i < 40; i++) {
    i % 7 === 6 ? d.drop("speeding", 10) : d.add(titles[(i * 5) % titles.length], i % 3 ? "detail " + i : "", (i % 4) * 5);
    log.push([d.weight, d.count, +d.enough, d.charges.map((c) => c.kind + c.times + (c.detail ?? "") + (c.paid ?? 0)).join()].join("|"));
  }
  put("record", 0, log.join(" ~ "));
  const c = casebook({ getItem: () => null, setItem() {} }), t = ["spike_strip", "roadblock", "pit_maneuver", "box_in"], steps = [];
  for (let i = 0; i < 24; i++) {
    c.note(t[(i * i) % 4], i % 3 === 0);
    c.book.stops = i >> 1, c.book.busts = i % 3, c.book.escapes = i % 4, c.book.crashes = i % 5 === 4 ? 2 : 0;
    steps.push([c.sensible(t).join(), c.best(t), c.results(t), c.history(i % 4)].join("|"));
  }
  put("record", 1, steps.join(" ~ "));
}
console.log(out.join("\n"));
