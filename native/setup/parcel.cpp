#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define UNICODE
#define _WIN32_WINNT 0x0A00
#include "parcel.hpp"
#include <windows.h>
// After windows.h
#include <bcrypt.h>
#include <compressapi.h>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>

static const char mark[9] = "RACERBOX";

std::string fingerprint(const void* data, size_t size) {
  UCHAR sum[32] = {};
  std::string text;
  if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, PUCHAR(data), ULONG(size), sum, sizeof sum)) return text;
  for (const UCHAR b : sum) text += "0123456789abcdef"[b >> 4], text += "0123456789abcdef"[b & 15];
  return text;
}
bool Parcel::open(const std::wstring& path) {
  file = path;
  items.clear();
  std::ifstream in(std::filesystem::path(path), std::ios::binary | std::ios::ate);
  const uint64_t whole = in ? uint64_t(in.tellg()) : 0;
  char end[16] = {};
  uint64_t length = 0;
  if (whole < sizeof end || !in.seekg(-16, std::ios::end).read(end, 16) || std::memcmp(end + 8, mark, 8)) return begin = whole, false;
  std::memcpy(&length, end, 8);
  if (length > whole - 16 || length > 1 << 20) return false;
  std::string list(length, 0);
  if (!in.seekg(std::streamoff(whole - 16 - length)).read(list.data(), std::streamsize(length))) return false;
  std::istringstream lines(list);
  lines >> version >> begin;
  for (Item i; lines >> i.at >> i.packed >> i.size >> i.fingerprint && std::getline(lines >> std::ws, i.name);) {
    if (i.at > whole || i.packed > whole - i.at) return false;
    items.push_back(i);
  }
  return !items.empty();
}
std::vector<char> Parcel::unpack(const Item& item) const {
  std::ifstream in(std::filesystem::path(file), std::ios::binary);
  std::vector<char> small(item.packed), big(item.size);
  if (!in.seekg(std::streamoff(item.at)).read(small.data(), std::streamsize(small.size()))) return {};
  if (fingerprint(small.data(), small.size()) != item.fingerprint) return {};
  DECOMPRESSOR_HANDLE d = nullptr;
  SIZE_T n = 0;
  const bool good = CreateDecompressor(COMPRESS_ALGORITHM_LZMS, nullptr, &d) && Decompress(d, small.data(), small.size(), big.data(), big.size(), &n) && n == big.size();
  if (d) CloseDecompressor(d);
  return good ? big : std::vector<char>();
}
bool pack(const std::wstring& program, const std::wstring& out, const std::string& version, const std::vector<std::pair<std::string, std::wstring>>& files) {
  auto read = [](const std::wstring& path) {
    std::ifstream in(std::filesystem::path(path), std::ios::binary);
    return std::vector<char>(std::istreambuf_iterator<char>(in), {});
  };
  const std::vector<char> own = read(program);
  std::ofstream to(std::filesystem::path(out), std::ios::binary);
  if (own.empty() || !to.write(own.data(), std::streamsize(own.size()))) return false;
  uint64_t at = own.size();
  std::ostringstream list;
  list << version << ' ' << at << '\n';
  COMPRESSOR_HANDLE c = nullptr;
  if (!CreateCompressor(COMPRESS_ALGORITHM_LZMS, nullptr, &c)) return false;
  for (auto& [name, path] : files) {
    std::vector<char> big = read(path); // Windows wants it like this, but only reads
    SIZE_T most = 0, n = 0;
    Compress(c, big.data(), big.size(), nullptr, 0, &most);
    std::vector<char> small(most);
    if (big.empty() || !Compress(c, big.data(), big.size(), small.data(), small.size(), &n)) return CloseCompressor(c), false;
    to.write(small.data(), std::streamsize(n));
    list << at << ' ' << n << ' ' << big.size() << ' ' << fingerprint(small.data(), n) << ' ' << name << '\n';
    at += n;
  }
  CloseCompressor(c);
  const std::string text = list.str();
  const uint64_t length = text.size();
  to.write(text.data(), std::streamsize(length));
  to.write(reinterpret_cast<const char*>(&length), 8).write(mark, 8);
  return bool(to.flush());
}
