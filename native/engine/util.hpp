#pragma once
// Small helpers for numbers, lists and text that the whole game uses.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <string>
#include <tuple>
#include <vector>

constexpr double PI = 3.14159265358979323846;
constexpr double INF = std::numeric_limits<double>::infinity();
constexpr double UNSET = std::numeric_limits<double>::quiet_NaN();

namespace util {
inline double sign(double v) { return v > 0 ? 1 : v < 0 ? -1 : v; }
// Halves go up, also below zero, unlike std::round.
inline double round(double v) { return std::floor(v + 0.5); }
inline double clamp(double v, double lo, double hi) { return std::max(lo, std::min(hi, v)); }
inline double or0(double v) { return std::isnan(v) ? 0 : v; }
inline double orElse(double v, double other) { return std::isnan(v) ? other : v; }
inline double smoothstep(double x, double lo, double hi) {
  if (x <= lo) return 0;
  if (x >= hi) return 1;
  x = (x - lo) / (hi - lo);
  return x * x * (3 - 2 * x);
}
inline double lerp(double a, double b, double t) { return (1 - t) * a + t * b; }
// The angle between -pi and pi.
inline double wrap(double a) { return std::atan2(std::sin(a), std::cos(a)); }
// An entry of a list of names, or nothing outside it.
template <class List>
std::string pick(const List& list, double i) {
  return i >= 0 && i < double(std::size(list)) && i == std::floor(i) ? std::string(std::data(list)[size_t(i)]) : std::string();
}
// The remainder keeps the sign of the first number, also with fractions.
inline double mod(double a, double b) { return std::fmod(a, b); }
template <class... X>
double most(X... v) {
  return std::max({double(v)...});
}
template <class... X>
double least(X... v) {
  return std::min({double(v)...});
}
template <class X = double>
X one(std::initializer_list<X> list, double i) {
  return std::data(list)[size_t(i)];
}
template <class List, class Call>
void each(List&& list, Call call) {
  double i = 0;
  for (auto&& x : list) call(x, i++);
}
template <class List, class More>
void append(List& list, More&& more) {
  list.insert(list.end(), std::begin(more), std::end(more));
}
template <class List, class Call>
auto map(const List& list, Call call) {
  std::vector<std::decay_t<decltype(call(*std::begin(list)))>> out;
  for (auto& x : list) out.push_back(call(x));
  return out;
}
template <class List, class Call>
List filter(const List& list, Call call) {
  List out;
  for (auto& x : list)
    if (call(x)) out.push_back(x);
  return out;
}
template <class List, class Call>
bool some(const List& list, Call call) {
  return std::any_of(std::begin(list), std::end(list), call);
}
template <class List, class Call>
bool every(const List& list, Call call) {
  return std::all_of(std::begin(list), std::end(list), call);
}
template <class List, class Call>
int count(const List& list, Call call) {
  return int(std::count_if(std::begin(list), std::end(list), call));
}
template <class List, class Call>
auto find(List& list, Call call) {
  auto it = std::find_if(std::begin(list), std::end(list), call);
  return it == std::end(list) ? nullptr : &*it;
}
template <class List, class X>
bool has(const List& list, const X& x) {
  return std::find(std::begin(list), std::end(list), x) != std::end(list);
}
inline std::string upper(std::string s) {
  for (char& c : s)
    if (c >= 'a' && c <= 'z') c = char(c - 32);
  return s;
}
inline std::string lower(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = char(c + 32);
  return s;
}
// One character, as UTF-8.
inline std::string utf8(unsigned l) {
  if (l < 0x80) return {char(l)};
  if (l < 0x800) return {char(0xc0 | l >> 6), char(0x80 | (l & 63))};
  if (l < 0x10000) return {char(0xe0 | l >> 12), char(0x80 | (l >> 6 & 63)), char(0x80 | (l & 63))};
  return {char(0xf0 | l >> 18), char(0x80 | (l >> 12 & 63)), char(0x80 | (l >> 6 & 63)), char(0x80 | (l & 63))};
}
std::string thousands(double n);
double random(); // anything from 0 up to 1
}

using Each = std::initializer_list<double>;
using Words = std::initializer_list<const char*>;

// A spot on the ground. The yaw is unset where the original leaves it out.
struct P {
  double x = 0, z = 0, yaw = UNSET;
};
