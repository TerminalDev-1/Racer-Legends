#pragma once
// Opens files that were packed with gzip.
#include <cstdint>
#include <span>
#include <vector>

namespace util {
std::vector<uint8_t> unpack(std::span<const unsigned char> packed);
}
