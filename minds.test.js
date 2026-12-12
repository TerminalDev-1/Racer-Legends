import test from "node:test";
import assert from "node:assert/strict";
import { minds, parse, prefix } from "./minds.js";

const call = (name, body = "") =>
  "<tool_call>\n<function=" + name + ">\n" + body + "</function>\n</tool_call>";
const arg = (key, value) =>
  "<parameter=" + key + ">\n" + value + "\n</parameter>\n";

test("tool calls are read, checked and separated from speech", () => {
  const two = parse(
    minds.nova,
    "On it." +
      call("set_sky", arg("sky", "Rain")) +
      call("drive_to", arg("place", "marina")),
  );
  assert.equal(two.say, "On it.");
  assert.deepEqual(two.calls, [
    { name: "set_sky", args: { sky: "rain" } },
    { name: "drive_to", args: { place: "Marina" } },
  ]);
  // Made-up tools, places and missing arguments are dropped.
  for (const bad of [
    call("delete_save"),
    call("drive_to", arg("place", "the moon")),
    call("drive_to"),
    call("set_speed", arg("mph", "very fast")),
  ])
    assert.deepEqual(parse(minds.nova, bad).calls, []);
});
test("every example in the prompts uses a real tool correctly", () => {
  for (const mind of Object.values(minds)) {
    assert.equal(prefix(mind).includes("<tools>"), mind.tools.length > 0);
    for (const [, answer] of mind.examples) {
      const wanted = answer.split("<tool_call>").length - 1;
      assert.equal(parse(mind, answer).calls.length, wanted, answer);
    }
  }
});
