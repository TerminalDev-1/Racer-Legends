import test from "node:test";
import assert from "node:assert/strict";
import { companion, ideas } from "./companion.js";
import { answers, grounded, spoken } from "./minds.js";

const job = (role, name, pay, meters) => ({ role, name, pay, meters });
const state = (extra = {}) => ({
  hour: 10, sky: "Sunny", onFoot: false, indoors: false, parked: true, cash: 250, tickets: 0, job: null,
  jobs: [job("Barista", "Pacific Coffee", 65, 40), job("Teller", "North Bank", 95, 300)],
  home: 120, jeweler: 60, robbed: false,
  places: { Marina: 700, "Old Town": 900, "Ocean Drive": 400, Garage: 90 },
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
  assert.match(nova.next(state()).fact, /\$220/);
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
