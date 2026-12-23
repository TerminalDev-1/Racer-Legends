#include "explore.hpp"

Pace gait(const Person& w) {
  return {w.sprint ? (w.dash ? 5.3 : 4.6) : w.run ? 3.7 : 3, std::isfinite(w.remaining) ? STEP : w.sprint ? (w.dash ? 1.7 : STEP * 1.75) : w.run ? 1.1 : 1};
}
Walker::Walker(double a, double b, double angle) { x = a, z = b, yaw = angle; }
bool Walker::jump(double power) {
  if (air > 0 || land > 0.55) return false;
  vy = JUMP * power;
  air = 1e-4;
  airTime = land = 0;
  return true;
}
bool Walker::fallen(double dt) {
  if (land > 0) land = std::max(0., land - dt / 0.34);
  if (!(air > 0)) return false;
  airTime += dt;
  // Exact under constant gravity, so the jump is the same at any frame rate.
  air += vy * dt - 0.5 * GRAVITY * dt * dt;
  vy -= GRAVITY * dt;
  if (air > 0) return false;
  air = vy = 0;
  land = 1;
  return true;
}
void Walker::stop() {
  manual = false;
  remaining = progress = bob = 0;
}
void Walker::start(const Start& how) {
  stop();
  remaining = how.count;
  manual = how.manual;
  jog = how.run;
  run = how.run || how.sprint;
  sprint = how.sprint;
  dash = false;
  held = 0;
  offset = how.offset;
}
void Walker::steer(double move) {
  if (!manual) return;
  if (!move) return stop();
  offset = move < 0 ? PI : 0;
  remaining = INF;
}
Walker::Event Walker::update(double dt, const std::function<bool(double, double)>& allowed) {
  if (!remaining) return Event::none;
  const auto [rate, stride] = gait(*this);
  const double delta = std::min(dt * rate, remaining - progress), distance = stride * delta;
  const int slices = std::max(1, int(std::ceil(distance / 0.16)));
  const double dx = -std::sin(yaw + offset) * distance / slices, dz = -std::cos(yaw + offset) * distance / slices;
  double moved = 0;
  for (int i = 0; i < slices; i++) {
    const double a = x + dx, b = z + dz;
    if (allowed(a, b)) {
      x = a, z = b;
      moved += delta / slices;
    } else if (!manual) {
      stop();
      return Event::blocked;
    } else if (std::abs(dx) > 1e-7 && allowed(a, z)) {
      x = a;
      moved += std::abs(dx) / stride;
    } else if (std::abs(dz) > 1e-7 && allowed(x, b)) {
      z = b;
      moved += std::abs(dz) / stride;
    } else
      break;
  }
  if (!moved && manual) {
    // Plant the feet but keep listening for a turn away from the obstacle.
    remaining = bob = 0;
    return Event::none;
  }
  progress += moved;
  while (progress >= 1 - 1e-9) {
    progress = std::max(0., progress - 1);
    remaining--;
    steps++;
  }
  bob = 0.021 * std::sin(PI * progress);
  if (!remaining) {
    stop();
    return Event::standing;
  }
  return Event::none;
}
