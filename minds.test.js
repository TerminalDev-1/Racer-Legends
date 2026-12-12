import test from "node:test";
import assert from "node:assert/strict";
import { minds, parse, prefix } from "./minds.js";
import { choices, fair, matches, script, temper, unsure } from "./pullover.js";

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
    assert.ok(prefix(mind).includes("<tools>"));
    for (const [, answer] of mind.examples) {
      const wanted = answer.split("<tool_call>").length - 1;
      assert.equal(parse(mind, answer).calls.length, wanted, answer);
    }
  }
});
test("the officer tells insults, lies and apologies apart", () => {
  for (const said of ["fuck you", "get lost, pig", "this is bullshit"])
    assert.equal(temper(said), "rude", said);
  for (const said of [
    "sorry officer, my bad",
    "that was stupid, sorry",
    "holy shit i didn't see the sign",
  ])
    assert.equal(temper(said), "polite", said);
  assert.equal(temper("damn, what the fuck did i do"), "plain");
  assert.equal(temper("i've got a clean record"), "boast");
});
test("tickets only go to drivers who earned them", () => {
  const clean = { chased: false, record: "first stop, no tickets" },
    marked = { chased: false, record: "3 stops, 2 tickets" };
  assert.deepEqual(fair("fuck you", clean), ["write_ticket"]);
  assert.ok(!fair("i've got a clean record", clean).includes("write_ticket"));
  assert.equal(fair("i've got a clean record", marked)[0], "write_ticket");
  for (const said of ["(says nothing)", "sorry", "what did i do wrong?"])
    assert.ok(!fair(said, marked).includes("write_ticket"));
});
test("claims about the past are looked up, never guessed", () => {
  const clean = { chased: false, record: "first stop, no tickets" };
  assert.equal(choices("i've got a clean record", clean)[0], "check_record");
  assert.ok(!choices("what did i do wrong?", clean).includes("check_record"));
  assert.ok(unsure("Let's see if the computer agrees."));
  assert.ok(!unsure("Four stops and three tickets."));
});
test("what the officer says matches what the officer does", () => {
  assert.equal(matches("give_warning", "That's another ticket."), false);
  assert.equal(matches("write_ticket", "You're free to go."), false);
  assert.equal(matches("write_ticket", "Write the ticket now."), false);
  assert.equal(matches("let_go", "All good, drive safe."), true);
  for (const action of ["write_ticket", "give_warning", "let_go"])
    for (const said of ["sorry", "fuck you", "i have a clean record", "hm"])
      for (const chased of [true, false])
        assert.ok(matches(action, script(action, said, chased)));
});
