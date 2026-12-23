#include "ear.hpp"
#include "util.hpp"
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <utility>

constexpr int64_t END = 50256, START = 50257, HINT = 50360, SILENCE = 50361, PLAIN = 50362, WORDS = 51864;
constexpr int LAYERS = 6, ROWS = 80, COLUMNS = 3000, STEP = 160, WINDOW = 400, BANDS = WINDOW / 2 + 1;

// ---- The picture ---------------------------------------------------------------
// Pitch the way we hear it: even steps up to 1000 Hz, then ever wider ones.
static double pitch(double hz) { return hz < 1000 ? hz * 3 / 200 : 15 + std::log(hz / 1000) * 27 / std::log(6.4); }
static double hertz(double pitch) { return pitch < 15 ? pitch * 200 / 3 : 1000 * std::exp(std::log(6.4) / 27 * (pitch - 15)); }
struct Tables {
  std::array<std::array<float, WINDOW>, BANDS> cosine, sine; // with the soft window in them
  std::array<std::array<float, BANDS>, ROWS> rows{};
  std::array<std::pair<int, int>, ROWS> reach;
  Tables() {
    for (int b = 0; b < BANDS; b++)
      for (int i = 0; i < WINDOW; i++) {
        const double soft = 0.5 - 0.5 * std::cos(2 * PI * i / WINDOW), turn = 2 * PI * (b * i % WINDOW) / WINDOW;
        cosine[size_t(b)][size_t(i)] = float(soft * std::cos(turn));
        sine[size_t(b)][size_t(i)] = float(soft * std::sin(turn));
      }
    const double top = pitch(Ear::RATE / 2.);
    for (int r = 0; r < ROWS; r++) {
      const double low = hertz(top * r / (ROWS + 1)), middle = hertz(top * (r + 1) / (ROWS + 1)), high = hertz(top * (r + 2) / (ROWS + 1));
      reach[size_t(r)] = {BANDS, 0};
      for (int b = 0; b < BANDS; b++) {
        const double hz = double(b) * Ear::RATE / WINDOW, v = std::min((hz - low) / (middle - low), (high - hz) / (high - middle)) * 2 / (high - low);
        if (v <= 0) continue;
        rows[size_t(r)][size_t(b)] = float(v);
        auto& [from, to] = reach[size_t(r)];
        from = std::min(from, b), to = b + 1;
      }
    }
  }
};
std::vector<float> Ear::picture(std::span<const float> samples) {
  static const Tables t;
  const int length = COLUMNS * STEP, n = std::min(int(samples.size()), length);
  std::vector<float> out(size_t(ROWS * COLUMNS), -10);
  std::vector<float> sound(size_t(length + WINDOW));
  std::copy_n(samples.begin(), n, sound.begin() + WINDOW / 2);
  for (int i = 1; i <= WINDOW / 2; i++) { // the edges are mirrored
    sound[size_t(WINDOW / 2 - i)] = sound[size_t(WINDOW / 2 + i)];
    sound[size_t(length + WINDOW / 2 - 1 + i)] = sound[size_t(length + WINDOW / 2 - 1 - i)];
  }
  float most = -10;
  std::array<float, BANDS> power;
  // Everything after the last sound is silence, all the way.
  for (int c = 0; c < std::min(COLUMNS, (n + WINDOW) / STEP + 1); c++) {
    const float* s = &sound[size_t(c * STEP)];
    for (int b = 0; b < BANDS; b++) {
      float x = 0, y = 0;
      const auto &co = t.cosine[size_t(b)], &si = t.sine[size_t(b)];
      for (int i = 0; i < WINDOW; i++) x += s[i] * co[size_t(i)], y += s[i] * si[size_t(i)];
      power[size_t(b)] = x * x + y * y;
    }
    for (int r = 0; r < ROWS; r++) {
      float v = 0;
      for (int b = t.reach[size_t(r)].first; b < t.reach[size_t(r)].second; b++) v += power[size_t(b)] * t.rows[size_t(r)][size_t(b)];
      most = std::max(most, out[size_t(r * COLUMNS + c)] = std::log10(std::max(v, 1e-10f)));
    }
  }
  for (float& v : out) v = (std::max(v, most - 8) + 4) / 4;
  return out;
}

// ---- Words ---------------------------------------------------------------------
static void put(std::string& out, uint32_t letter) {
  if (letter < 0x80)
    out += char(letter);
  else if (letter < 0x800)
    out += {char(0xc0 | letter >> 6), char(0x80 | (letter & 63))};
  else
    out += {char(0xe0 | letter >> 12), char(0x80 | (letter >> 6 & 63)), char(0x80 | (letter & 63))};
}
// The word list writes every byte as a letter that can be seen.
static const std::array<std::string, 256>& visible() {
  static const auto table = [] {
    std::array<std::string, 256> t;
    uint32_t spare = 256;
    for (uint32_t i = 0; i < 256; i++) put(t[i], (i >= 33 && i <= 126) || (i >= 161 && i <= 172) || i >= 174 ? i : spare++);
    return t;
  }();
  return table;
}
// Reads "a text in quotes" from a place in the file, and moves on behind it.
static std::string quoted(const std::string& file, size_t& at) {
  std::string out;
  while (at < file.size() && file[at] != '"') at++;
  for (at++; at < file.size() && file[at] != '"'; at++) {
    if (file[at] != '\\') {
      out += file[at];
      continue;
    }
    const char c = file[++at];
    if (c == 'u') {
      put(out, uint32_t(std::stoul(file.substr(at + 1, 4), nullptr, 16)));
      at += 4;
    } else
      out += c == 'n' ? '\n' : c == 't' ? '\t' : c;
  }
  at++;
  return out;
}
Ear::Ear(Neural::Find find, const std::string& library, const std::string& folder, int threads)
    : listener(find, library, folder + "/encoder_model_int8.onnx", threads), writer(find, library, folder + "/decoder_model_merged_int8.onnx", threads) {
  std::ifstream in(std::filesystem::path((const char8_t*)(folder + "/tokenizer.json").c_str()), std::ios::binary);
  const std::string file(std::istreambuf_iterator<char>(in), {});
  size_t at = file.find("\"vocab\""), join = file.find("\"merges\"");
  if (at == std::string::npos || join == std::string::npos) throw std::runtime_error("no words at " + folder);
  pieces.resize(size_t(WORDS));
  for (at = file.find('{', at) + 1; at < join;) {
    const std::string word = quoted(file, at);
    while (at < join && !std::isdigit(uint8_t(file[at]))) at++;
    const int64_t n = std::atoll(&file[at]);
    if (n < 0 || n >= WORDS) throw std::runtime_error("a word list for another model");
    numbers[word] = n;
    pieces[size_t(n)] = word;
    while (std::isdigit(uint8_t(file[at]))) at++;
    if ((at = file.find_first_not_of(" \r\n\t", at)) == std::string::npos || file[at] != ',') break;
  }
  int rank = 0;
  for (at = file.find('[', join) + 1; (at = file.find_first_not_of(" \r\n\t,", at)) != std::string::npos && file[at] == '"';) joins[quoted(file, at)] = rank++;
}
std::vector<int64_t> Ear::tokens(const std::string& text) const {
  std::vector<int64_t> out;
  // A space belongs to the word after it. Letters, digits and signs never mix.
  auto kind = [](char c) { return c == ' ' ? 0 : std::isdigit(uint8_t(c)) ? 1 : std::isalpha(uint8_t(c)) || uint8_t(c) > 127 ? 2 : 3; };
  for (size_t i = 0; i < text.size();) {
    size_t end = i + (text[i] == ' ');
    const int k = end < text.size() ? kind(text[end]) : 0;
    while (end < text.size() && kind(text[end]) == k) end++;
    for (const char* ending : {"'s", "'t", "'re", "'ve", "'m", "'ll", "'d"}) // "it's" is "it" and "'s"
      if (text.compare(i, std::strlen(ending), ending) == 0) end = i + std::strlen(ending);
    std::vector<std::string> parts;
    for (; i < end; i++) parts.push_back(visible()[uint8_t(text[i])]);
    while (parts.size() > 1) {
      size_t best = 0;
      int rank = INT32_MAX;
      for (size_t p = 0; p + 1 < parts.size(); p++)
        if (const auto it = joins.find(parts[p] + " " + parts[p + 1]); it != joins.end() && it->second < rank) best = p, rank = it->second;
      if (rank == INT32_MAX) break;
      parts[best] += parts[best + 1];
      parts.erase(parts.begin() + long(best) + 1);
    }
    for (auto& p : parts)
      if (const auto it = numbers.find(p); it != numbers.end()) out.push_back(it->second);
  }
  return out;
}
std::string Ear::words(std::span<const int64_t> tokens) const {
  static const auto bytes = [] {
    std::unordered_map<std::string, char> out;
    for (size_t i = 0; i < 256; i++) out[visible()[i]] = char(i);
    return out;
  }();
  std::string out;
  for (int64_t t : tokens) {
    if (t < 0 || t >= END) continue;
    const std::string& p = pieces[size_t(t)];
    for (size_t i = 0, n; i < p.size(); i += n) {
      n = uint8_t(p[i]) < 0x80 ? 1 : uint8_t(p[i]) < 0xe0 ? 2 : 3;
      if (const auto it = bytes.find(p.substr(i, n)); it != bytes.end()) out += it->second;
    }
  }
  return out;
}

// ---- Listening -----------------------------------------------------------------
// Signs and sounds such as (coughs) that nobody means to say, as Whisper lists them.
static constexpr int64_t unsaid[] = {1,     2,     7,     8,     9,     10,    14,    25,    26,    27,    28,    29,    31,    58,    59,    60,    61,    62,    63,
                                     90,    91,    92,    93,    357,   366,   438,   532,   685,   705,   796,   930,   1058,  1220,  1267,  1279,  1303,  1343,  1377,
                                     1391,  1635,  1782,  1875,  2162,  2361,  2488,  3467,  4008,  4211,  4600,  4808,  5299,  5855,  6329,  7203,  9609,  9959,  10563,
                                     10786, 11420, 11709, 11907, 13163, 13697, 13700, 14808, 15306, 16410, 16791, 17992, 19203, 19510, 20724, 22305, 22935, 27007, 30109,
                                     30420, 33409, 34949, 40283, 40493, 40549, 47282, 49146, 50257, 50357, 50358, 50359, 50360, 50361, 50362};
// How likely every word is, as logarithms.
static std::vector<float> chances(std::span<const float> scores, bool first) {
  std::vector<float> out(scores.begin(), scores.end());
  for (int64_t u : unsaid) out[size_t(u)] = -INFINITY;
  for (size_t i = size_t(PLAIN); i < out.size(); i++) out[i] = -INFINITY; // times
  if (first) out[220] = out[size_t(END)] = -INFINITY;                     // not a space, and not nothing at all
  float most = -INFINITY;
  for (float v : out) most = std::max(most, v);
  double sum = 0;
  for (float v : out) sum += std::exp(double(v - most));
  for (float& v : out) v -= most + float(std::log(sum));
  return out;
}
// Whether the same words come round again and again, as they do when the model
// has lost the thread. Counts what is left of a text without the repeats.
static bool stuck(const std::string& text) {
  double left = 8;
  for (size_t i = 0; i < text.size();) {
    size_t longest = 0;
    for (size_t j = 0; j < i; j++) {
      size_t n = 0;
      while (i + n < text.size() && n < 258 && text[j + n] == text[i + n]) n++;
      longest = std::max(longest, n);
    }
    left += longest > 3 ? 2.5 : 0.8;
    i += longest > 3 ? longest : 1;
  }
  return double(text.size()) / left > 2.3;
}
std::string Ear::hear(std::span<const float> samples, const std::string& hint) {
  float peak = 0;
  double sum = 0;
  for (float s : samples) peak = std::max(peak, std::fabs(s)), sum += double(s) * s;
  if (peak < 0.005 || std::sqrt(sum / double(samples.size())) < 0.0012) return "";
  std::vector<float> sound(samples.begin(), samples.end());
  for (float& s : sound) s *= std::min(0.86f / peak, 8.f);

  const auto image = picture(sound);
  const char *seen[] = {"input_features"}, *felt[] = {"last_hidden_state"};
  const Neural::Value view[] = {listener.wrap(image, {1, ROWS, COLUMNS})};
  const auto heard = listener.run(seen, view, felt);

  static const auto labels = [] {
    std::pair<std::vector<std::string>, std::vector<std::string>> out{{"input_ids", "encoder_hidden_states", "use_cache_branch"}, {"logits"}};
    for (int i = 0; i < LAYERS; i++)
      for (const char* what : {".decoder.key", ".decoder.value", ".encoder.key", ".encoder.value"})
        out.first.push_back("past_key_values." + std::to_string(i) + what), out.second.push_back("present." + std::to_string(i) + what);
    return out;
  }();
  std::vector<const char*> names, results;
  for (auto& l : labels.first) names.push_back(l.c_str());
  for (auto& l : labels.second) results.push_back(l.c_str());

  std::vector<int64_t> row{HINT};
  const auto known = tokens(" " + hint);
  row.insert(row.end(), known.end() - std::min<long>(223, long(known.size())), known.end());
  row.insert(row.end(), {START, PLAIN});

  // Two guesses at once: a word that looked right can turn out wrong later.
  struct Guess {
    std::vector<int64_t> said;
    double score = 0;
    std::vector<Neural::Value> memory; // of the words so far, and of the sound
    std::vector<float> next;
  };
  auto think = [&](std::vector<Neural::Value> memory, std::span<const int64_t> now, bool again) {
    static constexpr bool flags[] = {false, true};
    std::vector<Neural::Value> in{writer.wrap(now, {1, int64_t(now.size())}), heard[0], writer.wrap({&flags[again], 1}, {1})};
    in.insert(in.end(), memory.begin(), memory.end());
    auto out = writer.run(names, in, results);
    // What it knows about the sound only comes out the first time.
    if (again)
      for (size_t i = 0; i < memory.size(); i++)
        if (i % 4 >= 2) out[i + 1] = memory[i];
    return out;
  };
  std::vector<Guess> guesses(1);
  std::vector<Neural::Value> blank;
  for (int i = 0; i < LAYERS * 4; i++) blank.push_back(writer.wrap(std::span<const float>(), {1, 8, 0, 64}));
  {
    // Whether anybody speaks at all is decided without the hint. Somebody who
    // expects names hears them in a breeze, too.
    static constexpr int64_t first[] = {START};
    const auto out = think(blank, first, false);
    const auto scores = writer.read(out[0]);
    float most = -INFINITY;
    double sum = 0;
    for (float v : scores) most = std::max(most, v);
    for (float v : scores) sum += std::exp(double(v - most));
    nobody = std::exp(double(scores[size_t(SILENCE)] - most)) / sum;
    if (nobody >= 0.6) return "";
  }
  {
    auto out = think(blank, row, false);
    guesses[0].next = chances(writer.read(out[0]).last(size_t(WORDS)), true);
    guesses[0].memory.assign(out.begin() + 1, out.end());
  }
  constexpr size_t BEAMS = 2, LONGEST = 110;
  std::vector<Guess> done;
  for (size_t step = 0; step < LONGEST && done.size() < BEAMS; step++) {
    struct Branch {
      size_t from;
      int64_t word;
      double score;
    };
    std::vector<Branch> best;
    for (size_t g = 0; g < guesses.size(); g++)
      for (int64_t w = 0; w < PLAIN; w++) {
        const double score = guesses[g].score + guesses[g].next[size_t(w)];
        if (!std::isfinite(score) || (best.size() >= BEAMS * 2 && score <= best.back().score)) continue;
        best.insert(std::upper_bound(best.begin(), best.end(), score, [](double s, const Branch& b) { return s > b.score; }), {g, w, score});
        if (best.size() > BEAMS * 2) best.pop_back();
      }
    std::vector<Guess> next;
    for (const Branch& b : best) {
      if (next.size() >= BEAMS) break;
      Guess g{guesses[b.from].said, b.score, {}, {}};
      if (b.word == END) {
        done.push_back(std::move(g));
        if (done.size() >= BEAMS) break;
        continue;
      }
      g.said.push_back(b.word);
      g.memory = guesses[b.from].memory;
      next.push_back(std::move(g));
    }
    if (done.size() >= BEAMS || next.empty()) break;
    if (step + 1 == LONGEST) {
      done.insert(done.end(), next.begin(), next.end());
      break;
    }
    for (Guess& g : next) {
      auto out = think(g.memory, {&g.said.back(), 1}, true);
      g.next = chances(writer.read(out[0]).last(size_t(WORDS)), false);
      g.memory.assign(out.begin() + 1, out.end());
    }
    guesses = std::move(next);
  }
  if (done.empty()) return "";
  auto sure = [](const Guess& g) { return g.score / double(g.said.size() + 1); };
  const Guess& best = *std::max_element(done.begin(), done.end(), [&](auto& a, auto& b) { return sure(a) < sure(b); });
  std::string text = words(best.said);
  const size_t from = text.find_first_not_of(" \n"), to = text.find_last_not_of(" \n");
  if (from == std::string::npos || sure(best) <= -0.95 || stuck(text)) return "";
  text = text.substr(from, std::min<size_t>(300, to - from + 1));
  // Whisper fills near-silence with these sign-offs.
  std::string bare;
  for (char c : text)
    if (c != '.' && c != '!') bare += char(std::tolower(uint8_t(c)));
  for (const char* sign : {"you", "bye", "bye bye", "thank you", "thanks for watching"})
    if (bare == sign) return "";
  return text;
}
