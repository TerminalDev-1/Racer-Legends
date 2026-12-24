#include "voyage.hpp"

constexpr double GRAVITY = 9.8, SINK = 2.3, TURN = 2.7, RISE = 1.5;
using util::clamp;
static double smooth(double t) {
  const double k = clamp(t, 0, 1);
  return k * k * (3 - 2 * k);
}
bool wet(double x, double z, double r) {
  if (!afloat(x, z, r)) return false;
  return !util::some(slips, [&](const Slip& s) { return (x - s.x) * s.out < PADDLE + r && std::abs(z - s.z) < SLIP + r; });
}
P openWater(double x, double z, double r) {
  if (wet(x, z, r)) return {x, z};
  for (double d = 1; d < 90; d += 1.5)
    for (int i = 0; i < 24; i++) {
      const double a = i * PI / 12;
      const P p{x + d * std::cos(a), z + d * std::sin(a)};
      if (wet(p.x, p.z, r)) return p;
    }
  return {clamp(x, WEST + 20, EAST - 40), z};
}
void Voyage::reset() {
  mode = none;
  t = k = y = pitch = roll = lift = spin = clock = 0;
  v = {0, 0};
}
bool Voyage::dive(const P& vehicle, double pace, bool reverse) {
  if (mode) return false;
  const auto found = launch(vehicle, pace, reverse);
  if (!found) return false;
  static_cast<Launch&>(plan) = *found;
  plan.sense = reverse ? -1 : 1;
  plan.way = {-std::sin(vehicle.yaw) * plan.sense, -std::cos(vehicle.yaw) * plan.sense};
  plan.left = std::hypot(plan.hit.x - vehicle.x, plan.hit.z - vehicle.z);
  plan.from = {vehicle.x, vehicle.z};
  next(glide);
  k = y = pitch = roll = lift = spin = 0;
  // Quick enough to clear the wall, slow enough to see it happen.
  const double quick = clamp(pace, 10, 21);
  v = {plan.way.x * quick, plan.way.z * quick};
  emit(News::glide, {plan.hit, plan.normal});
  return true;
}
void Voyage::launchHere(const P& vehicle, double pace) {
  next(boat);
  spin = lift = 0;
  v = {-std::sin(vehicle.yaw) * pace, -std::cos(vehicle.yaw) * pace};
  emit(News::afloat, {vehicle, {}});
}
void Voyage::skip(P& vehicle) {
  if (!film()) return;
  if (mode == glide) emit(News::rail, {plan.hit, plan.normal});
  const P under = mode == glide || mode == fall ? P{plan.hit.x + plan.normal.x * 11, plan.hit.z + plan.normal.z * 11} : vehicle, at = openWater(under.x, under.z);
  vehicle.x = at.x, vehicle.z = at.z;
  settle();
}
void Voyage::settle() {
  next(boat);
  k = 1, y = WATER + DRAUGHT;
  pitch = roll = lift = spin = 0;
  v = {0, 0};
  emit(News::boat, {});
}
void Voyage::update(double dt, P& vehicle, double move, double turn, const Craft& craft, double rough) {
  clock += dt;
  if (!mode) return ashore(dt, vehicle);
  if (mode == boat) return sail(dt, vehicle, move, turn, craft, rough);
  // Slow motion from the railing until the car has tipped over.
  const double h = dt * (mode == fall && t < 0.34 ? 0.3 : 1);
  t += h;
  if (mode == glide) {
    vehicle.x += v.x * h, vehicle.z += v.z * h;
    // Up the kerb and across the promenade.
    y = 0.13 * smooth(t * 9);
    pitch = 0.05 * std::sin(std::min(1., t * 6) * PI) * plan.sense;
    if (std::hypot(vehicle.x - plan.from.x, vehicle.z - plan.from.z) >= plan.left - 2.2) {
      emit(News::rail, {plan.hit, plan.normal});
      next(fall);
      lift = 1.6;
    }
  } else if (mode == fall) {
    vehicle.x += v.x * h, vehicle.z += v.z * h;
    lift -= GRAVITY * h;
    y += lift * h;
    pitch = -0.62 * smooth(t / 1.15) * plan.sense;
    roll = 0.13 * smooth(t / 1.1);
    if (y < WATER - 0.1) {
      emit(News::splash, {vehicle, {}, 1});
      home = openWater(vehicle.x + v.x * 0.25, vehicle.z + v.z * 0.25);
      start = {vehicle.x, vehicle.z, y, pitch, roll};
      next(sink);
    }
  } else if (mode == sink) {
    const double u = t / SINK, e = 1 - std::pow(1 - clamp(u, 0, 1), 2.2);
    vehicle.x = start.x + (home.x - start.x) * e;
    vehicle.z = start.z + (home.z - start.z) * e;
    y = start.y + (DEEP - start.y) * std::pow(smooth(u), 0.8);
    pitch = start.pitch * (1 - smooth((u - 0.25) / 0.75)) + 0.04 * std::sin(t * 2);
    roll = start.roll + 0.16 * std::sin(u * PI) - start.roll * smooth(u);
    if (u >= 1) {
      emit(News::unfold, {vehicle, {}});
      next(turning);
    }
  } else if (mode == turning) {
    k = smooth((t - 0.25) / (TURN - 0.7));
    y = DEEP + 0.14 * std::sin(t * 1.7);
    pitch = 0.05 * std::sin(t * 1.3);
    roll = 0.05 * std::sin(t * 1.9);
    if (t >= TURN) {
      k = 1;
      emit(News::rise, {vehicle, {}});
      next(rising);
    }
  } else {
    const double u = t / RISE, was = y;
    // Out of the water like a cork, and back down on it.
    y = DEEP + (WATER + 1.05 - DEEP) * std::pow(smooth(std::min(1., u)), 1.15);
    pitch = 0.42 * std::sin(std::min(1., u) * PI * 0.85);
    if (was < WATER - 0.4 && y >= WATER - 0.4) emit(News::breach, {vehicle, {}, 0.8});
    if (u >= 1) {
      k = 1;
      next(boat);
      lift = 0;
      // A little way on, so it does not just sit there.
      v = {-std::sin(vehicle.yaw) * 5, -std::cos(vehicle.yaw) * 5};
      emit(News::boat, {vehicle, {}});
    }
  }
}
// On tyres: the height of a slipway, and the hull folding away.
void Voyage::ashore(double dt, const P& vehicle) {
  k = std::max(0., k - dt / 1.1);
  const auto on = slipAt(vehicle.x, vehicle.z);
  const double facing = on ? -std::sin(vehicle.yaw) * on->slip->out : 0, tilt = on && on->along > 1 ? -0.183 * facing : 0;
  y = on ? on->along > 0 ? slipHeight(on->along) : 0 : y * std::exp(-9 * dt);
  pitch += (tilt - pitch) * std::min(1., dt * 7);
  roll *= std::exp(-7 * dt);
  if (std::abs(y) < 0.001) y = 0;
  if (std::abs(pitch) < 0.0005) pitch = 0;
}
void Voyage::sail(double dt, P& vehicle, double move, double turn, const Craft& craft, double rough) {
  t += dt;
  k = std::min(1., k + dt / 1.2);
  const double sin = std::sin(vehicle.yaw), cos = std::cos(vehicle.yaw), top = craft.top;
  double ahead = -v.x * sin - v.z * cos, side = v.x * cos - v.z * sin;
  if (move > 0)
    ahead += 8.5 * craft.go * dt * (ahead < 0 ? 1.6 : 1 - std::pow(std::min(1., ahead / top), 2.2));
  else if (move < 0)
    ahead = ahead > 0.3 ? std::max(0., ahead - 10 * dt) : std::max(-5., ahead - 4 * dt);
  else
    ahead *= std::exp(-0.42 * dt);
  if (ahead > top) ahead += (top - ahead) * std::min(1., dt * 1.5);
  // It slides through a bend and then bites.
  side *= std::exp(-(0.9 + 0.55 * craft.grip) * dt);
  const double bite = std::min(1., std::abs(ahead) / 4) * (ahead < 0 ? -1 : 1), want = turn * bite * (0.75 + 0.4 * craft.grip) / (1 + std::pow(ahead / 30, 2));
  spin += (want - spin) * std::min(1., dt * 3.4);
  vehicle.yaw += spin * dt;
  const double s = std::sin(vehicle.yaw), c = std::cos(vehicle.yaw);
  v = {-s * ahead + c * side, -c * ahead - s * side};
  const P to{vehicle.x + v.x * dt, vehicle.z + v.z * dt, vehicle.yaw};
  // Onto a slipway, heading up it, the tyres touch and it is a car again.
  const auto ramp = slipAt(to.x, to.z, 1);
  if (ramp && ramp->along < PADDLE && v.x * ramp->slip->out < 0 && -s * ramp->slip->out < -0.7) {
    vehicle = to;
    mode = none;
    v = {0, 0};
    return emit(News::land, {{ramp->slip->x, ramp->slip->z}, {}, std::max(3., ahead)});
  }
  const bool mouth = ramp && -s * ramp->slip->out < -0.4 && afloat(to.x, to.z, 1.2);
  if (wet(to.x, to.z) || mouth || !wet(vehicle.x, vehicle.z))
    vehicle = to;
  else
    bounce(vehicle, to);
  // Ride the swell that is drawn, nose up under power and leaning into bends.
  const Surface w = surface(vehicle.x, vehicle.z, clock, rough);
  const double plane = clamp(ahead / top, 0, 1), chop = 1 + 0.045 * std::abs(ahead), level = w.y + DRAUGHT + 0.2 * plane;
  lift += ((level - y) * 62 - lift * 7.5) * dt;
  y += lift * dt;
  const double rise = (-w.sx * s - w.sz * c) * chop, bank = (w.sx * c - w.sz * s) * chop,
               nose =
                   rise + (move > 0 ? 0.11 : 0.02) * plane + (move > 0 ? 0.08 * std::max(0., 1 - plane * 1.4) * std::min(1., ahead / 4) : 0) - (move < 0 && ahead > 2 ? 0.06 : 0),
               lean = bank + spin * 0.26 * std::min(1., std::abs(ahead) / 10);
  pitch += (nose - pitch) * std::min(1., dt * 5);
  roll += (lean - roll) * std::min(1., dt * 5);
}
// Off the wall, a pier or a jetty.
void Voyage::bounce(P& vehicle, const P& to) {
  double nx = 0, nz = 0;
  for (int i = 0; i < 24; i++) {
    const double a = i * PI / 12;
    if (wet(to.x + std::cos(a) * 1.1, to.z + std::sin(a) * 1.1)) nx += std::cos(a), nz += std::sin(a);
  }
  const double l = std::hypot(nx, nz);
  if (l < 0.01) {
    v = {0, 0};
    return;
  }
  const P normal{nx / l, nz / l};
  const double closing = -(v.x * normal.x + v.z * normal.z);
  if (closing > 0) {
    v.x += normal.x * closing * 1.35, v.z += normal.z * closing * 1.35;
    emit(News::hit, {{to.x - normal.x * 1.7, to.z - normal.z * 1.7}, normal, closing});
  }
  const P slide{vehicle.x + normal.x * 0.05, vehicle.z + normal.z * 0.05};
  if (wet(slide.x, slide.z)) vehicle.x = slide.x, vehicle.z = slide.z;
}
