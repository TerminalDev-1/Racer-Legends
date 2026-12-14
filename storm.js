import * as T from "three";

// Rain, wind and thunder. Everything that can be heard is synthesised here: no
// recordings, only thousands of small drops and some heavily filtered noise.

// ---- Lightning ------------------------------------------------------------------
// Strikes follow a fixed rhythm for as long as the storm lasts. The flash is
// there at once and the thunder comes as late as it would over that distance.
const SOUND = 343;
export class Lightning {
  clock = 0;
  count = 0;
  wait = 2.5;
  flash = 0;
  rolling = [];
  // Returns { strike } when one hits and { thunder } when it is heard.
  update(dt, strength) {
    const out = {};
    this.age = (this.age ?? 9) + dt;
    if (strength > 0.55) {
      this.clock += dt;
      if (this.clock >= this.wait) {
        const n = ++this.count,
          far = [420, 1300, 260, 2100, 700, 1700, 330][n % 7];
        this.clock = 0;
        this.wait = [9, 6.5, 12, 7.5, 10.5][n % 5];
        this.age = 0;
        this.power = Math.min(1, 420 / far + 0.25);
        out.strike = { far, bearing: n * 2.399, n };
        this.rolling.push({ in: far / SOUND, far, bearing: n * 2.399, n });
      }
    }
    for (const r of this.rolling) if ((r.in -= dt) <= 0) out.thunder = r;
    this.rolling = this.rolling.filter((r) => r.in > 0);
    // One stroke hardly ever comes alone: it flickers three times and fades.
    const t = this.age,
      beat = (at, long) => (t < at ? 0 : Math.exp(-(t - at) / long));
    this.flash = t > 1.2 ? 0 : this.power * Math.min(1, beat(0, 0.045) + 0.75 * beat(0.11, 0.05) + 0.9 * beat(0.2, 0.16));
    return out;
  }
}

// ---- What can be seen of it -------------------------------------------------------
// A jagged channel from the cloud to the ground, with a few side branches.
export function bolts(scene) {
  const MOST = 90,
    place = new Float32Array(MOST * 4 * 3),
    side = new Float32Array(MOST * 4 * 3),
    index = [];
  for (let i = 0; i < MOST; i++) index.push(i * 4, i * 4 + 1, i * 4 + 2, i * 4 + 2, i * 4 + 1, i * 4 + 3);
  const geometry = new T.BufferGeometry();
  geometry.setIndex(index);
  geometry.setAttribute("position", new T.BufferAttribute(place, 3));
  geometry.setAttribute("edge", new T.BufferAttribute(side, 3));
  const glow = { value: 0 };
  const mesh = new T.Mesh(
    geometry,
    new T.ShaderMaterial({
      uniforms: { glow },
      transparent: true,
      depthWrite: false,
      blending: T.AdditiveBlending,
      side: T.DoubleSide,
      // x: which side of the channel, y: how thick, z: how bright.
      vertexShader: `attribute vec3 edge;varying vec2 at;void main(){at=edge.xz;vec4 p=modelViewMatrix*vec4(position,1.);
        p.x+=edge.x*edge.y*(1.+.0035*-p.z);gl_Position=projectionMatrix*p;}`,
      fragmentShader: `uniform float glow;varying vec2 at;void main(){float c=1.-abs(at.x);
        gl_FragColor=vec4(mix(vec3(.5,.6,1.),vec3(1.),smoothstep(.4,.9,c))*(22.*smoothstep(.45,.9,c)+1.6*c*c)*at.y*glow,1.);}`,
    }),
  );
  mesh.frustumCulled = false;
  mesh.visible = false;
  mesh.renderOrder = 501;
  scene.add(mesh);
  return {
    strike({ far, bearing, n }, from) {
      const rand = (k) => {
        const v = Math.sin((n * 37 + k) * 91.7) * 43758.5453;
        return v - Math.floor(v);
      };
      let used = 0,
        k = 0;
      const line = (a, b, thick, bright) => {
        if (used >= MOST) return;
        const at = used++ * 12;
        [a, a, b, b].forEach((p, i) => {
          place.set([p.x, p.y, p.z], at + i * 3);
          side.set([i % 2 ? 1 : -1, thick, bright], at + i * 3);
        });
      };
      // Never so far that the haze of the sky swallows it.
      const away = Math.min(820, far),
        size = away / 420,
        x = from.x - Math.sin(bearing) * away,
        z = from.z - Math.cos(bearing) * away,
        crawl = (p, dx, dy, steps, thick, bright, branches) => {
          for (let i = 0; i < steps; i++) {
            const q = p.clone();
            q.x += (dx + (rand(k++) - 0.5) * 34) * size;
            q.z += (rand(k++) - 0.5) * 30 * size;
            q.y = Math.max(0, q.y - dy * (0.6 + 0.8 * rand(k++)));
            line(p, q, thick, bright);
            if (branches && rand(k++) > 0.62) crawl(q.clone(), (rand(k++) - 0.5) * 60, dy * 0.6, 5, thick * 0.5, bright * 0.35, false);
            p = q;
            if (!p.y) break;
          }
        };
      crawl(new T.Vector3(x, 330, z), 0, 17, 34, 1.5 * size, 1, true);
      geometry.setDrawRange(0, used * 6);
      geometry.attributes.position.needsUpdate = geometry.attributes.edge.needsUpdate = true;
    },
    update(flash) {
      glow.value = flash;
      mesh.visible = flash > 0.02;
    },
  };
}

// ---- What can be heard ---------------------------------------------------------------
// A few seconds of separate drops, each a tiny click with its own pitch.
function patter(ctx, seconds, perSecond, low, high, ring) {
  const rate = ctx.sampleRate,
    length = Math.floor(rate * seconds),
    buffer = ctx.createBuffer(2, length, rate),
    sides = [buffer.getChannelData(0), buffer.getChannelData(1)];
  for (let i = 0; i < seconds * perSecond; i++) {
    const at = Math.floor(Math.random() * length),
      // Mostly faint ones, now and then a fat drop close by.
      loud = 0.05 + Math.random() ** 6,
      f = low * (high / low) ** Math.random(),
      pan = Math.random(),
      long = Math.floor(rate * ring * (0.5 + Math.random())),
      w = (Math.PI * 2 * f) / rate,
      fade = Math.exp(-5 / long);
    let level = loud,
      phase = Math.random() * 6;
    for (let k = 0; k < long; k++) {
      const v = level * (0.65 * Math.sin(phase) + 0.35 * (Math.random() * 2 - 1)),
        j = (at + k) % length;
      sides[0][j] += v * (1 - pan);
      sides[1][j] += v * pan;
      phase += w;
      level *= fade;
    }
  }
  let peak = 0;
  for (const s of sides) for (let i = 0; i < length; i++) peak = Math.max(peak, Math.abs(s[i]));
  for (const s of sides) for (let i = 0; i < length; i++) s[i] /= peak;
  return buffer;
}
// Noise that gets quieter towards the top: wind, spray and thunder.
function rumble(ctx, seconds, depth) {
  const n = Math.floor(ctx.sampleRate * seconds),
    buffer = ctx.createBuffer(2, n, ctx.sampleRate);
  for (let c = 0; c < 2; c++) {
    const s = buffer.getChannelData(c);
    let v = 0,
      peak = 0;
    for (let i = 0; i < n; i++) {
      v = v * depth + (Math.random() * 2 - 1);
      s[i] = v;
    }
    // Fade the end into the beginning, so that the loop has no seam.
    const seam = Math.floor(ctx.sampleRate * 0.4);
    for (let i = 0; i < seam; i++) s[i] = (s[i] * i) / seam + (s[n - seam + i] * (seam - i)) / seam;
    for (let i = 0; i < n; i++) peak = Math.max(peak, Math.abs(s[i]));
    for (let i = 0; i < n; i++) s[i] /= peak;
  }
  return buffer;
}
export function weatherSound(ctx) {
  const out = ctx.createGain(),
    walls = ctx.createBiquadFilter(),
    limit = ctx.createDynamicsCompressor(),
    soft = ctx.createWaveShaper(),
    level = ctx.createGain();
  limit.threshold.value = -10;
  limit.ratio.value = 8;
  walls.type = "lowpass";
  walls.frequency.value = 18000;
  walls.Q.value = 0.2;
  out.gain.value = 0;
  // Thunder and rain outside go through the walls. Drops on the roof do not.
  walls.connect(out);
  // A crack right overhead is far louder than the rain, and still must not clip.
  level.gain.value = 0.5;
  soft.curve = Float32Array.from({ length: 513 }, (_, i) => Math.tanh((i / 256 - 1) * 2) / 1.05);
  out.connect(limit).connect(level).connect(soft).connect(ctx.destination);
  const voice = (buffer, to, type, frequency, q = 0.6) => {
    const source = ctx.createBufferSource(),
      filter = ctx.createBiquadFilter(),
      gain = ctx.createGain();
    source.buffer = buffer;
    source.loop = true;
    filter.type = type;
    filter.frequency.value = frequency;
    filter.Q.value = q;
    gain.gain.value = 0;
    source.connect(filter).connect(gain).connect(to);
    source.start(0, Math.random() * buffer.duration * 0.8);
    return { filter, gain, source };
  };
  const air = rumble(ctx, 7, 0.9),
    deep = rumble(ctx, 9, 0.995),
    white = rumble(ctx, 5, 0.35);
  const sheet = voice(white, walls, "bandpass", 3400, 0.35), // the rain as a whole
    drops = voice(patter(ctx, 5, 900, 1500, 7500, 0.006), walls, "highpass", 700), // on the pavement
    puddles = voice(patter(ctx, 6, 55, 380, 1500, 0.035), walls, "lowpass", 2600), // into standing water
    roof = voice(patter(ctx, 5, 260, 240, 1100, 0.014), out, "lowpass", 1900), // on the car
    wash = voice(white, out, "bandpass", 1900, 0.5), // from under the tyres
    wind = voice(air, walls, "bandpass", 320, 0.9),
    howl = voice(air, walls, "bandpass", 760, 9);
  let dry = true;

  function thunder({ far, bearing, n }, heading = 0) {
    const t = ctx.currentTime + 0.02,
      near = Math.max(0, 1 - far / 900),
      pan = ctx.createStereoPanner(),
      loud = ctx.createGain();
    pan.pan.value = 0.6 * Math.sin(bearing - heading) * -1;
    loud.gain.value = 0.55 + 0.75 * near;
    loud.connect(pan).connect(walls);
    // The roll: echoes from further and further along the channel.
    const long = 5.5 + (far / 2100) * 4.5,
      curve = new Float32Array(160),
      hit = near > 0.2 ? 0 : 0.06;
    for (let i = 0; i < curve.length; i++) {
      const u = i / (curve.length - 1);
      let v = Math.exp(-u * 3.1) * 0.8;
      for (let k = 0; k < 6; k++) {
        const at = 0.03 + k * 0.13 + 0.05 * Math.sin(n * 3.1 + k * 5.3);
        v += (0.85 - k * 0.11) * Math.exp(-(((u - at) / 0.045) ** 2));
      }
      curve[i] = v * Math.min(1, u / (hit + 0.012)) * (1 - u) ** 0.6 * 0.7;
    }
    curve[0] = curve[curve.length - 1] = 0;
    for (const [buffer, type, from, to, level] of [
      [deep, "lowpass", 160 + 260 * near, 70, 1.5],
      [air, "lowpass", 420 + 1500 * near, 130, 0.5 + 0.6 * near],
    ]) {
      const source = ctx.createBufferSource(),
        filter = ctx.createBiquadFilter(),
        gain = ctx.createGain(),
        trim = ctx.createGain();
      source.buffer = buffer;
      source.loop = true;
      filter.type = type;
      filter.frequency.setValueAtTime(from, t);
      filter.frequency.exponentialRampToValueAtTime(to, t + long);
      gain.gain.value = 0;
      gain.gain.setValueCurveAtTime(curve, t, long);
      trim.gain.value = level;
      source.connect(filter).connect(gain).connect(trim).connect(loud);
      source.start(t, (n * 1.7) % 4);
      source.stop(t + long + 0.1);
    }
    // Close by it tears before it booms.
    if (near > 0.2)
      for (let k = 0; k < 9; k++) {
        const at = t + [0, 0.035, 0.06, 0.1, 0.13, 0.19, 0.26, 0.31, 0.42][k],
          source = ctx.createBufferSource(),
          filter = ctx.createBiquadFilter(),
          gain = ctx.createGain();
        source.buffer = white;
        filter.type = "bandpass";
        filter.Q.value = 0.4;
        filter.frequency.setValueAtTime(3800 - k * 260, at);
        filter.frequency.exponentialRampToValueAtTime(420, at + 0.3);
        gain.gain.setValueAtTime(near * (1.5 - k * 0.12), at);
        gain.gain.exponentialRampToValueAtTime(0.0001, at + 0.28 + k * 0.03);
        source.connect(filter).connect(gain).connect(loud);
        source.start(at, (n + k * 0.31) % 4);
        source.stop(at + 0.7);
      }
  }
  // `place` is where the listener is: "street", "cabin" (behind the wheel),
  // "car" (looking at the car from outside) or "indoors".
  function update({ rain, storm, gale, place, speed = 0, quiet }) {
    const t = ctx.currentTime,
      set = (param, v, slow = 0.35) => param.setTargetAtTime(v, t, slow);
    set(out.gain, quiet ? 0 : 1, 0.08);
    if (rain < 0.01 && gale < 0.01 && dry) return;
    dry = rain < 0.01 && gale < 0.01;
    const pour = rain * (0.6 + 0.4 * storm),
      boxed = place === "cabin" || place === "indoors",
      gust = 0.62 + 0.38 * Math.sin(t * 0.43) * Math.sin(t * 0.17 + 1) + 0.16 * Math.sin(t * 1.3);
    set(walls.frequency, place === "indoors" ? 420 : place === "cabin" ? 950 : 17000, 0.15);
    set(sheet.gain.gain, pour * (place === "indoors" ? 0.5 : 0.42));
    set(sheet.filter.frequency, 2600 + 1500 * storm);
    set(drops.gain.gain, pour * 0.5);
    set(puddles.gain.gain, pour * 0.3);
    set(roof.gain.gain, pour * (place === "cabin" ? 0.75 : place === "car" ? 0.22 : 0));
    set(wash.gain.gain, boxed && place === "indoors" ? 0 : rain * Math.min(1, speed / 25) * (place === "cabin" ? 0.16 : 0.24), 0.15);
    set(wash.filter.frequency, 1300 + speed * 28, 0.15);
    const blow = gale * gust + rain * 0.12;
    set(wind.gain.gain, blow * 0.95, 0.5);
    set(wind.filter.frequency, 230 + 420 * gale * gust, 0.5);
    set(howl.gain.gain, gale * Math.max(0, gust - 0.45) * 0.9, 0.6);
    set(howl.filter.frequency, 520 + 420 * gust, 0.7);
  }
  return { update, thunder };
}
