import test from "node:test";
import assert from "node:assert/strict";
import { command, stepVoice, MAX_MPH, KM } from "./commands.js";
test("short phrases and race management", () => {
  for (const [word, mode] of Object.entries({
    go: "Drive",
    accelerate: "Drive",
    stop: "Stop",
    brake: "Stop",
    boost: "Boost",
    pause: "Pause",
    resume: "Resume",
    restart: "Restart",
    "microphone off": "Off",
  }))
    assert.equal(command(word).mode, mode);
});
test("urgent commands can interrupt before silence", () => {
  assert.equal(command("accelerate immediately", false).mode, "Boost");
  assert.equal(command("stop", false).mode, "Stop");
  assert.equal(command("go down to forty five miles per hour", false).mph, 45);
  assert.equal(command("go down to forty", false), undefined);
  assert.equal(command("go", false), undefined);
});
test("spoken MPH targets", () => {
  assert.deepEqual(
    command("Go down to one hundred and twenty miles per hour."),
    { mode: "Target", mph: 120, down: true },
  );
  assert.equal(command("go to sixty-seven").mph, 67);
  assert.equal(command("go to 7 mph").mph, 7);
  assert.equal(command("forty miles an hour").mph, 40);
  for (let n = 0; n <= MAX_MPH; n++) assert.equal(command("go to " + n).mph, n);
  assert.equal(command("go to 303"), undefined);
  assert.equal(command("please go down to"), undefined);
});
test("speed converges exactly and stays there at varying frame rates", () => {
  for (const dt of [1 / 120, 1 / 60, 1 / 24, 0.1])
    for (const start of [0, 375]) {
      let speed = start;
      for (let t = 0; t < 15; t += dt) {
        const next = stepVoice(
          speed,
          { mode: "Target", mph: 45, elapsed: t },
          dt,
        );
        assert.ok(start ? next.speed >= 45 * KM : next.speed <= 45 * KM);
        speed = next.speed;
      }
      assert.equal(speed, 45 * KM);
    }
});
test("stop ramps up gently, reaches zero and stays there", () => {
  let speed = 160;
  for (let t = 0; t < 12; t += 0.05) {
    const next = stepVoice(speed, { mode: "Stop", elapsed: t }, 0.05);
    if (t === 0) assert.ok(speed - next.speed < 0.5);
    assert.ok(next.speed >= 0 && next.speed <= speed);
    speed = next.speed;
  }
  assert.equal(speed, 0);
});
test("immediate acceleration is stronger than normal drive", () => {
  const rate = (mode) => stepVoice(0, { mode, elapsed: 0 }, 0.1).speed;
  assert.ok(rate("Boost") > 2 * rate("Drive"));
});
