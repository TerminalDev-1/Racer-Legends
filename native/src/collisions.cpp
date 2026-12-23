#include "collisions.hpp"

double clearance(const Body& a, const Body& b) {
  const double dx = b.x - a.x, dz = b.z - a.z, c = std::abs(std::cos(a.yaw - b.yaw)), s = std::abs(std::sin(a.yaw - b.yaw));
  const double aw = a.halfWidth, bw = b.halfWidth, al = a.halfLength, bl = b.halfLength;
  const double ac = std::cos(a.yaw), as = std::sin(a.yaw), bc = std::cos(b.yaw), bs = std::sin(b.yaw);
  return std::max({std::abs(dx * ac - dz * as) - aw - c * bw - s * bl, std::abs(dx * as + dz * ac) - al - s * bw - c * bl, std::abs(dx * bc - dz * bs) - bw - c * aw - s * al,
                   std::abs(dx * bs + dz * bc) - bl - s * aw - c * al});
}
P between(P a, P b, double t) { return {a.x + (b.x - a.x) * t, a.z + (b.z - a.z) * t, a.yaw + util::wrap(b.yaw - a.yaw) * t}; }
static Body bodyAt(P p) { return {p.x, p.z, util::or0(p.yaw)}; }

std::optional<Sweep> sweep(P from, P to, const std::vector<const Body*>& others, const Body* ignore) {
  const double dx = to.x - from.x, dz = to.z - from.z, da = to.yaw - from.yaw, travel = std::hypot(dx, dz) + 2.7 * std::abs(util::wrap(da));
  if (travel < 1e-8) return std::nullopt;
  const Body* hit = nullptr;
  double fraction = 1;
  const Body start = bodyAt(from), end = bodyAt(to);
  for (const Body* other : others) {
    if (other == ignore || !std::isfinite(other->x + other->z)) continue;
    if (std::abs(other->x - from.x) > 6 + std::abs(dx) || std::abs(other->z - from.z) > 6 + std::abs(dz)) continue;
    if (std::abs(da) < 1e-8) {
      // Exact swept intervals for translation (also allows sliding parallel).
      const double a = from.yaw, b = other->yaw, c = std::abs(std::cos(a - b)), s = std::abs(std::sin(a - b)), w = other->halfWidth, l = other->halfLength;
      double enter = 0, leave = fraction;
      const double axes[4][2] = {{a, 1.1 + c * w + s * l}, {a + PI / 2, 2.43 + s * w + c * l}, {b, w + 1.1 * c + 2.43 * s}, {b + PI / 2, l + 1.1 * s + 2.43 * c}};
      for (auto& [theta, r] : axes) {
        const double co = std::cos(theta), si = std::sin(theta), pos = (from.x - other->x) * co - (from.z - other->z) * si, vel = dx * co - dz * si;
        if (std::abs(vel) < 1e-9) {
          if (std::abs(pos) >= r - 0.00001) {
            leave = 0;
            break;
          }
        } else {
          const double mid = -pos / vel, half = r / std::abs(vel);
          enter = std::max(enter, mid - half);
          leave = std::min(leave, mid + half);
        }
      }
      if (leave > enter && !(enter == 0 && clearance(end, *other) > clearance(start, *other) && travel < 1.5)) {
        fraction = std::max(0.0, enter - 0.001 / travel);
        hit = other;
      }
      continue;
    }
    // Advance by at most the gap on the current separating axis.
    double t = 0, gap = clearance(start, *other);
    if (gap <= 0.001 && clearance(end, *other) > gap && travel < 1.5) continue;
    for (int i = 0; t < fraction; i++) {
      if (gap <= 0.001 || i >= 40) {
        hit = other;
        fraction = t;
        break;
      }
      t += gap / travel;
      if (t <= fraction) gap = clearance(bodyAt(between(from, to, t)), *other);
    }
  }
  if (!hit) return std::nullopt;
  return Sweep{hit, fraction, between(from, to, fraction)};
}
Touch contact(const Body& a, const Body& b) {
  auto reach = [](const Body& car, P n) {
    return car.halfWidth * std::abs(std::cos(car.yaw) * n.x - std::sin(car.yaw) * n.z) + car.halfLength * std::abs(std::sin(car.yaw) * n.x + std::cos(car.yaw) * n.z);
  };
  P normal;
  double widest = -INF;
  for (const Body* o : {&a, &b})
    for (P n : {P{std::cos(o->yaw), -std::sin(o->yaw)}, P{std::sin(o->yaw), std::cos(o->yaw)}}) {
      const double off = (a.x - b.x) * n.x + (a.z - b.z) * n.z, gap = std::abs(off) - reach(a, n) - reach(b, n), way = off < 0 ? -1 : 1;
      if (gap <= widest) continue;
      widest = gap;
      normal = {n.x * way, n.z * way};
    }
  // Each centre clamped to the other car. Halfway between is the overlap.
  auto nearest = [](const Body& car, const Body& p) {
    const double dx = p.x - car.x, dz = p.z - car.z, c = std::cos(car.yaw), s = std::sin(car.yaw);
    const double right = util::clamp(dx * c - dz * s, -car.halfWidth, car.halfWidth), back = util::clamp(dx * s + dz * c, -car.halfLength, car.halfLength);
    return P{car.x + right * c + back * s, car.z - right * s + back * c};
  };
  const P p = nearest(a, b), q = nearest(b, a);
  return {normal, {(p.x + q.x) / 2, (p.z + q.z) / 2}};
}
Rebound rebound(P a, const P* b, P va, P vb, const Touch& hit, double share) {
  constexpr double turning = 2.4; // how hard a car is to spin, in square metres
  const P n = hit.normal;
  const double closing = std::max(0.0, (vb.x - va.x) * n.x + (vb.z - va.z) * n.z), push = 1.2 * closing;
  auto after = [&](P car, P v, double k) {
    const double jx = n.x * push * k, jz = n.z * push * k, spin = (0.55 * ((hit.at.z - car.z) * jx - (hit.at.x - car.x) * jz)) / turning;
    return Motion{v.x + jx, v.z + jz, util::clamp(spin, -2.6, 2.6)};
  };
  return {closing, after(a, va, share), b ? after(*b, vb, share - 1) : Motion()};
}
P slide(P car, Motion& m, double dt) {
  const double v = std::hypot(m.vx, m.vz), left = v ? std::max(0.0, v - 8.5 * dt) / v : 0;
  const P next{car.x + m.vx * dt, car.z + m.vz * dt, car.yaw + m.spin * dt};
  m.vx *= left;
  m.vz *= left;
  m.spin *= std::exp(-3.4 * dt);
  m.still = v * left < 0.15 && std::abs(m.spin) < 0.08;
  return next;
}
std::optional<Accident> accident(double speed, P vehicle, const Body* other, bool reverse, const P* normal) {
  const P v = velocity(vehicle.yaw, (speed / 3.6) * (reverse ? -1 : 1)), w = other ? velocity(other->yaw, other->speed) : P{0, 0};
  const double closing = normal ? std::max(0.0, (w.x - v.x) * normal->x + (w.z - v.z) * normal->z) : std::hypot(v.x - w.x, v.z - w.z);
  if (closing < 2.5) return std::nullopt;
  const bool severe = closing >= 14;
  // Somebody calls the police about anything harder than a parking bump.
  return Accident{severe, closing, other ? closing >= 5 || other->police : closing >= 10, std::min(1.0, closing / 21), severe ? 1.8 : 0.45, severe ? "Heavy crash" : "Collision"};
}
