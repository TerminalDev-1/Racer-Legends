import test from "node:test";
import assert from "node:assert/strict";
import { Gossip, FIRST, GAP, chats, contacts } from "./gossip.js";

const store = () => {
  const kept = {};
  return { getItem: (k) => kept[k] ?? null, setItem: (k, v) => (kept[k] = v) };
};
const run = (g, seconds) => {
  for (let t = 0; t < seconds; t += 0.1) g.update(0.1);
};

test("the first text lands 4 seconds in, with a notification", () => {
  const seen = [],
    g = new Gossip(store(), (name, data) => seen.push(data), () => 0);
  run(g, FIRST - 0.2);
  assert.equal(seen.length, 0);
  run(g, 0.4);
  assert.equal(seen.length, 1);
  assert.equal(seen[0].name, chats[0][0]);
  assert.match(seen[0].text, /anthropic/i);
  assert.ok(g.unread[chats[0][0]]);
});
test("a whole conversation arrives, then a quiet gap before the next one", () => {
  const seen = [],
    g = new Gossip(store(), (name, data) => seen.push(data), () => 0);
  run(g, FIRST + 12);
  assert.equal(seen.length, chats[0][1].length);
  run(g, GAP[0] - 14);
  assert.equal(seen.length, chats[0][1].length);
  run(g, 20);
  assert.equal(seen.at(-1).name, chats[1][0]);
});
test("you can answer and they answer back", () => {
  const g = new Gossip(store(), () => {}, () => 0);
  run(g, FIRST + 12);
  const name = chats[0][0];
  assert.ok(g.reply(name, "cancel"));
  assert.equal(g.threads[name].at(-1).from, "");
  run(g, 2);
  assert.equal(g.threads[name].at(-1).from, name);
  assert.equal(g.reply(name, "nonsense"), false);
});
test("every contact swears and the inbox keeps its place across a reload", () => {
  for (const [name, lines] of chats) {
    assert.ok(contacts[name], name);
    assert.ok(lines.some((l) => /fuck|shit|piss|bullshit|ass\b/i.test(l)), name);
  }
  const kept = store(),
    g = new Gossip(kept, () => {}, () => 0);
  run(g, FIRST + 12);
  const again = new Gossip(kept);
  assert.deepEqual(again.inbox.map((r) => r.name), [chats[0][0]]);
  assert.equal(again.next, 1);
});
