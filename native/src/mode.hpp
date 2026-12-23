#pragma once
// Port of mode.js: five lives, each with its own wallet, record, cars and dents.
// Everything that is saved goes through here.
#include <map>
#include <optional>
#include <string>

enum class Mode { civilian, criminal, police, anthropic, chase };
inline constexpr const char* MODE = "racer-mode";
extern Mode mode;
extern bool criminal, onDuty, anthropic, cityChase;
const char* nameOf(Mode m);

// What the browser kept in localStorage: one file next to the user's settings.
struct Store {
  std::map<std::string, std::string> all;
  std::string path; // empty keeps everything in memory, for the tests
  void open(const std::string& file);
  std::optional<std::string> get(const std::string& key) const;
  void set(const std::string& key, const std::string& value);
  void remove(const std::string& key);
  void flush() const;
};
extern Store local;   // for good
extern Store session; // until the game closes

// Which life it is, read from the store.
void startMode();
// A clean slate for every life. Only the choice of life survives.
bool progress(const std::string& key);
void wipe();
namespace save {
std::optional<std::string> get(const std::string& key);
void set(const std::string& key, const std::string& value);
void remove(const std::string& key);
// The same entry in the save of another life.
std::optional<std::string> peek(Mode m, const std::string& key);
}
