import test from "node:test";
import assert from "node:assert/strict";
import { Newsroom } from "./newsroom.js";

test("stories are what happened, newest first, and never twice in a minute", () => {
  const kept = {};
  const n = new Newsroom(() => {}, { getItem: (k) => kept[k] ?? null, setItem: (k, v) => (kept[k] = v) });
  n.report("robbery", { name: "North Bank" });
  n.update(1);
  n.report("robbery", { name: "North Bank" });
  assert.equal(n.stories.length, 1);
  n.report("trial", { nights: 3, amount: 120 });
  assert.match(n.stories[0].headline, /3 nights/);
  const again = new Newsroom(() => {}, { getItem: (k) => kept[k] ?? null });
  assert.deepEqual(again.stories.map((s) => s.kind), ["trial", "robbery"]);
});
test("a chase is on air live until it is over", () => {
  const seen = [],
    n = new Newsroom((name) => seen.push(name));
  n.report("dive");
  n.follow("LIVE");
  assert.equal(n.program.shot, "anchor");
  for (let t = 0; t < 20; t += 0.1) n.update(0.1);
  assert.equal(n.program.shot, "live");
  n.follow(null);
  assert.equal(n.program.shot, "anchor");
  assert.deepEqual(seen.filter((s) => s !== "slot"), ["story", "live", "over"]);
});
test("the programme goes round through every story and the weather", () => {
  const n = new Newsroom(),
    shots = new Set(),
    heads = new Set();
  n.report("lost", { sea: true });
  for (let t = 0; t < 200; t += 0.5) {
    n.update(0.5);
    shots.add(n.program.shot);
    if (n.program.story) heads.add(n.program.story.headline);
  }
  assert.deepEqual([...shots].sort(), ["anchor", "photo", "weather"]);
  assert.equal(heads.size, 5);
});
