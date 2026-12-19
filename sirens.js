import { relative } from "./patrol.js";

// Every police sound is synthesised: sirens with Doppler shift and street
// echo, radio squelch, doors, footsteps, tyres and impacts.
export function sirens(ctx) {
  const out = ctx.createGain();
  out.gain.value = 0;
  const limit = ctx.createDynamicsCompressor();
  limit.threshold.value = -14;
  limit.ratio.value = 6;
  const trim = ctx.createGain();
  trim.gain.value = 0.72;
  out.connect(limit).connect(trim).connect(ctx.destination);

  // Two late, softer copies stand in for sound bouncing between buildings.
  const echo = ctx.createGain();
  echo.gain.value = 0.11;
  for (const [time, pan] of [
    [0.17, -0.6],
    [0.29, 0.6],
  ]) {
    const delay = ctx.createDelay(1),
      dull = ctx.createBiquadFilter(),
      side = ctx.createStereoPanner();
    delay.delayTime.value = time;
    dull.type = "lowpass";
    dull.frequency.value = 3400;
    side.pan.value = pan;
    echo.connect(delay).connect(dull).connect(side).connect(out);
  }
  const hiss = ctx.createBuffer(1, ctx.sampleRate * 2, ctx.sampleRate);
  const samples = hiss.getChannelData(0);
  for (let i = 0; i < samples.length; i++) samples[i] = Math.random() * 2 - 1;

  // A cruiser's speaker: an electronic siren drives a horn with a square
  // wave, and the horn rounds it off into a clean, piercing tone. Odd
  // harmonics falling away fast, with a trace of the even ones, sound like it.
  const reach = 14,
    real = new Float32Array(reach),
    imag = new Float32Array(reach);
  for (let n = 1; n < reach; n++) imag[n] = (n % 2 ? 1 : 0.06) / n ** 1.55;
  const horn = ctx.createPeriodicWave(real, imag);
  function speaker() {
    const saw = ctx.createOscillator(),
      thin = ctx.createBiquadFilter(),
      bell = ctx.createBiquadFilter(),
      air = ctx.createBiquadFilter(),
      level = ctx.createGain(),
      pan = ctx.createStereoPanner();
    saw.setPeriodicWave(horn);
    thin.type = "highpass";
    thin.frequency.value = 420;
    bell.type = "peaking";
    bell.frequency.value = 2100;
    bell.Q.value = 0.8;
    bell.gain.value = 3.5;
    air.type = "lowpass";
    air.Q.value = 0.5;
    level.gain.value = 0;
    saw.connect(thin).connect(bell).connect(air).connect(level);
    level.connect(pan).connect(out);
    level.connect(echo);
    // The engine underneath, only audible up close.
    const motor = ctx.createOscillator(),
      low = ctx.createBiquadFilter(),
      idle = ctx.createGain();
    motor.type = "triangle";
    low.type = "lowpass";
    low.frequency.value = 180;
    idle.gain.value = 0;
    motor.connect(low).connect(idle).connect(pan);
    saw.start();
    motor.start();
    return { saw, air, level, pan, motor, idle, clock: Math.random() * 4, away: null };
  }
  const speakers = [];

  // Siren patterns, as pitch over time in Hz, the way an electronic siren
  // sweeps them: a slow wail that rises a little faster than it falls, a
  // quick yelp up and down, and the rapid piercer for the last few metres.
  const sweep = (p, up) => {
      const x = p < up ? p / up : 1 - (p - up) / (1 - up);
      return x * x * (3 - 2 * x);
    },
    wail = (t) => 680 + 880 * sweep((t / 4.2) % 1, 0.46),
    yelp = (t) => 700 + 860 * sweep((t * 3.1) % 1, 0.5),
    phaser = (t) => 760 + 760 * sweep((t * 11) % 1, 0.75);

  // ---- One-off sounds -------------------------------------------------------
  let ear = { x: 0, z: 0, yaw: 0 };
  function place(at, reach = 14) {
    const gain = ctx.createGain(),
      pan = ctx.createStereoPanner();
    gain.connect(pan).connect(out);
    if (at) {
      const { right, ahead } = relative(ear, at),
        away = Math.hypot(right, ahead);
      gain.gain.value = 1 / (1 + (away / reach) ** 2);
      pan.pan.value = Math.max(-0.9, Math.min(0.9, right / Math.max(4, away)));
    }
    return gain;
  }
  function noise(to, { at = 0, length, level, type = "bandpass", from, until = from, q = 1 }) {
    const t = ctx.currentTime + at,
      source = ctx.createBufferSource(),
      filter = ctx.createBiquadFilter(),
      gain = ctx.createGain();
    source.buffer = hiss;
    filter.type = type;
    filter.Q.value = q;
    filter.frequency.setValueAtTime(from, t);
    filter.frequency.exponentialRampToValueAtTime(until, t + length);
    gain.gain.setValueAtTime(level, t);
    gain.gain.exponentialRampToValueAtTime(0.0001, t + length);
    source.connect(filter).connect(gain).connect(to);
    source.start(t, Math.random());
    source.stop(t + length);
  }
  function pitch(to, { at = 0, length, level, from, until = from, type = "sine" }) {
    const t = ctx.currentTime + at,
      osc = ctx.createOscillator(),
      gain = ctx.createGain();
    osc.type = type;
    osc.frequency.setValueAtTime(from, t);
    osc.frequency.exponentialRampToValueAtTime(until, t + length);
    gain.gain.setValueAtTime(level, t);
    gain.gain.exponentialRampToValueAtTime(0.0001, t + length);
    osc.connect(gain).connect(to);
    osc.start(t);
    osc.stop(t + length);
  }
  const play = {
    door(at) {
      const to = place(at);
      noise(to, { length: 0.05, level: 0.5, from: 2600, until: 1500, q: 2 });
      pitch(to, { at: 0.02, length: 0.17, level: 0.85, from: 130, until: 52 });
      noise(to, { at: 0.02, length: 0.12, level: 0.5, type: "lowpass", from: 700, until: 160 });
    },
    step(at) {
      const to = place(at, 7);
      noise(to, { length: 0.07, level: 0.75, type: "lowpass", from: 900, until: 260 });
      pitch(to, { length: 0.05, level: 0.35, from: 110, until: 62 });
    },
    // Two ratchets, left wrist and right.
    cuffs() {
      const to = place();
      for (const start of [0, 0.62]) {
        for (let i = 0; i < 9; i++)
          noise(to, { at: start + i * 0.028, length: 0.02, level: 0.75, from: 5200 - i * 120, until: 3800, q: 5 });
        pitch(to, { at: start + 0.27, length: 0.09, level: 0.28, from: 2900, until: 2100, type: "triangle" });
        noise(to, { at: start + 0.27, length: 0.07, level: 0.9, from: 4200, until: 2000, q: 3 });
      }
    },
    slam() {
      const to = place();
      pitch(to, { length: 0.26, level: 1, from: 150, until: 44 });
      noise(to, { length: 0.12, level: 0.9, type: "lowpass", from: 2600, until: 200 });
      for (const f of [612, 1480, 2310])
        pitch(to, { at: 0.01, length: 0.5, level: 0.07, from: f, until: f * 0.985 });
    },
    paper() {
      const to = place();
      for (const at of [0, 0.16, 0.3])
        noise(to, { at, length: 0.14, level: 0.08, type: "highpass", from: 2400, until: 5200, q: 0.6 });
    },
    // A heavy steel door with a long tail.
    cell() {
      const to = place();
      pitch(to, { length: 0.5, level: 0.9, from: 96, until: 38 });
      noise(to, { length: 0.22, level: 0.7, type: "lowpass", from: 1800, until: 160 });
      for (const f of [233, 377, 540])
        pitch(to, { at: 0.02, length: 1.4, level: 0.09, from: f, until: f * 0.97 });
      noise(to, { at: 0.42, length: 0.05, level: 0.5, from: 3400, until: 1900, q: 4 });
    },
    // Display glass: the hit, the burst, and pieces raining on marble.
    glass() {
      const to = place();
      pitch(to, { length: 0.09, level: 0.55, from: 210, until: 70 });
      noise(to, { length: 0.16, level: 0.85, type: "highpass", from: 2600, until: 5200, q: 0.7 });
      for (let i = 0; i < 16; i++)
        pitch(to, { at: 0.05 + i * 0.034 + ((i * 7) % 5) * 0.011, length: 0.12 + ((i * 3) % 4) * 0.05, level: 0.1, from: 2300 + ((i * 977) % 3600), until: 2200 + ((i * 977) % 3400), type: "triangle" });
      noise(to, { at: 0.1, length: 0.7, level: 0.14, type: "highpass", from: 5200, until: 7800 });
    },
    // A drawer springing open, and bundles landing in a bag.
    register() {
      const to = place();
      for (const [at, f] of [[0, 1865], [0.09, 2489]])
        pitch(to, { at, length: 0.5, level: 0.2, from: f, until: f * 0.998, type: "triangle" });
      noise(to, { at: 0.02, length: 0.08, level: 0.5, from: 1900, until: 900, q: 1.4 });
      pitch(to, { at: 0.1, length: 0.1, level: 0.4, from: 150, until: 70 });
      for (let i = 0; i < 9; i++)
        noise(to, { at: 0.5 + i * 0.24, length: 0.09, level: 0.3, type: "lowpass", from: 1500, until: 400 });
    },
    // The elevator bell in the apartment building.
    ding() {
      const to = place();
      for (const [at, f] of [[0, 1319], [0.32, 1047]])
        pitch(to, { at, length: 1.1, level: 0.2, from: f, until: f, type: "sine" });
    },
    // Small metal clicks, then the one that matters.
    lock() {
      const to = place();
      for (let i = 0; i < 9; i++) noise(to, { at: 0.2 + i * 0.31 + (i % 3) * 0.05, length: 0.018, level: 0.35, from: 5200, until: 2600, q: 5 });
      noise(to, { at: 3.05, length: 0.07, level: 0.8, from: 1900, until: 500, q: 2 });
    },
    // A burglar alarm on the wall of a shop. `where` tells where it hangs, or
    // null while standing inside. Rings until the returned function is called.
    alarm(where) {
      let to;
      const beat = () => {
        to = place(where(), 26);
        to.connect(echo);
        for (let i = 0; i < 4; i++) {
          pitch(to, { at: i * 0.25, length: 0.13, level: 0.13, from: 2350, type: "square" });
          pitch(to, { at: i * 0.25 + 0.125, length: 0.12, level: 0.13, from: 1880, type: "square" });
        }
      };
      beat();
      const timer = setInterval(() => ctx.state === "running" && beat(), 1000);
      return () => {
        clearInterval(timer);
        to.gain.setTargetAtTime(0, ctx.currentTime, 0.05);
      };
    },
    // The fluorescent hum of the room, until the returned function is called.
    hum() {
      const to = place();
      to.gain.value = 0;
      to.gain.setTargetAtTime(1, ctx.currentTime, 0.8);
      const parts = [
        [120, 0.012],
        [240, 0.005],
        [361, 0.003],
      ].map(([f, level]) => {
        const osc = ctx.createOscillator(),
          gain = ctx.createGain();
        osc.frequency.value = f;
        osc.type = "triangle";
        gain.gain.value = level;
        osc.connect(gain).connect(to);
        osc.start();
        return osc;
      });
      return () => {
        to.gain.setTargetAtTime(0, ctx.currentTime, 0.2);
        for (const osc of parts) osc.stop(ctx.currentTime + 1.5);
      };
    },
    // Squelch opening or closing around a radio message.
    radio(closing = false) {
      const to = place();
      to.gain.value = 1.2;
      if (!closing) pitch(to, { length: 0.07, level: 0.22, from: 1180, type: "square" });
      noise(to, { at: closing ? 0 : 0.06, length: closing ? 0.2 : 0.13, level: 0.4, from: 2100, until: 1500, q: 0.8 });
    },
    // Static under a radio voice, so it sounds like it comes over the air.
    carrier(seconds) {
      const to = place();
      to.gain.value = 1.2;
      const source = ctx.createBufferSource(),
        band = ctx.createBiquadFilter(),
        gain = ctx.createGain();
      source.buffer = hiss;
      source.loop = true;
      band.type = "bandpass";
      band.frequency.value = 1900;
      band.Q.value = 0.7;
      gain.gain.value = 0.02;
      source.connect(band).connect(gain).connect(to);
      source.start();
      const end = ctx.currentTime + seconds;
      source.stop(end);
      return () => {
        try {
          source.stop();
        } catch {}
      };
    },
    airhorn(at) {
      const to = place(at, 30);
      to.connect(echo);
      for (const beat of [0, 0.24])
        for (const f of [311, 392, 466])
          pitch(to, { at: beat, length: 0.2, level: 0.34, from: f, until: f * 0.97, type: "sawtooth" });
    },
    burst() {
      const to = place();
      for (const at of [0, 0.06, 0.13, 0.17]) {
        noise(to, { at, length: 0.11, level: 0.8, type: "lowpass", from: 3800, until: 300 });
        pitch(to, { at, length: 0.12, level: 0.7, from: 170, until: 45 });
      }
      noise(to, { at: 0.2, length: 1.5, level: 0.28, from: 3200, until: 900, q: 1.5 });
    },
    // Two tonnes into the river, and the water coming back down.
    splash(force = 1) {
      const to = place();
      pitch(to, { length: 0.5, level: 0.5 * force, from: 92, until: 30 });
      noise(to, { length: 0.9, level: 0.75 * force, type: "lowpass", from: 3800, until: 260 });
      noise(to, { at: 0.16, length: 2.3, level: 0.36 * force, from: 2600, until: 800, q: 0.6 });
      noise(to, { at: 0.5, length: 1.8, level: 0.16 * force, from: 5200, until: 2600, q: 0.8 });
    },
    // Under the surface: a low rumble and air on its way up.
    under(seconds = 5) {
      const to = place();
      noise(to, { length: seconds, level: 0.4, type: "lowpass", from: 210, until: 130 });
      for (let i = 0; i < seconds * 9; i++) {
        const f = 260 + 420 * Math.random();
        pitch(to, { at: i / 9 + Math.random() * 0.08, length: 0.09, level: 0.045, from: f, until: f * 1.9 });
      }
    },
    // The hull comes out: motors, then four latches.
    unfold() {
      const to = place();
      pitch(to, { length: 1.9, level: 0.05, from: 120, until: 310, type: "sawtooth" });
      pitch(to, { length: 1.9, level: 0.06, from: 244, until: 620 });
      for (const at of [0.75, 1.15, 1.5, 1.95]) {
        pitch(to, { at, length: 0.12, level: 0.3, from: 170, until: 60 });
        noise(to, { at, length: 0.07, level: 0.2, from: 1900, until: 900, q: 3 });
      }
    },
    // A rifle in the open: the crack, the thump and the street after it.
    gunshot(at) {
      const to = place(at, 40);
      noise(to, { length: 0.05, level: 1, type: "highpass", from: 2400, until: 900 });
      pitch(to, { length: 0.14, level: 0.8, from: 190, until: 44 });
      noise(to, { at: 0.02, length: 0.42, level: 0.34, type: "lowpass", from: 2200, until: 220 });
    },
    ricochet(at) {
      const to = place(at, 12);
      noise(to, { length: 0.06, level: 0.6, from: 3200, until: 1700, q: 4 });
      pitch(to, { length: 0.24, level: 0.12, from: 2600, until: 900, type: "triangle" });
    },
    // Wood on wood, twice.
    gavel() {
      const to = place();
      for (const at of [0, 0.28]) {
        pitch(to, { at, length: 0.1, level: 0.9, from: 420, until: 140, type: "triangle" });
        noise(to, { at, length: 0.06, level: 0.7, from: 1700, until: 700, q: 1.6 });
        noise(to, { at: at + 0.03, length: 0.5, level: 0.07, type: "lowpass", from: 900, until: 300 });
      }
    },
    // A fist through the air, and the thud when it lands.
    punch(hit) {
      const to = place();
      noise(to, { length: 0.16, level: 0.22, from: 900, until: 2600, q: 0.7 });
      if (!hit) return;
      pitch(to, { at: 0.03, length: 0.12, level: 0.85, from: 140, until: 60 });
      noise(to, { at: 0.03, length: 0.07, level: 0.6, type: "lowpass", from: 1800, until: 300 });
    },
    scrape() {
      const to = place();
      noise(to, { length: 0.5, level: 0.3, from: 2600, until: 1500, q: 9 });
      noise(to, { length: 0.45, level: 0.2, from: 900, until: 500, q: 4 });
    },
    crash(force = 1) {
      const to = place();
      pitch(to, { length: 0.32, level: 0.3 + 0.5 * force, from: 120, until: 34 });
      noise(to, { length: 0.28 + 0.2 * force, level: 0.25 + 0.45 * force, type: "lowpass", from: 5200, until: 240 });
      noise(to, { at: 0.04, length: 0.5, level: 0.22, from: 4200, until: 2400, q: 7 });
      play.screech(0.12);
    },
    screech(at = 0) {
      const to = place();
      for (const f of [880, 1130])
        pitch(to, { at, length: 0.85, level: 0.11, from: f, until: f * 0.72, type: "sawtooth" });
      noise(to, { at, length: 0.9, level: 0.3, from: 1500, until: 950, q: 6 });
    },
  };

  // Follow each cruiser: loudness, direction and pitch come from where it is.
  function update(listener, units, { dt, siren, quiet, duck }) {
    ear = listener;
    const t = ctx.currentTime;
    out.gain.setTargetAtTime(quiet ? 0 : duck ? 0.42 : 1, t, 0.06);
    const loud = units.filter((u) => u.active && (siren || u.siren)).slice(0, 3);
    while (speakers.length < Math.max(loud.length, Math.min(3, units.length)))
      speakers.push(speaker());
    speakers.forEach((s, i) => {
      const u = units[i];
      const on = u && loud.includes(u);
      if (!u) {
        s.level.gain.setTargetAtTime(0, t, 0.12);
        s.idle.gain.setTargetAtTime(0, t, 0.12);
        s.away = null;
        return;
      }
      const { right, ahead } = relative(listener, u),
        away = Math.hypot(right, ahead);
      const closing = s.away === null || !dt ? 0 : (s.away - away) / dt;
      s.away = away;
      s.clock += dt;
      // Wail from afar, yelp when close, and never two cars in step.
      const close = siren === "chase" && away < 32;
      const tone = (close ? (i % 2 ? phaser : yelp) : i % 2 ? yelp : wail)(s.clock);
      const shift = 343 / (343 - Math.max(-60, Math.min(60, closing)));
      s.saw.frequency.setTargetAtTime(tone * shift, t, 0.012);
      s.air.frequency.setTargetAtTime(2600 + 9000 / (1 + away / 30), t, 0.1);
      // From the driver’s seat it comes through the roof, so it is not as loud.
      s.level.gain.setTargetAtTime(on ? (u.own ? 0.055 : 0.105) / (1 + (away / 34) ** 1.5) : 0, t, on ? 0.05 : 0.22);
      s.pan.pan.setTargetAtTime(Math.max(-0.85, Math.min(0.85, right / Math.max(7, away))), t, 0.08);
      s.motor.frequency.setTargetAtTime(34 + u.speed * 2.1, t, 0.1);
      s.idle.gain.setTargetAtTime(u.own ? 0 : 0.05 / (1 + (away / 9) ** 2), t, 0.1);
    });
  }
  return { update, ...play };
}
