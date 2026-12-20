// A pulse train for the exhaust, a slightly detuned intake and filtered road noise.
export function engine(ctx) {
  const master = ctx.createGain(),
    filter = ctx.createBiquadFilter();
  master.gain.value = 0;
  filter.type = "lowpass";
  filter.Q.value = 0.55;
  filter.connect(master).connect(ctx.destination);
  const motors = [];
  for (const [ratio, level, partials] of [
    [1, 0.64, [0, 1, 0.63, 0.34, 0.55, 0.18, 0.27, 0.14, 0.08, 0.05]],
    [
      0.503,
      0.38,
      [0, 0.72, 0.35, 0.74, 0.15, 0.38, 0.1, 0.14, 0.08, 0.08, 0.04, 0.06],
    ],
  ]) {
    const oscillator = ctx.createOscillator(),
      mix = ctx.createGain();
    oscillator.setPeriodicWave(
      ctx.createPeriodicWave(
        new Float32Array(partials.length),
        new Float32Array(partials),
      ),
    );
    mix.gain.value = level;
    oscillator.connect(mix).connect(filter);
    oscillator.start();
    motors.push({ oscillator, ratio });
  }
  const noise = ctx.createBuffer(1, ctx.sampleRate * 2, ctx.sampleRate),
    samples = noise.getChannelData(0);
  for (let i = 0; i < samples.length; i++) samples[i] = Math.random() * 2 - 1;
  const source = ctx.createBufferSource(),
    wind = ctx.createGain();
  source.buffer = noise;
  source.loop = true;
  source.connect(wind).connect(filter);
  source.start();
  const gears = [62, 106, 163, 227, 302, 390, 487];
  let gear = 0;
  // `pitch` sets the note. An electric motor has one gear, less rumble and
  // rises with the speed alone.
  return function update(speed, load, quiet, mic, distance, { pitch = 1, electric = false } = {}) {
    while (gear < gears.length - 1 && speed > gears[gear]) gear++;
    while (gear > 0 && speed < gears[gear - 1] * 0.86) gear--;
    const t = ctx.currentTime;
    const rpm =
      pitch *
      (electric
        ? 300 + speed * 13
        : 880 + (speed / gears[gear]) * 6300 + Math.sin(t * 9) * 16 + Math.sin(t * 17) * 11);
    for (const { oscillator, ratio } of motors)
      oscillator.frequency.setTargetAtTime((rpm / 15) * ratio, t, 0.065);
    filter.frequency.setTargetAtTime(
      580 + rpm * 0.185 + (load ? 680 : 0),
      t,
      0.1,
    );
    wind.gain.setTargetAtTime(0.038 + speed * 0.00048, t, 0.08);
    const level =
      ((load ? 0.32 : speed ? 0.225 : 0.146) * (electric ? (speed ? 0.5 : 0.28) : 1) * (mic ? 0.68 : 1)) /
      (1 + distance * 0.24);
    master.gain.setTargetAtTime(quiet ? 0 : level, t, 0.032);
  };
}
