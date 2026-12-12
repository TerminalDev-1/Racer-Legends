// One pedal for braking and reversing, as in most driving games: hold S or the
// down arrow to stop, keep holding (or press again) to back up.
export class Gears {
  constructor() {
    this.clear();
  }
  clear() {
    this.reverse = false;
    this.fresh = true;
    this.held = 0;
  }
  // `wary` is set while the police want the car to stand still. Holding the
  // brake then only stops the car, and backing up takes a new press.
  step({ forward, back, stopped, wary = false }, dt) {
    if (stopped) {
      if (!back) {
        this.reverse = false;
        this.fresh = true;
        this.held = 0;
      } else {
        this.held += dt;
        if (this.fresh || (!wary && this.held > 0.35)) this.reverse = true;
      }
      if (forward) this.reverse = false;
    } else if (!this.reverse) {
      this.fresh = false;
      this.held = 0;
    }
    if (this.reverse) return forward ? "Brake" : back ? "Reverse" : "Coast";
    return back ? "Brake" : forward ? "Drive" : "";
  }
}
