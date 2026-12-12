import { compound, wishes } from "./intent.js";
import { test } from "node:test";
import assert from "node:assert/strict";
import { sky } from "./intent.js";

test("weather wishes pick the right sky without the language model", () => {
  for (const [said, tool] of [
    ["i wish it was raining", "make it rain"],
    ["i want some rain", "make it rain"],
    ["make it stop raining", "make it clear"],
    ["i wish it was sunny", "make it clear"],
    ["i want it to be night", "night"],
    ["make it foggy", "fog"],
    ["change the time to sunset", "sunset"],
    ["man it's way too dark out here", "day"],
    ["it's too bright", "night"],
  ])
    assert.equal(sky(said), tool, said);
  for (const said of ["is it raining", "take me to the hotel for the night", "i want a job", "turn left"])
    assert.equal(sky(said), undefined, said);
});
test("weather plus a place goes to the model, single wishes do not", () => {
  assert.ok(compound("turn it into a foggy night and head to old town"));
  assert.ok(compound("make it rain, then take me to the pier"));
  assert.ok(!compound("go to the marina"));
  assert.ok(!compound("make it rain and foggy"));
  assert.ok(!compound("turn left and then go to the pier"));
  assert.deepEqual(wishes("turn it into a foggy night and head to old town"), [
    "fog",
    "night",
  ]);
});
