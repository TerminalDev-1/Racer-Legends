// The last pressed direction wins until released. Keep presses that begin and
// end between animation frames long enough for the simulation to see them.
const movement = new Map([
  ["ArrowUp", 1],
  ["KeyW", 1],
  ["ArrowDown", -1],
  ["KeyS", -1],
]);
const turning = new Map([
  ["ArrowLeft", 1],
  ["KeyA", 1],
  ["ArrowRight", -1],
  ["KeyD", -1],
]);

export const isMovementKey = (code) => movement.has(code) || turning.has(code);
export class MovementKeys {
  held = new Set();
  pendingMove = 0;
  pendingTurn = 0;

  press(code) {
    if (this.held.has(code)) return;
    this.held.add(code);
    if (movement.has(code)) this.pendingMove = movement.get(code);
    if (turning.has(code)) this.pendingTurn = turning.get(code);
  }
  release(code) {
    this.held.delete(code);
  }
  clear() {
    this.held.clear();
    this.pendingMove = this.pendingTurn = 0;
  }
  get sprint() {
    return this.held.has("ShiftLeft") || this.held.has("ShiftRight");
  }
  axis(bindings) {
    let value = 0;
    for (const code of this.held) if (bindings.has(code)) value = bindings.get(code);
    return value;
  }
  get moving() {
    return !!(this.pendingMove || this.axis(movement));
  }
  sample() {
    const move = this.pendingMove || this.axis(movement);
    const turn = this.pendingTurn || this.axis(turning);
    const pressed = !!this.pendingMove;
    this.pendingMove = this.pendingTurn = 0;
    return { move, turn, pressed };
  }
}
