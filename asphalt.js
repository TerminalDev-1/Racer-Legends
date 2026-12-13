import * as T from "three";

// Three tiles that give a road its relief, each repeating without a seam.
export const TILE = { stones: 2.4, wear: 24, swell: 46 };
const random = (seed) => () => (seed = (seed * 16807) % 2147483647) / 2147483647;

function tile(array, size, sharp, type = T.UnsignedByteType) {
  const map = new T.DataTexture(array, size, size, T.RGBAFormat, type);
  map.wrapS = map.wrapT = T.RepeatWrapping;
  map.magFilter = T.LinearFilter;
  map.minFilter = T.LinearMipmapLinearFilter;
  map.generateMipmaps = true;
  map.anisotropy = sharp;
  map.needsUpdate = true;
  return map;
}

// Crushed stone pressed into bitumen, 10 mm across.
// Red and green hold the slope, blue the shade of each stone, alpha the height.
export function stones(size = 1024, cells = 250) {
  const next = random(91),
    count = cells * cells,
    px = new Float32Array(count),
    py = new Float32Array(count),
    top = new Float32Array(count),
    tone = new Float32Array(count),
    wide = new Float32Array(count);
  for (let i = 0; i < count; i++) {
    px[i] = next();
    py[i] = next();
    // Some stones stand proud, others are buried in the binder.
    top[i] = 0.25 + 0.75 * next() ** 0.8;
    tone[i] = next();
    wide[i] = 0.5 + 0.26 * next();
  }
  const height = new Float32Array(size * size),
    shade = new Float32Array(size * size);
  for (let y = 0; y < size; y++)
    for (let x = 0; x < size; x++) {
      const u = (x / size) * cells,
        v = (y / size) * cells,
        cx = Math.floor(u),
        cy = Math.floor(v);
      let best = 0,
        colour = 0;
      for (let j = cy - 1; j <= cy + 1; j++)
        for (let i = cx - 1; i <= cx + 1; i++) {
          const id = ((j + cells) % cells) * cells + ((i + cells) % cells),
            dx = i + px[id] - u,
            dy = j + py[id] - v,
            d = (dx * dx + dy * dy) / (wide[id] * wide[id]);
          if (d >= 1) continue;
          const h = top[id] * Math.sqrt(1 - d);
          if (h > best) {
            best = h;
            colour = tone[id];
          }
        }
      height[y * size + x] = best;
      shade[y * size + x] = best > 0.12 ? colour : 0;
    }
  const data = new Uint8Array(size * size * 4),
    at = (x, y) => height[((y + size) % size) * size + ((x + size) % size)];
  for (let y = 0; y < size; y++)
    for (let x = 0; x < size; x++) {
      const i = y * size + x;
      const sx = (at(x + 1, y) - at(x - 1, y)) * 0.8,
        sy = (at(x, y + 1) - at(x, y - 1)) * 0.8;
      data[i * 4] = 127.5 + 127.5 * Math.max(-1, Math.min(1, sx));
      data[i * 4 + 1] = 127.5 + 127.5 * Math.max(-1, Math.min(1, sy));
      data[i * 4 + 2] = shade[i] * 255;
      data[i * 4 + 3] = height[i] * 255;
    }
  return tile(data, size, 2);
}

// What years of traffic leave behind.
// Red is open cracks, green is tar poured into old ones, blue is oil and dirt.
export function wear(size = 1024) {
  const next = random(407),
    canvas = document.createElement("canvas");
  canvas.width = canvas.height = size;
  const c = canvas.getContext("2d", { willReadFrequently: true }),
    data = new Uint8Array(size * size * 4).fill(255);
  const layer = (channel, draw) => {
    c.globalCompositeOperation = "source-over";
    c.fillStyle = "#000";
    c.fillRect(0, 0, size, size);
    c.strokeStyle = c.fillStyle = "#fff";
    c.lineCap = c.lineJoin = "round";
    draw();
    const from = c.getImageData(0, 0, size, size).data;
    for (let i = 0; i < size * size; i++) data[i * 4 + channel] = from[i * 4];
  };
  // Everything is drawn nine times, so strokes carry on across the edges.
  const around = (draw) => {
    for (const x of [-size, 0, size])
      for (const y of [-size, 0, size]) {
        c.save();
        c.translate(x, y);
        draw();
        c.restore();
      }
  };
  const wander = (length, step, turn) => {
    let x = next() * size,
      y = next() * size,
      a = next() * 6.283;
    const path = [[x, y]];
    for (let i = 0; i < length; i++) {
      a += (next() - 0.5) * turn;
      path.push([(x += Math.cos(a) * step), (y += Math.sin(a) * step)]);
    }
    return path;
  };
  const trace = (path, width) =>
    around(() => {
      c.lineWidth = width;
      c.beginPath();
      path.forEach(([x, y], i) => (i ? c.lineTo(x, y) : c.moveTo(x, y)));
      c.stroke();
    });
  layer(0, () => {
    for (let i = 0; i < 9; i++) {
      const path = wander(46, 7, 1.3);
      trace(path, 1.5);
      // Short branches leave the main crack at a steep angle.
      for (let k = 6; k < path.length; k += 9) {
        const [x, y] = path[k],
          a = next() * 6.283,
          side = [[x, y]];
        for (let n = 1; n < 6; n++) side.push([x + Math.cos(a) * 6 * n + (next() - 0.5) * 5, y + Math.sin(a) * 6 * n + (next() - 0.5) * 5]);
        trace(side, 1);
      }
    }
  });
  layer(1, () => {
    for (let i = 0; i < 4; i++) trace(wander(38, 11, 0.5), 4.2);
  });
  layer(2, () => {
    c.globalCompositeOperation = "lighter";
    for (let i = 0; i < 70; i++) {
      const x = next() * size,
        y = next() * size,
        r = 5 + next() ** 3 * 46,
        strong = 0.12 + 0.4 * next();
      around(() => {
        const g = c.createRadialGradient(x, y, 0, x, y, r);
        g.addColorStop(0, `rgba(255,255,255,${strong})`);
        g.addColorStop(0.6, `rgba(255,255,255,${strong * 0.6})`);
        g.addColorStop(1, "rgba(255,255,255,0)");
        c.fillStyle = g;
        c.fillRect(x - r, y - r, r * 2, r * 2);
      });
    }
  });
  return tile(data, size, 4);
}

// Broad dips and swells. Red and green hold the slope, blue the height and
// alpha the tone, in half floats, since the slopes are only a few per cent.
export function swell(size = 256) {
  const next = random(1187),
    height = new Float32Array(size * size),
    tone = new Float32Array(size * size);
  const add = (field, waves, amount) => {
    const grid = Float32Array.from({ length: waves * waves }, () => next() - 0.5),
      at = (x, y) => grid[(y % waves) * waves + (x % waves)],
      soft = (t) => t * t * t * (t * (t * 6 - 15) + 10);
    for (let y = 0; y < size; y++)
      for (let x = 0; x < size; x++) {
        const u = (x / size) * waves,
          v = (y / size) * waves,
          i = Math.floor(u),
          j = Math.floor(v),
          a = soft(u - i),
          b = soft(v - j);
        field[y * size + x] +=
          amount * ((at(i, j) * (1 - a) + at(i + 1, j) * a) * (1 - b) + (at(i, j + 1) * (1 - a) + at(i + 1, j + 1) * a) * b);
      }
  };
  for (const [waves, amount] of [[6, 0.16], [14, 0.085], [33, 0.032], [70, 0.011]]) add(height, waves, amount);
  for (const [waves, amount] of [[5, 0.6], [12, 0.5], [40, 0.35], [90, 0.25]]) add(tone, waves, amount);
  const metre = TILE.swell / size,
    at = (x, y) => height[((y + size) % size) * size + ((x + size) % size)],
    data = new Uint16Array(size * size * 4);
  for (let y = 0; y < size; y++)
    for (let x = 0; x < size; x++) {
      const i = y * size + x;
      [(at(x + 1, y) - at(x - 1, y)) / (2 * metre), (at(x, y + 1) - at(x, y - 1)) / (2 * metre), height[i], tone[i]].forEach(
        (n, k) => (data[i * 4 + k] = T.DataUtils.toHalfFloat(n)),
      );
    }
  return tile(data, size, 1, T.HalfFloatType);
}
