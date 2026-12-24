// Draws the icon in every size Windows asks for. draw-icon <racer.ico> [folder for pictures]
#include "icon.hpp"
#include <cstdio>
#include <string>

int main(int argc, char** argv) {
  if (argc < 2) return 1;
  std::vector<uint8_t> list, data;
  auto put = [](std::vector<uint8_t>& to, uint32_t v, int bytes) {
    for (int i = 0; i < bytes; i++) to.push_back(uint8_t(v >> 8 * i));
  };
  const int sizes[] = {256, 128, 96, 64, 48, 40, 32, 24, 20, 16}, n = int(std::size(sizes));
  put(list, 0, 2), put(list, 1, 2), put(list, uint32_t(n), 2);
  for (const int s : sizes) {
    // Drawn four times as big and then made smaller, which is softer on the eye.
    Canvas c(s, s);
    Canvas plain(s * 4, s * 4);
    plain.scale(4, 4);
    drawIcon(plain, 0, 0, s);
    for (int y = 0; y < s; y++)
      for (int x = 0; x < s; x++) {
        double sum[4] = {};
        for (int v = 0; v < 4; v++)
          for (int u = 0; u < 4; u++) {
            const uint8_t* p = &plain.pixels[size_t((y * 4 + v) * s * 4 + x * 4 + u) * 4];
            for (int k = 0; k < 3; k++) sum[k] += p[k] * p[3];
            sum[3] += p[3];
          }
        uint8_t* to = &c.pixels[size_t(y * s + x) * 4];
        for (int k = 0; k < 3; k++) to[k] = sum[3] ? uint8_t(sum[k] / sum[3] + 0.5) : 0;
        to[3] = uint8_t(sum[3] / 16 + 0.5);
      }
    const uint32_t mask = uint32_t((s + 31) / 32 * 4 * s), bytes = 40 + uint32_t(s * s) * 4 + mask;
    put(list, uint32_t(s & 255), 1), put(list, uint32_t(s & 255), 1), put(list, 0, 2), put(list, 1, 2), put(list, 32, 2);
    put(list, bytes, 4), put(list, uint32_t(6 + 16 * n) + uint32_t(data.size()), 4);
    put(data, 40, 4), put(data, uint32_t(s), 4), put(data, uint32_t(2 * s), 4), put(data, 1, 2), put(data, 32, 2);
    for (int i = 0; i < 6; i++) put(data, 0, 4);
    for (int y = s; y--;)
      for (int x = 0; x < s; x++) {
        const uint8_t* p = &c.pixels[size_t(y * s + x) * 4];
        data.insert(data.end(), {p[2], p[1], p[0], p[3]});
      }
    data.insert(data.end(), mask, 0);
    if (argc > 2)
      if (FILE* f = std::fopen((std::string(argv[2]) + "/icon-" + std::to_string(s) + ".pam").c_str(), "wb")) {
        std::fwrite(c.pixels.data(), 1, c.pixels.size(), f);
        std::fclose(f);
      }
  }
  FILE* f = std::fopen(argv[1], "wb");
  if (!f) return 1;
  std::fwrite(list.data(), 1, list.size(), f);
  std::fwrite(data.data(), 1, data.size(), f);
  return std::fclose(f);
}
