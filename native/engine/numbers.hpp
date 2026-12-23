// Sums on eight numbers at a time, for the files that run Ara's models. Only
// include this in a file that is compiled for AVX2 (see CMakeLists.txt).
#pragma once
#include <immintrin.h>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <memory>

namespace numbers {
// Memory that starts on a 64 byte line. It is all zero, and the computer only
// really hands it out once it is written to.
template <class X>
struct Block {
  Block() = default;
  explicit Block(size_t n) : size(n), raw(std::calloc(n * sizeof(X) + 64, 1), std::free) {
    if (!raw) throw std::bad_alloc();
    data = (X*)(((uintptr_t)raw.get() + 63) & ~uintptr_t(63));
  }
  X* data = nullptr;
  size_t size = 0;
  X& operator[](size_t i) { return data[i]; }
  const X& operator[](size_t i) const { return data[i]; }
  explicit operator bool() const { return data; }

private:
  std::unique_ptr<void, void (*)(void*)> raw{nullptr, std::free};
};

using V = __m256;
inline V load(const float* p) { return _mm256_loadu_ps(p); }
inline void store(float* p, V v) { _mm256_storeu_ps(p, v); }
inline V all(float v) { return _mm256_set1_ps(v); }
inline V half(const uint16_t* p) { return _mm256_cvtph_ps(_mm_loadu_si128((const __m128i*)p)); }
inline void halve(uint16_t* to, const float* from, int n) {
  int i = 0;
  for (; i + 8 <= n; i += 8) _mm_storeu_si128((__m128i*)(to + i), _mm256_cvtps_ph(load(from + i), 0));
  for (; i < n; i++) to[i] = (uint16_t)_cvtss_sh(from[i], 0);
}
inline float sum(V v) {
  __m128 s = _mm_add_ps(_mm256_castps256_ps128(v), _mm256_extractf128_ps(v, 1));
  s = _mm_add_ps(s, _mm_movehl_ps(s, s));
  return _mm_cvtss_f32(_mm_add_ss(s, _mm_movehdup_ps(s)));
}
inline V exp(V x) {
  x = _mm256_max_ps(_mm256_min_ps(x, all(88.3f)), all(-87.3f));
  V n = _mm256_round_ps(_mm256_mul_ps(x, all(1.44269504088896341f)), _MM_FROUND_TO_NEAREST_INT | _MM_FROUND_NO_EXC);
  x = _mm256_fnmadd_ps(n, all(0.693359375f), x);
  x = _mm256_fnmadd_ps(n, all(-2.12194440e-4f), x);
  V y = all(1.9875691500e-4f);
  y = _mm256_fmadd_ps(y, x, all(1.3981999507e-3f));
  y = _mm256_fmadd_ps(y, x, all(8.3334519073e-3f));
  y = _mm256_fmadd_ps(y, x, all(4.1665795894e-2f));
  y = _mm256_fmadd_ps(y, x, all(1.6666665459e-1f));
  y = _mm256_fmadd_ps(y, x, all(5.0000001201e-1f));
  V x2 = _mm256_mul_ps(x, x);
  y = _mm256_add_ps(_mm256_fmadd_ps(y, x2, x), all(1));
  return _mm256_mul_ps(y, _mm256_castsi256_ps(_mm256_slli_epi32(_mm256_add_epi32(_mm256_cvtps_epi32(n), _mm256_set1_epi32(127)), 23)));
}
// Runs a formula over a whole row; the last few go through a small copy.
template <class F>
inline void each(float* x, int n, F f) {
  int i = 0;
  for (; i + 8 <= n; i += 8) store(x + i, f(load(x + i)));
  if (i < n) {
    float rest[8] = {};
    for (int j = i; j < n; j++) rest[j - i] = x[j];
    store(rest, f(load(rest)));
    for (int j = i; j < n; j++) x[j] = rest[j - i];
  }
}
inline float dot(const float* a, const float* b, int n) {
  V s = _mm256_setzero_ps(), t = s;
  int i = 0;
  for (; i + 16 <= n; i += 16) {
    s = _mm256_fmadd_ps(load(a + i), load(b + i), s);
    t = _mm256_fmadd_ps(load(a + i + 8), load(b + i + 8), t);
  }
  float r = sum(_mm256_add_ps(s, t));
  for (; i < n; i++) r += a[i] * b[i];
  return r;
}
// Numbers that add up to one, the biggest standing out the most.
inline void softmax(float* x, int n) {
  float top = x[0];
  for (int i = 1; i < n; i++) top = std::max(top, x[i]);
  each(x, n, [&](V v) { return exp(_mm256_sub_ps(v, all(top))); });
  float s = 0;
  for (int i = 0; i < n; i++) s += x[i];
  for (int i = 0; i < n; i++) x[i] /= s;
}
}
