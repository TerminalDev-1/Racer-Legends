#pragma once
// The files of the game, packed behind the installer in one file:
// installer | packed files | list | length of the list | mark
#include <cstdint>
#include <string>
#include <vector>

struct Parcel {
  struct Item {
    std::string name; // below the folder of the game, with /
    uint64_t at = 0, packed = 0, size = 0;
    std::string fingerprint; // of the packed file
  };
  std::string version;
  std::vector<Item> items;
  uint64_t begin = 0; // where the installer itself ends
  bool open(const std::wstring& file);
  // The file as it was, or nothing when it is damaged.
  std::vector<char> unpack(const Item& item) const;

private:
  std::wstring file;
};
// Writes one: the program, then every file. True when it worked.
bool pack(const std::wstring& program, const std::wstring& out, const std::string& version, const std::vector<std::pair<std::string, std::wstring>>& files);
std::string fingerprint(const void* data, size_t size);
