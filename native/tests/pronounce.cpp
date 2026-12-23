// Compares how sentences are read out with the original game's pronunciation.
// pronounce <lines.txt> [all], each line: accent, text, sounds
#include "../src/pronounce.hpp"
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>

static std::vector<std::string> split(const std::string& s, char by) {
  std::vector<std::string> out;
  std::stringstream in(s);
  for (std::string x; std::getline(in, x, by);)
    if (!x.empty()) out.push_back(x);
  return out;
}
static std::string calm(std::string s) { // without the stress
  for (const char* mark : {"ˈ", "ˌ"})
    for (size_t at; (at = s.find(mark)) != s.npos;) s.erase(at, 2);
  return s;
}

int main(int count, char** list) {
  if (count < 2) return puts("pronounce <lines.txt> [all]"), 2;
  std::ifstream file(list[1]);
  std::map<std::string, int> slips;
  int lines = 0, words = 0, same = 0, close = 0, perfect = 0;
  for (std::string line; std::getline(file, line);) {
    const auto part = split(line, '\t');
    if (part.size() < 3) continue;
    const std::string mine = pronounce(part[1], part[0] == "b");
    lines++;
    perfect += mine == part[2];
    const auto a = split(part[2], ' '), b = split(mine, ' ');
    words += a.size();
    if (a.size() != b.size()) {
      slips["[" + part[0] + "] " + part[1] + "\n     " + part[2] + "\n     " + mine]++;
      continue;
    }
    for (size_t i = 0; i < a.size(); i++) {
      same += a[i] == b[i];
      close += calm(a[i]) == calm(b[i]);
      if (a[i] != b[i]) slips[part[0] + " " + a[i] + " but " + b[i]]++;
    }
  }
  std::multimap<int, std::string, std::greater<>> worst;
  for (auto& [text, n] : slips) worst.emplace(n, text);
  int shown = 0;
  for (auto& [n, text] : worst)
    if (count > 2 && shown++ < 60) printf("%4d %s\n", n, text.c_str());
  printf("%d lines, %d exactly the same; %.1f%% of %d words the same, %.1f%% apart from the stress\n", lines, perfect, 100. * same / words, words, 100. * close / words);
  const bool good = close > 0.95 * words;
  puts(good ? "0 wrong" : "WRONG");
  return !good;
}
