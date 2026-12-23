#include "movement.hpp"
#include <algorithm>

void MovementKeys::press(Key k) {
  if (std::find(held.begin(), held.end(), k) != held.end()) return;
  held.push_back(k);
  if (moveOf(k)) pendingMove = moveOf(k);
  if (turnOf(k)) pendingTurn = turnOf(k);
}
void MovementKeys::release(Key k) { held.erase(std::remove(held.begin(), held.end(), k), held.end()); }
void MovementKeys::clear() {
  held.clear();
  pendingMove = pendingTurn = 0;
}
int MovementKeys::axis(int (*of)(Key)) const {
  int value = 0;
  for (Key k : held)
    if (of(k)) value = of(k);
  return value;
}
MovementKeys::Sample MovementKeys::sample() {
  Sample s{pendingMove ? pendingMove : axis(moveOf), pendingTurn ? pendingTurn : axis(turnOf), pendingMove != 0};
  pendingMove = pendingTurn = 0;
  return s;
}
