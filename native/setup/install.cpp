#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define UNICODE
#define _WIN32_WINNT 0x0A00
#include "install.hpp"
#include "../platform/web.hpp"
#include <windows.h>
// After windows.h
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <shlobj.h>
#include <sstream>

namespace fs = std::filesystem;
static const wchar_t* const PROGRAM = L"Racer Legends.exe";
static const wchar_t* const REMOVER = L"Uninstall.exe";
static const wchar_t* const LIST = L"installed.txt";
static const wchar_t* const KEY = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\RacerLegends";

std::string narrow(const std::wstring& w) {
  std::string s(size_t(WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr)), 0);
  WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), s.data(), int(s.size()), nullptr, nullptr);
  return s;
}
static fs::path below(const std::wstring& folder, const std::string& name) { return fs::path(folder) / fs::path(name).make_preferred(); }
static fs::path known(REFKNOWNFOLDERID id) {
  PWSTR p = nullptr;
  fs::path found;
  if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &p))) found = p;
  CoTaskMemFree(p);
  return found;
}
static uint64_t sizeOf(const fs::path& p) {
  std::error_code e;
  const uint64_t n = fs::file_size(p, e);
  return e ? 0 : n;
}

namespace install {
const Model models[5] = {
    {"data/models/LFM3-1.7B-QAD-Q4_0.gguf", 1049615680, "43a7d09a0e9cba91b63eb7052488b9564569bddfd65754d2e426465e572a7452",
     "https://huggingface.co/LiquidAI/LFM3-1.7B-GGUF/resolve/main/LFM3-1.7B-QAD-Q4_0.gguf"},
    {"data/models/kokoro/onnx-community/Kokoro-82M-v1.0-ONNX/onnx/model.onnx", 325532232, "8fbea51ea711f2af382e88c833d9e288c6dc82ce5e98421ea61c058ce21a34cb",
     "https://huggingface.co/onnx-community/Kokoro-82M-v1.0-ONNX/resolve/main/onnx/model.onnx"},
    {"data/models/whisper-base.en/encoder_model_int8.onnx", 23201297, "3d4c91680a8050bc13b8fd0f9acc9deb19f6e535c83bbf58f13b2c7bbcdf8e8d",
     "https://huggingface.co/onnx-community/whisper-base.en/resolve/main/onnx/encoder_model_int8.onnx"},
    {"data/models/whisper-base.en/decoder_model_merged_int8.onnx", 53692803, "dd4761a3f7add26afda3512abff4706920404c2517e85a9f2ff090b0c0987909",
     "https://huggingface.co/onnx-community/whisper-base.en/resolve/main/onnx/decoder_model_merged_int8.onnx"},
    {"data/models/whisper-base.en/tokenizer.json", 2405679, "5eb60cec1e77aeeb6869a2bb5a8e01a84c3fe5d072d75369343021fe6f5310d0",
     "https://huggingface.co/onnx-community/whisper-base.en/resolve/main/tokenizer.json"},
};
std::wstring usual() { return (known(FOLDERID_UserProgramFiles) / L"Racer Legends").wstring(); }
std::string present(const std::wstring& folder) {
  std::ifstream in(fs::path(folder) / LIST);
  std::string version;
  return fs::exists(fs::path(folder) / PROGRAM) && std::getline(in, version) ? version : "";
}
static fs::path desktopLink() { return known(FOLDERID_Desktop) / L"Racer Legends.lnk"; }
static fs::path startLink() { return known(FOLDERID_Programs) / L"Racer Legends.lnk"; }
bool onDesktop() { return fs::exists(desktopLink()); }

static bool has(const fs::path& folder) {
  return std::any_of(std::begin(models), std::end(models), [&](auto& m) { return sizeOf(below(folder.wstring(), m.path)) == m.size; });
}
std::vector<std::wstring> places(const std::wstring& beside) {
  std::vector<std::wstring> found;
  auto look = [&](const fs::path& p) {
    if (has(p) && std::find(found.begin(), found.end(), p.wstring()) == found.end()) found.push_back(p.wstring());
  };
  for (fs::path p = beside; p.has_relative_path(); p = p.parent_path()) look(p);
  for (auto id : {FOLDERID_Desktop, FOLDERID_Documents, FOLDERID_Downloads, FOLDERID_Profile}) {
    std::error_code e;
    for (fs::directory_iterator i(known(id), fs::directory_options::skip_permission_denied, e), end; !e && i != end; i.increment(e))
      if (std::error_code no; i->is_directory(no)) look(i->path());
  }
  return found;
}
static fs::path source(const Plan& plan, const Model& m) {
  for (auto& f : plan.from)
    if (const fs::path p = below(f, m.path); f != plan.folder && sizeOf(p) == m.size) return p;
  return {};
}
Missing missing(const Plan& plan) {
  Missing n;
  for (auto& m : models) {
    if (sizeOf(below(plan.folder, m.path)) == m.size) continue;
    n.all += m.size;
    if (source(plan, m).empty()) {
      n.internet += m.size;
      continue;
    }
    if (n.where.empty())
      for (auto& f : plan.from)
        if (f != plan.folder && sizeOf(below(f, m.path)) == m.size) {
          n.where = f;
          break;
        }
  }
  return n;
}
uint64_t room(const std::wstring& folder) {
  std::error_code e;
  fs::path p = folder;
  while (!fs::exists(p, e) && p.has_relative_path()) p = p.parent_path();
  const auto s = fs::space(p, e);
  return e ? 0 : s.available;
}
// A program that is running cannot be opened for writing.
bool waitForGame(const std::wstring& folder, int seconds) {
  for (int i = 0;; i++) {
    const HANDLE f = CreateFileW((fs::path(folder) / PROGRAM).c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f != INVALID_HANDLE_VALUE) return CloseHandle(f), true;
    if (GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND) return true;
    if (i >= seconds * 4) return false;
    Sleep(250);
  }
}
static bool link(const fs::path& at, const fs::path& program) {
  IShellLinkW* l = nullptr;
  IPersistFile* f = nullptr;
  bool good = false;
  if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, reinterpret_cast<void**>(&l)))) {
    l->SetPath(program.c_str());
    l->SetWorkingDirectory(program.parent_path().c_str());
    l->SetIconLocation(program.c_str(), 0);
    l->SetDescription(L"Racer Legends");
    if (SUCCEEDED(l->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&f)))) {
      good = SUCCEEDED(f->Save(at.c_str(), TRUE));
      f->Release();
    }
    l->Release();
  }
  return good;
}
static void enter(const std::wstring& folder, const std::string& version, uint64_t bytes) {
  HKEY key = nullptr;
  if (RegCreateKeyExW(HKEY_CURRENT_USER, KEY, 0, nullptr, 0, KEY_WRITE, nullptr, &key, nullptr)) return;
  auto text = [&](const wchar_t* name, const std::wstring& v) { RegSetValueExW(key, name, 0, REG_SZ, reinterpret_cast<const BYTE*>(v.c_str()), DWORD((v.size() + 1) * 2)); };
  auto number = [&](const wchar_t* name, DWORD v) { RegSetValueExW(key, name, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&v), 4); };
  const std::wstring remover = L"\"" + (fs::path(folder) / REMOVER).wstring() + L"\" --remove";
  text(L"DisplayName", L"Racer Legends");
  text(L"DisplayVersion", std::wstring(version.begin(), version.end()));
  text(L"Publisher", L"Talmeez Ahmad");
  text(L"DisplayIcon", (fs::path(folder) / PROGRAM).wstring());
  text(L"InstallLocation", folder);
  text(L"UninstallString", remover);
  text(L"QuietUninstallString", remover + L" --quiet");
  number(L"EstimatedSize", DWORD(bytes / 1024));
  number(L"NoModify", 1), number(L"NoRepair", 1);
  RegCloseKey(key);
}
// The names in the list, without any that would lead out of the folder.
static std::vector<std::string> listed(const std::wstring& folder) {
  std::ifstream in(fs::path(folder) / LIST);
  std::vector<std::string> names;
  std::string line;
  std::getline(in, line); // the version
  while (std::getline(in, line))
    if (!line.empty() && line.find("..") == std::string::npos && line.find(':') == std::string::npos && line[0] != '/' && line[0] != '\\') names.push_back(line);
  return names;
}
std::string game(const Parcel& parcel, const std::wstring& self, const Plan& plan) {
  std::error_code e;
  uint64_t all = 0, done = 0;
  for (auto& i : parcel.items) all += i.size;
  if (room(plan.folder) < all * 2) return "There is not enough room on the disk.";
  fs::create_directories(plan.folder, e);
  if (e) return "The folder for the game could not be made.";
  // Everything is unpacked first. Until that has worked, the old version stays.
  auto fresh = [](fs::path p) { return p += L".new"; };
  auto undo = [&] {
    for (auto& i : parcel.items) fs::remove(fresh(below(plan.folder, i.name)), e);
    fs::remove(fresh(fs::path(plan.folder) / REMOVER), e);
  };
  for (auto& i : parcel.items) {
    plan.tell("Unpacking the game", double(done) / double(all));
    const std::vector<char> bytes = parcel.unpack(i);
    if (bytes.empty()) return undo(), "This installer is damaged. Download it again.";
    const fs::path to = below(plan.folder, i.name);
    fs::create_directories(to.parent_path(), e);
    std::ofstream out(fresh(to), std::ios::binary);
    out.write(bytes.data(), std::streamsize(bytes.size()));
    if (!out.flush()) return out.close(), undo(), "The game could not be written to the disk.";
    done += i.size;
  }
  // The installer without its files is what removes the game again.
  {
    std::ifstream in(fs::path(self), std::ios::binary);
    std::vector<char> own(parcel.begin);
    in.read(own.data(), std::streamsize(own.size()));
    std::ofstream out(fresh(fs::path(plan.folder) / REMOVER), std::ios::binary);
    out.write(own.data(), std::streamsize(own.size()));
    if (!in || !out.flush()) return out.close(), undo(), "The game could not be written to the disk.";
  }
  const std::vector<std::string> before = listed(plan.folder);
  // A checkpoint: the saves as they were with the version that goes now.
  if (!before.empty() && !plan.bare)
    if (const fs::path saves = known(FOLDERID_SavedGames) / L"Racer Legends"; fs::exists(saves / L"saves", e))
      fs::copy_file(saves / L"saves", saves / L"saves before the last update", fs::copy_options::overwrite_existing, e);
  std::vector<std::string> names;
  for (auto& i : parcel.items) names.push_back(i.name);
  names.push_back(narrow(REMOVER));
  for (auto& n : names) {
    const fs::path to = below(plan.folder, n);
    if (!MoveFileExW(fresh(to).c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING)) return undo(), "The game is still open. Close it and try again.";
  }
  std::ofstream list(fs::path(plan.folder) / LIST);
  list << parcel.version << '\n';
  for (auto& n : names) list << n << '\n';
  list.close();
  for (auto& n : before)
    if (std::find(names.begin(), names.end(), n) == names.end()) fs::remove(below(plan.folder, n), e);
  if (plan.bare) return "";
  const fs::path program = fs::path(plan.folder) / PROGRAM;
  if (!link(startLink(), program)) return "The game is installed, but the start menu did not take it.";
  if (plan.desktop && !link(desktopLink(), program)) return "The game is installed, but the shortcut could not be made.";
  for (auto& m : models)
    if (plan.ara || sizeOf(below(plan.folder, m.path)) == m.size) all += m.size;
  enter(plan.folder, parcel.version, all);
  SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
  return "";
}
std::string ara(const Plan& plan) {
  const Missing n = missing(plan);
  if (!n.all) return "";
  uint64_t done = 0;
  std::error_code e;
  for (auto& m : models) {
    const fs::path to = below(plan.folder, m.path), from = source(plan, m);
    if (sizeOf(to) == m.size) continue;
    fs::create_directories(to.parent_path(), e);
    fs::remove(to, e);
    auto tell = [&](const std::string& what, uint64_t now) { plan.tell(what, double(done + now) / double(n.all)); };
    if (!from.empty()) {
      tell("Bringing Ara over", 0);
      // On the same disk both names can lead to one file, which takes no room.
      if (!CreateHardLinkW(to.c_str(), from.c_str(), nullptr)) {
        if (room(plan.folder) < m.size + (100 << 20)) return "There is not enough room on the disk for Ara.";
        if (!fs::copy_file(from, to, e)) return "Ara could not be copied.";
      }
    } else {
      if (room(plan.folder) < m.size + (100 << 20)) return "There is not enough room on the disk for Ara.";
      auto mega = [](uint64_t b) { return std::to_string(b / 1000000); };
      auto came = [&](uint64_t b) { tell("Downloading Ara, " + mega(done + b) + " of " + mega(n.all) + " MB", b); };
      came(0);
      const std::string url = plan.mirror.empty() ? m.url : plan.mirror + (m.url + std::string("https://huggingface.co").size());
      if (!web::save(url, to.wstring(), m.fingerprint, came)) return "The download of Ara stopped.";
    }
    done += m.size;
  }
  return "";
}
std::string remove(const std::wstring& folder, const std::wstring& self, bool bare) {
  std::error_code e;
  if (present(folder).empty()) return "The game is not in this folder.";
  if (!waitForGame(folder, 1)) return "The game is still open. Close it and try again.";
  // A program cannot delete itself, but it can move out of the way.
  if (fs::equivalent(self, fs::path(folder) / REMOVER, e))
    MoveFileExW(self.c_str(), (fs::temp_directory_path(e) / (L"racer-legends-removed-" + std::to_wstring(GetTickCount64()) + L".tmp")).c_str(), MOVEFILE_REPLACE_EXISTING);
  std::vector<fs::path> folders{fs::path(folder)};
  auto drop = [&](const fs::path& p) {
    fs::remove(p, e);
    for (fs::path up = p.parent_path(); up != folders[0] && up.wstring().size() > folder.size(); up = up.parent_path())
      if (std::find(folders.begin(), folders.end(), up) == folders.end()) folders.push_back(up);
  };
  for (auto& n : listed(folder)) drop(below(folder, n));
  for (auto& m : models) drop(below(folder, m.path)), drop(below(folder, std::string(m.path) + ".part"));
  // What Ara wrote down for herself, so that she wakes up faster.
  for (fs::directory_iterator i(fs::path(folder) / L"data" / L"models", e), end; !e && i != end; i.increment(e))
    if (i->path().extension() == L".mind") drop(fs::path(i->path()));
  drop(fs::path(folder) / LIST);
  // The deepest folders first. One that has something else in it stays.
  std::sort(folders.begin(), folders.end(), [](auto& a, auto& b) { return a.native().size() > b.native().size(); });
  for (auto& f : folders) RemoveDirectoryW(f.c_str());
  if (bare) return "";
  for (const fs::path& l : {desktopLink(), startLink()}) fs::remove(l, e);
  RegDeleteKeyW(HKEY_CURRENT_USER, KEY);
  SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
  return fs::exists(fs::path(folder) / PROGRAM) ? "Some of the game could not be deleted." : "";
}
void play(const std::wstring& folder) {
  const fs::path program = fs::path(folder) / PROGRAM;
  std::wstring line = L"\"" + program.wstring() + L"\"";
  STARTUPINFOW s = {};
  s.cb = sizeof s;
  PROCESS_INFORMATION p = {};
  if (!CreateProcessW(program.c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr, folder.c_str(), &s, &p)) return;
  CloseHandle(p.hThread);
  CloseHandle(p.hProcess);
}
}
