#include "unpack.hpp"
#include <algorithm>

namespace util {
namespace {
struct Bits {
  const unsigned char *at, *end;
  uint64_t held = 0;
  int count = 0;
  void fill() {
    while (count <= 56) held |= uint64_t(at < end ? *at++ : 0) << count, count += 8;
  }
  unsigned take(int n) {
    if (count < n) fill();
    const unsigned v = unsigned(held & ((uint64_t(1) << n) - 1));
    held >>= n, count -= n;
    return v;
  }
};
// Codes of up to fifteen bits, looked up in one step.
struct Codes {
  std::vector<uint16_t> table = std::vector<uint16_t>(1 << 15); // the symbol, and how long its code is
  void build(const uint8_t* lengths, int n) {
    int many[16] = {}, next[16] = {};
    for (int i = 0; i < n; i++) many[lengths[i]]++;
    many[0] = 0;
    for (int l = 1, code = 0; l < 16; l++) next[l] = code = (code + many[l - 1]) << 1;
    std::fill(table.begin(), table.end(), uint16_t(0));
    for (int i = 0; i < n; i++) {
      const int l = lengths[i];
      if (!l) continue;
      int code = next[l]++, turned = 0;
      for (int b = 0; b < l; b++) turned |= (code >> b & 1) << (l - 1 - b);
      for (int k = turned; k < 1 << 15; k += 1 << l) table[size_t(k)] = uint16_t(i << 4 | l);
    }
  }
  int read(Bits& b) const {
    if (b.count < 15) b.fill();
    const uint16_t v = table[b.held & 32767];
    b.held >>= v & 15, b.count -= v & 15;
    return v >> 4;
  }
};
}
std::vector<uint8_t> unpack(std::span<const unsigned char> packed) {
  std::vector<uint8_t> out;
  if (packed.size() < 18 || packed[0] != 0x1f || packed[1] != 0x8b) return {packed.begin(), packed.end()};
  const unsigned char *p = packed.data() + 10, *end = packed.data() + packed.size() - 8;
  const int flags = packed[3];
  if (flags & 4) p += 2 + (p[0] | p[1] << 8);
  for (int text : {8, 16}) // the name of the file, and a remark
    if (flags & text)
      while (p < end && *p++) {
      }
  if (flags & 2) p += 2;
  out.reserve(size_t(end[4]) | size_t(end[5]) << 8 | size_t(end[6]) << 16 | size_t(end[7]) << 24);
  Bits b{p, end};
  static const uint16_t from[] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
  static const uint8_t more[] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
  static const uint16_t back[] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
  static const uint8_t extra[] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
  Codes letters, distances;
  for (bool last = false; !last;) {
    last = b.take(1);
    const unsigned kind = b.take(2);
    uint8_t lengths[320] = {};
    if (kind == 0) {
      b.take(b.count % 8);
      unsigned n = b.take(16);
      b.take(16);
      while (n--) out.push_back(uint8_t(b.take(8)));
      continue;
    }
    if (kind == 1) {
      for (int i = 0; i < 288; i++) lengths[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
      letters.build(lengths, 288);
      std::fill_n(lengths, 30, uint8_t(5));
      distances.build(lengths, 30);
    } else if (kind == 2) {
      const int many = int(b.take(5)) + 257, far = int(b.take(5)) + 1, codes = int(b.take(4)) + 4;
      static const uint8_t order[] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
      for (int i = 0; i < codes; i++) lengths[order[i]] = uint8_t(b.take(3));
      letters.build(lengths, 19);
      std::fill_n(lengths, 320, uint8_t(0));
      for (int i = 0; i < many + far;) {
        const int s = letters.read(b);
        if (s < 16) {
          lengths[i++] = uint8_t(s);
          continue;
        }
        const uint8_t v = s == 16 && i ? lengths[i - 1] : 0;
        for (int n = s == 16 ? 3 + int(b.take(2)) : s == 17 ? 3 + int(b.take(3)) : 11 + int(b.take(7)); n-- && i < 320;) lengths[i++] = v;
      }
      letters.build(lengths, many);
      distances.build(lengths + many, far);
    } else
      return {};
    for (int s; (s = letters.read(b)) != 256;) {
      if (s < 256) {
        out.push_back(uint8_t(s));
        continue;
      }
      if (s > 285) return {};
      const int n = from[s - 257] + int(b.take(more[s - 257])), d = distances.read(b);
      if (d > 29) return {};
      const size_t far = back[d] + b.take(extra[d]);
      if (far > out.size()) return {};
      for (int i = 0; i < n; i++) out.push_back(out[out.size() - far]);
    }
    if (b.at >= b.end && b.count <= 0) return {};
  }
  return out;
}
}
