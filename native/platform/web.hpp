#pragma once
// Fetches things from the internet, for updates and for the installer. It uses
// what Windows has for that, only over a secure connection.
#include <cstdint>
#include <functional>
#include <string>

namespace web {
// What a page says. `status` is what the server answered, or 0 without one.
struct Page {
  int status = 0;
  std::string text;
};
Page get(const std::string& url);
// Downloads a file and keeps it only when its fingerprint (SHA-256) is right.
// A connection that breaks goes on where it stopped. `came` hears how many
// bytes there are so far.
bool save(const std::string& url, const std::wstring& file, const std::string& fingerprint, const std::function<void(uint64_t)>& came);
std::string fingerprint(const std::wstring& file); // empty when it cannot be read
void stop();                                       // ends what is going on, from another thread
}
