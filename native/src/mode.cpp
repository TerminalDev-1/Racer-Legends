#include "mode.hpp"
#include <cstdio>
#include <vector>

Mode mode = Mode::civilian;
bool criminal = false, onDuty = false, anthropic = false, cityChase = false;
Store local, session;

static const char* const names[] = {"civilian", "criminal", "police", "anthropic", "chase"};
const char* nameOf(Mode m) { return names[int(m)]; }

// Every entry is a line with two lengths, followed by the key and the value.
// Lengths instead of separators, so nothing in a value needs escaping.
void Store::open(const std::string& file) {
  path = file;
  all.clear();
  FILE* f = std::fopen(file.c_str(), "rb");
  if (!f) return;
  unsigned k, v;
  while (std::fscanf(f, "%u %u", &k, &v) == 2 && std::fgetc(f) == '\n') {
    if (k > 4096 || v > (64u << 20)) break;
    std::string key(k, 0), value(v, 0);
    if (std::fread(key.data(), 1, k, f) != k || std::fread(value.data(), 1, v, f) != v) break;
    std::fgetc(f);
    all[key] = value;
  }
  std::fclose(f);
}
void Store::flush() const {
  if (path.empty()) return;
  // Into a second file first: a crash halfway must not cost anybody their save.
  const std::string fresh = path + ".new";
  FILE* f = std::fopen(fresh.c_str(), "wb");
  if (!f) return;
  bool good = true;
  for (auto& [k, v] : all) {
    good &= std::fprintf(f, "%u %u\n", unsigned(k.size()), unsigned(v.size())) > 0;
    good &= std::fwrite(k.data(), 1, k.size(), f) == k.size() && std::fwrite(v.data(), 1, v.size(), f) == v.size();
    good &= std::fputc('\n', f) != EOF;
  }
  good &= std::fclose(f) == 0;
  if (!good) return;
  std::remove(path.c_str());
  std::rename(fresh.c_str(), path.c_str());
}
std::optional<std::string> Store::get(const std::string& key) const {
  auto it = all.find(key);
  return it == all.end() ? std::nullopt : std::optional(it->second);
}
void Store::set(const std::string& key, const std::string& value) {
  all[key] = value;
  flush();
}
void Store::remove(const std::string& key) {
  if (all.erase(key)) flush();
}

void startMode() {
  mode = Mode::civilian;
  const std::string picked = local.get(MODE).value_or("");
  for (int i = 1; i < 5; i++)
    if (picked == names[i]) mode = Mode(i);
  criminal = mode == Mode::criminal;
  onDuty = mode == Mode::police;
  anthropic = mode == Mode::anthropic;
  cityChase = mode == Mode::chase;
}
bool progress(const std::string& key) { return key != MODE && (key.rfind("racer-", 0) == 0 || key.find("pacific-") != std::string::npos); }
void wipe() {
  for (Store* s : {&local, &session}) {
    std::vector<std::string> gone;
    for (auto& [k, v] : s->all)
      if (progress(k)) gone.push_back(k);
    for (auto& k : gone) s->all.erase(k);
    s->flush();
  }
}
namespace save {
static std::string own(const std::string& key, Mode m = mode) { return m == Mode::civilian ? key : std::string(nameOf(m)) + "-" + key; }
std::optional<std::string> get(const std::string& key) { return local.get(own(key)); }
std::optional<std::string> peek(Mode m, const std::string& key) { return local.get(own(key, m)); }
void set(const std::string& key, const std::string& value) { local.set(own(key), value); }
void remove(const std::string& key) { local.remove(own(key)); }
}
