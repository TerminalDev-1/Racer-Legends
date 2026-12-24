#pragma once
// Looks on GitHub for a newer version of the game, when the player asks for it,
// and gets it. How to reach the internet comes from main.cpp.
#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

struct Release {
  std::string version, url, fingerprint; // of the installer
  double size = 0;
};
// Reads what GitHub says about the newest release. Without an installer that
// comes from this project and has a fingerprint, there is no version either.
Release readRelease(const std::string& text);
// Whether version `a` came out after version `b`, like 1.10.0 after 1.9.2.
bool newer(const std::string& a, const std::string& b);

struct Updates {
  enum class State { idle, asking, latest, found, coming, ready, silent, broken };
  // What a page says and what the server answered, or 0 when it did not.
  std::function<int(const std::string& url, std::string& text)> get;
  // Puts the installer on the disk. False when it did not arrive as it should.
  std::function<bool(const Release&, const std::function<void(double)>& share)> fetch;
  std::string feed = "https://api.github.com/repos/TerminalDev-1/Racer-Legends/releases/latest";
  void press(); // the button: look, then install, or try again
  State state() const { return now; }
  std::string label(); // what the button says
  bool lights() const { return now == State::found || now == State::coming || now == State::ready; }
  void failed() { now = State::broken; } // to start the installer
  void finish();                         // waits until nobody works any more

private:
  std::atomic<State> now{State::idle};
  std::atomic<int> share{0};
  std::mutex guard;
  Release release;
  std::thread worker;
  void look();
  void bring();
};
extern Updates updates;
