#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define UNICODE
#define _WIN32_WINNT 0x0A00
#include "web.hpp"
#include <windows.h>
// After windows.h
#include <atomic>
#include <bcrypt.h>
#include <mutex>
#include <vector>
#include <winhttp.h>

namespace web {
static std::atomic<bool> stopped{false};
static std::mutex guard;
static HINTERNET busy = nullptr; // the request that stop() has to end

static std::wstring wide(const std::string& s) {
  std::wstring w(size_t(MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0)), 0);
  MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), int(w.size()));
  return w;
}
// Asks for a page, from some byte on, and hands over what comes. `head` hears
// the answer of the server first and says whether to go on.
static bool ask(const std::string& url, uint64_t from, const std::function<bool(int)>& head, const std::function<bool(const char*, DWORD)>& body) {
  if (stopped) return false;
  const std::wstring address = wide(url);
  wchar_t host[256] = {}, path[2048] = {};
  URL_COMPONENTS u = {};
  u.dwStructSize = sizeof u;
  u.lpszHostName = host, u.dwHostNameLength = 256;
  u.lpszUrlPath = path, u.dwUrlPathLength = 2048;
  if (!WinHttpCrackUrl(address.c_str(), 0, 0, &u)) return false;
  // Only a test on this computer goes without encryption.
  const bool here = !wcscmp(host, L"127.0.0.1");
  if (u.nScheme != INTERNET_SCHEME_HTTPS && !here) return false;
  HINTERNET session = WinHttpOpen(L"RacerLegends", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0);
  if (!session) return false;
  WinHttpSetTimeouts(session, 10000, 10000, 20000, 20000);
  HINTERNET server = WinHttpConnect(session, host, u.nPort, 0);
  HINTERNET request = server ? WinHttpOpenRequest(server, L"GET", path, nullptr, nullptr, nullptr, here ? 0 : WINHTTP_FLAG_SECURE) : nullptr;
  bool good = false;
  if (request) {
    {
      std::lock_guard lock(guard);
      busy = request;
    }
    const std::wstring range = from ? L"Range: bytes=" + std::to_wstring(from) + L"-" : L"";
    if (!stopped && WinHttpSendRequest(request, range.empty() ? nullptr : range.c_str(), DWORD(-1), nullptr, 0, 0, 0) && WinHttpReceiveResponse(request, nullptr)) {
      DWORD status = 0, size = sizeof status;
      WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &size, nullptr);
      // A connection that ends too early looks like the end of the file, so what
      // arrived is compared with what was promised.
      wchar_t promise[32] = {};
      size = sizeof promise - 2;
      const bool told = WinHttpQueryHeaders(request, WINHTTP_QUERY_CONTENT_LENGTH, nullptr, promise, &size, nullptr);
      const uint64_t length = told ? _wcstoui64(promise, nullptr, 10) : 0;
      uint64_t got = 0;
      if (head(int(status))) {
        std::vector<char> part(1 << 17);
        for (;;) {
          DWORD n = 0;
          if (stopped || !WinHttpReadData(request, part.data(), DWORD(part.size()), &n)) break;
          if (!n) {
            good = !told || got == length;
            break;
          }
          got += n;
          if (!body(part.data(), n)) break;
        }
      }
    }
    std::lock_guard lock(guard);
    // stop() may have closed it already.
    if (busy) WinHttpCloseHandle(request);
    busy = nullptr;
  }
  if (server) WinHttpCloseHandle(server);
  WinHttpCloseHandle(session);
  return good && !stopped;
}
Page get(const std::string& url) {
  Page page;
  const bool whole =
      ask(url, 0, [&](int status) { return page.status = status, true; }, [&](const char* p, DWORD n) { return page.text.append(p, n), page.text.size() < 8 << 20; });
  if (!whole) page.status = 0;
  return page;
}
std::string fingerprint(const std::wstring& file) {
  const HANDLE f = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
  if (f == INVALID_HANDLE_VALUE) return "";
  BCRYPT_HASH_HANDLE hash = nullptr;
  BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE, &hash, nullptr, 0, nullptr, 0, 0);
  std::vector<UCHAR> part(1 << 20);
  DWORD n = 0;
  bool good = hash;
  while (good && (good = ReadFile(f, part.data(), DWORD(part.size()), &n, nullptr)) && n) good = !BCryptHashData(hash, part.data(), n, 0);
  CloseHandle(f);
  UCHAR sum[32] = {};
  good = good && !BCryptFinishHash(hash, sum, sizeof sum, 0);
  if (hash) BCryptDestroyHash(hash);
  std::string text;
  if (good)
    for (const UCHAR b : sum) text += "0123456789abcdef"[b >> 4], text += "0123456789abcdef"[b & 15];
  return text;
}
bool save(const std::string& url, const std::wstring& file, const std::string& expected, const std::function<void(uint64_t)>& came) {
  if (expected.size() != 64) return false;
  const std::wstring part = file + L".part";
  // What an earlier try left behind is still good, or the fingerprint says no.
  const HANDLE f = CreateFileW(part.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, 0, nullptr);
  if (f == INVALID_HANDLE_VALUE) return false;
  LARGE_INTEGER size = {};
  GetFileSizeEx(f, &size);
  uint64_t have = uint64_t(size.QuadPart);
  bool whole = false, full = false;
  for (int tries = 0; tries < 6 && !whole && !full && !stopped; tries++) {
    if (tries) Sleep(1500);
    const uint64_t before = have;
    int answer = 0;
    whole = ask(
        url, have,
        [&](int status) {
          answer = status;
          if (status == 200) have = 0; // the whole file again
          if (status != 200 && status != 206) return false;
          size.QuadPart = LONGLONG(have);
          return SetFilePointerEx(f, size, nullptr, FILE_BEGIN) && SetEndOfFile(f);
        },
        [&](const char* p, DWORD n) {
          DWORD wrote = 0;
          if (!WriteFile(f, p, n, &wrote, nullptr) || wrote != n) return full = true, false;
          have += n;
          came(have);
          return true;
        });
    if (answer == 416) whole = true; // everything was here already
    if (answer == 404) break;
    if (have > before) tries = 0; // slowly, but it comes
  }
  CloseHandle(f);
  if (!whole) return false;
  if (fingerprint(part) != expected) return DeleteFileW(part.c_str()), false;
  return MoveFileExW(part.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING);
}
void stop() {
  stopped = true;
  std::lock_guard lock(guard);
  if (busy) WinHttpCloseHandle(busy);
  busy = nullptr;
}
}
