export const STEP = 0.74;
// Steps per second and metres per step. A sprint takes longer strides, too.
export const gait = (w) =>
  w.sprint
    ? { rate: 4.6, stride: STEP * 1.75 }
    : { rate: w.run ? 3.4 : 1.85, stride: STEP };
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
    "make it sunny",
    "make it clear",
  ],
  Cloudy: ["cloudy", "overcast", "make it cloudy"],
  Fog: ["fog", "foggy", "make it foggy"],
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
    this.stop();
  }
  stop() {
    this.remaining = 0;
    this.progress = 0;
    this.bob = 0;
  }
  start({ count = Infinity, direction = "forward", run = false, sprint = false }) {
    this.stop();
    this.remaining = count;
    this.run = this.jog = run || sprint;
    this.sprint = sprint;
    this.offset = direction.startsWith("back")
      ? Math.PI
      : direction === "left"
        ? Math.PI / 2
        : direction === "right"
          ? -Math.PI / 2
          : 0;
  }
  update(dt, allowed) {
    if (!this.remaining) return;
    const { rate, stride } = gait(this);
    const delta = Math.min(dt * rate, this.remaining - this.progress);
    const x = this.x - Math.sin(this.yaw + this.offset) * stride * delta;
    const z = this.z - Math.cos(this.yaw + this.offset) * stride * delta;
    if (!allowed(x, z)) {
      this.stop();
      return "Path blocked";
    }
    this.x = x;
    this.z = z;
    this.progress += delta;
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

