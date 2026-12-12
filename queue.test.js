import test from "node:test";
import assert from "node:assert/strict";
import { command, MAX_MPH } from "./commands.js";
import { Conversation, describe } from "./directions.js";
import { speechOrder } from "./speech.js";

test("all integer acceleration targets, spoken shortcuts and range checks", () => {
  for (let mph = 0; mph <= MAX_MPH; mph++) {
    for (const suffix of ["", " miles per hour", " mph"])
      assert.deepEqual(command("accelerate to " + mph + suffix), {
        mode: "Target",
        mph,
        down: false,
      });
  }
  for (const n of [
    "one forty",
    "one hundred forty",
    "one hundred and forty",
    "one four zero",
    "a hundred and forty",
  ])
    assert.equal(command("accelerate to " + n + " miles per hour").mph, 140);
  assert.equal(command("accelerate to two hundred and fifteen").mph, 215);
  assert.equal(command("accelerate to three hundred and three"), undefined);
  assert.equal(command("accelerate to one", false), undefined);
  assert.deepEqual(command("slow down by twenty"), {
    mode: "Adjust",
    delta: -20,
  });
  assert.equal(command("make that 85").mph, 85);
});
test("new turns can correct boost or be queued across utterances", () => {
  const chat = new Conversation();
  const say = (s) => chat.resolve(command(s), true);
  assert.equal(say("boost").mode, "Boost");
  assert.equal(say("then turn left").mode, "Queued");
  say("add accelerate to one forty to the queue");
  say("after that get out");
  assert.deepEqual(chat.queue.map(describe), [
    "Turn left",
    "140 mph",
    "Get out",
  ]);
  assert.equal(say("what's next").mode, "QueueStatus");
  assert.equal(chat.queue.length, 3);
  assert.deepEqual(say("oh actually turn right"), {
    mode: "Turn",
    side: "right",
  });
  assert.equal(chat.queue.length, 0);
  assert.deepEqual(say("boost oh actually go left"), {
    mode: "Turn",
    side: "left",
  });
  assert.equal(say("um actually accelerate to one forty").mph, 140);
});
test("a speed question accepts the answer without losing queued instructions", () => {
  const chat = new Conversation();
  assert.equal(chat.resolve(command("one forty")).mode, "Unconfirmed");
  chat.question = chat.resolve(command("accelerate to then turn right"));
  assert.equal(chat.question.topic, "speed");
  assert.equal(chat.resolve(command("one forty")).mph, 140);
  assert.equal(chat.next().side, "right");
  assert.equal(chat.question, null);
});
test("queueing stores actions in order, cancellation removes pending actions", () => {
  const chat = new Conversation();
  const first = chat.resolve(
    command(
      "boost then steer right then accelerate to one hundred and forty miles per hour",
    ),
  );
  assert.equal(first.mode, "Boost");
  chat.resolve(command("queue up turn left then stop"), true);
  assert.equal(chat.next().side, "right");
  assert.equal(chat.next().mph, 140);
  assert.equal(chat.next().side, "left");
  assert.equal(chat.next().mode, "Stop");
  chat.resolve(command("boost then take the next left"));
  chat.resolve(command("stop"), true);
  assert.equal(chat.queue.length, 0);
});

test("Whisper dispatches a completed sequence once, with corrections",()=>{
 const chat=new Conversation();
 const first=chat.resolve(speechOrder("Boost, then turn right then accelerate to sixty!"));
 assert.equal(first.mode,"Boost");
 assert.deepEqual(chat.queue.map(describe),["Turn right","60 mph"]);
 assert.equal(chat.resolve(speechOrder("Oh, actually turn left."),true).side,"left");
 assert.equal(chat.queue.length,0);
});
