// Compares the language model with what llama.cpp, the engine of the original
// game, made of the same words. language <model.gguf> <tests/language.txt>
#include "../engine/language.hpp"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <map>

static double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

int main(int count, char** list) {
  if (count < 3) return puts("language <model.gguf> <answers.txt> [threads]"), 2;
  int wrong = 0;
  double t = now();
  Language model(list[1], count > 3 ? atoi(list[3]) : 4);
  printf("opened in %.1f s\n", now() - t);
  std::ifstream file(list[2]);
  std::string kind, name;
  auto numbers = [&] {
    int n = 0;
    file >> n;
    std::vector<int> v(n);
    for (int& x : v) file >> x;
    return v;
  };
  Memory memory;
  while (file >> kind >> name) {
    if (kind == "cut") {
      std::string text;
      for (size_t i = 0; i < name.size(); i += 2) text += char(std::stoi(name.substr(i, 2), nullptr, 16));
      const auto want = numbers(), got = model.cut(text, false);
      std::string back;
      for (int k : got) back += model.spell(k);
      if (got != want || back != text) {
        wrong++;
        printf("WRONG cut of \"%s\"\n  want", text.c_str());
        for (int k : want) printf(" %d", k);
        printf("\n  got ");
        for (int k : got) printf(" %d", k);
        puts("");
      }
      continue;
    }
    const auto tokens = numbers();
    int n;
    file >> n;
    std::vector<std::pair<int, double>> top(n);
    for (auto& [k, p] : top) file >> k >> p;
    const auto next = numbers();
    t = now();
    model.read(memory, tokens);
    const double read = now() - t;
    const auto x = model.chances();
    double most = -INFINITY, total = 0, apart = 0;
    for (float v : x) most = std::max<double>(most, v);
    for (float v : x) total += std::exp(v - most);
    for (auto& [k, p] : top) apart = std::max(apart, std::fabs(std::exp(x[k] - most) / total - p));
    std::vector<int> all = tokens, said;
    t = now();
    int same = 0;
    for (size_t i = 0; i < next.size(); i++) {
      const int k = model.pick({});
      said.push_back(k);
      if (k == next[i] && same == (int)i) same++;
      all.push_back(k);
      model.read(memory, all);
    }
    std::string words;
    for (int k : said) words += model.spell(k);
    printf("%s: %d read in %.2f s (%.0f a second), %.1f written a second, chances at most %.4f apart, %d of %d the same: %s\n", name.c_str(), (int)tokens.size(), read,
           tokens.size() / read, said.size() / (now() - t), apart, same, (int)next.size(), words.c_str());
    if (apart > 0.05 || !same) wrong++;
  }
  printf("%d wrong\n", wrong);
  return wrong > 0;
}
