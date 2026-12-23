#include "voice.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <unordered_map>

// ONNX Runtime hands out one long table of functions, always in this order.
enum { MESSAGE = 2, WORLD = 3, SESSION = 7, RUN = 9, SETTINGS = 10, EFFORT = 23, THREADS = 24, WRAP = 49, CONTENT = 51, COUNT = 64, SHAPE = 65, MEMORY = 69 };
enum { FREE_WORLD = 92, FREE_STATUS, FREE_MEMORY, FREE_SESSION, FREE_VALUE, FREE_SHAPE = 99, FREE_SETTINGS };
constexpr uint32_t VERSION = 21; // of that table
enum { FLOATS = 1, WHOLES = 7 };

template <int INDEX, class... Values>
void Voice::call(Values... values) {
  check(((void* (*)(Values...))api[INDEX])(values...));
}
static void drop(const void* const* api, int index, void* what) {
  if (what) ((void (*)(void*))api[index])(what);
}
void Voice::check(void* status) {
  if (!status) return;
  const std::string text = ((const char* (*)(const void*))api[MESSAGE])(status);
  drop(api, FREE_STATUS, status);
  throw std::runtime_error(text);
}

Voice::Voice(Find find, const std::string& library, const std::string& model, const std::string& voices, int threads) : folder(voices) {
  struct Base {
    const void* const* (*table)(uint32_t);
    const char* (*version)();
  };
  const auto open = (const Base* (*)())find(library, "OrtGetApiBase");
  if (!open) throw std::runtime_error("cannot open " + library);
  api = open()->table(VERSION);
  if (!api) throw std::runtime_error("ONNX Runtime is too old");
  const std::filesystem::path path((const char8_t*)model.c_str());
  if (!std::filesystem::exists(path)) throw std::runtime_error("no voice model at " + model);
  try {
    call<WORLD>(3 /* only errors */, "voice", &world);
    call<SETTINGS>(&settings);
    call<EFFORT>(settings, 99);
    call<THREADS>(settings, threads);
    call<SESSION>((const void*)world, path.c_str(), (const void*)settings, &session);
    call<MEMORY>(1, 0, &memory);
  } catch (...) {
    drop(api, FREE_SETTINGS, settings);
    drop(api, FREE_WORLD, world);
    throw;
  }
}
Voice::~Voice() {
  drop(api, FREE_MEMORY, memory);
  drop(api, FREE_SESSION, session);
  drop(api, FREE_SETTINGS, settings);
  drop(api, FREE_WORLD, world);
}

int Voice::sound(uint32_t letter) {
  // Kokoro's list: where a run of neighbours starts, and the run itself.
  static const auto numbers = [] {
    std::unordered_map<uint32_t, int> out;
    const std::pair<int, std::u32string_view> runs[] = {{0, U"$;:,.!?"},   {9, U"—…\"()“” \u0303ʣʥʦʨᵝ\uAB67AI"},
                                                        {31, U"O"},        {33, U"Q"},
                                                        {35, U"ST"},       {39, U"W"},
                                                        {41, U"Yᵊabcdef"}, {50, U"hijklmnopqrstuvwxyzɑɐɒæ"},
                                                        {75, U"βɔɕç"},     {80, U"ɖðʤə"},
                                                        {85, U"ɚɛɜ"},      {90, U"ɟ"},
                                                        {92, U"ɡ"},        {99, U"ɥ"},
                                                        {101, U"ɨɪʝ"},     {110, U"ɯɰŋɳɲɴø"},
                                                        {118, U"ɸθœ"},     {123, U"ɹ"},
                                                        {125, U"ɾɻ"},      {128, U"ʁɽʂʃʈʧ"},
                                                        {135, U"ʊʋ"},      {138, U"ʌɣɤ"},
                                                        {142, U"χʎ"},      {147, U"ʒʔ"},
                                                        {156, U"ˈˌː"},     {162, U"ʰ"},
                                                        {164, U"ʲ"},       {169, U"↓"},
                                                        {171, U"→↗↘"},     {177, U"ᵻ"}};
    for (auto [first, letters] : runs)
      for (size_t i = 0; i < letters.size(); i++) out[letters[i]] = first + int(i);
    return out;
  }();
  const auto it = numbers.find(letter);
  return it == numbers.end() ? -1 : it->second;
}

std::vector<float> Voice::say(std::span<const int> sounds, const std::string& voice, float speed) {
  constexpr int LONGEST = 510, STYLE = 256;
  auto& style = styles[voice];
  if (style.empty()) {
    std::ifstream file(std::filesystem::path((const char8_t*)(folder + "/" + voice + ".bin").c_str()), std::ios::binary);
    style.resize(LONGEST * STYLE);
    file.read((char*)style.data(), style.size() * 4);
    if (!file) {
      styles.erase(voice);
      throw std::runtime_error("no voice called " + voice);
    }
  }
  const int n = std::min<int>(LONGEST, sounds.size());
  std::vector<int64_t> row(n + 2); // with silence before and after
  std::copy(sounds.begin(), sounds.begin() + n, row.begin() + 1);
  // Kokoro has a way of speaking for every length of line.
  float* manner = &style[size_t(std::min(n, LONGEST - 1)) * STYLE];
  const int64_t length[] = {1, n + 2}, wide[] = {1, STYLE}, one[] = {1};
  void *in[3] = {}, *out = nullptr, *shape = nullptr;
  std::vector<float> samples;
  auto clean = [&] {
    for (void* v : in) drop(api, FREE_VALUE, v);
    drop(api, FREE_VALUE, out);
    drop(api, FREE_SHAPE, shape);
  };
  try {
    call<WRAP>((const void*)memory, (void*)row.data(), row.size() * 8, length, size_t(2), int(WHOLES), &in[0]);
    call<WRAP>((const void*)memory, (void*)manner, size_t(STYLE * 4), wide, size_t(2), int(FLOATS), &in[1]);
    call<WRAP>((const void*)memory, (void*)&speed, size_t(4), one, size_t(1), int(FLOATS), &in[2]);
    const char *names[] = {"input_ids", "style", "speed"}, *result[] = {"waveform"};
    call<RUN>(session, (const void*)nullptr, (const char* const*)names, (void* const*)in, size_t(3), (const char* const*)result, size_t(1), &out);
    size_t count = 0;
    float* data = nullptr;
    call<SHAPE>((const void*)out, &shape);
    call<COUNT>((const void*)shape, &count);
    call<CONTENT>(out, (void**)&data);
    samples.assign(data, data + count);
  } catch (...) {
    clean();
    throw;
  }
  clean();
  return samples;
}

// Kokoro speaks softly, well under the engine and the sirens. The loudness is
// measured on the speech and not the pauses, and a limiter that looks a few
// milliseconds ahead keeps the peaks from clipping.
std::vector<float> loud(std::span<const float> samples, double target, double ceiling, double rate) {
  const int n = (int)samples.size(), frame = (int)std::lround(rate * 0.02);
  std::vector<float> out(n);
  double sum = 0, floor = 0;
  long count = 0;
  for (float s : samples) floor = std::max<double>(floor, std::fabs(s));
  floor *= 0.05;
  for (int start = 0; start < n; start += frame) {
    double energy = 0, peak = 0;
    const int end = std::min(n, start + frame);
    for (int i = start; i < end; i++) energy += double(samples[i]) * samples[i], peak = std::max<double>(peak, std::fabs(samples[i]));
    if (peak > floor) sum += energy, count += end - start;
  }
  if (!count) return out;
  const double gain = std::min(12., target / std::sqrt(sum / count));
  // How far each sample must come down to stay under the ceiling...
  std::vector<double> need(n);
  for (int i = 0; i < n; i++) need[i] = std::min(1., ceiling / std::max(1e-9, std::fabs(samples[i] * gain)));
  // ...reached a moment early and let go slowly, so it never clicks.
  const int ahead = (int)std::lround(rate * 0.005);
  const double release = std::exp(-1 / (rate * 0.06));
  double held = 1;
  for (int i = 0; i < n; i++) {
    double want = 1;
    for (int j = std::max(0, i - ahead); j <= std::min(n - 1, i + ahead); j++) want = std::min(want, need[j]);
    held = std::min(1., want < held ? want : 1 - (1 - held) * release);
    out[i] = float(std::clamp(samples[i] * gain * held, -ceiling, ceiling));
  }
  return out;
}
