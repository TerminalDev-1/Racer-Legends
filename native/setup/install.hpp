#pragma once
// What the installer does to the computer. Everything goes into the folder of
// this user, so Windows never has to ask for an administrator.
#include "parcel.hpp"
#include <functional>

namespace install {
// What Ara, the voices and the microphone need. It is too big for the installer
// and belongs to others, so it comes from where they publish it.
struct Model {
  const char* path;
  uint64_t size;
  const char *fingerprint, *url;
};
extern const Model models[5];
struct Plan {
  std::wstring folder; // where the game goes
  bool desktop = true, ara = true;
  bool bare = false;              // for a test: no shortcuts and nothing in the list of programs
  std::string mirror;             // another server than the one of each model
  std::vector<std::wstring> from; // folders that may have the models already
  std::function<void(const std::string& what, double share)> tell;
};
std::wstring usual();                            // the folder it goes into
std::string present(const std::wstring& folder); // the version that is in there, or nothing
bool onDesktop();                                // whether there is a shortcut already
// Folders on this computer that have the models: this one, those above it and
// what lies in the folders people keep things in.
std::vector<std::wstring> places(const std::wstring& beside);
// What is still missing in the folder, and how much of that has to be downloaded.
struct Missing {
  uint64_t all = 0, internet = 0;
  std::wstring where; // the first folder that has something
};
Missing missing(const Plan& plan);
uint64_t room(const std::wstring& folder); // free space there
bool waitForGame(const std::wstring& folder, int seconds);
// Both say what went wrong, or nothing at all.
std::string game(const Parcel& parcel, const std::wstring& self, const Plan& plan);
std::string ara(const Plan& plan);
std::string remove(const std::wstring& folder, const std::wstring& self, bool bare);
void play(const std::wstring& folder);
}
std::string narrow(const std::wstring& w);
