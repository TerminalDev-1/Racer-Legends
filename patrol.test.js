import test from "node:test";
import assert from "node:assert/strict";
import { Patrol, local, relative } from "./patrol.js";
import { economy } from "./career.js";
import { Walker } from "./explore.js";
import { distance, limitAt } from "./navigation.js";

// Drive straight up the avenue. `steer` may move the car sideways.
function drive(patrol, car, seconds, mph, options = {}) {
  const { log = [], steer, walker = null, indoors } = options;
  const dt = 1 / 30;
  for (let t = 0; t < seconds; t += dt) {
    const v = typeof mph === "function" ? mph(t) : mph;
    car.z -= v * 0.44704 * dt;
    steer?.(car, dt);
    const event = patrol.update(dt, car, v, walker, indoors);
    if (event) log.push(event);
    for (const u of [...patrol.cruisers, ...patrol.agents])
      assert.ok(Number.isFinite(u.x + u.z + u.yaw), "position");
  }
  return log;
}
const setup = (options) => {
  const ledger = economy(),
    heard = [];
  const patrol = new Patrol(ledger, {
    limit: () => 55,
    patience: 1.25,
    emit: (name) => heard.push(name),
    ...options,
  });
  return { ledger, patrol, heard, car: { x: 122, z: 340, yaw: 0 } };
};
const memory = () => {
  const data = {};
  return { getItem: (k) => data[k] ?? null, setItem: (k, v) => (data[k] = v) };
};
const stopping = (t) => (t < 3 ? 70 : 0);

test("speeding is always fined and always brings the police", () => {
  for (let i = 0; i < 40; i++) {
    const { ledger, patrol, car } = setup();
    drive(patrol, car, 2.5, 70);
    assert.equal(ledger.state.cash, 95);
    assert.equal(patrol.phase, "stop");
  }
  const legal = setup();
  drive(legal.patrol, legal.car, 20, 54);
  assert.equal(legal.ledger.state.tickets, 0);
});
test("staying over the limit keeps costing money", () => {
  const { ledger, patrol, car } = setup();
  drive(patrol, car, 45, 100);
  assert.ok(ledger.state.tickets >= 3);
});
test("an officer gets out, walks to the window and leaves again", () => {
  const { ledger, patrol, car, heard } = setup();
  drive(patrol, car, 20, stopping);
  assert.equal(patrol.scene.stage, "talk");
  const at = relative(car, patrol.officers[0]);
  assert.ok(at.right > 1.2 && at.right < 2 && Math.abs(at.ahead) < 0.8);
  // The cruiser is parked behind, not inside the player's car.
  assert.ok(relative(car, patrol.unit).ahead < -5);
  assert.ok(heard.includes("door") && heard.includes("talk"));
  assert.match(patrol.decide("give_warning"), /Warning/);
  assert.equal(ledger.state.cash, 95);
  assert.equal(patrol.unit, null);
  assert.equal(patrol.agents.length, 1);
  drive(patrol, car, 30, 0);
  assert.equal(patrol.agents.length, 0);
  assert.equal(patrol.cruisers.length, 0);
});
test("an extra ticket costs money, and only counts at the window", () => {
  const { ledger, patrol, car } = setup();
  drive(patrol, car, 2, 70);
  assert.equal(patrol.decide("write_ticket"), undefined);
  drive(patrol, car, 20, 0);
  patrol.decide("write_ticket", "Disrespecting an officer");
  assert.equal(ledger.state.cash, 65);
});
test("refusing to stop starts a two-car pursuit that ends in an arrest", () => {
  const { patrol, car } = setup();
  drive(patrol, car, 13, 70);
  assert.equal(patrol.phase, "chase");
  assert.equal(patrol.units.length, 2);
  const caught = drive(patrol, car, 25, 0);
  assert.ok(caught.some((m) => m.startsWith("Busted")));
  assert.equal(patrol.scene.stage, "talk");
  assert.equal(patrol.officers.length, 2);
});
test("driving off from the window restarts the chase", () => {
  const { patrol, car } = setup();
  drive(patrol, car, 20, stopping);
  const log = drive(patrol, car, 12, 40);
  assert.ok(log.some((m) => m.startsWith("Fleeing")));
  assert.equal(patrol.phase, "chase");
  assert.equal(patrol.officers.length, 0);
});
test("a spike strip bursts tyres in its lane and misses in another", () => {
  for (const dodge of [false, true]) {
    const { patrol, car, heard } = setup();
    drive(patrol, car, 12, 70);
    assert.equal(patrol.phase, "chase");
    patrol.launch("spike_strip");
    const steer = (c) => (c.x = Math.max(116, c.x - 0.1));
    drive(patrol, car, 9, 70, { steer: dodge ? steer : undefined });
    assert.equal(heard.includes("flat"), !dodge);
    assert.deepEqual(patrol.cases.book.tactics.spike_strip, [1, dodge ? 0 : 1]);
  }
});
test("ramming and boxing in are done by a cruiser that is there", () => {
  const a = setup();
  drive(a.patrol, a.car, 13, 60);
  a.patrol.launch("pit_maneuver");
  drive(a.patrol, a.car, 5, 60);
  assert.ok(a.heard.includes("pit"));

  const b = setup();
  drive(b.patrol, b.car, 13, 60);
  b.patrol.launch("box_in");
  let front = -Infinity;
  drive(b.patrol, b.car, 7, 40, {
    steer: (c) =>
      (front = Math.max(front, relative(c, b.patrol.unit).ahead)),
  });
  assert.ok(front > 5, "got in front, " + front);
});
test("dispatch drops what fails on this driver and repeats what works", () => {
  const storage = memory();
  const { patrol } = setup({ storage });
  patrol.cases.note("spike_strip", false);
  patrol.cases.note("spike_strip", false);
  patrol.cases.note("roadblock", true);
  const { cases } = setup({ storage }).patrol;
  assert.deepEqual(cases.sensible(["spike_strip", "roadblock"]), ["roadblock"]);
  assert.deepEqual(cases.sensible(["spike_strip"]), ["spike_strip"]);
  assert.equal(cases.best(["pit_maneuver", "roadblock"]), "roadblock");
  assert.equal(
    cases.results(["spike_strip", "box_in"]),
    "spike_strip 0 of 2 worked, box_in never used",
  );
});
test("a broken dispatcher never stalls the chase", async () => {
  const { patrol, car } = setup({
    choose: () => Promise.reject(Error("offline")),
  });
  drive(patrol, car, 15.5, 70);
  await new Promise((r) => setTimeout(r));
  assert.ok(patrol.plan);
});
test("bailing out leads to a foot chase, and hiding ends it", () => {
  const { patrol, car, heard } = setup();
  drive(patrol, car, 12, 70);
  const walker = { ...local(car, -2.6, 0), yaw: 0, remaining: Infinity };
  const log = drive(patrol, car, 25, 0, {
    walker,
    steer: (_, dt) => (walker.z -= 1.2 * dt),
  });
  assert.ok(heard.includes("foot"));
  assert.ok(log.some((m) => m.startsWith("Busted")));

  const b = setup();
  drive(b.patrol, b.car, 12, 70);
  const inside = { ...local(b.car, 12, 0), yaw: 0 };
  const lost = drive(b.patrol, b.car, 30, 0, { walker: inside, indoors: true });
  assert.ok(lost.some((m) => m.startsWith("Police lost you")));
});
test("nobody at or under the limit is ever stopped or fined", () => {
  for (const mph of [40, 54.6, 55, 55.4]) {
    const { ledger, patrol, car } = setup();
    for (let t = 0; t < 1200; t += 60) {
      drive(patrol, car, 60, mph);
      assert.equal(patrol.phase, "clear", mph + " mph");
    }
    assert.equal(ledger.state.tickets, 0);
  }
});
test("there are four seconds to notice, and more where the limit drops", () => {
  const fined = (limit, mph, options) => {
    const { ledger, patrol, car } = setup({ limit, patience: undefined, ...options });
    for (let t = 0; t < 20; t += 0.1) {
      drive(patrol, car, 0.1, typeof mph === "function" ? mph(t) : mph);
      if (ledger.state.tickets) return t;
    }
  };
  const steady = fined(() => 80, 95);
  assert.ok(steady > 3.8 && steady < 4.4, "after " + steady);
  // From 120 into a 60 zone at z = 250, keeping the old speed or braking.
  const drop = (car) => (car.z > 250 ? 120 : 60);
  assert.ok(fined(drop, 118) > 9);
  assert.equal(fined(drop, (t) => Math.max(58, 118 - Math.max(0, t - 3) * 10)), undefined);
});
test("the whole map has a limit, the same for signs, police and dashboard", () => {
  assert.equal(limitAt({ x: -2, z: -900, yaw: 0 }), 40);
  assert.equal(limitAt({ x: 122, z: 60, yaw: 0 }), 30);
  assert.equal(limitAt({ x: 122, z: -1500, yaw: Math.PI }), 50);
  assert.equal(limitAt({ x: 180, z: 2, yaw: Math.PI / 2 }), 30);
  assert.equal(limitAt({ x: 360, z: -360, yaw: 0 }), 20);
  assert.equal(limitAt({ x: 600, z: 120, yaw: 0 }), 20);
  // At a junction the direction of travel decides.
  assert.equal(limitAt({ x: 120, z: 0, yaw: 0 }), 30);
  assert.equal(limitAt({ x: 120, z: 0, yaw: Math.PI / 2 }), 30);
});
test("an officer can take an honest mistake's fine back", () => {
  const { ledger, patrol, car } = setup();
  drive(patrol, car, 20, stopping);
  assert.equal(ledger.state.cash, 95);
  assert.match(patrol.decide("give_warning", undefined, true), /Fine cancelled/);
  assert.equal(ledger.state.cash, 120);
  assert.equal(ledger.state.tickets, 0);
  assert.equal(ledger.state.history.length, 0);
});
test("a fast enough car can lose the police", () => {
  const { patrol, car, ledger } = setup();
  const log = drive(patrol, car, 22, 240);
  assert.ok(log.some((m) => m.startsWith("Police lost you")));
  assert.equal(patrol.cases.book.escapes, 1);
  assert.ok(ledger.state.history.every((h) => h.title !== "Failure to stop"));
});
test("a roadblock clears the road again after the arrest", () => {
  const { patrol, car } = setup();
  drive(patrol, car, 12, 70);
  patrol.launch("roadblock");
  const { at } = patrol.plan;
  assert.equal(patrol.props.length, 2);
  // Brake to a stop right in front of it.
  let mph = 70;
  while (relative(at, car).ahead < -5) {
    mph = Math.max(8, Math.min(70, -relative(at, car).ahead * 1.6));
    drive(patrol, car, 1 / 31, mph);
  }
  drive(patrol, car, 15, 0);
  assert.deepEqual(patrol.cases.book.tactics.roadblock, [1, 1]);
  assert.equal(patrol.scene?.stage, "talk");
  patrol.decide("give_warning");
  let closest = Infinity;
  drive(patrol, car, 40, 0, {
    steer: () => {
      for (const { unit } of patrol.leaving)
        if (unit.turn !== undefined)
          closest = Math.min(closest, Math.hypot(unit.x - car.x, unit.z - car.z));
    },
  });
  assert.equal(patrol.cruisers.length, 0);
  assert.ok(closest > 2.2, "too close: " + closest);
});
test("no cruiser ever jumps, whatever the chase does", () => {
  for (const tactic of ["box_in", "pit_maneuver", "roadblock", "spike_strip"]) {
    const { patrol, car } = setup();
    drive(patrol, car, 12, 60);
    patrol.launch(tactic);
    const seen = new Map();
    const steer = () => {
      for (const u of patrol.cruisers) {
        const old = seen.get(u);
        if (old) {
          const jump = Math.hypot(u.x - old.x, u.z - old.z);
          assert.ok(jump < 3.2, tactic + " jumped " + jump.toFixed(1) + " m");
        }
        seen.set(u, { x: u.x, z: u.z });
      }
    };
    // Slow down, get held, then take off again.
    drive(patrol, car, 3, 45, { steer });
    drive(patrol, car, 2, 0, { steer });
    drive(patrol, car, 12, (t) => Math.min(60, t * 12), { steer });
  }
});

// Get stopped, then arrested, and play the walk to the cruiser.
function custody(car, patrol, heard, walker, nights = 1, jailed = () => {}) {
  const dt = 1 / 30,
    seen = [];
  let cell;
  for (let t = 0; t < 180 && patrol.scene; t += dt) {
    const before = { x: walker.x, z: walker.z };
    const event = patrol.update(dt, car, 0, walker);
    for (const key of ["x", "z", "yaw", "offset", "progress", "steps"])
      assert.ok(Number.isFinite(walker[key]), key);
    assert.ok(Math.hypot(walker.x - before.x, walker.z - before.z) < 0.2, "no jumps");
    if (event) seen.push(event);
    if (patrol.custody && seen.at(-1) !== patrol.custody) seen.push(patrol.custody);
    if (patrol.custody === "cell" && !cell) {
      cell = true;
      patrol.discharge(55, nights);
    }
    if (patrol.custody === "jail") jailed(patrol);
  }
  return seen;
}
test("an arrest runs from the cuffs to the cell and back to the street", () => {
  const { ledger, patrol, car, heard } = setup();
  drive(patrol, car, 20, stopping);
  patrol.arrest("strikes");
  const walker = new Walker(car.x - 2.6, car.z, 0);
  const cash = ledger.state.cash;
  const seen = custody(car, patrol, heard, walker);
  assert.deepEqual(seen.slice(0, 5), ["cuff", "escort", "ride", "cell", "booked"]);
  assert.deepEqual(seen.slice(5, 7), ["jail", "free"]);
  assert.match(seen.at(-1), /^Sentence served · −£55/);
  assert.equal(walker.pose, "cuffed");
  for (const cue of ["arrest", "cuffs", "ride", "cell", "verdict", "jail", "unlock", "free"])
    assert.equal(heard.filter((h) => h === cue).length, 1, cue);
  assert.equal(ledger.state.cash, Math.max(0, cash - 55));
  assert.equal(patrol.phase, "clear");
  assert.equal(patrol.officers.length, 0);
  // Nobody is stopped again the moment they are let go.
  assert.equal(drive(patrol, car, 10, 0).length, 0);
});
function jail(nights, jailed) {
  const { ledger, patrol, car, heard } = setup();
  drive(patrol, car, 20, stopping);
  patrol.arrest("strikes");
  let seconds = 0;
  const seen = custody(car, patrol, heard, new Walker(car.x - 2.6, car.z, 0), nights, (p) => {
    seconds += 1 / 30;
    jailed?.(p, seconds);
  });
  return { ledger, patrol, seconds, end: seen.at(-1) };
}
test("every night in the cell lasts as long as it should", () => {
  const one = jail(1),
    three = jail(3);
  assert.ok(Math.abs(one.seconds - 24) < 1, one.seconds + " s");
  assert.ok(Math.abs(three.seconds - 120) < 1, three.seconds + " s");
  assert.match(three.end, /^Sentence served/);
});
test("sleeping skips to the next morning and nothing further", () => {
  const mornings = [];
  const { seconds, end } = jail(3, (patrol, t) => {
    if (Math.abs((t % 2) - 1) > 1 / 60) return;
    patrol.sleepIn();
    mornings.push([Math.round(patrol.jailHour), patrol.served]);
  });
  assert.deepEqual(mornings.slice(0, 3), [[8, 1], [8, 2], [8, 3]]);
  assert.ok(seconds < 8);
  assert.match(end, /^Sentence served/);
});
test("bail costs $60 for each night left and needs the money", () => {
  let refused;
  const broke = jail(1, (patrol) => {
    patrol.ledger.state.cash = 59;
    refused = patrol.postBail();
  });
  assert.equal(refused, false);
  assert.match(broke.end, /^Sentence served/);
  const { ledger, end, seconds } = jail(2, (patrol) => {
    if (patrol.custody !== "jail") return;
    patrol.ledger.state.cash = 500;
    assert.equal(patrol.bail, 120);
    assert.ok(patrol.postBail());
  });
  assert.ok(seconds < 1);
  assert.match(end, /^Out on bail/);
  assert.equal(ledger.state.cash, 500 - 120 - 55);
});
const shop = { avenue: 120, side: -1, style: 8, x: 137, z: 340 };
test("a robbery brings two cruisers and ends in an arrest", () => {
  const { patrol, car, heard } = setup();
  drive(patrol, car, 2, 0);
  patrol.raid({ name: "Crown Jewelers", amount: 1400, shop });
  assert.equal(patrol.phase, "chase");
  assert.equal(patrol.cruisers.length, 2);
  const log = drive(patrol, car, 40, 0);
  assert.ok(log.some((e) => /^Busted/.test(e)));
  assert.ok(heard.includes("bust"));
  assert.ok(patrol.facts.long);
  assert.equal(patrol.facts.robbed.amount, 1400);
});
test("hiding in the shop that was just robbed does not shake them off", () => {
  const { patrol, car, heard } = setup();
  drive(patrol, car, 2, 0);
  const walker = new Walker(shop.x, shop.z, 0);
  patrol.raid({ name: "Crown Jewelers", amount: 350, shop }, walker);
  drive(patrol, car, 45, 0, { walker, indoors: "robbery" });
  assert.ok(heard.includes("storm"));
  assert.ok(!heard.includes("lost"));
});
test("nobody can drive or walk out of handcuffs", () => {
  const { patrol, car } = setup();
  drive(patrol, car, 20, stopping);
  patrol.arrest("strikes");
  patrol.arrest("strikes");
  const walker = new Walker(car.x - 2.6, car.z, 0);
  for (let i = 0; i < 30; i++) patrol.update(1 / 30, car, 0, walker);
  walker.x += 40;
  patrol.update(1 / 30, car, 60, walker);
  assert.ok(patrol.custody);
});
test("the interview knows what the driver did", () => {
  const { patrol, car } = setup();
  drive(patrol, car, 20, stopping);
  assert.equal(patrol.facts.chased, false);
  assert.ok(patrol.facts.mph >= 60);
  const runner = setup();
  drive(runner.patrol, runner.car, 40, 70);
  assert.ok(runner.patrol.facts.chased && runner.patrol.facts.seconds > 5);
});
test("a cruiser never parks inside the player's car", () => {
  // Stopped before having driven anywhere.
  const { patrol, car } = setup();
  patrol.update(1 / 30, car, 0);
  patrol.start("Random check");
  drive(patrol, car, 12, 0);
  assert.ok(relative(car, patrol.unit).ahead < -5);
  // And backing up towards the police pushes them back too.
  const other = setup();
  drive(other.patrol, other.car, 8, (t) => (t < 3 ? 70 : 8));
  drive(other.patrol, other.car, 0.6, 0);
  for (let i = 0; i < 90; i++) {
    other.car.z += 0.08;
    other.patrol.update(1 / 30, other.car, 5);
    assert.ok(distance(other.car, other.patrol.unit) > 4.8, "touching at " + i);
  }
});

import { patrolNearby } from "./traffic.js";
import { Heist } from "./heist.js";

test("a legacy career and police record survive a save and recognise a new offence only in range", () => {
  const storage=memory();
  const original={cash:783,shifts:5,tickets:1,jacket:3,job:4,region:"uk",flight:{from:"uk",to:"pk"},history:[{title:"Salary",amount:100}]};
  storage.setItem("pacific-career-v1",JSON.stringify(original));
  storage.setItem("pacific-police-v1",JSON.stringify({stops:1,escapes:1,busts:0,tactics:{roadblock:[3,1]}}));
  const car={x:120,z:180,yaw:0};
  const unit={police:true,x:178,z:180};
  const patrol=new Patrol(economy(storage),{storage,nearby:p=>patrolNearby([unit],p)});
  patrol.update(.1,car,29);
  patrol.update(.1,car,36);
  assert.equal(patrol.phase,"clear");
  unit.x=177;
  patrol.update(.1,car,36);
  assert.equal(patrol.phase,"chase");
  assert.equal(patrol.units.length,2);
  patrol.escape();
  patrol.update(.1,car,36);
  assert.equal(patrol.phase,"clear");
  patrol.update(.1,car,28);
  patrol.update(.1,car,36);
  assert.equal(patrol.phase,"chase");
  assert.deepEqual(economy(storage).state,original);
  const restored=new Patrol(economy(storage),{storage});
  assert.equal(restored.cases.book.escapes,2);
  assert.deepEqual(restored.cases.book.tactics.roadblock,[3,1]);
});
test("the first alarm uses normal dispatch, a recognised repeat can dispatch once immediately",()=>{
  const storage=memory();
  const first=setup({storage});
  assert.equal(first.patrol.alarm(),false);
  const {patrol,car}=setup({storage,nearby:()=>true});
  patrol.update(.1,car,0);
  const shop={style:0,avenue:120,side:1,z:330,x:104};
  let calls=0;
  const heist=new Heist((name,data)=>{
    if(name==="alarm")heist.repeat=patrol.alarm();
    if(name==="raid"){
      calls++;
      patrol.raid(data,shop,data.recognized);
    }
  });
  heist.register(shop);
  heist.update(3);
  assert.ok(heist.repeat);
  assert.equal(heist.response,75);
  heist.dispatch(true);
  heist.update(61);
  assert.equal(calls,1);
  assert.equal(patrol.phase,"chase");
  assert.equal(patrol.units.length,2);
  assert.ok(distance(patrol.unit,car)<58);
  assert.equal(patrol.cases.book.alarms,2);
});

test("the walk to the cruiser goes around every car and ends at its rear door", () => {
  const { patrol, car } = setup();
  drive(patrol, car, 20, stopping);
  patrol.arrest("strikes");
  const walker = new Walker(car.x + 2.6, car.z, 0);
  let load = 0;
  for (let t = 0; t < 40 && patrol.custody !== "ride"; t += 1 / 30) {
    patrol.update(1 / 30, car, 0, walker);
    if (patrol.scene.load) {
      load = Math.max(load, patrol.scene.car.door?.open ?? 0);
      continue;
    }
    for (const person of [walker, ...patrol.officers])
      for (const c of [car, ...patrol.cruisers]) {
        const { right, ahead } = relative(c, person);
        assert.ok(Math.abs(right) > 1.05 || Math.abs(ahead) > 2.38, "walked through a car");
      }
  }
  assert.equal(patrol.custody, "ride");
  assert.ok(load > 0.95, "the door opened");
  assert.ok(walker.hidden && distance(walker, patrol.scene.car) < 1);
  assert.equal(patrol.scene.car.door, undefined);
});
test("a crash is always fined and always followed up", () => {
  const { ledger, patrol, car, heard } = setup();
  drive(patrol, car, 2, 40);
  const other = { x: car.x, z: car.z - 5, yaw: 0 };
  const event = patrol.collision({ other, mph: 40, closing: 12, at: { x: car.x, z: car.z } });
  assert.match(event, /^Collision at 27 mph · −.40 · Stay at the scene$/);
  assert.equal(ledger.state.cash, 80);
  assert.ok(heard.includes("collision") && patrol.wreck.car);
  // The second bump of the same crash is the same crash.
  patrol.collision({ other, mph: 5, closing: 6, at: { x: car.x, z: car.z } });
  assert.equal(ledger.state.cash, 80);
  drive(patrol, car, 25, 0);
  assert.equal(patrol.scene.stage, "talk");
  assert.equal(patrol.facts.crash.impact, 27);
  assert.equal(patrol.facts.mph, 0);
  patrol.decide("give_warning");
  assert.equal(patrol.wreck, null);
  assert.equal(patrol.cases.book.crashes, 1);
});
test("driving away from a crash starts a pursuit", () => {
  const { ledger, patrol, car, heard } = setup();
  drive(patrol, car, 2, 40);
  patrol.collision({ other: { police: true }, mph: 40, closing: 12, at: { x: car.x, z: car.z } });
  assert.equal(ledger.state.cash, 40);
  const log = drive(patrol, car, 8, 40);
  assert.equal(patrol.phase, "chase");
  assert.equal(patrol.detail, "Leaving the scene of a crash");
  assert.ok(log.some((e) => /Left the scene/.test(e)) && heard.includes("leaving"));
});

test("a mask is recognised by the first police car it passes, and chased further", () => {
  const { patrol, car, ledger, heard } = setup({ wanted: true, sighted: (me) => (me.z < 300 && me.z > 290 ? { x: 117, z: me.z + 4, yaw: Math.PI, speed: 8 } : null) });
  assert.ok(patrol.cooldown > 10); // a head start
  patrol.cooldown = 0;
  const log = drive(patrol, car, 3, 40);
  assert.deepEqual(log, ["Recognised by a police car · Run"]);
  assert.equal(patrol.phase, "chase");
  assert.equal(patrol.units.length, 3);
  assert.equal(heard.filter((n) => n === "chase").length, 1);
  assert.equal(ledger.state.cash, 120);
  // 200 m would be enough for anybody else.
  drive(patrol, car, 20, 240);
  assert.equal(patrol.unit, null);
  assert.equal(patrol.cases.book.escapes, 1);
});
test("on foot the police car drives up to the mask and the officers get out", () => {
  const { patrol, car, heard } = setup({ wanted: true, sighted: () => ({ x: 125, z: 300, yaw: 0, speed: 8 }) });
  const walker = new Walker(131, 285, 0);
  patrol.cooldown = 0;
  drive(patrol, { ...car }, 4, 0, { walker });
  assert.equal(patrol.phase, "chase");
  assert.ok(heard.includes("foot"));
  drive(patrol, { ...car }, 12, 0, { walker });
  // Standing still in front of them ends in handcuffs, without a chat.
  assert.ok(patrol.custody);
  assert.ok(!heard.includes("talk"));
});

const street = { avenue: 120, side: 1, z: 280, x: 109 };
const gunfight = (options = {}) => {
  const all = setup({ wanted: true, armed: () => true, ...options });
  const walker = new Walker(131, 285, 0);
  all.patrol.update(1 / 30, all.car, 0, walker);
  all.patrol.ambush(walker, street);
  all.patrol.provoke();
  return { ...all, walker };
};
test("in the new country they come by car, do not shoot first, and can be outrun", () => {
  const { patrol, heard, ledger } = setup({ wanted: true, armed: () => true });
  const car = { x: 112.6, z: 280, yaw: 0 },
    lost = [];
  const { emit } = patrol;
  patrol.emit = (name, data) => (name === "lost" && lost.push(data), emit(name, data));
  const walker = new Walker(110, 280, 0);
  patrol.update(1 / 30, car, 0, walker);
  patrol.ambush(walker, street);
  assert.equal(patrol.units.length, 3);
  assert.ok(patrol.units.every((u) => Math.hypot(u.x - walker.x, u.z - walker.z) > 100));
  assert.match(patrol.message, /Jump in the car/);
  // Three seconds to get in, and nobody has fired at them.
  drive(patrol, car, 3, 0, { walker });
  assert.equal(patrol.officers.length, 0);
  assert.equal(patrol.phase, "chase");
  drive(patrol, car, 6, 60);
  assert.equal(patrol.phase, "chase");
  assert.equal(patrol.shooters.length, 0);
  drive(patrol, car, 30, 240);
  assert.equal(patrol.unit, null);
  assert.deepEqual(lost, [{ ambushed: true }]);
});
test("a gun in the pocket alone never starts a gunfight", () => {
  const { patrol, car } = setup({ wanted: true, armed: () => true });
  const walker = new Walker(131, 285, 0);
  patrol.update(1 / 30, car, 0, walker);
  patrol.ambush(walker, street);
  drive(patrol, car, 25, 0, { walker });
  assert.equal(patrol.fighting, 0);
  assert.ok(patrol.custody || patrol.scene, "they arrest instead");
});
test("whoever shoots first gets a gunfight, on foot", () => {
  const { patrol, car, walker } = gunfight();
  assert.equal(patrol.units.length, 3);
  // Nobody is there yet. They come by car.
  assert.equal(patrol.officers.length, 0);
  drive(patrol, car, 16, 0, { walker });
  assert.equal(patrol.officers.length, 6);
  assert.ok(patrol.shooters.length >= 4);
  assert.equal(patrol.scene, null);
  for (const o of patrol.officers) assert.ok(Math.hypot(o.x - walker.x, o.z - walker.z) > 4);
});
test("once everybody is down more come, and after those it is over", () => {
  const { patrol, car, walker, heard } = gunfight();
  const log = [];
  for (let i = 0; i < 60 && patrol.unit; i++) {
    log.push(...drive(patrol, car, 1, 0, { walker }));
    for (const o of [...patrol.officers]) patrol.wound(o, 34), patrol.wound(o, 34), patrol.wound(o, 34);
  }
  assert.ok(heard.includes("backup"));
  assert.deepEqual(log.slice(-1), ["You fought them off"]);
  assert.equal(patrol.fallen.length, 10);
  assert.ok(patrol.docket.list.some((o) => o.kind === "shooting"));
  // The hurt ones are gone a while later, and so are their cars.
  drive(patrol, { ...car }, 90, 0, { walker: new Walker(131, 285, 0) });
  assert.equal(patrol.fallen.length, 0);
});
test("going down in a gunfight ends in an arrest", () => {
  const { patrol, car, walker } = gunfight();
  drive(patrol, car, 8, 0, { walker });
  patrol.bust();
  drive(patrol, car, 20, 0, { walker });
  assert.ok(patrol.custody);
});
test("driving off in a gunfight turns it back into a chase", () => {
  const { patrol, car, walker } = gunfight();
  drive(patrol, car, 14, 0, { walker });
  patrol.wound(patrol.officers[0], 100);
  // A long way back to the car for some of them.
  for (let i = 0; i < 25 && patrol.officers.length; i++) drive(patrol, car, 1, 0);
  assert.equal(patrol.phase, "chase");
  assert.equal(patrol.officers.length, 0);
  drive(patrol, car, 25, 240);
  assert.equal(patrol.unit, null);
});

test("civilian crashes wait for crashDelay before a police car arrives", () => {
  const { patrol, car } = setup({ crashDelay: 60 });
  drive(patrol, car, 2, 40);
  patrol.collision({ other: { x: car.x, z: car.z - 5, yaw: 0 }, mph: 40, closing: 12, at: { x: car.x, z: car.z } });
  assert.equal(patrol.unit, null);
  drive(patrol, car, 30, 0);
  assert.equal(patrol.unit, null);
  drive(patrol, car, 35, 0);
  assert.ok(patrol.unit);
});
test("a cruiser in front cannot turn with the player, it overshoots and comes back", () => {
  const { patrol, car } = setup();
  drive(patrol, car, 13, 60);
  patrol.launch("box_in");
  // Hold the speed until the cruiser is alongside and ahead.
  for (let i = 0; i < 400 && relative(car, patrol.unit).ahead < 3; i++) drive(patrol, car, 1 / 30, 40);
  const unit = patrol.unit,
    before = unit.yaw;
  assert.ok(relative(car, unit).ahead >= 3, "got ahead");
  // Turn left at once and drive off down the side road.
  car.yaw = Math.PI / 2;
  let worst = 0;
  for (let t = 0; t < 1.5; t += 1 / 30) {
    car.x -= 15 / 30;
    const was = unit.yaw;
    patrol.update(1 / 30, car, 34);
    worst = Math.max(worst, Math.abs(unit.yaw - was));
  }
  assert.ok(Math.abs(unit.yaw - before) < 0.25, "kept its own heading: " + (unit.yaw - before).toFixed(2));
  assert.ok(worst < 0.2, "no snap turn");
  assert.ok(unit.free || !patrol.units.includes(unit), "fell out of formation");
});
test("a hard hit wrecks a cruiser, its officers run, call it in and get picked up", () => {
  const { patrol, car, heard } = setup();
  drive(patrol, car, 13, 60);
  assert.equal(patrol.phase, "chase");
  const victim = patrol.unit,
    count = patrol.units.length;
  assert.equal(patrol.rammed(victim, 15), true);
  assert.ok(victim.wrecked);
  assert.equal(patrol.units.length, count - 1);
  assert.equal(patrol.stranded.length, 2);
  assert.ok(patrol.cruisers.includes(victim), "the wreck stays on the street");
  const spot = { x: victim.x, z: victim.z };
  // Keep driving: the officers give up, radio, and wait. Backup comes.
  drive(patrol, car, 12, 45);
  assert.ok(heard.includes("radio"), "radioed");
  assert.ok(heard.includes("backup"), "backup sent");
  assert.ok(Math.hypot(victim.x - spot.x, victim.z - spot.z) < 0.01, "the wreck never moves");
  drive(patrol, car, 25, 45);
  assert.equal(patrol.stranded.length, 0, "both picked up");
  assert.equal(patrol.phase, "chase");
  assert.ok(patrol.units.length >= count, "back to full strength");
});
test("light knocks only stun a cruiser, three of them wreck it", () => {
  const { patrol, car } = setup();
  drive(patrol, car, 13, 60);
  const u = patrol.unit;
  assert.equal(patrol.rammed(u, 5), false);
  assert.ok(u.stun > 0 && !u.wrecked);
  patrol.rammed(u, 5);
  assert.equal(patrol.rammed(u, 5.5), true);
  assert.ok(u.wrecked);
});
test("officers of a wreck arrest a driver who stops next to them", () => {
  const { patrol, car } = setup();
  drive(patrol, car, 13, 60);
  for (const u of [...patrol.units]) patrol.rammed(u, 20);
  const log = drive(patrol, car, 12, 0);
  assert.ok(log.some((m) => m.startsWith("Busted")), log.join(" | "));
});

test("City Chase sends motorcycles, which go down from a light knock and leave one rider", () => {
  const patrol = new Patrol(economy(), { storage: memory(), wanted: true, arcade: true, bikes: true, limit: () => 30 });
  const car = { x: 122, z: 340, yaw: 0 };
  drive(patrol, car, 1, 0);
  for (let i = 0; i < 3; i++) patrol.add(40 + i * 20, i % 2 ? 3 : -3.1);
  const bikes = patrol.units.filter((u) => u.bike);
  assert.ok(bikes.length >= 1, "a bike in the chase");
  assert.ok(patrol.units.some((u) => !u.bike), "and still a car");
  const bike = bikes[0];
  assert.ok(bike.halfWidth < 0.6 && bike.halfLength < 1.3, "a bike is narrow");
  patrol.units.unshift(...patrol.units.splice(patrol.units.indexOf(bike), 1));
  assert.equal(patrol.rammed(bike, 6), true, "a 13 mph knock is enough");
  assert.ok(bike.wrecked);
  assert.equal(patrol.stranded.filter((o) => o.unit === bike).length, 1, "one rider");
});
