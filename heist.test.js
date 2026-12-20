import test from "node:test";
import assert from "node:assert/strict";
import { CASES, CASE_VALUE, Heist } from "./heist.js";
import { BAR, FLATS, HOME, JEWELER, businesses, economy, shopStyle, venue } from "./career.js";
import { Walker } from "./explore.js";
import { routeRequest } from "./copilot.js";

const setup = () => {
  const heard = [];
  return { heard, heist: new Heist((name, data) => heard.push([name, data])) };
};
const run = (heist, seconds) => {
  for (let t = 0; t < seconds; t += 1 / 30) heist.update(1 / 30);
};
const names = (heard) => heard.map(([name]) => name);

test("every register pays what it holds, rings the alarm and brings the police", () => {
  businesses.forEach(({ till }, style) => {
    if (!till) return;
    const { heard, heist } = setup(),
      shop = { style };
    assert.ok(heist.register(shop));
    run(heist, 3);
    assert.equal(heist.loot, till);
    assert.equal(heist.alarm, shop);
    assert.ok(heist.hot);
    run(heist, 73);
    assert.ok(!names(heard).includes("raid"));
    run(heist, 2);
    assert.deepEqual(names(heard), ["holdup", "alarm", "raid"]);
    assert.equal(heist.register(shop), false);
    assert.equal(heist.settle(), till);
    assert.equal(heist.hot, false);
  });
});
test("running off early keeps part of the money and still rings the alarm", () => {
  const { heard, heist } = setup();
  heist.register({ style: 0 });
  run(heist, 1.4);
  heist.interrupt();
  assert.ok(heist.loot > 0 && heist.loot < businesses[0].till);
  assert.deepEqual(names(heard), ["holdup", "alarm"]);
});
test("four display cases, one alarm", () => {
  const { heard, heist } = setup(),
    shop = { style: JEWELER };
  assert.equal(heist.register(shop), false);
  for (let i = 0; i < CASES; i++) {
    assert.ok(heist.smash(shop, i));
    run(heist, 0.8);
    assert.equal(heist.smash(shop, i), false);
  }
  assert.equal(heist.loot, CASES * CASE_VALUE);
  assert.equal(names(heard).filter((n) => n === "alarm").length, 1);
  assert.equal(names(heard).filter((n) => n === "cleared").length, 1);
});
test("a robbed shop opens again after five minutes", () => {
  const { heist } = setup(),
    shop = { style: 0 };
  heist.register(shop);
  run(heist, 3);
  heist.settle();
  run(heist, 290);
  assert.ok(heist.closed(shop));
  run(heist, 12);
  assert.ok(heist.register(shop));
});
test("sprinting is faster than running, which is faster than walking", () => {
  const speed = (options) => {
    const w = new Walker(0, 0, 0);
    w.start(options);
    for (let i = 0; i < 60; i++) w.update(1 / 30, () => true);
    return -w.z / 2;
  };
  const [walk, jog, sprint] = [speed({}), speed({ run: true }), speed({ sprint: true })];
  assert.ok(walk < jog && jog < sprint, [walk, jog, sprint].join());
  assert.ok(sprint > 5.2, "officers would catch up");
});
test("Bayview Apartments made way for a Tesco across from the jeweler", () => {
  // Kingston people live in houses now (houses.js); the old door is a shop.
  assert.equal(venue(HOME).name, "Home");
  assert.equal(venue(JEWELER).name, "Crown Jewelers");
  assert.equal(businesses[shopStyle(120, 30, 1)].name, "Tesco Express");
  assert.equal(shopStyle(120, 30, -1), JEWELER);
});
test("asking to go home or to the jewelry store works in plain words", () => {
  for (const t of ["take me home", "go home", "drive to my apartment", "bring me back to my place"])
    assert.deepEqual(routeRequest(t), { tool: "go to home" }, t);
  for (const t of ["go to the jewelry store", "take me to the jeweler", "drive to crown jewelers"])
    assert.deepEqual(routeRequest(t), { tool: "go to crown jewelers" }, t);
  assert.equal(routeRequest("go to the marina").order.destination, "Marina");
});
test("bail and fines come out of the same wallet", () => {
  const ledger = economy();
  ledger.state.cash = 100;
  assert.equal(ledger.pay("Bail", 120), false);
  assert.ok(ledger.pay("Bail", 60));
  ledger.earn("Robbery", 350);
  assert.equal(ledger.state.cash, 390);
});

test("jewellery dispatch gives a full minute from the first case, without restarting", () => {
  const { heard, heist } = setup(), shop = { style: JEWELER };
  for (let i = 0; i < CASES; i++) {
    heist.smash(shop, i);
    heist.update(0.75);
    if (i < CASES - 1) heist.update(15.25);
  }
  assert.equal(heist.response, 67);
  heist.update(66.99);
  assert.ok(!names(heard).includes("raid"));
  heist.update(0.01);
  heist.update(60);
  assert.equal(names(heard).filter(n => n === "raid").length, 1);
});

test("in a bar the till and every wallet can go, on one alarm", () => {
  const { heard, heist } = setup(),
    shop = { style: BAR };
  assert.ok(heist.take(shop, 0, { value: 80, seconds: 1, name: "a wallet" }));
  run(heist, 1.1);
  assert.equal(heist.take(shop, 0, { value: 80 }), false);
  assert.ok(heist.register(shop));
  run(heist, 3);
  assert.equal(heist.register(shop), false);
  assert.equal(heist.loot, 80 + businesses[BAR].till);
  run(heist, 75);
  assert.equal(names(heard).filter((n) => n === "raid").length, 1);
});
test("a lock always opens, quietly, and the neighbours always call", () => {
  const { heard, heist } = setup(),
    shop = { style: FLATS };
  heist.pick(shop);
  run(heist, 1);
  heist.interrupt();
  assert.equal(heist.busy, false);
  heist.pick(shop);
  run(heist, 3.3);
  assert.equal(heist.alarm, null);
  assert.ok(heist.hot);
  heist.take(shop, 2, { value: 900, seconds: 4, name: "the safe" });
  run(heist, 4.1);
  assert.equal(heist.loot, 900);
  run(heist, 97);
  const [, raid] = heard.find(([name]) => name === "raid");
  assert.equal(raid.burglary, true);
  assert.deepEqual(names(heard), ["lock", "lock", "tipped", "open", "reach", "taken", "raid"]);
});
test("every part of town has a bar and flats to break into", () => {
  for (const style of [BAR, FLATS]) {
    let n = 0;
    for (let avenue = 0; avenue <= 720; avenue += 120) for (let z = -690; z < 300; z += 30) for (const side of [-1, 1]) if (z % 120 && shopStyle(avenue, z, side) === style) n++;
    assert.ok(n > 8, style + ": " + n);
  }
});
