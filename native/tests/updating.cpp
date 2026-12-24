// Reads answers like GitHub's and goes through an update with a pretend internet.
#include "../src/updates.hpp"
#include <chrono>
#include <cstdio>

static int wrong = 0;
static void check(bool good, const char* what) {
  if (!good) wrong++, std::printf("WRONG  %s\n", what);
}
static std::string answer(const std::string& version, const std::string& url, const std::string& sum) {
  return "{\"url\":\"https://api.github.com/repos/x/releases/1\",\"tag_name\":\"v" + version +
         "\",\"name\":\"Racer Legends\",\"assets\":[{\"url\":\"https://api.github.com/a/1\",\"id\":7,\"name\":\"RacerLegendsSetup.exe\",\"label\":null,"
         "\"uploader\":{\"login\":\"x\",\"id\":1},\"state\":\"uploaded\",\"size\":41943040,\"digest\":\"" +
         sum + "\",\"browser_download_url\":\"" + url + "\"}],\"body\":\"New \\\"tag_name\\\": \\\"v9.9.9\\\"\"}";
}
int main() {
  const std::string home = "https://github.com/TerminalDev-1/Racer-Legends/releases/download/v", file = "/RacerLegendsSetup.exe", sum = "sha256:" + std::string(64, 'a');
  check(newer("1.0.1", "1.0.0") && newer("1.10.0", "1.9.9") && newer("2.0.0", "1.99.99"), "newer");
  check(!newer("1.0.0", "1.0.0") && !newer("0.9.9", "1.0.0") && !newer("", "1.0.0") && !newer("2.0", "1.0.0") && !newer("2.0.0-beta", "1.0.0"), "not newer");
  const Release r = readRelease(answer("7.2.0", home + "7.2.0" + file, sum));
  check(r.version == "7.2.0" && r.fingerprint == std::string(64, 'a') && r.size == 41943040 && r.url == home + "7.2.0" + file, "a release");
  check(readRelease("").version.empty() && readRelease("<html>").version.empty() && readRelease("{\"message\":\"Not Found\"}").version.empty(), "no release");
  check(readRelease(answer("7.2.0", "https://example.com" + file, sum)).version.empty(), "somebody else's file");
  check(readRelease(answer("7.2.0", home + "7.1.0" + file, sum)).version.empty(), "another version's file");
  check(readRelease(answer("7.2.0", home + "7.2.0" + file, "")).version.empty(), "no fingerprint");
  check(readRelease(answer("7.2.0", home + "7.2.0" + file, "sha256:" + std::string(64, 'x'))).version.empty(), "no real fingerprint");

  using S = Updates::State;
  Updates u;
  int status = 0;
  bool arrives = false;
  std::string page;
  u.get = [&](const std::string&, std::string& text) { return text = page, status; };
  u.fetch = [&](const Release& got, const std::function<void(double)>& share) { return share(0.5), got.version == "7.2.0" && arrives; };
  auto press = [&](S then, const char* what) { u.press(), u.finish(), check(u.state() == then, what); };
  check(u.label() == "Check for updates", "the first words");
  press(S::silent, "no internet");
  status = 403;
  press(S::silent, "GitHub is busy");
  status = 404;
  press(S::latest, "nothing published");
  status = 200, page = answer("0.0.1", home + "0.0.1" + file, sum);
  press(S::latest, "an old release");
  page = answer("7.2.0", home + "7.2.0" + file, sum);
  press(S::found, "a new release");
  check(u.label() == "Install version 7.2.0" && u.lights(), "the button offers it");
  press(S::broken, "a download that fails");
  arrives = true;
  press(S::ready, "and works the second time");
  press(S::ready, "pressing it again does nothing");
  std::printf("%d wrong\n", wrong);
  return wrong > 0;
}
