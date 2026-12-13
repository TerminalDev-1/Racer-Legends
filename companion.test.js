import test from "node:test";
import assert from "node:assert/strict";
import { companion, ideas } from "./companion.js";
import { answers, grounded, spoken } from "./minds.js";

const job = (role, name, pay, meters) => ({ role, name, pay, meters });
const state = (extra = {}) => ({
  hour: 10, sky: "Sunny", onFoot: false, indoors: false, parked: true, car: { name: "Legend R1", top: 302 }, cash: 250, tickets: 0, job: null,
  jobs: [job("Barista", "Station Coffee", 65, 40), job("Teller", "North Bank", 95, 300)],
  home: 120, jeweler: 60, robbed: false,
  places: { Marina: 700, "Old Town": 900, "River Thames": 400, Garage: 90 },
  seen: new Set(),
  ...extra,
});

test("Nova speaks up by herself, on time and never twice about the same thing", () => {
  const nova = companion(),
    said = [];
  for (let t = 0; t < 280; t++)
    if (nova.tick(1, true)) {
      const idea = nova.next(state());
      if (idea) said.push([t, idea.key]);
    }
  assert.equal(said[0][0], 15);
  assert.equal(said[1][0] - said[0][0], 38);
  assert.ok(said.length >= 5);
  assert.equal(new Set(said.map(([, key]) => key)).size, said.length);
});
test("she stays quiet while the player is busy", () => {
  const nova = companion();
  for (let t = 0; t < 200; t++) assert.equal(nova.tick(1, false), false);
});
test("a payday is mentioned within seconds", () => {
  const nova = companion(),
    old = { title: "Speeding fine", amount: -25 };
  nova.tick(1, true, [old]);
  nova.heard();
  const history = [{ title: "Robbery", amount: 220 }, old];
  let t = 0;
  while (!nova.tick(1, true, history)) t++;
  assert.ok(t < 6);
  assert.match(nova.next(state()).fact, /£220/);
  // Once is enough, also when the history does not change.
  for (let i = 0; i < 20; i++) assert.equal(nova.tick(1, true, history), false);
});
test("ideas fit the moment", () => {
  const keys = (extra) => ideas(state(extra)).map((i) => i.key);
  assert.ok(keys({ hour: 23 }).includes("home"));
  assert.ok(!keys({ hour: 12 }).includes("home"));
  assert.ok(keys({ sky: "Rain" }).includes("Rain"));
  assert.ok(keys({ hour: 18 }).includes("sunset"));
  assert.equal(keys({ job: job("Teller", "North Bank", 95, 300) })[0], "shift");
  assert.ok(!keys({ robbed: true }).includes("cases"));
  assert.equal(ideas(state())[0].offer.job.role, "Teller");
});
test("a busy model gets the same idea again later", () => {
  const nova = companion();
  for (let t = 0; t < 16; t++) nova.tick(1, true);
  const idea = nova.next(state());
  nova.retry(idea);
  for (let t = 0; t < 8; t++) nova.tick(1, true);
  assert.equal(nova.next(state()).key, idea.key);
});
test("streamed words only appear once they are finished", () => {
  assert.equal(spoken("The Marina is 42"), "The Marina is");
  assert.equal(spoken("The Marina is 420 m away. "), "The Marina is 420 m away.");
  assert.equal(spoken("Sure. <tool_call>\n<function"), "Sure.");
  assert.equal(spoken("One. Two. Three. Four. Fi"), "One. Two. Three.");
  assert.equal(spoken("Done. And then it sto", true), "Done.");
  assert.equal(spoken("waiting—job"), "waiting,");
});
test("numbers and places have to come from the game", () => {
  const fact = "Marina is 700 m away. You have $1,250.";
  assert.ok(grounded("700 m to the Marina, $1250 to spend.", fact));
  assert.ok(!grounded("Only 70 m to the Marina.", fact));
  assert.ok(!grounded("Old Town is nicer.", fact));
  assert.ok(answers("700 m to go.", fact));
  assert.ok(!answers("Not far now.", fact));
  const shift = "North Bank is looking for a Teller. The shift pays $95 and is 310 m away.";
  assert.ok(!answers("North Bank sells loans for $95.", shift));
  assert.ok(answers("North Bank needs a teller, $95.", shift));
});
test("at the wheel she talks a lot more, and asks things", () => {
  const nova = companion(),
    said = [];
  const road = { parked: false, driving: true, zone: { name: "River Thames", limit: 120 }, clean: 2300, shop: { name: "Kino", meters: 80, items: ["Screen 1"] } };
  for (let t = 0; t < 300; t++)
    if (nova.tick(1, true, [], 60)) {
      const idea = nova.next(state(road));
      if (idea) said.push(idea);
    }
  assert.ok(said.length >= 17, said.length + " messages in five minutes");
  assert.equal(new Set(said.map((i) => i.key)).size, said.length);
  assert.ok(said.filter((i) => i.key.startsWith("ask")).length >= 6);
  for (let i = 1; i < 12; i++) assert.ok(!(said[i].key.startsWith("ask") && said[i - 1].key.startsWith("ask")), "two questions in a row");
  // On a trip she never tries to send the car somewhere else.
  assert.ok(ideas(state({ ...road, trip: "Marina" })).every((i) => !i.offer));
});
test("a new top speed gets a comment once, and a cancelled fine is no payday", () => {
  const nova = companion();
  nova.heard();
  for (let i = 0; i < 5; i++) nova.tick(1, true, [], 104);
  assert.match(nova.next(state()).fact, /100 mph/);
  for (let i = 0; i < 8; i++) assert.equal(nova.tick(1, true, [], 120), false);
  const pay = { title: "Barista", amount: 65 },
    fine = { title: "Speeding fine", amount: -25 };
  const other = companion();
  other.tick(1, true, [fine, pay]);
  other.heard();
  for (let i = 0; i < 10; i++) assert.equal(other.tick(1, true, [pay]), false);
});
test("a conversation starter has to keep its question", () => {
  const fact = "Ask: What would you buy first with a million dollars?";
  assert.ok(answers("Sunny and rich. What would you buy first with a million dollars?", fact, true));
  assert.ok(!answers("Million bucks?", fact, true));
  assert.ok(!answers("A million dollars buys a lot.", fact, true));
});
