#include "updates.hpp"
#include <cstdio>
#include <cstdlib>

Updates updates;

static std::string after(const std::string& text, const std::string& name, size_t from = 0) {
  size_t at = text.find("\"" + name + "\"", from);
  if (at == std::string::npos) return "";
  at = text.find_first_not_of(": \n\r\t", at + name.size() + 2);
  if (at == std::string::npos) return "";
  if (text[at] != '"') return text.substr(at, text.find_first_of(",}] \n", at) - at);
  const size_t end = text.find('"', at + 1);
  return end == std::string::npos ? "" : text.substr(at + 1, end - at - 1);
}
static bool numbers(const std::string& v, int (&n)[3]) {
  int used = 0;
  return std::sscanf(v.c_str(), "%4d.%4d.%4d%n", &n[0], &n[1], &n[2], &used) == 3 && size_t(used) == v.size() && n[0] >= 0 && n[1] >= 0 && n[2] >= 0;
}
bool newer(const std::string& a, const std::string& b) {
  int m[3], n[3];
  if (!numbers(a, m) || !numbers(b, n)) return false;
  for (int i = 0; i < 3; i++)
    if (m[i] != n[i]) return m[i] > n[i];
  return false;
}
Release readRelease(const std::string& text) {
  Release r;
  std::string tag = after(text, "tag_name");
  if (!tag.empty() && tag[0] == 'v') tag.erase(0, 1);
  int n[3];
  const size_t file = text.find("\"RacerLegendsSetup.exe\"");
  if (!numbers(tag, n) || file == std::string::npos) return r;
  const std::string url = after(text, "browser_download_url", file), sum = after(text, "digest", file);
  // Nothing but this project's own files, and never one that cannot be checked.
  if (url != "https://github.com/TerminalDev-1/Racer-Legends/releases/download/v" + tag + "/RacerLegendsSetup.exe" && url.rfind("http://127.0.0.1:", 0)) return r;
  if (sum.size() != 71 || sum.rfind("sha256:", 0) || sum.find_first_not_of("0123456789abcdef", 7) != std::string::npos) return r;
  r.version = tag, r.url = url, r.fingerprint = sum.substr(7), r.size = std::atof(after(text, "size", file).c_str());
  return r;
}
void Updates::look() {
  std::string text;
  const int status = get(feed, text);
  // 404: there is no release at all yet.
  if (status != 200 && status != 404) return now = State::silent, void();
  const Release r = readRelease(text);
  if (!newer(r.version, GAME_VERSION)) return now = State::latest, void();
  std::lock_guard lock(guard);
  release = r;
  now = State::found;
}
void Updates::bring() {
  Release r;
  {
    std::lock_guard lock(guard);
    r = release;
  }
  now = fetch(r, [this](double s) { share = int(100 * s); }) ? State::ready : State::broken;
}
void Updates::press() {
  const State s = now;
  if (s == State::asking || s == State::coming || s == State::ready || !get) return;
  finish();
  share = 0;
  const bool have = s == State::found || s == State::broken;
  now = have ? State::coming : State::asking;
  worker = std::thread([this, have] { have ? bring() : look(); });
}
std::string Updates::label() {
  switch (now) {
    case State::idle:
      return "Check for updates";
    case State::asking:
      return "Checking GitHub";
    case State::latest:
      return "Up to date, version " GAME_VERSION;
    case State::found: {
      std::lock_guard lock(guard);
      return "Install version " + release.version;
    }
    case State::coming:
      return "Downloading " + std::to_string(share) + "%";
    case State::ready:
      return "Restarting";
    case State::silent:
      return "GitHub did not answer. Try again";
    case State::broken:
      return "The download failed. Try again";
  }
  return "";
}
void Updates::finish() {
  if (worker.joinable()) worker.join();
}
