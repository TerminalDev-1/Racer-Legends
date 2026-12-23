#pragma once
// Finds and replaces parts of a text by a pattern. The patterns are the ones of
// the original game, so they can be compared letter by letter.
#include <optional>
#include <string>
#include <vector>

namespace pattern {
// The whole find first, then every pair of brackets. Unused ones are empty.
using Groups = std::vector<std::string>;
bool has(const std::string& text, const char* p);
std::optional<Groups> match(const std::string& text, const char* p);
std::vector<Groups> every(const std::string& text, const char* p);
std::string replace(const std::string& text, const char* p, const std::string& to);    // the first one
std::string replaceAll(const std::string& text, const char* p, const std::string& to); // all of them
std::vector<std::string> split(const std::string& text, const char* p);
}
