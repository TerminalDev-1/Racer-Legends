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
  ])
    assert.equal(sky(said), tool, said);
  for (const said of ["is it raining", "take me to the hotel for the night", "i want a job", "turn left"])
    assert.equal(sky(said), undefined, said);
});
