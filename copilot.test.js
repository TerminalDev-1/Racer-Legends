import test from "node:test";
import assert from "node:assert/strict";
import { routeRequest, tripReporter, duration } from "./copilot.js";
import { speechOrder, normalizedSpeech, utterances } from "./speech.js";

test("natural requests resolve to places and shops", () => {
  const to = (t) => routeRequest(t)?.order?.destination ?? routeRequest(t)?.tool;
  assert.equal(to("i want to go to the marina"), "Marina");
  assert.equal(to("drive me downtown"), "City Center");
  assert.equal(to("let's hit the beach and go"), "River Thames");
  assert.equal(to("take me to ocean drive"), "River Thames");
  assert.equal(to("get me to the north pier"), "North Pier");
  assert.equal(to("take me to the bank"), "go to north bank");
  assert.equal(to("take me to north bank"), "go to north bank");
  assert.equal(to("take me to a coffee shop"), "go to station coffee");
  assert.equal(to("the marina looks nice"), undefined);
});
test("Ara narrates a whole trip and looks for work on the way", () => {
  const said = [];
  const plan = { name: "Marina", length: 800, s: 0 };
  const reporter = tripReporter((t) => said.push(t), () => "job tip");
  const state = () => ({ routeId: plan.s < plan.length ? plan : null, route: "Marina", remaining: Math.ceil(plan.length - plan.s), onFoot: false });
  for (let i = 0; plan.s < plan.length; i++) {
    plan.s = Math.min(plan.length, plan.s + 1.5);
    reporter.tick(state(), i > 200 && i < 230, 0.1);
  }
  reporter.tick(state(), false, 0.1);
  assert.match(said[0], /^You're on the way to the Marina\. 799 m to go/);
  assert.equal(said[1], "job tip");
  assert.ok(said.some((s) => s.startsWith("Police behind you")));
  assert.ok(said.some((s) => s.startsWith("All clear")));
  assert.ok(said.some((s) => s.startsWith("Halfway")));
  assert.equal(said.at(-1), "You've arrived at the Marina.");
  assert.ok(said.every((s) => !/\b(?:I|I'm|I've|I'll)\b/.test(s)));
});
test("a cancelled trip is reported once, and turns are never narrated", () => {
  const said = [];
  const reporter = tripReporter((t) => said.push(t));
  const plan = { name: "Garage", length: 300, s: 20 };
  reporter.tick({ routeId: plan, route: "Garage", remaining: 280 }, false);
  reporter.tick({ routeId: null }, false);
  reporter.tick({ routeId: null }, false);
  assert.equal(said.length, 2);
  assert.match(said[1], /You have the wheel/);
  reporter.tick({ routeId: { name: "Turn left", through: true, length: 60, s: 0 } }, false);
  assert.equal(said.length, 2);
  assert.equal(duration(20), "about 20 seconds");
  assert.equal(duration(60), "about 1 minute");
});
test("real mishearings from the microphone still reach the right command", () => {
  const mode = (t) => speechOrder(t)?.mode;
  assert.equal(mode("Ouch."), "Exit");
  assert.equal(mode("Blow down."), "Stop");
  assert.equal(mode("Get rain."), "Rain");
  assert.equal(speechOrder("Drive left.").side, "left");
  assert.equal(speechOrder("Accelerate to fifty more per hour.").mph, 50);
  assert.equal(mode("Yo bro, get out."), "Exit");
  assert.equal(speechOrder("Turn right").side, "right");
  assert.equal(normalizedSpeech("Hey Ara, find me a job."), "find me a job");
});
test("a thinking pause does not cut a longer sentence in half", () => {
  const clips = [];
  const gate = utterances((pcm) => clips.push(pcm));
  const feed = (n, level) => {
    for (let i = 0; i < n; i++) gate.feed(Float32Array.from({ length: 320 }, (_, j) => (j % 2 ? level : -level)));
  };
  feed(20, 0.0004);
  feed(50, 0.05);
  feed(28, 0.0004);
  feed(30, 0.05);
  feed(60, 0.0004);
  assert.equal(clips.length, 1);
});

test("Ara knows the shops by the names people use", () => {
  for (const [said, tool] of [
    ["take me to woolies", "go to woolworths"],
    ["drive to the microsoft store", "go to microsoft store"],
    ["take me to the apple store", "go to apple store"],
    ["can you take me to wilco", "go to wilko"],
    ["let's go to nandos", "go to nando's"],
    ["take me to tesco", "go to tesco express"],
  ])
    assert.equal(routeRequest(said)?.tool, tool, said);
});

test("the dealership, the court and the news station are places Ara drives to", () => {
  for (const [said, tool] of [
    ["take me to the dealership", "go to legends motors"],
    ["drive me to a car dealer", "go to legends motors"],
    ["take me to buy a new car", "go to legends motors"],
    ["go to the news station", "go to rln news"],
    ["take me to the courthouse", "go to crown court"],
  ])
    assert.equal(routeRequest(said)?.tool, tool, said);
  assert.equal(routeRequest("take me to hampton court")?.order?.destination ?? "Hampton Court", "Hampton Court");
});
