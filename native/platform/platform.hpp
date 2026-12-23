#pragma once
// Everything the game needs from the computer it runs on. There are two of
// these: win32.cpp, which only talks to Windows itself, and one on top of
// Raylib. The game cannot tell which one it is running on.
#include "../src/movement.hpp"
#include <functional>
#include <string>

namespace platform {
struct Events {
  std::function<void(Key, bool down, bool again)> key;
  std::function<void(unsigned)> character;                            // typed text, as Unicode
  std::function<void(double x, double y, double dx, double dy)> move; // of the mouse, in pixels
  std::function<void(int button, bool down, double x, double y)> button;
  std::function<void(double)> wheel;
  std::function<void(bool)> focus;
  std::function<void(int w, int h)> resize;
};
extern Events events;
extern int width, height;
extern double density; // how much bigger Windows draws everything on this screen
bool open(const char* title, int w, int h, bool visible = true);
void* gl(const char* name);
bool pump(); // false once the window is closed
void swap(bool wait);
void close();
double now(); // seconds
void fullscreen(bool on);
bool isFullscreen();
void capture(bool on); // hides the mouse and keeps it in the window
std::string saves();   // the folder for saved games, made if needed
// Something that was installed with the game: next to the program or in one of
// the folders above it. Empty when it is not there.
std::string installed(const std::string& path);
void message(const std::string& title, const std::string& text);
// Asks for sound: pairs of left and right at 48 kHz, from a thread of its own.
bool startAudio(std::function<void(float* out, int frames)> mix);
void stopAudio();
// Asks for the microphone: one channel at 16 kHz, from a thread of its own.
enum class Mic { off, starting, on, blocked, missing };
void startMicrophone(std::function<void(const float* samples, int n)> hear);
void stopMicrophone();
Mic microphone(); // how that is going
// A function out of a program library, which is opened the first time. Nothing
// when there is no such library or function.
void* function(const std::string& library, const char* name);
}
