// Puts the files of the game behind the installer.
// pack <installer> <result> <version> name=file ...
#include "parcel.hpp"
#include <cstdio>
#include <filesystem>

int main(int argc, char** argv) {
  std::vector<std::pair<std::string, std::wstring>> files;
  auto path = [](const std::string& s) { return std::filesystem::path(s).wstring(); };
  for (int i = 4; i < argc; i++) {
    const std::string a = argv[i];
    const size_t at = a.find('=');
    if (at == std::string::npos) return 1;
    files.emplace_back(a.substr(0, at), path(a.substr(at + 1)));
  }
  if (files.empty() || !pack(path(argv[1]), path(argv[2]), argv[3], files)) return std::puts("The installer could not be packed."), 1;
  // Everything has to come out again.
  Parcel p;
  if (!p.open(path(argv[2])) || p.items.size() != files.size()) return std::puts("The installer cannot be read."), 1;
  for (auto& item : p.items)
    if (p.unpack(item).empty()) return std::printf("%s is damaged.\n", item.name.c_str()), 1;
  std::printf("%s, version %s, %zu files, %.1f MB\n", argv[2], argv[3], files.size(), double(std::filesystem::file_size(path(argv[2]))) / 1048576);
}
