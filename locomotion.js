// How people walk, run and sprint. The cycles below follow the sagittal joint
// angles of real gait: the heel lands with the toes up, the knee gives a little
// as the weight comes on, the leg straightens under the body, the heel lifts
// and the toes push off, then the knee folds to carry the foot through. Runners
// spend part of every step in the air. The pelvis twists and drops with each
// step, the chest turns the other way and the head stays level.
//
// Angles are in radians. Positive hip = thigh forward, positive knee = bent,
// foot = the angle of the sole to the ground, positive with the toes up.
// `g` is where one leg is in its own cycle: 0 is the moment its foot lands.

// A smooth closed curve through keyframes, kept as a table so that a frame
// only costs a lookup.
const SAMPLES = 128;
function loop(keys) {
  const n = keys.length,
    table = new Float32Array(SAMPLES + 1);
  const at = (i) => {
    const k = ((i % n) + n) % n,
      lap = Math.floor(i / n);
    return [keys[k][0] + lap, keys[k][1]];
  };
  for (let s = 0; s <= SAMPLES; s++) {
    const g = s / SAMPLES;
    let i = n - 1;
    for (let k = 0; k < n; k++)
      if (keys[k][0] > g) {
        i = k - 1;
        break;
      }
    const [t0, p0] = at(i),
      [t1, p1] = at(i + 1),
      [tb, pb] = at(i - 1),
      [ta, pa] = at(i + 2);
    // Hermite with Catmull-Rom tangents, for uneven spacing.
    const m0 = ((p1 - pb) / (t1 - tb)) * (t1 - t0),
      m1 = ((pa - p0) / (ta - t0)) * (t1 - t0),
      u = (g - t0 + (i < 0 ? 1 : 0)) / (t1 - t0),
      u2 = u * u,
      u3 = u2 * u;
    table[s] = (2 * u3 - 3 * u2 + 1) * p0 + (u3 - 2 * u2 + u) * m0 + (-2 * u3 + 3 * u2) * p1 + (u3 - u2) * m1;
  }
  return (g) => {
    const x = (g - Math.floor(g)) * SAMPLES,
      i = Math.floor(x);
    return table[i] + (table[i + 1] - table[i]) * (x - i);
  };
}

const gaits = {
  walk: {
    stance: 0.62,
    hip: loop([[0, 0.42], [0.1, 0.38], [0.3, 0.12], [0.5, -0.22], [0.6, -0.3], [0.68, -0.18], [0.8, 0.2], [0.9, 0.44]]),
    knee: loop([[0, 0.06], [0.12, 0.3], [0.25, 0.16], [0.4, 0.08], [0.55, 0.45], [0.63, 0.75], [0.72, 1.05], [0.82, 0.72], [0.92, 0.16]]),
    foot: loop([[0, 0.28], [0.07, 0.05], [0.12, 0], [0.45, 0], [0.53, -0.2], [0.62, -0.62], [0.7, -0.45], [0.8, -0.1], [0.9, 0.16]]),
  },
  run: {
    stance: 0.36,
    hip: loop([[0, 0.5], [0.1, 0.3], [0.25, -0.05], [0.36, -0.32], [0.45, -0.3], [0.58, 0.05], [0.75, 0.7], [0.86, 0.72], [0.95, 0.58]]),
    knee: loop([[0, 0.4], [0.1, 0.72], [0.22, 0.5], [0.36, 0.32], [0.48, 1.25], [0.6, 1.85], [0.72, 1.5], [0.84, 0.85], [0.94, 0.45]]),
    foot: loop([[0, 0.06], [0.08, 0], [0.22, -0.05], [0.32, -0.45], [0.4, -0.75], [0.55, -0.55], [0.75, -0.05], [0.9, 0.1]]),
  },
  sprint: {
    stance: 0.33,
    hip: loop([[0, 0.6], [0.1, 0.32], [0.25, -0.12], [0.34, -0.42], [0.44, -0.38], [0.58, 0.15], [0.74, 0.95], [0.85, 0.95], [0.95, 0.72]]),
    knee: loop([[0, 0.45], [0.1, 0.7], [0.22, 0.45], [0.34, 0.3], [0.46, 1.5], [0.58, 2.15], [0.7, 1.8], [0.82, 1.0], [0.93, 0.5]]),
    foot: loop([[0, 0], [0.08, -0.02], [0.2, -0.1], [0.32, -0.55], [0.4, -0.85], [0.55, -0.6], [0.75, -0.1], [0.9, 0.05]]),
  },
};

export const THIGH = 0.43,
  SHIN = 0.417,
  SOLE = 0.099; // from the ankle down to the ground
const TOE = 0.15, // from the ankle forward to the ball of the foot
  HEEL = 0.05;
// The ankle turns the sole to `foot` as far as it can. Then how high the hip is
// over the ground with this leg on it, rolled up onto the toes or back onto
// the heel.
function ground(L, booted) {
  L.ankle = Math.max(booted ? -0.5 : -0.8, Math.min(booted ? 0.32 : 0.48, L.foot - L.hip + L.knee));
  const sole = L.hip - L.knee + L.ankle;
  L.height = THIGH * Math.cos(L.hip) + SHIN * Math.cos(L.hip - L.knee) + SOLE * Math.cos(sole) + (sole < 0 ? TOE * Math.sin(-sole) : HEEL * Math.sin(sole));
  return L.height;
}
const probe = {};

// How much of each gait: `pace` runs from 0 (walk) through 1 (run) to 2 (sprint).
function mix(pace) {
  const p = Math.max(0, Math.min(2, pace));
  return p <= 1 ? [1 - p, p, 0] : [0, 2 - p, p - 1];
}
const out = { hip: 0, knee: 0, foot: 0 };
function sample(g, [w, r, s]) {
  out.hip = out.knee = out.foot = 0;
  for (const [weight, gait] of [[w, gaits.walk], [r, gaits.run], [s, gaits.sprint]]) {
    if (!weight) continue;
    out.hip += weight * gait.hip(g);
    out.knee += weight * gait.knee(g);
    out.foot += weight * gait.foot(g);
  }
  return out;
}

const legs = [{}, {}];
// Pose the joints for one moment of walking or running, blended with standing
// still by `go` (0 standing, 1 on the move). `cycle` counts steps, two to a
// full cycle. `size` scales the stride to the distance covered per step.
// Returns the height of the hip above the ground.
export function locomote({ hip, body, head, limbs }, { cycle = 0, go = 1, pace = 0, size = 1, time = 0, seed = 0, booted = false }) {
  const weights = mix(pace),
    [, r, s] = weights,
    stance = weights[0] * gaits.walk.stance + r * gaits.run.stance + s * gaits.sprint.stance,
    // The right foot lands at the half-way mark of the step count.
    gR = cycle / 2 + 0.5,
    reach = Math.max(0.7, Math.min(1.5, size));
  // Standing: the weight on one leg, breathing, never quite still.
  const sway = Math.sin(time * 0.42 + seed * 2.3),
    breath = Math.sin(time * 1.9 + seed),
    // How much each leg is the relaxed one, without a jump from one to the other.
    ease = (x) => {
      const u = Math.max(0, Math.min(1, (x - 0.15) / 0.5));
      return u * u * (3 - 2 * u);
    },
    rest = ease(sway) - ease(-sway);
  let height = 0;
  for (const leg of limbs) {
    const g = gR + (leg.s > 0 ? 0 : 0.5),
      a = sample(g, weights),
      relaxed = (1 - go) * 0.1 * ease(leg.s * sway),
      L = legs[leg.s > 0 ? 1 : 0];
    L.g = g - Math.floor(g);
    L.hip = 0.05 + relaxed * 0.4 + go * ((a.hip - 0.05) * reach + 0.02 * (r + s));
    L.knee = 0.095 + relaxed + go * (a.knee - 0.095);
    L.foot = go * a.foot;
    ground(L, booted);
    // A foot on the ground holds the hip up: never through the pavement.
    if (L.g < stance) height = Math.max(height, L.height);
  }
  // The weight goes over from one foot to the other in the last part of every
  // step: up on an arc, for a runner through the air, and down onto the foot
  // that lands next. Never in less than a moment, so that a pace between a
  // walk and a run cannot jerk the body up.
  const span = Math.max(0.5 - stance, 0.14),
    from = 0.5 - span,
    last = legs.find((L) => L.g >= from && L.g < 0.5);
  if (last) {
    const at = (g) => {
      const a = sample(g, weights);
      probe.hip = 0.05 + go * ((a.hip - 0.05) * reach + 0.02 * (r + s));
      probe.knee = 0.095 + go * (a.knee - 0.095);
      probe.foot = go * a.foot;
      return ground(probe, booted);
    };
    const t = (last.g - from) / span,
      start = at(from),
      end = at(0);
    height = Math.max(height, start + (end - start) * t + go * (0.05 * r + 0.075 * s) * Math.sin(Math.PI * t));
  }
  // Pelvis: turns with the leg that swings forward, drops on the side that is
  // off the ground, and the weight moves over the foot that is down.
  const [R, Lf] = legs,
    twist = go * 0.1 * (R.hip - Lf.hip),
    roll = go * (0.055 - 0.02 * (r + s)) * Math.sin(2 * Math.PI * R.g) - (1 - go) * 0.03 * rest,
    shift = go * (0.024 - 0.012 * (r + s)) * Math.sin(2 * Math.PI * R.g) - (1 - go) * 0.012 * rest;
  hip.rotation.set(0, twist, roll);
  hip.position.x = shift;
  for (const leg of limbs) {
    const L = legs[leg.s > 0 ? 1 : 0];
    leg.thigh.rotation.set(L.hip, 0, -roll - shift / (THIGH + SHIN));
    leg.shin.rotation.set(-L.knee, 0, 0);
    leg.foot.rotation.set(L.ankle, 0, 0);
  }
  // The chest turns against the pelvis, leans into the pace and breathes.
  const lean = go * (-0.06 * weights[0] - 0.2 * r - 0.34 * s),
    bounce = go * (weights[0] * -0.018 * Math.cos(4 * Math.PI * R.g) + (r + s) * -0.03 * Math.cos(4 * Math.PI * (R.g - 0.1)));
  body.rotation.set(-0.016 + (1 - go) * 0.009 * breath + lean + bounce, -twist * (1.7 + 0.4 * (r + s)), -roll * 0.8);
  // The head stays level and looks where it is going.
  head.rotation.set(-body.rotation.x * 0.75 + (1 - go) * 0.02 * Math.sin(time * 0.31 + seed * 5), -(twist + body.rotation.y) * 0.9, -(body.rotation.z + roll) * 0.9);
  // Arms swing against the legs, a beat behind them. Runners pump them bent.
  for (const leg of limbs) {
    const L = legs[leg.s > 0 ? 1 : 0],
      swing = -Math.cos(2 * Math.PI * (L.g - 0.98)),
      forward = Math.max(0, swing),
      w = weights[0];
    const shoulder = w * (-0.06 + 0.34 * swing * reach) + r * (-0.25 + 0.62 * swing) + s * (-0.3 + 0.95 * swing),
      elbow = w * (0.28 + 0.22 * forward) + r * (1.42 + 0.22 * swing) + s * (1.5 + 0.32 * swing);
    leg.arm.rotation.set(
      (1 - go) * (0.02 + 0.015 * breath) + go * shoulder,
      go * leg.s * (r + s) * 0.22 * forward,
      leg.s * (0.095 + go * 0.05 * (r + s) + (1 - go) * 0.008 * breath),
    );
    leg.forearm.rotation.set((1 - go) * (0.18 + 0.04 * leg.s) + go * elbow, 0, 0);
  }
  return height;
}
