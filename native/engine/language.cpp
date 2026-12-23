#include "language.hpp"
#include "crew.hpp"
#include "numbers.hpp"
#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <map>
#include <queue>
#include <stdexcept>
#include <unordered_map>

using namespace numbers;

namespace {
// The shape of LFM3 1.7B. The file is checked against it.
constexpr int LAYERS = 24, WIDTH = 2048, INNER = 7680, HEADS = 16, GROUPS = 4, HEAD = WIDTH / HEADS;
constexpr int LOOK = 7;       // how many words the short layers see
constexpr int WINDOW = 256;   // and the ones that look back a little further
constexpr int LONGEST = 4608; // words in one memory
constexpr int BATCH = 128;    // words read at once
constexpr float TINY = 1e-5f;
constexpr int ROWS = 16; // rows of a matrix that are worked out together

// ---- Matrices ----

bool vnni() {
  static const bool yes = __builtin_cpu_supports("avx512f") && __builtin_cpu_supports("avx512bw") && __builtin_cpu_supports("avx512vl") && __builtin_cpu_supports("avx512vnni");
  return yes;
}

// Numbers rounded to whole ones between -127 and 127, with one scale for
// every `span` of them, and the sum of every `part`.
struct Rounded {
  int span, part, stride = 0;
  std::vector<int8_t> whole;
  std::vector<float> scale;
  std::vector<int> sums;
  Rounded(int span, int part) : span(span), part(part) {}
  void size(int n, int width) {
    stride = width;
    whole.resize(size_t(n) * width);
    scale.resize(size_t(n) * width / span);
    sums.resize(size_t(n) * width / part);
  }
  void row(int t, const float* x) {
    for (int b = 0; b < stride / span; b++) {
      const float* from = x + b * span;
      int8_t* to = &whole[size_t(t) * stride + b * span];
      V big = all(0);
      for (int i = 0; i < span; i += 8) big = _mm256_max_ps(big, _mm256_andnot_ps(all(-0.f), load(from + i)));
      alignas(32) float most[8];
      _mm256_store_ps(most, big);
      const float peak = *std::max_element(most, most + 8);
      const float step = peak / 127, inverse = step ? 1 / step : 0;
      scale[size_t(t) * stride / span + b] = span == 32 ? _cvtsh_ss(_cvtss_sh(step, 0)) : step;
      for (int i = 0; i < span; i += 8) {
        __m256i v = _mm256_cvtps_epi32(_mm256_mul_ps(load(from + i), all(inverse)));
        __m128i s = _mm_packs_epi32(_mm256_castsi256_si128(v), _mm256_extracti128_si256(v, 1));
        _mm_storel_epi64((__m128i*)(to + i), _mm_packs_epi16(s, s));
      }
      for (int p = 0; p < span; p += part) {
        int s = 0;
        for (int i = 0; i < part; i++) s += to[p + i];
        sums[(size_t(t) * stride + b * span + p) / part] = s;
      }
    }
  }
};

// A matrix of four bit numbers. Sixteen rows are woven together, four numbers
// of each at a time, because that is how the processor likes to add them up.
struct Four {
  static constexpr int SPAN = 32;
  static constexpr size_t PIECE = 2 * ROWS + SPAN / 2 * ROWS; // sixteen scales, then the numbers
  int rows = 0, columns = 0;
  Block<uint8_t> data;
  const uint8_t* group(int g) const { return data.data + size_t(g) * (columns / SPAN) * PIECE; }

  void fill(const std::vector<uint8_t>& raw, int r, int c, Crew& crew) {
    rows = r, columns = c;
    constexpr size_t FROM = 2 + SPAN / 2;
    const size_t line = columns / SPAN * FROM;
    if (rows % ROWS || columns % SPAN || raw.size() != line * rows) throw std::runtime_error("a matrix has the wrong size");
    data = Block<uint8_t>(size_t(rows) / ROWS * (columns / SPAN) * PIECE);
    crew.share(rows / ROWS, [&](int g) {
      uint8_t* to = data.data + size_t(g) * (columns / SPAN) * PIECE;
      for (int b = 0; b < columns / SPAN; b++, to += PIECE)
        for (int r = 0; r < ROWS; r++) {
          const uint8_t* from = &raw[(size_t(g) * ROWS + r) * line + b * FROM];
          std::memcpy(to + 2 * r, from, 2);
          auto number = [&](int i) { return i < 16 ? from[2 + i] & 15 : from[2 + i - 16] >> 4; };
          for (int k = 0; k < 4; k++)
            for (int i = 0; i < 4; i++) to[2 * ROWS + k * 64 + r * 4 + i] = uint8_t(number(8 * k + i) | number(8 * k + 4 + i) << 4);
        }
    });
  }
};

// The list of words, with six bit numbers kept as whole bytes. Each row is
// what one word means, and also how it is recognised at the end.
struct Six {
  static constexpr int SPAN = 256, PART = 16;
  static constexpr size_t PIECE = 4 * ROWS + SPAN / PART * ROWS + SPAN * ROWS;
  int rows = 0, columns = 0;
  Block<uint8_t> data;
  const uint8_t* group(int g) const { return data.data + size_t(g) * (columns / SPAN) * PIECE; }

  void fill(std::ifstream& file, int r, int c, Crew& crew) {
    rows = r, columns = c;
    constexpr size_t FROM = SPAN / 2 + SPAN / 4 + SPAN / PART + 2;
    const size_t line = columns / SPAN * FROM;
    if (rows % ROWS || columns % SPAN) throw std::runtime_error("the word list has the wrong size");
    data = Block<uint8_t>(size_t(rows) / ROWS * (columns / SPAN) * PIECE);
    constexpr int CHUNK = 256;
    std::vector<uint8_t> raw(line * ROWS * CHUNK);
    for (int first = 0; first < rows / ROWS; first += CHUNK) {
      const int count = std::min(CHUNK, rows / ROWS - first);
      file.read((char*)raw.data(), line * ROWS * count);
      crew.share(count, [&](int g) {
        uint8_t* to = data.data + size_t(first + g) * (columns / SPAN) * PIECE;
        for (int b = 0; b < columns / SPAN; b++, to += PIECE)
          for (int r = 0; r < ROWS; r++) {
            const uint8_t *low = &raw[(size_t(g) * ROWS + r) * line + b * FROM], *high = low + SPAN / 2, *scales = high + SPAN / 4;
            uint16_t step;
            std::memcpy(&step, scales + SPAN / PART, 2);
            const float whole = _cvtsh_ss(step);
            std::memcpy(to + 4 * r, &whole, 4);
            for (int p = 0; p < SPAN / PART; p++) to[4 * ROWS + p * ROWS + r] = scales[p];
            for (int i = 0; i < SPAN; i++) {
              const int j = i % 128, at = i / 128 * 64 + j % 64, up = i / 128 * 32 + j % 32;
              const int v = (j < 64 ? low[at] & 15 : low[at] >> 4) | (high[up] >> (j / 32 * 2) & 3) << 4;
              to[(4 + SPAN / PART) * ROWS + i / 4 * 64 + r * 4 + i % 4] = uint8_t(v);
            }
          }
      });
    }
  }
  void row(int index, float* out) const {
    const uint8_t* from = group(index / ROWS);
    const int r = index % ROWS;
    for (int b = 0; b < columns / SPAN; b++, from += PIECE) {
      float whole;
      std::memcpy(&whole, from + 4 * r, 4);
      const int8_t* scales = (const int8_t*)from + 4 * ROWS;
      const uint8_t* v = from + (4 + SPAN / PART) * ROWS;
      for (int i = 0; i < SPAN; i++) *out++ = whole * scales[i / PART * ROWS + r] * (int(v[i / 4 * 64 + r * 4 + i % 4]) - 32);
    }
  }
};

inline int four(const int8_t* p) {
  int v;
  std::memcpy(&v, p, 4);
  return v;
}

// Sixteen rows times up to six words at once, for processors with AVX-512.
template <int N>
__attribute__((target("avx512f,avx512bw,avx512vl,avx512vnni"))) void fourWide(const uint8_t* m, int blocks, const Rounded& x, int first, float* const* out) {
  const int8_t* v[N];
  const float* scale[N];
  const int* sums[N];
  __m512 total[N];
  for (int t = 0; t < N; t++) {
    v[t] = &x.whole[size_t(first + t) * x.stride];
    scale[t] = &x.scale[size_t(first + t) * blocks];
    sums[t] = &x.sums[size_t(first + t) * blocks];
    total[t] = _mm512_setzero_ps();
  }
  const __m512i low = _mm512_set1_epi8(15);
  for (int b = 0; b < blocks; b++, m += Four::PIECE) {
    __m512i a[N];
#pragma GCC unroll 8
    for (int t = 0; t < N; t++) a[t] = _mm512_set1_epi32(-8 * sums[t][b]);
#pragma GCC unroll 4
    for (int k = 0; k < 4; k++) {
      const __m512i w = _mm512_loadu_si512(m + 2 * ROWS + k * 64), w0 = _mm512_and_si512(w, low), w1 = _mm512_and_si512(_mm512_srli_epi16(w, 4), low);
#pragma GCC unroll 8
      for (int t = 0; t < N; t++) {
        a[t] = _mm512_dpbusd_epi32(a[t], w0, _mm512_set1_epi32(four(v[t] + b * 32 + k * 8)));
        a[t] = _mm512_dpbusd_epi32(a[t], w1, _mm512_set1_epi32(four(v[t] + b * 32 + k * 8 + 4)));
      }
    }
    const __m512 steps = _mm512_cvtph_ps(_mm256_loadu_si256((const __m256i*)m));
#pragma GCC unroll 8
    for (int t = 0; t < N; t++) total[t] = _mm512_fmadd_ps(_mm512_cvtepi32_ps(a[t]), _mm512_mul_ps(steps, _mm512_set1_ps(scale[t][b])), total[t]);
  }
  for (int t = 0; t < N; t++) _mm512_storeu_ps(out[t], total[t]);
}
// The same for older processors, eight rows and two words at a time.
inline __m256i add(__m256i a, __m256i w, int x) { return _mm256_add_epi32(a, _mm256_madd_epi16(_mm256_maddubs_epi16(w, _mm256_set1_epi32(x)), _mm256_set1_epi16(1))); }
template <int N>
void fourNarrow(const uint8_t* m, int blocks, const Rounded& x, int first, float* const* out) {
  const __m256i low = _mm256_set1_epi8(15);
  for (int side = 0; side < 2; side++) {
    V total[N];
    for (int t = 0; t < N; t++) total[t] = _mm256_setzero_ps();
    const uint8_t* p = m;
    for (int b = 0; b < blocks; b++, p += Four::PIECE) {
      __m256i a[N];
      for (int t = 0; t < N; t++) a[t] = _mm256_set1_epi32(-8 * x.sums[size_t(first + t) * blocks + b]);
#pragma GCC unroll 4
      for (int k = 0; k < 4; k++) {
        const __m256i w = _mm256_loadu_si256((const __m256i*)(p + 2 * ROWS + k * 64 + side * 32)), w0 = _mm256_and_si256(w, low),
                      w1 = _mm256_and_si256(_mm256_srli_epi16(w, 4), low);
#pragma GCC unroll 4
        for (int t = 0; t < N; t++) {
          const int8_t* v = &x.whole[size_t(first + t) * x.stride + b * 32 + k * 8];
          a[t] = add(add(a[t], w0, four(v)), w1, four(v + 4));
        }
      }
      const V steps = half((const uint16_t*)p + side * 8);
      for (int t = 0; t < N; t++) total[t] = _mm256_fmadd_ps(_mm256_cvtepi32_ps(a[t]), _mm256_mul_ps(steps, all(x.scale[size_t(first + t) * blocks + b])), total[t]);
    }
    for (int t = 0; t < N; t++) store(out[t] + side * 8, total[t]);
  }
}

__attribute__((target("avx512f,avx512bw,avx512vl,avx512vnni"))) void sixWide(const uint8_t* m, int blocks, const Rounded& x, float* out) {
  __m512 total = _mm512_setzero_ps();
  for (int b = 0; b < blocks; b++, m += Six::PIECE) {
    const uint8_t* w = m + (4 + Six::SPAN / Six::PART) * ROWS;
    const int8_t* v = &x.whole[size_t(b) * Six::SPAN];
    __m512i whole = _mm512_setzero_si512();
    for (int p = 0; p < Six::SPAN / Six::PART; p++) {
      __m512i a = _mm512_set1_epi32(-32 * x.sums[b * (Six::SPAN / Six::PART) + p]);
#pragma GCC unroll 4
      for (int k = 0; k < 4; k++) a = _mm512_dpbusd_epi32(a, _mm512_loadu_si512(w + (p * 4 + k) * 64), _mm512_set1_epi32(four(v + p * 16 + k * 4)));
      whole = _mm512_add_epi32(whole, _mm512_mullo_epi32(a, _mm512_cvtepi8_epi32(_mm_loadu_si128((const __m128i*)(m + 4 * ROWS + p * ROWS)))));
    }
    total = _mm512_fmadd_ps(_mm512_cvtepi32_ps(whole), _mm512_mul_ps(_mm512_loadu_ps(m), _mm512_set1_ps(x.scale[b])), total);
  }
  _mm512_storeu_ps(out, total);
}
void sixNarrow(const uint8_t* m, int blocks, const Rounded& x, float* out) {
  for (int side = 0; side < 2; side++) {
    V total = _mm256_setzero_ps();
    const uint8_t* from = m;
    for (int b = 0; b < blocks; b++, from += Six::PIECE) {
      const uint8_t* w = from + (4 + Six::SPAN / Six::PART) * ROWS + side * 32;
      const int8_t* v = &x.whole[size_t(b) * Six::SPAN];
      __m256i whole = _mm256_setzero_si256();
      for (int p = 0; p < Six::SPAN / Six::PART; p++) {
        __m256i a = _mm256_set1_epi32(-32 * x.sums[b * (Six::SPAN / Six::PART) + p]);
#pragma GCC unroll 4
        for (int k = 0; k < 4; k++) a = add(a, _mm256_loadu_si256((const __m256i*)(w + (p * 4 + k) * 64)), four(v + p * 16 + k * 4));
        whole = _mm256_add_epi32(whole, _mm256_mullo_epi32(a, _mm256_cvtepi8_epi32(_mm_loadl_epi64((const __m128i*)(from + 4 * ROWS + p * ROWS + side * 8)))));
      }
      total = _mm256_fmadd_ps(_mm256_cvtepi32_ps(whole), _mm256_mul_ps(load((const float*)from + side * 8), all(x.scale[b])), total);
    }
    store(out + side * 8, total);
  }
}

// out[word][row] = the sum of matrix[row][column] * in[word][column]
void multiply(const Four& m, const float* in, int words, float* out, Crew& crew) {
  static thread_local Rounded x{Four::SPAN, Four::SPAN};
  Rounded& r = x; // the helpers have to see this thread's copy
  r.size(words, m.columns);
  crew.share(words, [&](int t) { r.row(t, in + size_t(t) * m.columns); });
  const bool wide = vnni();
  const int blocks = m.columns / Four::SPAN, groups = m.rows / ROWS, chunk = std::max(1, groups / (crew.size() * 8));
  crew.share((groups + chunk - 1) / chunk, [&](int c) {
    for (int g = c * chunk; g < std::min(groups, (c + 1) * chunk); g++) {
      for (int t = 0; t < words;) {
        float* to[6];
        const int n = std::min(wide ? 6 : 2, words - t);
        for (int i = 0; i < n; i++) to[i] = out + size_t(t + i) * m.rows + g * ROWS;
        const uint8_t* from = m.group(g);
        if (!wide)
          n == 2 ? fourNarrow<2>(from, blocks, r, t, to) : fourNarrow<1>(from, blocks, r, t, to);
        else if (n == 6)
          fourWide<6>(from, blocks, r, t, to);
        else if (n == 5)
          fourWide<5>(from, blocks, r, t, to);
        else if (n == 4)
          fourWide<4>(from, blocks, r, t, to);
        else if (n == 3)
          fourWide<3>(from, blocks, r, t, to);
        else if (n == 2)
          fourWide<2>(from, blocks, r, t, to);
        else
          fourWide<1>(from, blocks, r, t, to);
        t += n;
      }
    }
  });
}
void multiply(const Six& m, const float* in, float* out, Crew& crew) {
  Rounded x{Six::SPAN, Six::PART};
  x.size(1, m.columns);
  x.row(0, in);
  const int groups = m.rows / ROWS, chunk = 64;
  crew.share((groups + chunk - 1) / chunk, [&](int c) {
    for (int g = c * chunk; g < std::min(groups, (c + 1) * chunk); g++)
      vnni() ? sixWide(m.group(g), m.columns / Six::SPAN, x, out + g * ROWS) : sixNarrow(m.group(g), m.columns / Six::SPAN, x, out + g * ROWS);
  });
}

// Brings a row to the same loudness, then weighs it.
void level(float* x, const float* weight, int n) {
  const V scale = all(1 / std::sqrt(dot(x, x, n) / n + TINY));
  for (int i = 0; i < n; i += 8) store(x + i, _mm256_mul_ps(_mm256_mul_ps(load(x + i), scale), load(weight + i)));
}

// ---- Letters ----

struct Letter {
  uint32_t code;
  int at, length;
};
std::vector<Letter> letters(std::string_view text) {
  std::vector<Letter> out;
  for (size_t i = 0; i < text.size();) {
    const uint8_t c = text[i];
    size_t n = c < 0x80 ? 1 : c >> 5 == 6 ? 2 : c >> 4 == 14 ? 3 : c >> 3 == 30 ? 4 : 1;
    if (i + n > text.size()) n = 1;
    uint32_t code = n == 1 ? c : c & (0x7f >> n);
    for (size_t k = 1; k < n; k++) code = code << 6 | (text[i + k] & 63);
    out.push_back({code, (int)i, (int)n});
    i += n;
  }
  return out;
}
bool blank(uint32_t c) {
  return c == ' ' || (c >= 9 && c <= 13) || c == 0x85 || c == 0xa0 || c == 0x1680 || (c >= 0x2000 && c <= 0x200a) || c == 0x2028 || c == 0x2029 || c == 0x202f || c == 0x205f ||
         c == 0x3000;
}
bool line(uint32_t c) { return c == '\r' || c == '\n'; }
bool digit(uint32_t c) {
  return (c >= '0' && c <= '9') || c == 0xb2 || c == 0xb3 || c == 0xb9 || (c >= 0xbc && c <= 0xbe) || (c >= 0x660 && c <= 0x669) || (c >= 0x6f0 && c <= 0x6f9) ||
         (c >= 0x966 && c <= 0x96f);
}
bool alphabetic(uint32_t c) {
  if (c < 0x80) return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
  if (blank(c) || digit(c)) return false;
  if (c < 0xc0) return c == 0xaa || c == 0xb5 || c == 0xba;
  auto in = [&](uint32_t lo, uint32_t hi) { return c >= lo && c <= hi; };
  return !(c == 0xd7 || c == 0xf7 || in(0x300, 0x36f) || in(0x600, 0x61f) || in(0x64b, 0x65f) || c == 0x66a || c == 0x66b || c == 0x66c || c == 0x670 || c == 0x6d4 ||
           in(0x900, 0x903) || in(0x93a, 0x93c) || in(0x93e, 0x94f) || in(0x951, 0x957) || in(0x962, 0x965) || in(0x2000, 0x2bff) || in(0x3001, 0x3004) || in(0x3008, 0x3020) ||
           in(0xd800, 0xf8ff) || in(0xfe00, 0xfe6f) || in(0xff01, 0xff20) || c >= 0x1f000);
}
// Cuts text the way the model was taught: words with the space in front of
// them, numbers of up to three digits, runs of signs and runs of space.
std::vector<std::string_view> chop(std::string_view text) {
  const auto t = letters(text);
  const int n = (int)t.size();
  auto code = [&](int i) { return i < n ? t[i].code : 0u; };
  auto letter = [&](int i) { return i < n && alphabetic(t[i].code); };
  auto sign = [&](int i) { return i < n && !blank(t[i].code) && !alphabetic(t[i].code) && !digit(t[i].code); };
  auto low = [&](int i) { return code(i) < 0x80 ? code(i) | 32 : code(i); };
  std::vector<std::string_view> out;
  for (int i = 0; i < n;) {
    int j = i;
    if (code(i) == '\'') {
      const uint32_t a = low(i + 1), b = low(i + 2);
      if (a == 's' || a == 't' || a == 'm' || a == 'd')
        j = i + 2;
      else if ((a == 'r' && b == 'e') || (a == 'v' && b == 'e') || (a == 'l' && b == 'l'))
        j = i + 3;
    }
    if (j == i && (letter(i) || (!line(code(i)) && !digit(code(i)) && letter(i + 1)))) {
      for (j = i + 1; letter(j);) j++;
    }
    if (j == i && digit(code(i)))
      for (; j < n && j < i + 3 && digit(code(j));) j++;
    if (j == i && (sign(i) || (code(i) == ' ' && sign(i + 1)))) {
      for (j = i + 1; sign(j);) j++;
      while (j < n && line(code(j))) j++;
    }
    if (j == i) {
      int end = i, last = -1;
      for (; end < n && blank(code(end)); end++)
        if (line(code(end))) last = end;
      j = last >= 0 ? last + 1 : end < n && end - i > 1 ? end - 1 : std::max(end, i + 1);
    }
    out.push_back(text.substr(t[i].at, (j < n ? t[j].at : text.size()) - t[i].at));
    i = j;
  }
  return out;
}
void utf8(std::string& out, uint32_t c) {
  if (c < 0x80)
    out += char(c);
  else
    out += char(0xc0 | c >> 6), out += char(0x80 | (c & 63));
}
// Every byte has a letter that stands for it in the model's own word list.
const std::array<std::string, 256>& disguise() {
  static const auto table = [] {
    std::array<std::string, 256> out;
    int extra = 0;
    for (int b = 0; b < 256; b++) utf8(out[b], (b >= 33 && b <= 126) || (b >= 161 && b <= 172) || b >= 174 ? b : 256 + extra++);
    return out;
  }();
  return table;
}
}

// ---- What is remembered ----

struct Memory::Notes {
  // For each looking layer and group of heads: one row for every word.
  Block<uint16_t> keys, values;
  // The short layers only need the last few words.
  using Recent = std::vector<float>;
  Recent recent = Recent(size_t(LAYERS) * (LOOK - 1) * WIDTH);
  struct Mark {
    int length;
    Recent recent;
  };
  std::vector<Mark> marks; // places to go back to
  static constexpr int LOOKING = 11;
  static size_t place(int layer, int group, int word) { return ((size_t(layer / 2 - 1) * GROUPS + group) * LONGEST + word) * HEAD; }
  Notes() : keys(size_t(LOOKING) * GROUPS * LONGEST * HEAD), values(size_t(LOOKING) * GROUPS * LONGEST * HEAD) {}
};
Memory::Memory() : notes(new Notes) {}
Memory::Memory(Memory&&) noexcept = default;
Memory::~Memory() = default;

// ---- The model ----

static bool looking(int layer) { return layer >= 2 && layer % 2 == 0; }
static bool near(int layer) { return layer >= 4 && layer % 4 == 0; } // only the last 256 words

struct Language::Model {
  Crew crew;
  std::vector<std::string> words;
  std::vector<int> kinds;
  std::unordered_map<std::string_view, int> index;
  std::vector<std::string> merges;
  std::unordered_map<std::string_view, int> ranks;
  std::vector<std::pair<std::string_view, int>> marks; // the longest first
  int start = 0, end = 0;

  struct Layer {
    Four gate, up, down; // the thinking part
    Four in, out;        // the listening part
    Four q, k, v, heads; // the looking part
    std::vector<float> before, after, thinkBefore, thinkAfter, qLevel, kLevel, kernel;
  } layers[LAYERS];
  Six list;
  std::vector<float> last;
  Block<float> turnFar, turnNear; // cosine and sine for every place in the text
  std::vector<float> chances;

  explicit Model(int threads) : crew(threads) {}
  void open(const std::string& path);
  void think(Memory::Notes& notes, int at, std::span<const int> tokens, bool answer);
  void look(Memory::Notes& notes, int l, int at, int n, std::vector<float>& h);
  void listen(Memory::Notes& notes, int l, int n, std::vector<float>& h);
};

bool Language::possible() { return __builtin_cpu_supports("avx2") && __builtin_cpu_supports("fma") && __builtin_cpu_supports("f16c"); }

void Language::Model::open(const std::string& path) {
  std::ifstream file(path, std::ios::binary);
  if (!file) throw std::runtime_error("cannot open " + path);
  auto get = [&]<class X>(X) {
    X v{};
    file.read((char*)&v, sizeof v);
    return v;
  };
  auto u32 = [&] { return get(uint32_t()); };
  auto u64 = [&] { return get(uint64_t()); };
  auto text = [&] {
    const uint64_t n = u64();
    if (!file || n > (1 << 24)) throw std::runtime_error("the file is damaged");
    std::string s(n, 0);
    file.read(s.data(), n);
    return s;
  };
  if (u32() != 0x46554747 || u32() != 3) throw std::runtime_error("not a GGUF file");
  const uint64_t tensors = u64(), facts = u64();
  std::map<std::string, double> known;
  std::map<std::string, std::string> said;
  auto number = [&](uint32_t kind) -> double {
    switch (kind) {
      case 0:
        return get(uint8_t());
      case 1:
        return get(int8_t());
      case 2:
        return get(uint16_t());
      case 3:
        return get(int16_t());
      case 4:
        return u32();
      case 5:
        return get(int32_t());
      case 6:
        return get(float());
      case 7:
        return get(uint8_t());
      case 10:
        return double(u64());
      case 11:
        return double(get(int64_t()));
      case 12:
        return get(double());
    }
    throw std::runtime_error("the file is damaged");
  };
  for (uint64_t i = 0; i < facts; i++) {
    const std::string name = text();
    const uint32_t kind = u32();
    if (kind == 8)
      said[name] = text();
    else if (kind == 9) {
      const uint32_t of = u32();
      const uint64_t n = u64();
      for (uint64_t k = 0; k < n; k++) {
        if (of == 8) {
          std::string s = text();
          if (name == "tokenizer.ggml.tokens")
            words.push_back(std::move(s));
          else if (name == "tokenizer.ggml.merges")
            merges.push_back(std::move(s));
        } else {
          const double v = number(of);
          if (name == "tokenizer.ggml.token_type")
            kinds.push_back(int(v));
          else if (k < 64)
            known[name + "." + std::to_string(k)] = v;
        }
      }
    } else
      known[name] = number(kind);
    if (!file) throw std::runtime_error("the file is damaged");
  }
  bool fits = said["general.architecture"] == "lfm3" && known["lfm3.block_count"] == LAYERS && known["lfm3.embedding_length"] == WIDTH &&
              known["lfm3.feed_forward_length"] == INNER && known["lfm3.attention.head_count"] == HEADS && known["lfm3.shortconv.l_cache"] == LOOK &&
              known["lfm3.attention.sliding_window"] == WINDOW && kinds.size() == words.size();
  for (int l = 0; l < LAYERS; l++) {
    const std::string n = "." + std::to_string(l);
    fits = fits && known["lfm3.attention.head_count_kv" + n] == (looking(l) ? GROUPS : 0) && known["lfm3.attention.sliding_window_pattern" + n] == near(l);
  }
  if (!fits) throw std::runtime_error("this is not LFM3 1.7B");
  start = int(known["tokenizer.ggml.bos_token_id"]);
  end = int(known["tokenizer.ggml.eos_token_id"]);
  index.reserve(words.size());
  for (int i = 0; i < (int)words.size(); i++) {
    index.emplace(words[i], i);
    if (kinds[i] == 3 || kinds[i] == 4) marks.push_back({words[i], i});
  }
  std::stable_sort(marks.begin(), marks.end(), [](auto& a, auto& b) { return a.first.size() > b.first.size(); });
  ranks.reserve(merges.size());
  for (int i = 0; i < (int)merges.size(); i++) ranks.emplace(merges[i], i);

  struct Place {
    uint64_t rows, columns, at;
    uint32_t kind;
  };
  std::map<std::string, Place> places;
  for (uint64_t i = 0; i < tensors; i++) {
    const std::string name = text();
    const uint32_t axes = u32();
    uint64_t size[2] = {1, 1};
    if (axes > 2) throw std::runtime_error("the file is damaged");
    for (uint32_t a = 0; a < axes; a++) size[a] = u64();
    const uint32_t kind = u32();
    places[name] = {size[1], size[0], u64(), kind};
  }
  const uint64_t base = (uint64_t(file.tellg()) + 31) / 32 * 32;
  auto find = [&](const std::string& name, uint32_t kind, uint64_t rows, uint64_t columns) {
    const auto it = places.find(name);
    if (it == places.end() || it->second.kind != kind || it->second.rows != rows || it->second.columns != columns) throw std::runtime_error("this is not LFM3 1.7B: " + name);
    file.seekg(base + it->second.at);
  };
  auto plain = [&](const std::string& name, int rows, int columns) {
    find(name, 0, rows, columns);
    std::vector<float> v(size_t(rows) * columns);
    file.read((char*)v.data(), v.size() * 4);
    return v;
  };
  std::vector<uint8_t> raw;
  auto matrix = [&](Four& m, const std::string& name, int rows, int columns) {
    find(name, 2, rows, columns);
    raw.resize(size_t(rows) * columns / 32 * 18);
    file.read((char*)raw.data(), raw.size());
    m.fill(raw, rows, columns, crew);
  };
  last = plain("output_norm.weight", 1, WIDTH);
  const auto slower = plain("rope_freqs.weight", 1, HEAD / 2);
  find("token_embd.weight", 14, words.size(), WIDTH);
  list.fill(file, (int)words.size(), WIDTH, crew);
  for (int l = 0; l < LAYERS; l++) {
    Layer& y = layers[l];
    const std::string n = "blk." + std::to_string(l) + ".";
    y.before = plain(n + "attn_norm.weight", 1, WIDTH);
    y.after = plain(n + "post_attention_norm.weight", 1, WIDTH);
    y.thinkBefore = plain(n + "ffn_norm.weight", 1, WIDTH);
    y.thinkAfter = plain(n + "post_ffw_norm.weight", 1, WIDTH);
    matrix(y.gate, n + "ffn_gate.weight", INNER, WIDTH);
    matrix(y.up, n + "ffn_up.weight", INNER, WIDTH);
    matrix(y.down, n + "ffn_down.weight", WIDTH, INNER);
    if (looking(l)) {
      y.qLevel = plain(n + "attn_q_norm.weight", 1, HEAD);
      y.kLevel = plain(n + "attn_k_norm.weight", 1, HEAD);
      matrix(y.q, n + "attn_q.weight", WIDTH, WIDTH);
      matrix(y.k, n + "attn_k.weight", GROUPS * HEAD, WIDTH);
      matrix(y.v, n + "attn_v.weight", GROUPS * HEAD, WIDTH);
      matrix(y.heads, n + "attn_gate.weight", HEADS, WIDTH);
      matrix(y.out, n + "attn_output.weight", WIDTH, WIDTH);
    } else {
      const auto kernel = plain(n + "shortconv.conv.weight", WIDTH, LOOK);
      y.kernel.resize(kernel.size());
      for (int i = 0; i < WIDTH; i++)
        for (int k = 0; k < LOOK; k++) y.kernel[k * WIDTH + i] = kernel[i * LOOK + k];
      matrix(y.in, n + "shortconv.in_proj.weight", 3 * WIDTH, WIDTH);
      matrix(y.out, n + "shortconv.out_proj.weight", WIDTH, WIDTH);
    }
    if (!file) throw std::runtime_error("the file is not complete");
  }
  // Every place in the text turns the numbers a little further.
  auto turns = [&](double base, const float* slow) {
    Block<float> out(size_t(LONGEST) * HEAD);
    for (int p = 0; p < LONGEST; p++)
      for (int i = 0; i < HEAD / 2; i++) {
        const double a = p * std::pow(base, -2.0 * i / HEAD) / (slow ? slow[i] : 1);
        out[size_t(p) * HEAD + i] = float(std::cos(a));
        out[size_t(p) * HEAD + HEAD / 2 + i] = float(std::sin(a));
      }
    return out;
  };
  turnFar = turns(known["lfm3.rope.freq_base"], slower.data());
  turnNear = turns(known["lfm3.rope.freq_base_swa"], nullptr);
  chances.resize(words.size());
}

static void turn(float* x, const float* with) {
  constexpr int H = HEAD / 2;
  for (int i = 0; i < H; i += 8) {
    const V a = load(x + i), b = load(x + H + i), c = load(with + i), s = load(with + H + i);
    store(x + i, _mm256_fmsub_ps(a, c, _mm256_mul_ps(b, s)));
    store(x + H + i, _mm256_fmadd_ps(a, s, _mm256_mul_ps(b, c)));
  }
}

// Each word looks back at the words before it and takes from the ones that
// matter to it.
void Language::Model::look(Memory::Notes& notes, int l, int at, int n, std::vector<float>& h) {
  Layer& y = layers[l];
  std::vector<float> q(size_t(n) * WIDTH), k(size_t(n) * GROUPS * HEAD), v(k.size()), open(size_t(n) * HEADS), seen(q.size());
  multiply(y.q, h.data(), n, q.data(), crew);
  multiply(y.k, h.data(), n, k.data(), crew);
  multiply(y.v, h.data(), n, v.data(), crew);
  multiply(y.heads, h.data(), n, open.data(), crew);
  const Block<float>& turns = near(l) ? turnNear : turnFar;
  crew.share(n, [&](int t) {
    const float* with = &turns[size_t(at + t) * HEAD];
    for (int g = 0; g < GROUPS; g++) {
      float* key = &k[(size_t(t) * GROUPS + g) * HEAD];
      level(key, y.kLevel.data(), HEAD);
      turn(key, with);
      halve(&notes.keys[Memory::Notes::place(l, g, at + t)], key, HEAD);
      halve(&notes.values[Memory::Notes::place(l, g, at + t)], &v[(size_t(t) * GROUPS + g) * HEAD], HEAD);
    }
    for (int i = 0; i < HEADS; i++) {
      float* ask = &q[(size_t(t) * HEADS + i) * HEAD];
      level(ask, y.qLevel.data(), HEAD);
      turn(ask, with);
    }
  });
  crew.share(n * HEADS, [&](int job) {
    const int t = job / HEADS, i = job % HEADS, now = at + t, from = near(l) ? std::max(0, now - WINDOW + 1) : 0, count = now + 1 - from;
    const float* ask = &q[(size_t(t) * HEADS + i) * HEAD];
    const uint16_t *key = &notes.keys[Memory::Notes::place(l, i / (HEADS / GROUPS), from)], *value = &notes.values[Memory::Notes::place(l, i / (HEADS / GROUPS), from)];
    static thread_local std::vector<float> share;
    share.resize(count);
    static const float scale = 1 / std::sqrt(float(HEAD));
    for (int w = 0; w < count; w++, key += HEAD) {
      V a = _mm256_setzero_ps(), b = a;
      for (int j = 0; j < HEAD; j += 16) {
        a = _mm256_fmadd_ps(load(ask + j), half(key + j), a);
        b = _mm256_fmadd_ps(load(ask + j + 8), half(key + j + 8), b);
      }
      share[w] = sum(_mm256_add_ps(a, b)) * scale;
    }
    softmax(share.data(), count);
    float* to = &seen[(size_t(t) * HEADS + i) * HEAD];
    std::fill(to, to + HEAD, 0.f);
    for (int w = 0; w < count; w++, value += HEAD) {
      const V s = all(share[w]);
      for (int j = 0; j < HEAD; j += 8) store(to + j, _mm256_fmadd_ps(s, half(value + j), load(to + j)));
    }
    // How far this head is open for this word.
    const V gate = all(1 / (1 + std::exp(-open[size_t(t) * HEADS + i])));
    for (int j = 0; j < HEAD; j += 8) store(to + j, _mm256_mul_ps(load(to + j), gate));
  });
  multiply(y.out, seen.data(), n, h.data(), crew);
}

// Each word is mixed with the six before it.
void Language::Model::listen(Memory::Notes& notes, int l, int n, std::vector<float>& h) {
  Layer& y = layers[l];
  std::vector<float> in(size_t(n) * 3 * WIDTH), line(size_t(n + LOOK - 1) * WIDTH), mixed(size_t(n) * WIDTH);
  multiply(y.in, h.data(), n, in.data(), crew);
  float* recent = &notes.recent[size_t(l) * (LOOK - 1) * WIDTH];
  std::copy(recent, recent + (LOOK - 1) * WIDTH, line.data());
  crew.share(n, [&](int t) {
    const float *b = &in[size_t(t) * 3 * WIDTH], *x = b + 2 * WIDTH;
    float* to = &line[size_t(t + LOOK - 1) * WIDTH];
    for (int i = 0; i < WIDTH; i++) to[i] = b[i] * x[i];
  });
  crew.share(n, [&](int t) {
    const float* c = &in[(size_t(t) * 3 + 1) * WIDTH];
    float* to = &mixed[size_t(t) * WIDTH];
    for (int i = 0; i < WIDTH; i += 8) {
      V s = _mm256_setzero_ps();
#pragma GCC unroll 7
      for (int k = 0; k < LOOK; k++) s = _mm256_fmadd_ps(load(&line[size_t(t + k) * WIDTH + i]), load(&y.kernel[k * WIDTH + i]), s);
      store(to + i, _mm256_mul_ps(s, load(c + i)));
    }
  });
  std::copy(line.end() - (LOOK - 1) * WIDTH, line.end(), recent);
  multiply(y.out, mixed.data(), n, h.data(), crew);
}

void Language::Model::think(Memory::Notes& notes, int at, std::span<const int> tokens, bool answer) {
  const int n = (int)tokens.size();
  std::vector<float> all(size_t(n) * WIDTH), h(all.size()), gate(size_t(n) * INNER), up(gate.size());
  crew.share(n, [&](int t) { list.row(tokens[t], &all[size_t(t) * WIDTH]); });
  auto levels = [&](const std::vector<float>& weight) { crew.share(n, [&](int t) { level(&h[size_t(t) * WIDTH], weight.data(), WIDTH); }); };
  auto add = [&] {
    crew.share(n, [&](int t) {
      for (size_t i = size_t(t) * WIDTH; i < size_t(t + 1) * WIDTH; i++) all[i] += h[i];
    });
  };
  for (int l = 0; l < LAYERS; l++) {
    Layer& y = layers[l];
    h = all;
    levels(y.before);
    if (looking(l))
      look(notes, l, at, n, h);
    else
      listen(notes, l, n, h);
    levels(y.after);
    add();
    h = all;
    levels(y.thinkBefore);
    multiply(y.gate, h.data(), n, gate.data(), crew);
    multiply(y.up, h.data(), n, up.data(), crew);
    crew.share(n, [&](int t) {
      float *g = &gate[size_t(t) * INNER], *u = &up[size_t(t) * INNER];
      for (int i = 0; i < INNER; i += 8) {
        const V x = load(g + i);
        store(g + i, _mm256_mul_ps(_mm256_div_ps(x, _mm256_add_ps(numbers::all(1), numbers::exp(_mm256_sub_ps(_mm256_setzero_ps(), x)))), load(u + i)));
      }
    });
    multiply(y.down, gate.data(), n, h.data(), crew);
    levels(y.thinkAfter);
    add();
  }
  if (!answer) return;
  float* end = &all[size_t(n - 1) * WIDTH];
  level(end, last.data(), WIDTH);
  multiply(list, end, chances.data(), crew);
}

// ---- What the game uses ----

Language::Language(const std::string& path, int threads) : model(new Model(threads)) {
  if (!possible()) throw std::runtime_error("this processor is too old");
  model->open(path);
}
Language::~Language() = default;
int Language::start() const { return model->start; }
bool Language::over(int token) const { return token == model->end || token == model->start || model->words[token] == "<|endoftext|>"; }
std::span<float> Language::chances() { return model->chances; }

std::string Language::spell(int token) const {
  static const auto back = [] {
    std::unordered_map<std::string, char> out;
    for (int b = 0; b < 256; b++) out[disguise()[b]] = char(b);
    return out;
  }();
  const std::string& word = model->words.at(token);
  if (model->kinds[token] != 1) return word;
  std::string out;
  for (auto& c : letters(word)) {
    const auto it = back.find(word.substr(c.at, c.length));
    if (it != back.end()) out += it->second;
  }
  return out;
}

std::vector<int> Language::cut(std::string_view text, bool marks) const {
  std::vector<int> out;
  auto plain = [&](std::string_view part) {
    for (auto piece : chop(part)) {
      std::string word;
      for (uint8_t b : piece) word += disguise()[b];
      if (auto it = model->index.find(word); it != model->index.end()) {
        out.push_back(it->second);
        continue;
      }
      // Not a word of its own: start with letters and join the best pair,
      // over and over.
      std::vector<std::string_view> parts;
      for (auto& c : letters(word)) parts.push_back(std::string_view(word).substr(c.at, c.length));
      for (;;) {
        int best = -1, rank = INT32_MAX;
        for (int i = 0; i + 1 < (int)parts.size(); i++) {
          std::string pair(parts[i]);
          pair += ' ';
          pair += parts[i + 1];
          const auto it = model->ranks.find(pair);
          if (it != model->ranks.end() && it->second < rank) best = i, rank = it->second;
        }
        if (best < 0) break;
        parts[best] = std::string_view(parts[best].data(), parts[best].size() + parts[best + 1].size());
        parts.erase(parts.begin() + best + 1);
      }
      for (auto p : parts)
        if (auto it = model->index.find(p); it != model->index.end()) out.push_back(it->second);
    }
  };
  size_t from = 0;
  for (size_t i = 0; i < text.size();) {
    int hit = -1;
    if (text[i] == '<' || text[i] == '[')
      for (auto& [word, token] : model->marks)
        if ((marks || model->kinds[token] == 4) && text.substr(i, word.size()) == word) {
          hit = token;
          break;
        }
    if (hit < 0) {
      i++;
      continue;
    }
    if (i > from) plain(text.substr(from, i - from));
    out.push_back(hit);
    from = i += model->words[hit].size();
  }
  if (from < text.size()) plain(text.substr(from));
  return out;
}

bool Language::read(Memory& memory, std::span<const int> tokens, const std::atomic<bool>* stop) {
  if (tokens.empty() || (int)tokens.size() > LONGEST) throw std::runtime_error("too much to read");
  auto& notes = *memory.notes;
  int same = 0;
  while (same < (int)std::min(tokens.size(), memory.read.size()) && memory.read[same] == tokens[same]) same++;
  // The answer comes from the last word, so that one is always read.
  same = std::min(same, (int)tokens.size() - 1);
  if (same < (int)memory.read.size()) {
    std::erase_if(notes.marks, [&](auto& m) { return m.length > same; });
    if (notes.marks.empty()) {
      same = 0;
      std::fill(notes.recent.begin(), notes.recent.end(), 0.f);
    } else {
      same = notes.marks.back().length;
      notes.recent = notes.marks.back().recent;
    }
    memory.read.resize(same);
  }
  const bool more = tokens.size() - same > 1;
  while (same < (int)tokens.size()) {
    if (stop && *stop) return false;
    int n = std::min(BATCH, (int)tokens.size() - same);
    // Stop one word early to leave a mark there: the next message can only
    // share what comes before the answer.
    if (more && n > 1 && same + n == (int)tokens.size()) n--;
    model->think(notes, same, tokens.subspan(same, n), same + n == (int)tokens.size());
    memory.read.insert(memory.read.end(), tokens.begin() + same, tokens.begin() + same + n);
    same += n;
    if (more && same == (int)tokens.size() - 1) {
      // The first mark is the end of the fixed instructions and always stays.
      if (notes.marks.size() >= 6) notes.marks.erase(notes.marks.begin() + 1);
      notes.marks.push_back({same, notes.recent});
    }
  }
  return true;
}

int Language::pick(const Taste& taste) {
  std::vector<float> x(model->chances);
  for (int t : taste.never) x[t] = -1e30f;
  std::vector<int> recent(taste.recent.begin(), taste.recent.end());
  std::sort(recent.begin(), recent.end());
  recent.erase(std::unique(recent.begin(), recent.end()), recent.end());
  for (int t : recent) x[t] = x[t] <= 0 ? x[t] * 1.1f : x[t] / 1.1f;
  if (taste.temperature <= 0) return int(std::max_element(x.begin(), x.end()) - x.begin());
  // The fifty best, of those the ones that make up 95%, then roll the dice.
  std::vector<int> best(x.size());
  for (int i = 0; i < (int)best.size(); i++) best[i] = i;
  std::partial_sort(best.begin(), best.begin() + 50, best.end(), [&](int a, int b) { return x[a] > x[b]; });
  std::vector<double> chance(50);
  double total = 0, sum = 0;
  for (int i = 0; i < 50; i++) total += chance[i] = std::exp(double(x[best[i]] - x[best[0]]));
  int kept = 0;
  while (kept < 50 && sum < 0.95) sum += chance[kept++] / total;
  chance.resize(kept);
  for (int i = 0; i < kept; i++) chance[i] = std::exp(double(x[best[i]] - x[best[0]]) / taste.temperature);
  return best[std::discrete_distribution<int>(chance.begin(), chance.end())(dice)];
}

// ---- Kept between games ----

static constexpr char STAMP[] = "RLMEM01";
bool Language::keep(const Memory& memory, const std::string& path) const {
  const std::string part = path + ".part";
  {
    std::ofstream file(part, std::ios::binary);
    const auto& notes = *memory.notes;
    const int n = (int)memory.read.size();
    file.write(STAMP, sizeof STAMP);
    file.write((const char*)&n, 4);
    file.write((const char*)memory.read.data(), n * 4);
    file.write((const char*)notes.recent.data(), notes.recent.size() * 4);
    for (int l = 2; l < LAYERS; l += 2)
      for (int g = 0; g < GROUPS; g++) {
        const int from = near(l) ? std::max(0, n - WINDOW) : 0;
        for (auto* block : {&notes.keys, &notes.values}) file.write((const char*)&(*block)[Memory::Notes::place(l, g, from)], size_t(n - from) * HEAD * 2);
      }
    if (!file.flush()) return false;
  }
  std::remove(path.c_str());
  return !std::rename(part.c_str(), path.c_str());
}
bool Language::recall(Memory& memory, const std::string& path, std::span<const int> tokens) const {
  std::ifstream file(path, std::ios::binary);
  char stamp[sizeof STAMP] = {};
  int n = 0;
  file.read(stamp, sizeof stamp);
  file.read((char*)&n, 4);
  if (!file || std::memcmp(stamp, STAMP, sizeof stamp) || n != (int)tokens.size()) return false;
  std::vector<int> read(n);
  file.read((char*)read.data(), n * 4);
  if (!file || !std::equal(read.begin(), read.end(), tokens.begin())) return false;
  auto& notes = *memory.notes;
  memory.read.clear();
  notes.marks.clear();
  file.read((char*)notes.recent.data(), notes.recent.size() * 4);
  for (int l = 2; l < LAYERS; l += 2)
    for (int g = 0; g < GROUPS; g++) {
      const int from = near(l) ? std::max(0, n - WINDOW) : 0;
      for (auto* block : {&notes.keys, &notes.values}) file.read((char*)&(*block)[Memory::Notes::place(l, g, from)], size_t(n - from) * HEAD * 2);
    }
  if (!file) return false;
  memory.read = std::move(read);
  notes.marks.push_back({n, notes.recent});
  return true;
}
