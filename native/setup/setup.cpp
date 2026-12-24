// The installer. The same program, without the game packed behind it, is the
// uninstaller that stays in the folder of the game.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define UNICODE
#define _WIN32_WINNT 0x0A00
#include "../engine/panel.hpp"
#include "../platform/web.hpp"
#include "icon.hpp"
#include "install.hpp"
#include <windows.h>
#include <windowsx.h>
// After windows.h
#include <algorithm>
#include <atomic>
#include <filesystem>
#include <mutex>
#include <objbase.h>
#include <shellapi.h>
#include <thread>

static const char* const INK = "#14191c";
static const char* const INK2 = "#4d585f";
static const double W = 640, H = 424;

enum class Stage { ask, busy, done, failed };
static struct {
  std::mutex guard;
  std::string what;
  double share = 0;
} news;
static std::atomic<Stage> stage{Stage::ask};
static Parcel parcel;
static install::Plan plan;
static install::Missing lacks;
static std::string before; // the version that is there now
static std::wstring self;
static bool removing = false, updating = false, quiet = false;
static std::atomic<bool> playable{false};
static std::thread worker;
static HWND window;
static double density = 1;

struct Spot {
  double x, y, w, h;
  int does; // 1 the big key, 2 the shortcut, 3 Ara, 4 close
};
static std::vector<Spot> spots;
static int over = 0;

static std::string size(uint64_t bytes) { return bytes >= 1000000000 ? T::fixed(double(bytes) / 1e9) + " GB" : std::to_string(bytes / 1000000) + " MB"; }
static std::string shortened(Canvas& c, std::string text, double width) {
  if (c.measureText(text) <= width) return text;
  // The end of a folder says more than its beginning.
  while (text.size() > 4 && c.measureText("…" + text) > width) {
    text.erase(0, 1);
    while (!text.empty() && (text[0] & 0xc0) == 0x80) text.erase(0, 1);
  }
  return "…" + text;
}
static const std::vector<BoxShadow> lit{{true, 0, 0, 0, 1, "#aeb9bf"}, {true, 0, 2, 4, 0, "#0b121630"}};

static void row(Canvas& c, double y, int does, const char* key, bool on, const std::string& title, const std::string& line) {
  const double x = 34, w = W - 68, h = 58;
  spots.push_back({x, y, w, h, does});
  box(c, x, y, w, h, 9, over == does ? Paint("#ffffff") : vertical(y, h, {{0, "#ffffff"}, {0.7, "#f1f4f5"}, {1, "#e6ebed"}}), keyLift);
  if (on)
    box(c, x + 14, y + 16, 26, 26, 7, vertical(y + 16, 26, {{0, signs.lit}, {0.7, signs.sign}}), {{false, 0, 2, 0, 0, signs.deep}});
  else
    box(c, x + 14, y + 16, 26, 26, 7, "#ffffff", lit);
  if (on) {
    c.save();
    c.strokeStyle = "#ffffff", c.lineWidth = 3.4, c.s.roundCap = c.s.roundJoin = true;
    c.beginPath();
    c.moveTo(x + 21, y + 29.5), c.lineTo(x + 25.5, y + 34), c.lineTo(x + 33.5, y + 24.5);
    c.stroke();
    c.restore();
  }
  c.fillStyle = INK;
  c.font = "700 16px Barlow";
  c.fillText(title, x + 54, y + 25);
  c.fillStyle = INK2;
  c.font = "600 14px Barlow";
  c.fillText(shortened(c, line, w - 54 - 48), x + 54, y + 44);
  keycap(c, x + w - 38, y + 17, key);
}
static double button(Canvas& c, double right, double y, int does, const std::string& word, const char* key, bool big) {
  c.font = "700 17px Barlow";
  const double text = c.measureText(word);
  Canvas ruler(1, 1);
  ruler.font = "700 13px Barlow";
  const double cap = ruler.measureText(key) + 14, w = 20 + text + 12 + cap + 12, x = right - w;
  spots.push_back({x, y, w, 44, does});
  if (big && removing)
    box(c, x, y, w, 44, 10, vertical(y, 44, {{0, "#ef4a3d"}, {0.65, over == does ? "#e23a2f" : "#d8281e"}}), alarmLift);
  else if (big)
    box(c, x, y, w, 44, 10,
        vertical(y, 44,
                 over == does ? std::vector<std::pair<double, const char*>>{{0, "#1bb981"}, {0.65, "#008a5c"}}
                              : std::vector<std::pair<double, const char*>>{{0, signs.lit}, {0.65, signs.sign}}),
        mainLift());
  else
    box(c, x, y, w, 44, 10, over == does ? Paint("#ffffff") : vertical(y, 44, {{0, "#ffffff"}, {0.7, "#edf1f3"}, {1, "#e1e7ea"}}), keyLift);
  c.fillStyle = big ? "#ffffff" : INK;
  c.fillText(word, x + 20, y + 28);
  keycap(c, x + 20 + text + 12, y + 10.5, key, big);
  return x - 14;
}
static void paragraph(Canvas& c, const std::string& text, double y) {
  c.font = "600 16px Barlow";
  c.fillStyle = INK;
  for (auto& l : wrapText(c, text, W - 72)) c.fillText(l, 36, y), y += 24;
}
static void draw(Canvas& c, double seconds) {
  spots.clear();
  std::string what;
  double share = 0;
  {
    std::lock_guard lock(news.guard);
    what = news.what, share = news.share;
  }
  const Stage now = stage;
  c.save();
  c.scale(density, density);
  c.fillStyle = vertical(0, H, {{0, "#ffffff"}, {0.6, "#eef2f4"}, {1, "#dfe5e8"}});
  c.fillRect(0, 0, W, H);
  // The head: the icon, the name and what is going to happen.
  drawIcon(c, 30, 22, 108);
  c.font = "800 58px \"Barlow Condensed\"";
  for (int i = 5; i >= 0; i--) c.fillStyle = i ? signs.deep : signs.lit, c.fillText("Racer Legends", 158, 77 + i);
  c.font = "600 16px Barlow";
  c.fillStyle = INK2;
  const std::string version = removing ? before : parcel.version;
  c.fillText(removing                               ? "Uninstall version " + before
             : !before.empty() && before != version ? "Version " + before + " is installed. This is version " + version
                                                    : "Version " + version,
             160, 108);

  const double foot = H - 66;
  if (now == Stage::ask && removing) {
    paragraph(c, "This removes the game, its shortcuts and Ara's files from this computer. Your progress stays, so you can carry on if you install it again.", 184);
    c.font = "600 14px Barlow";
    c.fillStyle = INK2;
    c.fillText(shortened(c, "Folder: " + narrow(plan.folder), W - 72), 36, 262);
  } else if (now == Stage::ask) {
    row(c, 152, 2, "D", plan.desktop, "Desktop shortcut", "Starts the game from your desktop");
    const std::string from = !lacks.all                    ? "Already installed"
                             : lacks.internet == lacks.all ? size(lacks.all) + " to download"
                             : lacks.internet              ? size(lacks.internet) + " to download, the rest is on this computer"
                                                           : "Already on this computer, nothing to download";
    row(c, 222, 3, "A", plan.ara, "Ara, voices and microphone", from);
    c.font = "600 14px Barlow";
    c.fillStyle = INK2;
    c.fillText(shortened(c, "Folder: " + narrow(plan.folder), W - 72), 36, 314);
  } else if (now == Stage::busy) {
    // The arrows of a sharp bend, in a slot that fills up.
    const double x = 34, y = 190, w = W - 68, full = std::max(28., w * util::clamp(share, 0, 1)), slide = std::fmod(seconds, 0.9) / 0.9 * 60;
    box(c, x, y, w, 40, 12, "#d3dbdf", wellSink);
    c.save();
    c.beginPath();
    c.roundRect(x, y, full, 40, 12);
    c.clip();
    c.fillStyle = vertical(y, 40, {{0, signs.lit}, {0.65, signs.sign}});
    c.fillRect(x, y, full, 40);
    c.fillStyle = "#ffffff38";
    for (double u = x + slide - 60; u < x + full; u += 60) {
      c.beginPath();
      c.moveTo(u + 6, y), c.lineTo(u + 26, y), c.lineTo(u + 46, y + 20), c.lineTo(u + 26, y + 40), c.lineTo(u + 6, y + 40), c.lineTo(u + 26, y + 20);
      c.closePath();
      c.fill();
    }
    c.restore();
    c.font = "600 16px Barlow";
    c.fillStyle = INK;
    c.fillText(what, 36, y + 70);
    c.textAlign = "right";
    c.font = "700 16px Barlow";
    c.fillText(std::to_string(int(share * 100)) + "%", W - 36, y + 70);
    c.textAlign = "left";
  } else if (now == Stage::done)
    paragraph(c,
              removing ? "Racer Legends is gone from this computer. Your progress is still here, in Saved Games."
                       : "Racer Legends is installed. It is in your Start menu" + std::string(plan.desktop ? " and on your desktop." : "."),
              184);
  else
    paragraph(c, playable ? what + " The game itself is installed and works without her. Trying again carries on where it stopped." : what, 184);

  double right = W - 34;
  if (now == Stage::ask) right = button(c, right, foot, 1, removing ? "Uninstall" : before.empty() ? "Install" : before == version ? "Install again" : "Update", "Enter", true);
  if (now == Stage::done && !removing) right = button(c, right, foot, 1, "Play", "Enter", true);
  if (now == Stage::failed) right = button(c, right, foot, 1, "Try again", "Enter", true);
  button(c, right, foot, 4, now == Stage::done ? "Close" : "Cancel", "Esc", false);
  c.restore();
}

static void work() {
  CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  auto tell = [](const std::string& what, double share) {
    std::lock_guard lock(news.guard);
    news.what = what, news.share = share;
  };
  // The game is quick and the models are not, so each has its own bar.
  plan.tell = tell;
  std::string wrong;
  if (removing) {
    tell("Uninstalling", 0.3);
    wrong = install::remove(plan.folder, self, plan.bare);
  } else {
    if (!playable) {
      tell(before.empty() ? "Getting ready" : "Waiting for the game to close", 0);
      wrong = install::waitForGame(plan.folder, updating ? 60 : 2) ? install::game(parcel, self, plan) : "The game is still open. Close it and try again.";
      if (wrong.empty()) playable = true;
    }
    if (wrong.empty() && plan.ara) wrong = install::ara(plan);
  }
  if (!wrong.empty()) tell(wrong, 0);
  stage = wrong.empty() ? Stage::done : Stage::failed;
  CoUninitialize();
}
static void start() {
  if (worker.joinable()) worker.join();
  stage = Stage::busy;
  worker = std::thread(work);
}
static void act(int does) {
  if (does == 4) return void(DestroyWindow(window));
  if (stage == Stage::ask && !removing && does == 2) plan.desktop = !plan.desktop;
  if (stage == Stage::ask && !removing && does == 3) plan.ara = !plan.ara;
  if (does != 1) return;
  if (stage == Stage::done && !removing) {
    install::play(plan.folder);
    DestroyWindow(window);
  } else if (stage == Stage::ask || stage == Stage::failed)
    start();
}
static void paint(HDC to) {
  static std::unique_ptr<Canvas> c;
  const int w = int(std::lround(W * density)), h = int(std::lround(H * density));
  if (!c || c->width != w || c->height != h) c = std::make_unique<Canvas>(w, h);
  draw(*c, GetTickCount64() % 900000 / 1000.);
  std::vector<uint8_t> turned(c->pixels.size());
  for (size_t i = 0; i < turned.size(); i += 4) turned[i] = c->pixels[i + 2], turned[i + 1] = c->pixels[i + 1], turned[i + 2] = c->pixels[i], turned[i + 3] = 255;
  BITMAPINFO b = {};
  b.bmiHeader = {sizeof b.bmiHeader, w, -h, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
  SetDIBitsToDevice(to, 0, 0, DWORD(w), DWORD(h), 0, 0, 0, UINT(h), turned.data(), &b, DIB_RGB_COLORS);
}
static LRESULT CALLBACK handle(HWND self, UINT m, WPARAM p, LPARAM l) {
  auto under = [&] {
    const double x = GET_X_LPARAM(l) / density, y = GET_Y_LPARAM(l) / density;
    for (auto& s : spots)
      if (x >= s.x && x < s.x + s.w && y >= s.y && y < s.y + s.h) return s.does;
    return 0;
  };
  switch (m) {
    case WM_PAINT: {
      PAINTSTRUCT s;
      paint(BeginPaint(self, &s));
      EndPaint(self, &s);
      return 0;
    }
    case WM_ERASEBKGND:
      return 1;
    case WM_TIMER: {
      static Stage last = Stage::ask;
      if (stage == Stage::busy || stage != last) InvalidateRect(self, nullptr, FALSE);
      last = stage;
      // An update ends with the game being back.
      if (updating && stage == Stage::done) act(1);
      return 0;
    }
    case WM_MOUSEMOVE: {
      const int now = under();
      if (now != over) over = now, InvalidateRect(self, nullptr, FALSE);
      SetCursor(LoadCursorW(nullptr, now ? IDC_HAND : IDC_ARROW));
      return 0;
    }
    case WM_LBUTTONUP:
      act(under());
      if (IsWindow(self)) InvalidateRect(self, nullptr, FALSE);
      return 0;
    case WM_KEYDOWN:
      if (l >> 30 & 1) return 0; // held down
      act(p == VK_RETURN ? 1 : p == VK_ESCAPE ? 4 : p == 'D' ? 2 : p == 'A' ? 3 : 0);
      if (IsWindow(self)) InvalidateRect(self, nullptr, FALSE);
      return 0;
    case WM_DPICHANGED: {
      density = LOWORD(p) / 96.0;
      const RECT* r = reinterpret_cast<RECT*>(l);
      SetWindowPos(self, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
      return 0;
    }
    case WM_DESTROY:
      PostQuitMessage(0);
      return 0;
  }
  return DefWindowProcW(self, m, p, l);
}
static bool openWindow(HINSTANCE program) {
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  density = GetDpiForSystem() / 96.0;
  WNDCLASSW kind = {};
  kind.lpfnWndProc = handle;
  kind.hInstance = program;
  kind.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  kind.hIcon = LoadIconW(program, MAKEINTRESOURCEW(1));
  kind.lpszClassName = L"RacerLegendsSetup";
  RegisterClassW(&kind);
  const DWORD style = WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
  RECT r = {0, 0, std::lround(W * density), std::lround(H * density)}, work;
  AdjustWindowRectExForDpi(&r, style, FALSE, 0, GetDpiForSystem());
  SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
  const int w = r.right - r.left, h = r.bottom - r.top;
  window = CreateWindowExW(0, kind.lpszClassName, removing ? L"Uninstall Racer Legends" : L"Racer Legends setup", style, work.left + (work.right - work.left - w) / 2,
                           work.top + (work.bottom - work.top - h) / 2, w, h, nullptr, nullptr, program, nullptr);
  if (!window) return false;
  ShowWindow(window, SW_SHOW);
  SetForegroundWindow(window);
  SetTimer(window, 1, 33, nullptr);
  return true;
}
int WINAPI wWinMain(HINSTANCE program, HINSTANCE, PWSTR, int) {
  int n = 0;
  wchar_t** words = CommandLineToArgvW(GetCommandLineW(), &n);
  plan.folder = install::usual();
  bool noDesktop = false, noAra = false;
  for (int i = 1; i < n; i++) {
    const std::wstring a = words[i];
    if (a == L"--remove") removing = true;
    if (a == L"--update") updating = true;
    if (a == L"--quiet") quiet = true; // without a window
    if (a == L"--no-shortcut") noDesktop = true;
    if (a == L"--no-ara") noAra = true;
    if (a == L"--bare") plan.bare = true;
    if (a == L"--mirror" && i + 1 < n) plan.mirror = narrow(words[++i]); // for a test: a server that has the models
    if (a == L"--into" && i + 1 < n) plan.folder = std::filesystem::path(words[++i]).make_preferred().wstring();
  }
  LocalFree(words);
  self.resize(32768);
  self.resize(GetModuleFileNameW(nullptr, self.data(), DWORD(self.size())));
  // Without anything packed behind it, this is the one that uninstalls.
  if (!parcel.open(self)) removing = true;
  if (removing && self.ends_with(L"\\Uninstall.exe") && !plan.bare) plan.folder = self.substr(0, self.find_last_of(L'\\'));
  const HANDLE alone = CreateMutexW(nullptr, TRUE, L"RacerLegendsSetup");
  if (GetLastError() == ERROR_ALREADY_EXISTS) {
    if (const HWND other = FindWindowW(L"RacerLegendsSetup", nullptr)) SetForegroundWindow(other);
    return 1;
  }
  before = install::present(plan.folder);
  if (!removing) {
    if (plan.mirror.empty()) plan.from = install::places(self.substr(0, self.find_last_of(L'\\')));
    lacks = install::missing(plan);
    // An update keeps things as they are.
    plan.desktop = !noDesktop && (before.empty() || install::onDesktop());
    plan.ara = !noAra && (before.empty() || !updating || !lacks.all);
  }
  if (quiet) {
    work();
    return stage == Stage::done ? 0 : 1;
  }
  if (!openWindow(program)) return 1;
  if (updating) start();
  MSG m;
  while (GetMessageW(&m, nullptr, 0, 0) > 0) {
    TranslateMessage(&m);
    DispatchMessageW(&m);
  }
  // Whatever is being downloaded stops, and the rest finishes what it began.
  web::stop();
  if (worker.joinable()) worker.join();
  CloseHandle(alone);
  return 0;
}
