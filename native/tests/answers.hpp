#pragma once
// What the original game answered, from the files in answers/.
#include "../engine/unpack.hpp"
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>

inline std::istringstream answers(const std::string& path) {
  std::ifstream file(path, std::ios::binary);
  const std::vector<char> packed{std::istreambuf_iterator<char>(file), {}};
  if (packed.empty()) return std::istringstream();
  const auto text = util::unpack({(const unsigned char*)packed.data(), packed.size()});
  return std::istringstream(std::string(text.begin(), text.end()));
}
