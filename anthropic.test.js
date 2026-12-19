import test from "node:test";
import assert from "node:assert/strict";
import { tags, tagFor, MOST } from "./placards.js";
import { extra, spot } from "./billboard.js";
import { boards, more } from "./roast.js";

test("every stranger always says the same thing, and they don't all say one thing", () => {
  for (let id = 0; id < 200; id++) assert.equal(tagFor(id), tagFor(id));
  const said = new Set(Array.from({ length: 200 }, (_, id) => tagFor(id)));
  assert.ok(said.size > tags.length / 2);
  for (const line of said) assert.ok(tags.includes(line));
  assert.ok(MOST >= 2 && MOST <= 6);
});

test("Anthropic mode's extra billboards pick real boards and skip the original", () => {
  let count = 0;
  for (let x = 60; x <= 1500; x += 120)
    for (let z = -900; z <= 900; z += 120) {
      const which = extra(x, z);
      if (which === -1) continue;
      count++;
      assert.ok(which >= 1 && which < boards.length);
    }
  assert.equal(extra(...spot.block), -1);
  assert.ok(count > 10 && count < 40, `${count} extra boards`);
  for (const board of boards) {
    assert.ok(board.length >= 5);
    assert.ok(board.slice(0, 5).every((line) => typeof line === "string" && line.length));
  }
});

test("Anthropic mode has its own news", () => {
  assert.equal(more.length, 2);
  for (const story of more) assert.ok(Object.values(story).some((v) => typeof v === "string" && v.length > 20));
});
