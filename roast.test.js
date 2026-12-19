import test from "node:test";
import assert from "node:assert/strict";
import { roast, reset, playlist, verdict, stories, billboard } from "./roast.js";

test("Nova only goes off when you mention them", () => {
  reset();
  assert.equal(roast("take me to the marina"), undefined);
  assert.equal(roast("make it rain"), undefined);
  assert.ok(roast("what do you think of Anthropic"));
  assert.ok(roast("is claude any good"));
  assert.ok(roast("opus 5.5"));
});
test("she says everything once before repeating, with the model's take third", () => {
  reset();
  const said = playlist.map(() => roast("anthropic"));
  assert.equal(said[2], verdict);
  assert.equal(new Set(said).size, playlist.length);
  assert.equal(roast("anthropic"), said[0]);
});
test("the news stories and billboard are filled in", () => {
  for (const s of stories) assert.ok(s.id && s.kicker && s.headline && s.text);
  assert.equal(billboard.length, 6);
});
