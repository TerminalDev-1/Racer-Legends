#include "pattern.hpp"
#include <mutex>
#include <regex>
#include <unordered_map>

namespace pattern {
// Making sense of a pattern takes much longer than using it, so it happens once.
static const std::regex& known(const char* p) {
  static std::mutex lock;
  static std::unordered_map<std::string, std::regex> all;
  std::lock_guard hold(lock);
  auto it = all.find(p);
  if (it == all.end()) it = all.emplace(p, std::regex(p)).first;
  return it->second;
}
static Groups groups(const std::smatch& m) {
  Groups out;
  for (auto& part : m) out.push_back(part.str());
  return out;
}
bool has(const std::string& text, const char* p) { return std::regex_search(text, known(p)); }
std::optional<Groups> match(const std::string& text, const char* p) {
  std::smatch m;
  if (!std::regex_search(text, m, known(p))) return std::nullopt;
  return groups(m);
}
std::vector<Groups> every(const std::string& text, const char* p) {
  std::vector<Groups> out;
  for (std::sregex_iterator it(text.begin(), text.end(), known(p)), end; it != end; ++it) out.push_back(groups(*it));
  return out;
}
std::string replace(const std::string& text, const char* p, const std::string& to) { return std::regex_replace(text, known(p), to, std::regex_constants::format_first_only); }
std::string replaceAll(const std::string& text, const char* p, const std::string& to) { return std::regex_replace(text, known(p), to); }
std::vector<std::string> split(const std::string& text, const char* p) {
  std::vector<std::string> out;
  for (std::sregex_token_iterator it(text.begin(), text.end(), known(p), -1), end; it != end; ++it) out.push_back(it->str());
  return out;
}
}
