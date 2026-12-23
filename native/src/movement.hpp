#pragma once
// Port of movement.js. The last pressed direction wins until released. Presses
// that begin and end between two frames are kept long enough to be seen.
#include <vector>

// Keys by the place they have on the keyboard, like the browser's `code`.
enum class Key : short {
  none, A, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
  D0, D1, D2, D3, D4, D5, D6, D7, D8, D9,
  Up, Down, Left, Right, Space, Enter, Escape, Backspace, Tab, Delete, Shift, Ctrl, Alt,
  F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12, count
};
struct MovementKeys {
  std::vector<Key> held;
  int pendingMove = 0, pendingTurn = 0;
  struct Sample {
    int move, turn;
    bool pressed;
  };
  static int moveOf(Key k) { return k == Key::Up || k == Key::W ? 1 : k == Key::Down || k == Key::S ? -1 : 0; }
  static int turnOf(Key k) { return k == Key::Left || k == Key::A ? 1 : k == Key::Right || k == Key::D ? -1 : 0; }
  static bool uses(Key k) { return moveOf(k) || turnOf(k); }
  void press(Key k);
  void release(Key k);
  void clear();
  bool moving() const { return pendingMove || axis(moveOf); }
  Sample sample();

private:
  int axis(int (*of)(Key)) const;
};
