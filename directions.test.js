import test from "node:test";
import assert from "node:assert/strict";
import { command, MAX_MPH, MAX_SPEED, stepVoice } from "./commands.js";
import { nearby, Conversation } from "./directions.js";
import { road, autopilot, angle, route } from "./navigation.js";
const spawn = () => ({ x: 122.2, z: 60, yaw: 0 });
function drive(car, nav) {
  let speed = 0;
  for (let t = 0; t < 600 && nav.s < nav.length; t++) {
    speed = autopilot(car, nav, speed, 0.05);
    assert.ok(road(car.x, car.z));
  }
  assert.equal(nav.s, nav.length);
  return speed;
}
test("turns change the driving heading in all four orientations", () => {
  for (const yaw of [0, Math.PI / 2, Math.PI, -Math.PI / 2]) {
    for (const side of ["right", "left"]) {
      const car = { x: 360, z: -360, yaw };
      const turn = command("turn " + side);
      assert.equal(turn.mode, "Turn");
      assert.notEqual(command("look " + side).mode, "Turn");
      const nav = nearby(car, turn, []);
      assert.ok(drive(car, nav) > 0);
      assert.ok(
        Math.abs(
          angle(car.yaw - yaw - ((side === "right" ? -1 : 1) * Math.PI) / 2),
        ) < 0.01,
      );
    }
  }
});
test("relative stop then park resolves the building after the stop", () => {
  const car = spawn(),
    chat = new Conversation();
  const order = chat.resolve(
    command("drive to that stop and park next to that building on the right"),
  );
  const buildings = [
    { x: 90, z: -265 },
    { x: 150, z: 30 },
    { x: 150, z: -270 },
  ];
  // The two junctions before that one have lights.
  assert.equal(drive(car, nearby(car, order, buildings)), 0);
  assert.equal(car.z, -226);
  assert.equal(drive(car, nearby(car, chat.queue.shift(), buildings)), 0);
  assert.equal(car.x, 127.55);
  assert.equal(car.z, -270);
  assert.equal(
    nearby(car, command("park next to that building on the right"), []),
    undefined,
  );
});
test("multi-turn garage, side clarification, cancellation", () => {
  const chat = new Conversation(),
    car = spawn();
  const order = chat.resolve(command("go to garage and then get out"));
  assert.equal(order.destination, "Garage");
  assert.equal(drive(car, route(car, order.destination)), 0);
  assert.equal(chat.queue.shift().mode, "Exit");
  chat.resolve(command("go to garage"));
  assert.equal(chat.resolve(command("then get out"), true).mode, "Queued");
  chat.resolve(command("stop"));
  assert.equal(chat.queue.length, 0);
  chat.question = command("park by that building");
  assert.deepEqual(chat.resolve(command("on the right")), {
    mode: "Park",
    building: true,
    side: "right",
  });
});
test("speed modifiers and physical top speed", () => {
  assert.equal(MAX_MPH, 302);
  for (const phrase of [
    "speed up to about forty miles per hour",
    "speed up to 40",
    "accelerate to roughly 40 mph",
    "drive at around forty",
  ])
    assert.equal(command(phrase).mph, 40);
  assert.equal(command("accelerate to three hundred and two").mph, 302);
  assert.equal(command("accelerate to 303"), undefined);
  for (const phrase of ["top speed", "boost"]) {
    let speed = 0;
    for (let i = 0; i < 400; i++)
      speed = stepVoice(speed, command(phrase), 0.1).speed;
    assert.equal(speed, MAX_SPEED);
  }
  assert.equal(command("drive to that stop", false), undefined);
});
