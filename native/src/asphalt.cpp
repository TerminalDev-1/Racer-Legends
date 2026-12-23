#include "asphalt.hpp"

struct Dice {
  long long seed;
  double operator()() { return double(seed = (seed * 16807) % 2147483647) / 2147483647; }
};
static T::Tex tile(std::vector<uint8_t> data, int size, double sharp, T::Texture::Format format = T::Texture::rgba) {
  T::Tex map = T::DataTexture(std::move(data), size, size, format);
  map->repeatX = map->repeatY = true;
  map->anisotropy = sharp;
  return map;
}
// Crushed stone pressed into bitumen, 10 mm across.
// Red and green hold the slope, blue the shade of each stone, alpha the height.
T::Tex stones(int size, int cells) {
  Dice next{91};
  const size_t count = size_t(cells) * size_t(cells), all = size_t(size) * size_t(size);
  std::vector<float> px(count), py(count), top(count), tone(count), wide(count), height(all), shade(all);
  for (size_t i = 0; i < count; i++) {
    px[i] = float(next());
    py[i] = float(next());
    // Some stones stand proud, others are buried in the binder.
    top[i] = float(0.25 + 0.75 * std::pow(next(), 0.8));
    tone[i] = float(next());
    wide[i] = float(0.5 + 0.26 * next());
  }
  for (int y = 0; y < size; y++)
    for (int x = 0; x < size; x++) {
      const float u = float(x) / float(size) * float(cells), v = float(y) / float(size) * float(cells);
      const int cx = int(u), cy = int(v);
      float best = 0, colour = 0;
      for (int j = cy - 1; j <= cy + 1; j++)
        for (int i = cx - 1; i <= cx + 1; i++) {
          const size_t id = size_t((j + cells) % cells * cells + (i + cells) % cells);
          const float dx = float(i) + px[id] - u, dy = float(j) + py[id] - v, d = (dx * dx + dy * dy) / (wide[id] * wide[id]);
          if (d >= 1) continue;
          const float h = top[id] * std::sqrt(1 - d);
          if (h > best) best = h, colour = tone[id];
        }
      height[size_t(y * size + x)] = best;
      shade[size_t(y * size + x)] = best > 0.12f ? colour : 0;
    }
  std::vector<uint8_t> data(all * 4);
  auto at = [&](int x, int y) { return height[size_t((y + size) % size * size + (x + size) % size)]; };
  for (int y = 0; y < size; y++)
    for (int x = 0; x < size; x++) {
      const size_t i = size_t(y * size + x);
      const double sx = (at(x + 1, y) - at(x - 1, y)) * 0.8, sy = (at(x, y + 1) - at(x, y - 1)) * 0.8;
      data[i * 4] = uint8_t(127.5 + 127.5 * util::clamp(sx, -1, 1));
      data[i * 4 + 1] = uint8_t(127.5 + 127.5 * util::clamp(sy, -1, 1));
      data[i * 4 + 2] = uint8_t(shade[i] * 255);
      data[i * 4 + 3] = uint8_t(height[i] * 255);
    }
  return tile(std::move(data), size, 2);
}

// What years of traffic leave behind.
// Red is open cracks, green is tar poured into old ones, blue is oil and dirt.
T::Tex wear(int size) {
  Dice next{407};
  Canvas c(size, size);
  using Path = std::vector<std::pair<double, double>>;
  std::vector<uint8_t> data(size_t(size) * size_t(size) * 4, 255);
  auto layer = [&](size_t channel, auto draw) {
    c.s.lighter = false;
    c.fillStyle = "#000";
    c.fillRect(0, 0, size, size);
    c.strokeStyle = c.fillStyle = "#fff";
    c.s.roundCap = c.s.roundJoin = true;
    draw();
    for (size_t i = 0; i < size_t(size) * size_t(size); i++) data[i * 4 + channel] = c.pixels[i * 4];
  };
  // Everything is drawn nine times, so strokes carry on across the edges.
  auto around = [&](auto draw) {
    for (int x : {-size, 0, size})
      for (int y : {-size, 0, size}) {
        c.save();
        c.translate(x, y);
        draw();
        c.restore();
      }
  };
  auto wander = [&](int length, double step, double turn) {
    double x = next() * size, y = next() * size, a = next() * 6.283;
    Path path{{x, y}};
    for (int i = 0; i < length; i++) {
      a += (next() - 0.5) * turn;
      x += std::cos(a) * step, y += std::sin(a) * step;
      path.push_back({x, y});
    }
    return path;
  };
  auto trace = [&](const Path& path, double width) {
    around([&] {
      c.lineWidth = width;
      c.beginPath();
      for (size_t i = 0; i < path.size(); i++) i ? c.lineTo(path[i].first, path[i].second) : c.moveTo(path[i].first, path[i].second);
      c.stroke();
    });
  };
  layer(0, [&] {
    for (int i = 0; i < 9; i++) {
      const Path path = wander(46, 7, 1.3);
      trace(path, 1.5);
      // Short branches leave the main crack at a steep angle.
      for (size_t k = 6; k < path.size(); k += 9) {
        const auto [x, y] = path[k];
        const double a = next() * 6.283;
        Path side{{x, y}};
        for (int n = 1; n < 6; n++) {
          const double sx = x + std::cos(a) * 6 * n + (next() - 0.5) * 5, sy = y + std::sin(a) * 6 * n + (next() - 0.5) * 5;
          side.push_back({sx, sy});
        }
        trace(side, 1);
      }
    }
  });
  layer(1, [&] {
    for (int i = 0; i < 4; i++) trace(wander(38, 11, 0.5), 4.2);
  });
  layer(2, [&] {
    c.s.lighter = true;
    for (int i = 0; i < 70; i++) {
      const double x = next() * size, y = next() * size, r = 5 + std::pow(next(), 3) * 46, strong = 0.12 + 0.4 * next();
      around([&] {
        Paint g = Canvas::createRadialGradient(x, y, 0, x, y, r);
        g.addColorStop(0, "rgba(255,255,255," + std::to_string(strong) + ")");
        g.addColorStop(0.6, "rgba(255,255,255," + std::to_string(strong * 0.6) + ")");
        g.addColorStop(1, "rgba(255,255,255,0)");
        c.fillStyle = g;
        c.fillRect(x - r, y - r, r * 2, r * 2);
      });
    }
  });
  return tile(std::move(data), size, 4);
}

// Broad dips and swells. Red and green hold the slope, blue the height and
// alpha the tone, in half floats, since the slopes are only a few per cent.
T::Tex swell(int size) {
  Dice next{1187};
  const size_t all = size_t(size) * size_t(size);
  std::vector<float> height(all), tone(all);
  auto add = [&](std::vector<float>& field, int waves, double amount) {
    std::vector<float> grid(size_t(waves * waves));
    for (float& g : grid) g = float(next() - 0.5);
    auto at = [&](int x, int y) { return double(grid[size_t(y % waves * waves + x % waves)]); };
    auto soft = [](double t) { return t * t * t * (t * (t * 6 - 15) + 10); };
    for (int y = 0; y < size; y++)
      for (int x = 0; x < size; x++) {
        const double u = double(x) / size * waves, v = double(y) / size * waves;
        const int i = int(u), j = int(v);
        const double a = soft(u - i), b = soft(v - j);
        field[size_t(y * size + x)] += float(amount * ((at(i, j) * (1 - a) + at(i + 1, j) * a) * (1 - b) + (at(i, j + 1) * (1 - a) + at(i + 1, j + 1) * a) * b));
      }
  };
  for (auto [waves, amount] : {std::pair{6, 0.16}, {14, 0.085}, {33, 0.032}, {70, 0.011}}) add(height, waves, amount);
  for (auto [waves, amount] : {std::pair{5, 0.6}, {12, 0.5}, {40, 0.35}, {90, 0.25}}) add(tone, waves, amount);
  const double metre = TILE::swell / size;
  auto at = [&](int x, int y) { return double(height[size_t((y + size) % size * size + (x + size) % size)]); };
  std::vector<uint8_t> data(all * 8);
  for (int y = 0; y < size; y++)
    for (int x = 0; x < size; x++) {
      const size_t i = size_t(y * size + x);
      const double four[4] = {(at(x + 1, y) - at(x - 1, y)) / (2 * metre), (at(x, y + 1) - at(x, y - 1)) / (2 * metre), height[i], tone[i]};
      for (size_t k = 0; k < 4; k++) {
        const uint16_t h = T::toHalfFloat(four[k]);
        data[(i * 4 + k) * 2] = uint8_t(h & 255), data[(i * 4 + k) * 2 + 1] = uint8_t(h >> 8);
      }
    }
  return tile(std::move(data), size, 1, T::Texture::half);
}
