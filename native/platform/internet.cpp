// Pages from the internet, for the browser on the desk at home. Windows has an
// engine for them built in, which other programs can borrow as a small window of
// their own. This asks for it directly. The tables below are the parts of its
// published interface that the game uses, in the order Microsoft lists them.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define UNICODE
#define _WIN32_WINNT 0x0A00
#include "platform.hpp"
#include <windows.h>
#include <objbase.h>
#include <shellapi.h>

namespace platform {
namespace {
struct View : IUnknown { // ICoreWebView2
  virtual HRESULT STDMETHODCALLTYPE settings(void** to) = 0;
  virtual HRESULT STDMETHODCALLTYPE source(LPWSTR* to) = 0;
  virtual HRESULT STDMETHODCALLTYPE navigate(LPCWSTR url) = 0;
};
struct Press : IUnknown {                              // ICoreWebView2AcceleratorKeyPressedEventArgs
  virtual HRESULT STDMETHODCALLTYPE kind(int* to) = 0; // 0 is down
  virtual HRESULT STDMETHODCALLTYPE key(UINT* to) = 0;
  virtual HRESULT STDMETHODCALLTYPE param(INT* to) = 0;
  virtual HRESULT STDMETHODCALLTYPE status(void* to) = 0;
  virtual HRESULT STDMETHODCALLTYPE handled(BOOL* to) = 0;
  virtual HRESULT STDMETHODCALLTYPE handle(BOOL yes) = 0;
};
struct Controller : IUnknown { // ICoreWebView2Controller
  virtual HRESULT STDMETHODCALLTYPE visible(BOOL* to) = 0;
  virtual HRESULT STDMETHODCALLTYPE show(BOOL yes) = 0;
  virtual HRESULT STDMETHODCALLTYPE bounds(RECT* to) = 0;
  virtual HRESULT STDMETHODCALLTYPE place(RECT to) = 0;
  virtual HRESULT STDMETHODCALLTYPE zoom(double* to) = 0;
  virtual HRESULT STDMETHODCALLTYPE setZoom(double to) = 0;
  virtual HRESULT STDMETHODCALLTYPE onZoom(void* handler, INT64* token) = 0;
  virtual HRESULT STDMETHODCALLTYPE offZoom(INT64 token) = 0;
  virtual HRESULT STDMETHODCALLTYPE placeAndZoom(RECT to, double zoom) = 0;
  virtual HRESULT STDMETHODCALLTYPE focus(int reason) = 0;
  virtual HRESULT STDMETHODCALLTYPE onMove(void* handler, INT64* token) = 0;
  virtual HRESULT STDMETHODCALLTYPE offMove(INT64 token) = 0;
  virtual HRESULT STDMETHODCALLTYPE onFocus(void* handler, INT64* token) = 0;
  virtual HRESULT STDMETHODCALLTYPE offFocus(INT64 token) = 0;
  virtual HRESULT STDMETHODCALLTYPE onBlur(void* handler, INT64* token) = 0;
  virtual HRESULT STDMETHODCALLTYPE offBlur(INT64 token) = 0;
  virtual HRESULT STDMETHODCALLTYPE onKey(IUnknown* handler, INT64* token) = 0;
  virtual HRESULT STDMETHODCALLTYPE offKey(INT64 token) = 0;
  virtual HRESULT STDMETHODCALLTYPE parent(HWND* to) = 0;
  virtual HRESULT STDMETHODCALLTYPE setParent(HWND to) = 0;
  virtual HRESULT STDMETHODCALLTYPE moved() = 0;
  virtual HRESULT STDMETHODCALLTYPE close() = 0;
  virtual HRESULT STDMETHODCALLTYPE view(View** to) = 0;
};
struct Engine : IUnknown { // ICoreWebView2Environment
  virtual HRESULT STDMETHODCALLTYPE create(HWND parent, IUnknown* handler) = 0;
};
// The three things it calls back for: it is ready, the page is, and a key.
template <class Self>
struct Reply : IUnknown {
  LONG count = 1;
  const GUID id;
  explicit Reply(const GUID& id) : id(id) {}
  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID want, void** to) override {
    if (want != IID_IUnknown && want != id) return *to = nullptr, E_NOINTERFACE;
    *to = this;
    AddRef();
    return S_OK;
  }
  ULONG STDMETHODCALLTYPE AddRef() override { return ULONG(InterlockedIncrement(&count)); }
  ULONG STDMETHODCALLTYPE Release() override {
    const LONG left = InterlockedDecrement(&count);
    if (!left) delete static_cast<Self*>(this);
    return ULONG(left);
  }
};
Engine* engine = nullptr;
Controller* controller = nullptr;
View* view = nullptr;
std::wstring wanted, shown;
RECT where = {};
enum { cold, starting, ready, missing } state = cold;
bool wish = false; // it should be on the screen

std::wstring wide(const std::string& s) {
  std::wstring w(size_t(MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0)), 0);
  MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), int(w.size()));
  return w;
}
void arrange() {
  if (!controller) return;
  controller->show(wish);
  if (!wish) return;
  controller->place(where);
  if (view && shown != wanted) view->navigate((shown = wanted).c_str());
}
struct Pressed final : Reply<Pressed> {
  Pressed() : Reply({0xb29c7e28, 0xfa79, 0x41a8, {0x8e, 0x44, 0x65, 0x81, 0x1c, 0x76, 0xdc, 0xb2}}) {}
  // Escape switches the computer off, also from inside a page.
  virtual HRESULT STDMETHODCALLTYPE Invoke(Controller*, Press* p) {
    UINT key = 0;
    int kind = 1;
    p->key(&key), p->kind(&kind);
    if (key != VK_ESCAPE || kind) return S_OK;
    p->handle(TRUE);
    PostMessageW(HWND(platform::handle()), WM_KEYDOWN, VK_ESCAPE, 0x00010001);
    return S_OK;
  }
};
struct Made final : Reply<Made> {
  Made() : Reply({0x6c4819f3, 0xc9b7, 0x4260, {0x81, 0x27, 0xc9, 0xf5, 0xbd, 0xe7, 0xf6, 0x8c}}) {}
  virtual HRESULT STDMETHODCALLTYPE Invoke(HRESULT how, Controller* c) {
    if (FAILED(how) || !c) return state = missing, S_OK;
    controller = c;
    c->AddRef();
    c->view(&view);
    INT64 token;
    auto* keys = new Pressed;
    c->onKey(keys, &token);
    keys->Release();
    state = ready;
    arrange();
    return S_OK;
  }
};
struct Started final : Reply<Started> {
  Started() : Reply({0x4e8a3389, 0xc9d8, 0x4bd2, {0xb6, 0xb5, 0x12, 0x4f, 0xee, 0x6c, 0xc1, 0x4d}}) {}
  virtual HRESULT STDMETHODCALLTYPE Invoke(HRESULT how, Engine* e) {
    if (FAILED(how) || !e) return state = missing, S_OK;
    engine = e;
    e->AddRef();
    auto* made = new Made;
    if (FAILED(e->create(HWND(platform::handle()), made))) state = missing;
    made->Release();
    return S_OK;
  }
};
// Where Windows keeps it, from the list of installed programs.
std::wstring library() {
  static const wchar_t* const key = L"Microsoft\\EdgeUpdate\\ClientState\\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}";
  for (auto [root, base] : {std::pair{HKEY_LOCAL_MACHINE, L"SOFTWARE\\WOW6432Node\\"}, {HKEY_LOCAL_MACHINE, L"SOFTWARE\\"}, {HKEY_CURRENT_USER, L"SOFTWARE\\"}}) {
    wchar_t folder[MAX_PATH] = {};
    DWORD size = sizeof folder;
    if (RegGetValueW(root, (std::wstring(base) + key).c_str(), L"EBWebView", RRF_RT_REG_SZ, nullptr, folder, &size)) continue;
    const std::wstring path = std::wstring(folder) + L"\\EBWebView\\x64\\EmbeddedBrowserWebView.dll";
    if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) return path;
  }
  return L"";
}
void start() {
  state = missing;
  const std::wstring path = library();
  if (path.empty()) return;
  if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return;
  const HMODULE dll = LoadLibraryExW(path.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
  if (!dll) return;
  using Create = HRESULT(STDMETHODCALLTYPE*)(bool, int, PCWSTR, IUnknown*, IUnknown*);
  const auto create = reinterpret_cast<Create>(reinterpret_cast<void*>(GetProcAddress(dll, "CreateWebViewEnvironmentWithOptionsInternal")));
  if (!create) return;
  state = starting;
  auto* started = new Started;
  if (FAILED(create(true, 0, wide(saves() + "\\browser").c_str(), nullptr, started))) state = missing;
  started->Release();
}
}
bool browse(const std::string& url, int x, int y, int w, int h) {
  const RECT to = {x, y, x + w, y + h};
  const std::wstring next = wide(url);
  if (wish && next == wanted && EqualRect(&to, &where)) return state != missing;
  wish = true, wanted = next, where = to;
  if (state == cold) start();
  arrange();
  return state != missing;
}
void endBrowsing() {
  wish = false;
  if (controller) controller->close(), controller->Release();
  if (view) view->Release();
  if (engine) engine->Release();
  controller = nullptr, view = nullptr, engine = nullptr;
  state = missing;
}
void stopBrowsing() {
  if (!wish) return;
  wish = false;
  // Whatever it was playing stops as well.
  if (view) view->navigate((shown = L"about:blank").c_str());
  arrange();
  SetFocus(HWND(handle()));
}
bool browsing() { return wish; }
void openOutside(const std::string& url) {
  if (url.starts_with("https://") || url.starts_with("http://")) ShellExecuteW(nullptr, L"open", wide(url).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}
}
