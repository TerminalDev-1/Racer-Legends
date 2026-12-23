#include "pronounce.hpp"
#include "../assets/assets.hpp"
#include "../engine/unpack.hpp"
#include "../engine/voice.hpp"
#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <string_view>
#include <unordered_map>

namespace {
enum Place { MIDDLE, VOWEL, END, ALONE }; // where a word stands in its sentence
using Ways = std::array<std::string_view, 8>;

const std::unordered_map<std::string_view, Ways>& book() {
  static const auto text = util::unpack(asset(words));
  static const auto pages = [] {
    std::unordered_map<std::string_view, Ways> out;
    out.reserve(40000);
    std::string_view rest((const char*)text.data(), text.size());
    while (!rest.empty()) {
      const size_t end = rest.find('\n');
      std::string_view line = rest.substr(0, end);
      rest.remove_prefix(end == rest.npos ? rest.size() : end + 1);
      Ways ways;
      std::string_view word;
      for (int i = -1; i < 8; i++) {
        const size_t tab = line.find('\t');
        (i < 0 ? word : ways[i]) = line.substr(0, tab);
        line = tab == line.npos ? std::string_view() : line.substr(tab + 1);
      }
      if (!word.empty()) out.emplace(word, ways);
    }
    return out;
  }();
  return pages;
}
std::string lower(std::string s) {
  for (char& c : s) c = char(tolower((unsigned char)c));
  return s;
}
bool letter(char c) { return isalpha((unsigned char)c); }
bool digit(char c) { return c >= '0' && c <= '9'; }

bool known(const std::string& word, bool british, Place place, std::string& out) {
  const auto it = book().find(word);
  if (it == book().end()) return false;
  const std::string_view* way = &it->second[british ? 4 : 0];
  std::string_view best = way[place];
  if (best.empty() && place == ALONE) best = way[END];
  if (best.empty()) best = way[MIDDLE];
  out = best;
  return !best.empty();
}
bool ends(const std::string& s, std::string_view with) { return s.size() >= with.size() && std::string_view(s).substr(s.size() - with.size()) == with; }
bool starts(const std::string& s, std::string_view with) { return s.starts_with(with); }
// Whether a word starts with a vowel when it is said.
bool open(const std::string& said) {
  size_t i = 0;
  while (starts(said.substr(i), "ˈ") || starts(said.substr(i), "ˌ")) i += 2;
  for (const char* v : {"a", "e", "i", "o", "u", "æ", "ɑ", "ɐ", "ɒ", "ɔ", "ə", "ɚ", "ɛ", "ɜ", "ɪ", "ʊ", "ʌ", "ᵻ"})
    if (starts(said.substr(i), v)) return true;
  return false;
}
std::string without(std::string s, std::string_view mark) {
  for (size_t at; (at = s.find(mark)) != s.npos;) s.erase(at, mark.size());
  return s;
}

// How English spelling usually sounds, the longest first.
constexpr std::pair<const char*, const char*> SPELLING[] = {
    {"tion", "ʃən"}, {"sion", "ʒən"}, {"ture", "tʃɚ"}, {"ough", "oʊ"}, {"augh", "ɔː"}, {"eigh", "eɪ"}, {"igh", "aɪ"}, {"tch", "tʃ"}, {"dge", "dʒ"}, {"sch", "sk"},
    {"ch", "tʃ"},    {"sh", "ʃ"},     {"th", "θ"},     {"ph", "f"},    {"wh", "w"},    {"ck", "k"},    {"ng", "ŋ"},   {"qu", "kw"},  {"kn", "n"},   {"wr", "ɹ"},
    {"ee", "iː"},    {"ea", "iː"},    {"oo", "uː"},    {"ou", "aʊ"},   {"ow", "aʊ"},   {"oi", "ɔɪ"},   {"oy", "ɔɪ"},  {"ai", "eɪ"},  {"ay", "eɪ"},  {"au", "ɔː"},
    {"aw", "ɔː"},    {"ew", "uː"},    {"ie", "iː"},    {"ey", "i"},    {"oa", "oʊ"},   {"ue", "uː"},   {"ar", "ɑːɹ"}, {"er", "ɚ"},   {"ir", "ɜː"},  {"or", "ɔːɹ"},
    {"ur", "ɜː"},    {"bb", "b"},     {"dd", "d"},     {"ff", "f"},    {"gg", "ɡ"},    {"ll", "l"},    {"mm", "m"},   {"nn", "n"},   {"pp", "p"},   {"rr", "ɹ"},
    {"ss", "s"},     {"tt", "t"},     {"zz", "z"},     {"cc", "k"},    {"a", "æ"},     {"b", "b"},     {"c", "k"},    {"d", "d"},    {"e", "ɛ"},    {"f", "f"},
    {"g", "ɡ"},      {"h", "h"},      {"i", "ɪ"},      {"j", "dʒ"},    {"k", "k"},     {"l", "l"},     {"m", "m"},    {"n", "n"},    {"o", "ɑː"},   {"p", "p"},
    {"q", "k"},      {"r", "ɹ"},      {"s", "s"},      {"t", "t"},     {"u", "ʌ"},     {"v", "v"},     {"w", "w"},    {"x", "ks"},   {"y", "i"},    {"z", "z"}};
std::string spelled(const std::string& word, bool british) {
  std::string out;
  bool stressed = false;
  for (size_t i = 0; i < word.size();) {
    if (word[i] == 'e' && i + 1 == word.size() && i > 1) break; // silent at the end
    size_t used = 1;
    if (word[i] == 'c' && i + 1 < word.size() && strchr("eiy", word[i + 1]))
      out += "s";
    else if (word[i] == 'y' && !i)
      out += "j";
    else
      for (auto [text, sound] : SPELLING)
        if (word.compare(i, strlen(text), text) == 0) {
          if (!stressed && open(sound)) out += "ˈ", stressed = true;
          out += sound;
          used = strlen(text);
          break;
        }
    i += used;
  }
  if (british)
    for (auto [from, to] : {std::pair{"ɚ", "ə"}, {"oʊ", "əʊ"}, {"æ", "a"}, {"ɑːɹ", "ɑː"}, {"ɔːɹ", "ɔː"}})
      for (size_t at = 0; (at = out.find(from, at)) != out.npos; at += strlen(to)) out.replace(at, strlen(from), to);
  return out;
}

std::string word(const std::string& text, bool british, Place place, bool whole = true);
// A word that is not in the book, from the ones that are.
bool built(const std::string& w, bool british, Place place, std::string& out) {
  auto stem = [&](const std::string& s) { return s.size() > 1 && known(s, british, MIDDLE, out); };
  const std::string r = place == VOWEL && british ? "ɹ" : "";
  auto hiss = [&] {
    for (const char* s : {"s", "z", "ʃ", "ʒ"})
      if (ends(out, s)) return out += "ᵻz", true;
    for (const char* s : {"p", "t", "k", "f", "θ"})
      if (ends(out, s)) return out += "s", true;
    return out += "z", true;
  };
  const size_t n = w.size();
  if (ends(w, "'s") && stem(w.substr(0, n - 2))) return hiss();
  if (ends(w, "s'") && stem(w.substr(0, n - 1))) return true;
  if (ends(w, "ies") && stem(w.substr(0, n - 3) + "y")) return hiss();
  if (ends(w, "s") && !ends(w, "ss") && (stem(w.substr(0, n - 1)) || (ends(w, "es") && stem(w.substr(0, n - 2))))) return hiss();
  // hoped, hopped, hopping: the end may have been changed.
  auto changed = [&](size_t cut) {
    const std::string s = w.substr(0, n - cut);
    if (s.size() < 2) return false;
    return stem(s) || stem(s + "e") || (s[s.size() - 1] == s[s.size() - 2] && stem(s.substr(0, s.size() - 1)));
  };
  if (ends(w, "ed") && changed(2)) {
    if (ends(out, "t") || ends(out, "d") || ends(out, "ɾ")) return out += "ᵻd", true;
    for (const char* s : {"p", "k", "f", "θ", "s", "ʃ"})
      if (ends(out, s)) return out += "t", true;
    return out += "d", true;
  }
  if (ends(w, "ing") && changed(3)) return out += "ɪŋ", true;
  if (ends(w, "ers") && changed(3)) return out += british ? "əz" : "ɚz", true;
  if (ends(w, "er") && changed(2)) return out += british ? "ə" + r : "ɚ", true;
  if (ends(w, "ly") && stem(w.substr(0, n - 2))) return out += "li", true;
  if (ends(w, "less") && stem(w.substr(0, n - 4))) return out += "ləs", true;
  if (ends(w, "ness") && stem(w.substr(0, n - 4))) return out += "nəs", true;
  if (starts(w, "un") && n > 4 && stem(w.substr(2))) return out = "ʌn" + out, true;
  if (starts(w, "re") && n > 5 && stem(w.substr(2))) return out = "ɹiː" + out, true;
  // Two words written as one, split where both parts are longest.
  for (size_t apart = 0; n >= 6 && apart <= n / 2 - 3; apart++)
    for (size_t at : {n / 2 + apart, n / 2 - apart}) {
      if (at < 3 || at + 3 > n) continue;
      std::string first, second;
      if (known(w.substr(0, at), british, MIDDLE, first) && (known(w.substr(at), british, place == ALONE ? END : place, second) || built(w.substr(at), british, place, second))) {
        for (size_t at; (at = second.find("ˈ")) != second.npos;) second.replace(at, strlen("ˈ"), "ˌ");
        return out = first + second, true;
      }
    }
  return false;
}
std::string word(const std::string& text, bool british, Place place, bool whole) {
  std::string out;
  bool capitals = text.size() > 1, vowels = false;
  for (char c : text) capitals = capitals && isupper((unsigned char)c), vowels = vowels || strchr("AEIOUYaeiouy", c);
  if (capitals && known(text, british, place, out)) return out;
  const std::string small = lower(text);
  if (known(small, british, place, out)) return out;
  if (whole && !capitals && built(small, british, place, out)) return out;
  if (!vowels || (capitals && text.size() < 6)) {
    // Letter by letter, the last one the loudest.
    for (size_t i = 0; i < small.size(); i++) {
      std::string one;
      if (!known(std::string(1, small[i]), british, ALONE, one)) continue;
      one = without(one, "ˈ");
      out += (i + 1 < small.size() ? "ˌ" : "ˈ") + one;
    }
    return out;
  }
  return spelled(without(small, "'"), british);
}

// ---- Numbers ----

const char* const SMALL[] = {"zero", "one",    "two",    "three",    "four",     "five",    "six",     "seven",     "eight",    "nine",
                             "ten",  "eleven", "twelve", "thirteen", "fourteen", "fifteen", "sixteen", "seventeen", "eighteen", "nineteen"};
const char* const TENS[] = {"", "", "twenty", "thirty", "forty", "fifty", "sixty", "seventy", "eighty", "ninety"};
std::string count(long long n, bool british) {
  std::string out;
  auto say = [&](const std::string& s) { out += (out.empty() ? "" : " ") + s; };
  if (n >= 1000000000000) {
    for (char c : std::to_string(n)) say(SMALL[c - '0']);
    return out;
  }
  for (auto [size, name] : {std::pair{1000000000LL, "billion"}, {1000000LL, "million"}, {1000LL, "thousand"}})
    if (n >= size) say(count(n / size, british) + " " + name), n %= size;
  if (n >= 100) {
    say(std::string(SMALL[n / 100]) + " hundred");
    n %= 100;
    if (n && british) say("and");
  } else if (n && british && !out.empty())
    say("and");
  if (n >= 20)
    say(TENS[n / 10]), n %= 10;
  else if (n || out.empty())
    return say(SMALL[n]), out;
  if (n) say(SMALL[n]);
  return out;
}

// ---- Texts ----

void swap(std::string& s, std::string_view from, std::string_view to) {
  for (size_t at = 0; (at = s.find(from, at)) != s.npos; at += to.size()) s.replace(at, from.size(), to);
}
// Writes out times, years, money and the like, one number at a time.
std::string plain(const std::string& s) {
  std::string out;
  auto edge = [&](size_t i) { return !i || (!isalnum((unsigned char)s[i - 1]) && s[i - 1] != '_'); };
  for (size_t i = 0; i < s.size();) {
    const bool dollar = s[i] == '$', pound = s.compare(i, 2, "£") == 0;
    size_t from = i + (dollar ? 1 : pound ? 2 : 0), j = from;
    std::string whole, part;
    while (j < s.size() && (digit(s[j]) || (s[j] == ',' && j > from && j + 1 < s.size() && digit(s[j - 1]) && digit(s[j + 1])))) {
      if (s[j] != ',') whole += s[j];
      j++;
    }
    const bool commas = whole.size() != j - from;
    if (j + 1 < s.size() && s[j] == '.' && digit(s[j + 1]))
      for (j++; j < s.size() && digit(s[j]);) part += s[j++];
    if (whole.empty() && part.empty()) {
      out += s[i++];
      continue;
    }
    if (dollar || pound) {
      std::string big;
      for (const char* name : {" hundred", " thousand", " million", " billion", " trillion"})
        if (s.compare(j, strlen(name), name) == 0) big = name;
      const std::string coin = dollar ? "dollar" : "pound";
      j += big.size();
      if (!big.empty())
        out += whole + (part.empty() ? "" : " point " + part) + big + " " + coin + "s";
      else if (part.empty())
        out += whole + " " + coin + (whole == "1" ? "" : "s");
      else {
        const int cents = std::stoi((part + "0").substr(0, 2));
        out += whole + " " + coin + (whole == "1" ? "" : "s") + " and " + std::to_string(cents) + " " + (dollar ? cents == 1 ? "cent" : "cents" : cents == 1 ? "penny" : "pence");
      }
    } else if (!part.empty()) {
      out += whole + " point";
      for (char c : part) out += std::string(" ") + c;
    } else if (edge(i) && whole.size() <= 2 && std::stoi(whole) >= 1 && std::stoi(whole) <= 12 && whole[0] != '0' && j + 2 < s.size() && s[j] == ':' && s[j + 1] >= '0' &&
               s[j + 1] <= '5' && digit(s[j + 2]) && (j + 3 == s.size() || (!isalnum((unsigned char)s[j + 3]) && s[j + 3] != ':'))) {
      const int minutes = std::stoi(s.substr(j + 1, 2));
      out += whole + (minutes ? (minutes < 10 ? " oh " : " ") + std::to_string(minutes) : " o'clock");
      j += 3;
    } else if (whole.size() == 4 && !commas && edge(i) &&
               (j == s.size() || !isalnum((unsigned char)s[j]) || (s[j] == 's' && (j + 1 == s.size() || !isalnum((unsigned char)s[j + 1]))))) {
      // Four digits are read as a year, unless they are close to a thousand.
      const int year = std::stoi(whole), rest = year % 100;
      if (year < 1100 || year % 1000 < 10)
        out += whole;
      else {
        out += whole.substr(0, 2);
        if (year % 1000 >= 100 && !rest)
          out += " hundred";
        else if (year % 1000 >= 100 && rest < 10)
          out += " oh " + std::to_string(rest);
        else
          out += " " + std::to_string(rest);
      }
    } else
      out += whole;
    i = j;
    if (i + 1 < s.size() && s[i] == '-' && digit(s[i + 1])) out += " to ", i++;
  }
  return out;
}

// Everything between two pauses.
std::string stretch(const std::string& text, bool british) {
  std::vector<std::string> list;
  std::vector<int> joined; // words with nothing between them and the one before
  for (size_t i = 0; i < text.size();) {
    size_t j = i;
    if (digit(text[i])) {
      while (j < text.size() && digit(text[j])) j++;
      size_t zeros = i;
      while (zeros + 1 < j && text[zeros] == '0') list.push_back("zero"), zeros++;
      std::string words = j - i > 15 ? text.substr(i, j - i) : count(std::stoll(text.substr(i, j - i)), british);
      for (size_t a = 0; a < words.size();) {
        const size_t b = std::min(words.find(' ', a), words.size());
        list.push_back(words.substr(a, b - a));
        a = b + 1;
      }
    } else if (letter(text[i])) {
      while (j < text.size() && (letter(text[j]) || (text[j] == '\'' && j + 1 < text.size() && letter(text[j + 1])))) j++;
      // Two words in one, such as DeepMind.
      for (size_t k = i + 1; k + 1 < j; k++)
        if (islower((unsigned char)text[k - 1]) && isupper((unsigned char)text[k]) && islower((unsigned char)text[k + 1])) j = k;
      if (i && text[i - 1] == '-' && i > 1 && letter(text[i - 2])) joined.push_back((int)list.size());
      list.push_back(text.substr(i, j - i));
    } else {
      j++;
      for (auto [sign, name] : {std::pair{'&', "and"}, {'%', "percent"}, {'+', "plus"}, {'=', "equals"}, {'@', "at"}, {'/', "slash"}, {'#', "hash"}})
        if (text[i] == sign) list.push_back(name);
    }
    i = j;
  }
  // From the back, because a word can depend on how the next one starts.
  std::string out;
  for (int i = (int)list.size() - 1; i >= 0; i--) {
    const bool last = i + 1 == (int)list.size();
    const Place place = last ? i ? END : ALONE : open(out) ? VOWEL : MIDDLE;
    const int at = i;
    std::string one;
    // Little words that melt together, such as "in the".
    if (i && known(lower(list[i - 1] + " " + list[i]), british, last && i == 1 ? ALONE : place, one))
      i--;
    else
      one = word(list[i], british, place);
    if (!i && list.size() > 1 && one.starts_with("w") && (lower(list[0]) == "what" || lower(list[0]) == "what's")) one.insert(1, "ˌ");
    const bool close = std::find(joined.begin(), joined.end(), at + 1) != joined.end();
    if (!one.empty()) out = one + (out.empty() || close ? "" : " ") + out;
  }
  if (british) swap(out, "hˈʌndɹɪd and ", "hˈʌndɹɪdən ");
  return out;
}
}

std::string pronounce(const std::string& text, bool british) {
  std::string s = text;
  for (auto [from, to] : {std::pair{"‘", "'"},
                          {"’", "'"},
                          {"\r", " "},
                          {"\t", " "},
                          {"Mr. ", "Mister "},
                          {"Mrs. ", "Mrs "},
                          {"Ms. ", "Miss "},
                          {"Dr. ", "Doctor "},
                          {"etc.", "etc"},
                          {"\u00a0", " "}})
    swap(s, from, to);
  s = plain(s);
  std::string out, part;
  auto flush = [&] {
    out += stretch(part, british);
    part.clear();
  };
  // Pauses stay as they are, with the space around them.
  for (size_t i = 0; i < s.size();) {
    size_t used = 0;
    for (const char* mark : {";", ":", ",", ".", "!", "?", "¡", "¿", "—", "…", "\"", "«", "»", "“", "”", "(", ")", "{", "}", "[", "]"})
      if (s.compare(i, strlen(mark), mark) == 0) used = strlen(mark);
    if (!used) {
      part += s[i++];
      continue;
    }
    const bool gap = !part.empty() && part.back() == ' ';
    flush();
    if (gap && !out.empty() && out.back() != ' ') out += ' ';
    const std::string mark = s.substr(i, used);
    out += mark == "(" ? "«" : mark == ")" ? "»" : mark == "“" || mark == "”" ? "\"" : mark;
    i += used;
    while (i < s.size() && s[i] == ' ') {
      if (out.back() != ' ') out += ' ';
      i++;
    }
  }
  flush();
  while (!out.empty() && out.back() == ' ') out.pop_back();
  if (!british) {
    swap(out, "nˈaɪnti", "nˈaɪndi");
    swap(out, "nˈaɪndiː", "nˈaɪntiː");
  }
  return out;
}

std::vector<int> sounds(const std::string& text, bool british) {
  std::vector<int> out;
  const std::string s = pronounce(text, british);
  for (size_t i = 0; i < s.size();) {
    const uint8_t c = s[i];
    const int n = c < 0x80 ? 1 : c < 0xe0 ? 2 : c < 0xf0 ? 3 : 4;
    uint32_t code = n == 1 ? c : c & (0x7f >> n);
    for (int k = 1; k < n && i + k < s.size(); k++) code = code << 6 | (s[i + k] & 63);
    if (const int id = Voice::sound(code); id >= 0) out.push_back(id);
    i += n;
  }
  return out;
}
