import test from "node:test";
import assert from "node:assert/strict";
import { Events, REST, Supplies, clock, crates, headline, pace, survey } from "./events.js";
import { road } from "./navigation.js";

const shelf = () => {
  const map = new Map();
  return { getItem: (k) => map.get(k) ?? null, setItem: (k, v) => map.set(k, v) };
};
const modes = ["civilian", "criminal", "police", "anthropic"];
const node = (e, event) => e.nodes.find((n) => n.name === event.where);
// Stands at every stop in turn for as long as it takes.
function visit(e, extra = {}) {
  const { run } = e;
  for (let i = 0; i < 4000 && run.stage !== "over"; i++) {
    const g = run.gates[run.gate] ?? { x: 0, z: 0 };
    e.update(0.05, { x: g.x, z: g.z, yaw: 0, v: 0, driving: true, ...extra });
  }
}
// Drives the course at a share of what the car can do.
function race(e, share) {
  const { run } = e;
  let s = run.grid.s,
    v = 0;
  for (let i = 0; i < 30000 && run.stage !== "over"; i++) {
    const { road: r } = run,
      n = r.pts.length,
      at = Math.floor((s + run.origin) / r.step) + 1,
      goal = run.plan[r.loop ? ((at % n) + n) % n : Math.min(n - 1, at)] * share;
    if (run.stage === "run") {
      v = v < goal ? Math.min(goal, v + (run.perf.go * share) / 60) : Math.max(goal, v - run.perf.stop / 60);
      s += v / 60;
    }
    const p = r.pick(Math.round((s + run.origin) / r.step)),
      me = { x: p.x, z: p.z, yaw: p.yaw, v, driving: true };
    e.sense(me);
    e.update(1 / 60, me);
  }
  return run;
}

test("every life has something of its own to do at every new place", () => {
  const lists = modes.map((mode) => new Events({ mode }));
  for (const e of lists) {
    assert.ok(e.nodes.length >= 11, e.mode + " has " + e.nodes.length + " places");
    for (const n of e.nodes) assert.ok(Number.isFinite(n.x + n.z), n.name + " is on the map");
    assert.equal(new Set(e.list.map((x) => x.id)).size, e.list.length);
  }
  for (const n of lists[0].nodes.filter((x) => x.list[0].kind !== "strike" && x.list[0].kind !== "ride")) {
    const titles = lists.map((e) => e.list.find((x) => x.where === n.name).title);
    assert.ok(new Set(titles).size >= 2, n.name + " differs between lives: " + titles);
  }
  assert.equal(new Events({ mode: "chase" }).list.length, 0);
});
test("every stop, gate and crate can be reached by car", () => {
  for (const mode of modes) {
    const e = new Events({ mode });
    for (const event of e.list) {
      const run = e.begin(event, { ...node(e, event), yaw: 0 });
      for (const g of run.gates) assert.ok(road(g.x, g.z), event.id + " stop at " + g.x + "," + g.z);
      for (const p of run.props) assert.ok(road(p.x, p.z), event.id + " prop at " + p.x + "," + p.z);
      if (run.targets) assert.ok(run.targets[0] < run.targets[1] && run.targets[1] < run.targets[2], event.id);
      if (run.left && run.targets) assert.ok(run.left > run.targets[2]);
      assert.equal(typeof headline(run), "string");
      e.quit();
    }
  }
  assert.equal(crates.length, 20);
});
test("the same start gives the same race, and driving better places higher", () => {
  const e = new Events({ mode: "civilian", storage: shelf() }),
    event = e.list.find((x) => x.id === "track-race");
  const place = (share) => (e.begin(event, { x: 0, z: 0, yaw: 0 }), race(e, share).result.place);
  const fast = place(0.95),
    middle = place(0.82),
    slow = place(0.6);
  assert.equal(fast, 1);
  assert.ok(middle > fast && middle < slow, [fast, middle, slow].join());
  assert.equal(slow, 6);
  assert.equal(place(0.82), middle);
});
test("a slow car has targets it can meet", () => {
  for (const top of [90, 150, 302]) {
    const e = new Events({ mode: "civilian", car: () => ({ top, go: 0.9, grip: 0.8, stop: 0.9 }) });
    for (const id of ["track-lap", "track-race", "street"]) {
      e.begin(e.list.find((x) => x.id === id), { x: 0, z: 0, yaw: 0 });
      assert.equal(race(e, 0.95).result.medal, "gold", id + " at " + top);
    }
  }
});
test("rivals never drive through each other or through a parked player", () => {
  const e = new Events({ mode: "civilian" });
  const run = e.begin(e.list.find((x) => x.id === "track-race"), { x: 0, z: 0, yaw: 0 }),
    p = run.road.pick(Math.round((run.origin + 160) / run.road.step)),
    me = { x: p.x, z: p.z, yaw: p.yaw, v: 0, driving: true };
  run.s = 160;
  for (let i = 0; i < 60 * 40; i++) {
    e.sense(me);
    e.update(1 / 60, me);
    for (const a of run.rivals) {
      for (const b of run.rivals) if (a.id < b.id) assert.ok(Math.abs(a.s - b.s) > 4.9 || Math.abs(a.lane - b.lane) > 2, a.name + " and " + b.name);
      if (Math.abs(a.s - run.s) < 4.8) assert.ok(Math.abs(a.lane - run.lane) > 2, a.name + " and the player");
    }
  }
  assert.ok(run.rivals.every((r) => r.s > 300), "everybody got past");
});
test("pushing a rival never brings them to a stop", () => {
  const e = new Events({ mode: "civilian" });
  const run = e.begin(e.list.find((x) => x.id === "track-race"), { x: 0, z: 0, yaw: 0 });
  run.stage = "run";
  const r = run.rivals[0];
  for (let i = 0; i < 1200; i++) {
    e.bump(r, 4);
    e.drive(r, run, 1 / 60);
  }
  assert.ok(r.speed > 8);
});
test("deliveries pay a full medal once and less after that", () => {
  const storage = shelf(),
    e = new Events({ mode: "civilian", storage }),
    event = e.list.find((x) => x.id === "food");
  e.begin(event, { ...node(e, event), yaw: 0 });
  visit(e);
  const first = e.run.result;
  assert.equal(first.medal, "gold");
  assert.equal(first.pay, event.pay[0]);
  e.begin(event, { ...node(e, event), yaw: 0 });
  visit(e);
  assert.ok(e.run.result.pay > 0 && e.run.result.pay < first.pay);
  const again = new Events({ mode: "civilian", storage });
  assert.equal(again.best.food.medal, "gold");
  assert.equal(again.best.food.runs, 2);
  assert.equal(again.medals.gold, 1);
});
test("running out of time ends a delivery, and an arrest ends anything", () => {
  const e = new Events({ mode: "civilian" }),
    event = e.list.find((x) => x.id === "food");
  const run = e.begin(event, { ...node(e, event), yaw: 0 });
  for (let i = 0; i < 2000 && run.stage !== "over"; i++) e.update(0.5, { x: 0, z: 0, yaw: 0, v: 5, driving: true });
  assert.equal(run.result.reason, "Out of time");
  assert.equal(run.result.pay, 0);
  const next = e.begin(event, { ...node(e, event), yaw: 0 });
  e.update(0.1, { x: 0, z: 0, yaw: 0, v: 5, driving: true, busted: true });
  assert.equal(next.result.reason, "Arrested");
});
test("a rough taxi ride costs the medal, not the fare", () => {
  const e = new Events({ mode: "civilian" }),
    event = e.list.find((x) => x.id === "taxi");
  e.begin(event, { ...node(e, event), yaw: 0 });
  e.bump(null, 8);
  visit(e);
  assert.equal(e.run.result.medal, "silver");
  assert.ok(e.run.result.pay > 0);
});
test("night cargo brings the police, and nobody unloads in front of them", () => {
  const heard = [],
    e = new Events({ mode: "criminal", emit: (name) => heard.push(name) }),
    event = e.list.find((x) => x.id === "cargo");
  const run = e.begin(event, { ...node(e, event), yaw: 0 });
  const stop = (chased) => {
    for (let i = 0; i < 60; i++) e.update(0.05, { ...run.gates[run.gate], yaw: 0, v: 0, driving: true, chased });
  };
  stop(false);
  assert.ok(heard.includes("tipoff"));
  const at = run.gate;
  stop(true);
  assert.equal(run.gate, at);
  assert.equal(headline(run), "Lose the police first");
  stop(false);
  assert.ok(run.stage === "over" || run.gate > at);
});
test("a car stolen to order has to be the right kind", () => {
  const e = new Events({ mode: "criminal" }),
    event = e.list.find((x) => x.id === "order");
  const run = e.begin(event, { ...node(e, event), yaw: 0 }),
    me = { x: 120, z: 240, yaw: 0, v: 0, driving: true };
  e.update(0.1, { ...me, stolen: "nothing like it" });
  assert.equal(run.stage, "find");
  e.update(0.1, { ...me, stolen: run.wants });
  assert.equal(run.stage, "run");
  assert.equal(run.targets.length, 3);
  visit(e, { stolen: run.wants });
  assert.equal(run.result.medal, "gold");
  const wanted = run.wants;
  e.begin(event, { ...node(e, event), yaw: 0 });
  assert.notEqual(e.run.wants, wanted);
});
test("the strongman scores what the light shows", () => {
  const e = new Events({ mode: "civilian" }),
    event = e.list.find((x) => x.id === "strike"),
    run = e.begin(event, { x: 0, z: 0, yaw: 0 });
  assert.equal(e.swing(), null, "not before the light moves");
  for (let k = 0; k < 3; k++) {
    // The top comes 1.65 seconds after it starts over.
    for (let i = 0; i < 165; i++) e.update(0.01, {});
    assert.ok(e.swing() > 0.99);
  }
  assert.equal(run.result.medal, "gold");
  assert.equal(run.score, 100);
});
test("a race clears the streets and everything else leaves them alone", () => {
  const e = new Events({ mode: "civilian" });
  for (const event of e.list) {
    e.begin(event, { ...node(e, event), yaw: 0 });
    assert.equal(e.closed, ["race", "trial"].includes(event.kind));
    e.quit();
    assert.equal(e.closed, false);
  }
});
test("City Chase gets five places that help, each with a rest after", () => {
  const got = [],
    s = new Supplies((x) => got.push(x.effect));
  assert.equal(s.list.length, 5);
  for (const at of s.list) {
    s.update(0.1, at);
    s.update(0.1, at);
  }
  assert.deepEqual(got.sort(), ["boost", "heat", "lose", "repair", "stun"]);
  s.update(REST, { x: 1e6, z: 0 });
  s.update(0.1, s.list[0]);
  assert.equal(got.length, 6);
  s.update(REST, { x: 1e6, z: 0 });
  s.update(0.1, s.list[1], false);
  assert.equal(got.length, 6);
});
test("the pace of a bend is slower than of a straight", () => {
  const bent = survey({ length: 200, at: (s) => (s < 100 ? { x: 0, z: -s } : { x: s - 100, z: -100 }) }),
    { v, time } = pace(bent);
  assert.ok(Math.min(...v.slice(20, 30)) < v[10]);
  assert.ok(time > 4);
  assert.equal(clock(83.46), "1:23.4");
});
