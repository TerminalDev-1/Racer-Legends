// The version without any libraries: a window, a mouse, a keyboard, OpenGL and
// sound, asked from Windows directly.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define UNICODE
#define _WIN32_WINNT 0x0A00
#include "platform.hpp"
#include <windows.h>
#include <windowsx.h>
// After windows.h
#include <GL/gl.h>
#include <GL/wglext.h>
#include <algorithm>
#include <atomic>
#include <audioclient.h>
#include <cmath>
#include <mmdeviceapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <thread>

// So laptops with two graphics chips pick the fast one.
extern "C" {
__declspec(dllexport) DWORD NvOptimusEnablement = 1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}

namespace platform {
Events events;
int width = 1280, height = 720;
double density = 1;
static HWND window;
static HDC screen;
static HGLRC context;
static bool running = true, held = false, full = false;
static double lastX = 0, lastY = 0;
static WINDOWPLACEMENT before = {};
static PFNWGLSWAPINTERVALEXTPROC swapInterval;

static std::wstring wide(const std::string& s) {
  std::wstring w(size_t(MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0)), 0);
  MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), int(w.size()));
  return w;
}
static std::string narrow(const wchar_t* w) {
  std::string s(size_t(WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr)), 0);
  WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), int(s.size()), nullptr, nullptr);
  s.pop_back();
  return s;
}
// By where the key is, not by what is printed on it.
static Key keyOf(LPARAM l) {
  const int code = int(l >> 16 & 0xff);
  const bool extended = l >> 24 & 1;
  static const char letters[] = "\x1e\x30\x2e\x20\x12\x21\x22\x23\x17\x24\x25\x26\x32\x31\x18\x19\x10\x13\x1f\x14\x16\x2f\x11\x2d\x15\x2c";
  for (int i = 0; i < 26; i++)
    if (letters[i] == code) return Key(int(Key::A) + i);
  if (code == 0x0b) return Key::D0;
  if (code >= 0x02 && code <= 0x0a) return Key(int(Key::D1) + code - 2);
  if (code >= 0x3b && code <= 0x44) return Key(int(Key::F1) + code - 0x3b);
  switch (code) {
    case 0x48:
      return Key::Up;
    case 0x50:
      return Key::Down;
    case 0x4b:
      return Key::Left;
    case 0x4d:
      return Key::Right;
    case 0x39:
      return Key::Space;
    case 0x1c:
      return Key::Enter;
    case 0x01:
      return Key::Escape;
    case 0x0e:
      return Key::Backspace;
    case 0x0f:
      return Key::Tab;
    case 0x53:
      return extended ? Key::Delete : Key::none;
    case 0x2a:
    case 0x36:
      return Key::Shift;
    case 0x1d:
      return Key::Ctrl;
    case 0x38:
      return Key::Alt;
    case 0x57:
      return Key::F11;
    case 0x58:
      return Key::F12;
  }
  return Key::none;
}
static LRESULT CALLBACK handle(HWND w, UINT m, WPARAM p, LPARAM l) {
  switch (m) {
    case WM_CLOSE:
      running = false;
      return 0;
    case WM_SIZE:
      if (LOWORD(l) && HIWORD(l)) {
        width = LOWORD(l), height = HIWORD(l);
        if (events.resize) events.resize(width, height);
      }
      return 0;
    case WM_DPICHANGED: {
      density = HIWORD(p) / 96.0;
      const RECT* r = reinterpret_cast<const RECT*>(l);
      SetWindowPos(w, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
      return 0;
    }
    case WM_GETMINMAXINFO:
      reinterpret_cast<MINMAXINFO*>(l)->ptMinTrackSize = {LONG(640 * density), LONG(600 * density)};
      return 0;
    case WM_KEYDOWN:
    case WM_KEYUP:
    case WM_SYSKEYDOWN:
    case WM_SYSKEYUP: {
      const bool down = m == WM_KEYDOWN || m == WM_SYSKEYDOWN;
      const Key k = keyOf(l);
      if (k != Key::none && events.key) events.key(k, down, down && (l >> 30 & 1));
      if (m == WM_SYSKEYDOWN && p == VK_F4) break;
      return 0;
    }
    case WM_CHAR: {
      static wchar_t high = 0;
      const wchar_t c = wchar_t(p);
      if (IS_HIGH_SURROGATE(c)) return high = c, 0;
      const unsigned code = IS_LOW_SURROGATE(c) && high ? 0x10000u + ((unsigned(high) - 0xd800u) << 10) + (unsigned(c) - 0xdc00u) : unsigned(c);
      high = 0;
      if (code >= 32 && code != 127 && events.character) events.character(code);
      return 0;
    }
    case WM_MOUSEMOVE: {
      if (held) return 0;
      const double x = GET_X_LPARAM(l), y = GET_Y_LPARAM(l);
      if (events.move) events.move(x, y, x - lastX, y - lastY);
      lastX = x, lastY = y;
      return 0;
    }
    case WM_INPUT: {
      RAWINPUT raw;
      UINT size = sizeof raw;
      if (held && GetRawInputData(reinterpret_cast<HRAWINPUT>(l), RID_INPUT, &raw, &size, sizeof(RAWINPUTHEADER)) != UINT(-1) && raw.header.dwType == RIM_TYPEMOUSE &&
          !(raw.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE) && events.move)
        events.move(lastX, lastY, raw.data.mouse.lLastX, raw.data.mouse.lLastY);
      break;
    }
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONUP: {
      const bool down = m == WM_LBUTTONDOWN || m == WM_RBUTTONDOWN;
      down ? void(SetCapture(w)) : void(ReleaseCapture());
      if (events.button) events.button(m == WM_RBUTTONDOWN || m == WM_RBUTTONUP, down, GET_X_LPARAM(l), GET_Y_LPARAM(l));
      return 0;
    }
    case WM_MOUSEWHEEL:
      if (events.wheel) events.wheel(GET_WHEEL_DELTA_WPARAM(p) / 120.0);
      return 0;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
      if (m == WM_KILLFOCUS) capture(false);
      if (browsing()) return 0; // it is in the page on the screen of the computer
      if (events.focus) events.focus(m == WM_SETFOCUS);
      return 0;
    case WM_ERASEBKGND:
      return 1;
  }
  return DefWindowProcW(w, m, p, l);
}
static HGLRC modern(HDC dc) {
  auto create = reinterpret_cast<PFNWGLCREATECONTEXTATTRIBSARBPROC>(reinterpret_cast<void*>(wglGetProcAddress("wglCreateContextAttribsARB")));
  if (!create) return nullptr;
  const int want[] = {WGL_CONTEXT_MAJOR_VERSION_ARB, 3, WGL_CONTEXT_MINOR_VERSION_ARB, 3, WGL_CONTEXT_PROFILE_MASK_ARB, WGL_CONTEXT_CORE_PROFILE_BIT_ARB, 0};
  return create(dc, nullptr, want);
}
bool open(const char* title, int w, int h, bool visible) {
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  const HINSTANCE self = GetModuleHandleW(nullptr);
  WNDCLASSW kind = {};
  kind.style = CS_OWNDC;
  kind.lpfnWndProc = handle;
  kind.hInstance = self;
  kind.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  kind.hIcon = LoadIconW(self, MAKEINTRESOURCEW(1));
  kind.lpszClassName = L"RacerLegends";
  RegisterClassW(&kind);
  density = GetDpiForSystem() / 96.0;
  RECT r = {0, 0, LONG(w), LONG(h)};
  AdjustWindowRectExForDpi(&r, WS_OVERLAPPEDWINDOW, FALSE, 0, GetDpiForSystem());
  RECT work;
  SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
  const int ow = std::min(r.right - r.left, work.right - work.left), oh = std::min(r.bottom - r.top, work.bottom - work.top);
  window = CreateWindowExW(0, kind.lpszClassName, wide(title).c_str(), WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, work.left + (work.right - work.left - ow) / 2,
                           work.top + (work.bottom - work.top - oh) / 2, ow, oh, nullptr, nullptr, self, nullptr);
  if (!window) return false;
  screen = GetDC(window);
  PIXELFORMATDESCRIPTOR f = {};
  f.nSize = sizeof f;
  f.nVersion = 1;
  f.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
  f.iPixelType = PFD_TYPE_RGBA;
  f.cColorBits = 24;
  if (!SetPixelFormat(screen, ChoosePixelFormat(screen, &f), &f)) return false;
  // An old context first: only through that can a new one be asked for.
  const HGLRC old = wglCreateContext(screen);
  wglMakeCurrent(screen, old);
  context = modern(screen);
  if (!context) return false;
  wglMakeCurrent(screen, context);
  wglDeleteContext(old);
  swapInterval = reinterpret_cast<PFNWGLSWAPINTERVALEXTPROC>(reinterpret_cast<void*>(wglGetProcAddress("wglSwapIntervalEXT")));
  const RAWINPUTDEVICE mouse = {1, 2, 0, window};
  RegisterRawInputDevices(&mouse, 1, sizeof mouse);
  RECT c;
  GetClientRect(window, &c);
  width = c.right, height = c.bottom;
  if (visible) {
    ShowWindow(window, SW_SHOW);
    SetForegroundWindow(window);
  }
  return true;
}
void* gl(const char* name) {
  void* p = reinterpret_cast<void*>(wglGetProcAddress(name));
  // Some drivers answer with small numbers instead of nothing.
  if (reinterpret_cast<uintptr_t>(p) + 1 <= 4) p = reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"opengl32.dll"), name));
  return p;
}
bool pump() {
  MSG m;
  while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
    if (m.message == WM_QUIT) running = false;
    TranslateMessage(&m);
    DispatchMessageW(&m);
  }
  return running;
}
void swap(bool wait) {
  static int set = -1;
  if (set != int(wait) && swapInterval) swapInterval(set = wait);
  SwapBuffers(screen);
}
void close() {
  stopAudio();
  endBrowsing();
  capture(false);
  wglMakeCurrent(nullptr, nullptr);
  if (context) wglDeleteContext(context);
  if (window) DestroyWindow(window);
}
double now() {
  static const LONGLONG rate = [] {
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    return f.QuadPart;
  }();
  static LONGLONG first = 0;
  LARGE_INTEGER t;
  QueryPerformanceCounter(&t);
  if (!first) first = t.QuadPart;
  return double(t.QuadPart - first) / double(rate);
}
void fullscreen(bool on) {
  if (on == full) return;
  full = on;
  const LONG_PTR style = GetWindowLongPtrW(window, GWL_STYLE);
  if (on) {
    before.length = sizeof before;
    GetWindowPlacement(window, &before);
    MONITORINFO m = {};
    m.cbSize = sizeof m;
    GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &m);
    SetWindowLongPtrW(window, GWL_STYLE, style & ~LONG_PTR(WS_OVERLAPPEDWINDOW));
    SetWindowPos(window, HWND_TOP, m.rcMonitor.left, m.rcMonitor.top, m.rcMonitor.right - m.rcMonitor.left, m.rcMonitor.bottom - m.rcMonitor.top, SWP_FRAMECHANGED);
  } else {
    SetWindowLongPtrW(window, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
    SetWindowPlacement(window, &before);
    SetWindowPos(window, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
  }
}
bool isFullscreen() { return full; }
void* handle() { return window; }
void capture(bool on) {
  if (on == held) return;
  held = on;
  ShowCursor(!on);
  RECT r;
  GetClientRect(window, &r);
  MapWindowPoints(window, nullptr, reinterpret_cast<POINT*>(&r), 2);
  ClipCursor(on ? &r : nullptr);
}
void* function(const std::string& library, const char* name) {
  // The whole path, so Windows does not take an older one of its own.
  std::wstring path(library.size(), 0);
  path.resize(MultiByteToWideChar(CP_UTF8, 0, library.data(), int(library.size()), path.data(), int(path.size())));
  for (auto& c : path)
    if (c == L'/') c = L'\\';
  const HMODULE opened = LoadLibraryExW(path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
  return opened ? (void*)GetProcAddress(opened, name) : nullptr;
}
std::string installed(const std::string& path) {
  wchar_t program[MAX_PATH];
  const DWORD n = GetModuleFileNameW(nullptr, program, MAX_PATH);
  std::string folder = narrow(std::wstring(program, n).c_str());
  for (size_t at; (at = folder.find_last_of("\\/")) != std::string::npos;) {
    folder.resize(at);
    std::string found = folder + "/" + path;
    for (char& c : found)
      if (c == '\\') c = '/';
    if (GetFileAttributesW(wide(found).c_str()) != INVALID_FILE_ATTRIBUTES) return found;
  }
  return "";
}
std::string saves() {
  PWSTR folder = nullptr;
  std::wstring path = L".";
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_SavedGames, 0, nullptr, &folder))) path = std::wstring(folder) + L"\\Racer Legends";
  CoTaskMemFree(folder);
  CreateDirectoryW(path.c_str(), nullptr);
  return narrow(path.c_str());
}
std::wstring updateFile() {
  wchar_t folder[MAX_PATH + 1];
  return std::wstring(folder, GetTempPathW(MAX_PATH + 1, folder)) + L"RacerLegendsSetup.exe";
}
bool startUpdate() {
  const std::wstring program = updateFile();
  std::wstring line = L"\"" + program + L"\" --update", folder = wide(installed("installed.txt"));
  // Into the folder this one is in, when it has been installed.
  if (!folder.empty()) line += L" --into \"" + folder.substr(0, folder.find_last_of(L'/')) + L"\"";
  STARTUPINFOW s = {};
  s.cb = sizeof s;
  PROCESS_INFORMATION p = {};
  if (!CreateProcessW(program.c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &s, &p)) return false;
  AllowSetForegroundWindow(p.dwProcessId);
  CloseHandle(p.hThread);
  CloseHandle(p.hProcess);
  return true;
}
void message(const std::string& title, const std::string& text) { MessageBoxW(window, wide(text).c_str(), wide(title).c_str(), MB_ICONERROR); }

// ---- Sound -------------------------------------------------------------------
static std::thread speaker;
static std::atomic<bool> playing{false};
static void play(std::function<void(float*, int)> mix) {
  CoInitializeEx(nullptr, COINIT_MULTITHREADED);
  const GUID clsid = {0xbcde0395, 0xe52f, 0x467c, {0x8e, 0x3d, 0xc4, 0x57, 0x92, 0x91, 0x69, 0x2e}},
             iid = {0xa95664d2, 0x9614, 0x4f35, {0xa7, 0x46, 0xde, 0x8d, 0xb6, 0x36, 0x17, 0xe6}},
             clientId = {0x1cb9ad4c, 0xdbfa, 0x4c32, {0xb1, 0x78, 0xc2, 0xf5, 0x68, 0xa7, 0x03, 0xb2}},
             renderId = {0xf294acfc, 0x3146, 0x4483, {0xa7, 0xbf, 0xad, 0xdc, 0xa7, 0xc2, 0x60, 0xe2}};
  // Headphones come and go: whenever the device is lost, look for the new one.
  while (playing) {
    IMMDeviceEnumerator* all = nullptr;
    IMMDevice* device = nullptr;
    IAudioClient* client = nullptr;
    IAudioRenderClient* out = nullptr;
    HANDLE ready = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    WAVEFORMATEX f = {WAVE_FORMAT_IEEE_FLOAT, 2, 48000, 48000 * 8, 8, 32, 0};
    UINT32 size = 0;
    const DWORD flags = AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY;
    if (SUCCEEDED(CoCreateInstance(clsid, nullptr, CLSCTX_ALL, iid, reinterpret_cast<void**>(&all))) && SUCCEEDED(all->GetDefaultAudioEndpoint(eRender, eConsole, &device)) &&
        SUCCEEDED(device->Activate(clientId, CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&client))) &&
        SUCCEEDED(client->Initialize(AUDCLNT_SHAREMODE_SHARED, flags, 300000, 0, &f, nullptr)) && SUCCEEDED(client->SetEventHandle(ready)) &&
        SUCCEEDED(client->GetBufferSize(&size)) && SUCCEEDED(client->GetService(renderId, reinterpret_cast<void**>(&out))) && SUCCEEDED(client->Start())) {
      while (playing) {
        WaitForSingleObject(ready, 200);
        UINT32 waiting = 0;
        BYTE* buffer = nullptr;
        if (FAILED(client->GetCurrentPadding(&waiting))) break;
        const UINT32 n = size - waiting;
        if (!n) continue;
        if (FAILED(out->GetBuffer(n, &buffer))) break;
        mix(reinterpret_cast<float*>(buffer), int(n));
        out->ReleaseBuffer(n, 0);
      }
      client->Stop();
    }
    if (out) out->Release();
    if (client) client->Release();
    if (device) device->Release();
    if (all) all->Release();
    CloseHandle(ready);
    if (playing) Sleep(500);
  }
  CoUninitialize();
}
bool startAudio(std::function<void(float*, int)> mix) {
  if (playing.exchange(true)) return true;
  speaker = std::thread(play, std::move(mix));
  return true;
}
void stopAudio() {
  if (!playing.exchange(false)) return;
  speaker.join();
}

// ---- The microphone ------------------------------------------------------------
static std::thread listener;
static std::atomic<bool> listening{false};
static std::atomic<Mic> mic{Mic::off};
static void hear(std::function<void(const float*, int)> take) {
  CoInitializeEx(nullptr, COINIT_MULTITHREADED);
  const GUID clsid = {0xbcde0395, 0xe52f, 0x467c, {0x8e, 0x3d, 0xc4, 0x57, 0x92, 0x91, 0x69, 0x2e}},
             iid = {0xa95664d2, 0x9614, 0x4f35, {0xa7, 0x46, 0xde, 0x8d, 0xb6, 0x36, 0x17, 0xe6}},
             clientId = {0x726778cd, 0xf60a, 0x4eda, {0x82, 0xde, 0xe4, 0x76, 0x10, 0xcd, 0x78, 0xaa}},
             captureId = {0xc8adbd64, 0xe71e, 0x48a0, {0xa4, 0xde, 0x18, 0x5c, 0x39, 0x5c, 0xd3, 0x17}};
  // A headset comes and goes, just like the speakers do.
  while (listening) {
    IMMDeviceEnumerator* all = nullptr;
    IMMDevice* device = nullptr;
    IAudioClient2* client = nullptr;
    IAudioCaptureClient* in = nullptr;
    WAVEFORMATEX f = {WAVE_FORMAT_IEEE_FLOAT, 1, 16000, 16000 * 4, 4, 32, 0};
    HRESULT r = CoCreateInstance(clsid, nullptr, CLSCTX_ALL, iid, reinterpret_cast<void**>(&all));
    if (SUCCEEDED(r)) r = all->GetDefaultAudioEndpoint(eCapture, eConsole, &device);
    if (SUCCEEDED(r)) r = device->Activate(clientId, CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&client));
    if (SUCCEEDED(r)) {
      // Windows cleans the sound up when it knows that it is speech.
      AudioClientProperties what = {};
      what.cbSize = sizeof what;
      what.eCategory = AudioCategory_Speech;
      client->SetClientProperties(&what);
      r = client->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY, 2000000, 0, &f, nullptr);
    }
    if (SUCCEEDED(r)) r = client->GetService(captureId, reinterpret_cast<void**>(&in));
    if (SUCCEEDED(r)) r = client->Start();
    if (SUCCEEDED(r)) {
      mic = Mic::on;
      std::vector<float> silence;
      while (listening && SUCCEEDED(r)) {
        UINT32 n = 0;
        while (SUCCEEDED(r = in->GetNextPacketSize(&n)) && n) {
          BYTE* data = nullptr;
          DWORD flags = 0;
          if (FAILED(r = in->GetBuffer(&data, &n, &flags, nullptr, nullptr))) break;
          if (flags & AUDCLNT_BUFFERFLAGS_SILENT) {
            silence.assign(n, 0);
            take(silence.data(), int(n));
          } else
            take(reinterpret_cast<const float*>(data), int(n));
          in->ReleaseBuffer(n);
        }
        Sleep(10);
      }
      client->Stop();
    } else
      mic = r == E_ACCESSDENIED ? Mic::blocked : Mic::missing;
    if (in) in->Release();
    if (client) client->Release();
    if (device) device->Release();
    if (all) all->Release();
    for (int i = 0; i < 10 && listening; i++) Sleep(50);
  }
  CoUninitialize();
}
void startMicrophone(std::function<void(const float*, int)> take) {
  if (listening.exchange(true)) return;
  mic = Mic::starting;
  listener = std::thread(hear, std::move(take));
}
void stopMicrophone() {
  if (!listening.exchange(false)) return;
  listener.join();
  mic = Mic::off;
}
Mic microphone() { return mic; }
}
