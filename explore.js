export const STEP = 0.74;
// A standing jump clears about 55 cm and lasts about 0.6 s.
export const JUMP = 3.8,
  GRAVITY = 13;
// Keep spoken step counts in the same units regardless of the pace.
export function gait(w) {
  const rate = w.sprint ? (w.dash ? 5.3 : 4.6) : w.run ? 3.7 : 3;
  const stride = Number.isFinite(w.remaining) ? STEP : w.sprint ? (w.dash ? 1.7 : STEP * 1.75) : w.run ? 1.1 : 1;
  return { rate, stride };
}
const phrases = {
  Exit: [
    "walk out",
    "walk out of the car",
    "get out",
    "get out of the car",
    "exit",
    "exit car",
    "leave the car",
    "step out",
  ],
  Enter: [
    "get in",
    "get back in",
    "get in the car",
    "enter car",
    "return to car",
    "back to the car",
  ],
  First: ["first person", "driver view", "inside view", "cockpit"],
  Third: ["third person", "outside view", "chase camera"],
  Left: ["look left", "turn left", "face left"],
  Right: ["look right", "turn right", "face right"],
  Around: ["turn around", "look behind", "look back"],
  Forward: ["look forward", "look straight", "face forward", "straight ahead"],
  Up: ["look up"],
  Down: ["look down"],
  Center: ["level view", "look ahead"],
  Car: ["look at the car", "look at car", "find car"],
  Sea: ["look at the ocean", "look at the sea"],
  Walk: ["walk", "walk forward", "move", "move forward", "start walking"],
  Back: ["walk backwards", "walk back", "move backwards", "move back"],
  Run: ["run", "run forward", "start running"],
  Stop: ["stop walking", "stand still", "park", "stop moving", "stop running"],
  Help: ["help", "commands", "show commands", "what can i say"],
  Close: ["close", "hide commands", "close help"],
  Lights: ["lights on", "headlights on"],
  Dark: ["lights off", "headlights off"],
  Dawn: ["sunrise", "dawn"],
  Rain: ["rain", "rainy", "make it rain", "start raining", "rainy weather"],
  Sunny: [
    "sunny",
    "clear skies",
    "clear weather",
    "stop raining",
    "stop the storm",
    "make it sunny",
    "make it clear",
  ],
  Cloudy: ["cloudy", "overcast", "make it cloudy"],
  Fog: ["fog", "foggy", "make it foggy"],
  Storm: ["storm", "stormy", "thunderstorm", "thunder", "lightning", "start a storm", "make it storm", "stormy weather"],
  Day: ["day", "make it day", "daytime", "day time", "morning"],
  Evening: ["sunset", "evening"],
  Night: ["make it night", "night", "night time"],
  Quiet: ["mute", "sound off"],
  Sound: ["unmute", "sound on"],
  Horn: ["horn", "honk", "beep"],
  Hold: ["hold speed", "cruise", "maintain speed"],
  Restart: ["reset", "start over"],
};
export const vocabulary = [
  ...Object.values(phrases).flat(),
  "move two steps",
  "one step",
  "walk three steps",
  "take five steps",
  "move forward",
  "backward",
  "right",
  "left",
  "backwards",
  "for",
  "a step",
  "turn left ninety degrees",
  "turn right forty five degrees",
  "degrees",
];
export function exploreCommand(text, numbers) {
  for (const [mode, list] of Object.entries(phrases))
    if (list.includes(text)) return { mode };
  const count = (value) =>
    value === "a"
      ? 1
      : value === "to"
        ? 2
        : value === "for"
          ? 4
          : /^\d+$/.test(value)
            ? Number(value)
            : numbers.get(value?.replace("hundred and ", "hundred "));
  const turn = text.match(/^(?:turn|look) (left|right) (.+) degrees?$/);
  if (turn) {
    const degrees = count(turn[2]);
    if (degrees > 0 && degrees <= 180)
      return { mode: turn[1] === "left" ? "Left" : "Right", degrees };
  }
  const steps = text.match(
    /^(?:(move|walk|take|run|go) )?(?:(forward|back|backwards?|left|right) )?(?:for )?(.+?) steps?(?: (forward|back|backwards?|left|right))?$/,
  );
  if (steps) {
    const parts = steps[3].split(" thousand");
    const n =
      parts.length === 1
        ? count(parts[0])
        : parts.length === 2 && count(parts[0]) < 10
          ? count(parts[0]) * 1000 +
            (parts[1] ? count(parts[1].trim().replace(/^and /, "")) : 0)
          : NaN;
    if (n >= 1 && n <= 9999)
      return {
        mode: "Steps",
        count: n,
        direction: steps[4] || steps[2] || "forward",
        run: steps[1] === "run",
      };
  }
}
export class Walker {
  constructor(x, z, angle) {
    this.x = x;
    this.z = z;
    this.yaw = angle;
    this.steps = 0;
    this.offset = 0;
    // Jumping: height off the ground, upward speed, seconds in the air, and
    // how much of the landing is still in the knees (1 just landed, 0 done).
    this.air = 0;
    this.vy = 0;
    this.airTime = 0;
    this.land = 0;
    this.stop();
  }
  // Off both feet. A sprinter goes a little higher.
  jump(power = 1) {
    if (this.air > 0 || this.land > 0.55) return false;
    this.vy = JUMP * power;
    this.air = 1e-4;
    this.airTime = 0;
    this.land = 0;
    return true;
  }
  // Gravity, every frame. "Landed" on the frame the feet touch down.
  fall(dt) {
    if (this.land > 0) this.land = Math.max(0, this.land - dt / 0.34);
    if (!(this.air > 0)) return;
    this.airTime += dt;
    // Exact under constant gravity, so the jump is the same at any frame rate.
    this.air += this.vy * dt - 0.5 * GRAVITY * dt * dt;
    this.vy -= GRAVITY * dt;
    if (this.air > 0) return;
    this.air = this.vy = 0;
    this.land = 1;
    return "Landed";
  }
  stop() {
    this.manual = false;
    this.remaining = 0;
    this.progress = 0;
    this.bob = 0;
  }
  start({ count = Infinity, direction = "forward", run = false, sprint = false, manual = false }) {
    this.stop();
    this.remaining = count;
    this.manual = manual;
    this.jog = run;
    this.run = run || sprint;
    this.sprint = sprint;
    this.dash = false; // an officer right behind somebody: 9 m/s
    this.held = 0; // seconds since they set off
    this.offset = direction.startsWith("back")
      ? Math.PI
      : direction === "left"
        ? Math.PI / 2
        : direction === "right"
          ? -Math.PI / 2
          : 0;
  }
  // Reversing or switching between W and Up preserves the current stride.
  steer(move) {
    if (!this.manual) return;
    if (!move) return this.stop();
    this.offset = move < 0 ? Math.PI : 0;
    this.remaining = Infinity;
  }
  update(dt, allowed) {
    if (!this.remaining) return;
    const { rate, stride } = gait(this);
    const delta = Math.min(dt * rate, this.remaining - this.progress);
    const distance = stride * delta;
    const slices = Math.max(1, Math.ceil(distance / 0.16));
    const dx = -Math.sin(this.yaw + this.offset) * distance / slices;
    const dz = -Math.cos(this.yaw + this.offset) * distance / slices;
    let moved = 0;
    for (let i = 0; i < slices; i++) {
      const x = this.x + dx, z = this.z + dz;
      if (allowed(x, z)) {
        this.x = x;
        this.z = z;
        moved += delta / slices;
      } else if (!this.manual) {
        this.stop();
        return "Path blocked";
      } else if (Math.abs(dx) > 1e-7 && allowed(x, this.z)) {
        this.x = x;
        moved += Math.abs(dx) / stride;
      } else if (Math.abs(dz) > 1e-7 && allowed(this.x, z)) {
        this.z = z;
        moved += Math.abs(dz) / stride;
      } else break;
    }
    if (!moved && this.manual) {
      // Plant the feet but keep listening for a turn away from the obstacle.
      this.remaining = this.bob = 0;
      return;
    }
    this.progress += moved;
    while (this.progress >= 1 - 1e-9) {
      this.progress = Math.max(0, this.progress - 1);
      this.remaining--;
      this.steps++;
    }
    this.bob = 0.021 * Math.sin(Math.PI * this.progress);
    if (!this.remaining) {
      this.stop();
      return "Standing";
    }
  }
}

