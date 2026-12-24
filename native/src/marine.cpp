#include "marine.hpp"
#include "navigation.hpp"
#include <utility>

constexpr double FAR = 140, CLEAR = 5, HOLD = 3, SPRINT = 24, // how long their engines take being flat out
    WARNING = 8;                                              // seconds of shouting before anybody shoots
using util::clamp;
void Marine::reset() {
  phase = idle;
  boats.clear(), leaving.clear();
  t = hold = far = seconds = range = 0;
  hull = 100;
}
std::vector<Marine::Boat> Marine::fleet() const {
  auto all = boats;
  util::append(all, leaving);
  return all;
}
void Marine::call(double delay) {
  if (phase) return;
  phase = called;
  t = delay;
  hold = far = seconds = 0;
  hull = 100;
  warned = false;
  emit(News::called, {});
}
std::vector<const Marine::Boat*> Marine::shooters(const P& me, const P& v) const {
  std::vector<const Boat*> list;
  if (phase != chase || seconds < WARNING || std::hypot(v.x, v.z) < 2.4 || !hull) return list;
  for (auto& b : boats)
    if (distance(b.at(), me) > 9) list.push_back(&b);
  return list;
}
void Marine::struck(double power) {
  if (!hull) return;
  hull = std::max(0., hull - power);
  if (!hull) emit(News::dead, {});
}
// One from behind and one from ahead, along the river.
void Marine::spawn(const P& me) {
  const double back = std::cos(me.yaw) >= 0 ? 1 : -1;
  boats.clear();
  for (int i = 0; i < 2; i++) {
    const double way = i ? -back : back;
    double z = me.z + way * (i ? 150 : 105), x = me.x;
    if (z < NORTH + 30 || z > RIVER_SOUTH - 30) z = me.z - way * (i ? 190 : 150);
    for (double d = 0; d < 120 && !wet(x, z, 4); d += 2) x = wet(me.x - d, z, 4) ? me.x - d : me.x + d;
    Boat b{x, z, std::atan2(x - me.x, z - me.z), 10};
    b.lane = i ? 5.5 : -5.5;
    boats.push_back(b);
  }
}
void Marine::stand(News reason) {
  if (!phase) return;
  phase = idle;
  leaving = std::exchange(boats, {});
  for (auto& b : leaving) b.active = false, b.t = 0;
  emit(reason, {});
}
void Marine::steer(Boat& b, const P& goal, double want, double dt, const Boat* other) {
  const double heading = std::atan2(b.x - goal.x, b.z - goal.z);
  // The first course that is free, starting with the direct one.
  double best = b.yaw;
  for (double off : {0., 0.3, -0.3, 0.6, -0.6, 1., -1., 1.5, -1.5, 2.2, -2.2, 3.1}) {
    const double a = heading + off, look = std::max(6., b.speed * 1.3);
    bool free = true;
    for (double d = 3; d <= look && free; d += 2.5) {
      const P p{b.x - std::sin(a) * d, b.z - std::cos(a) * d};
      if (distance(p, goal) < 3) break;
      free = wet(p.x, p.z, 1.9) && (!other || distance(other->at(), p) > 4.6);
    }
    if (!free) continue;
    best = a;
    break;
  }
  const double turn = angle(best - b.yaw);
  b.spin += (clamp(turn * 2.4, -1.35, 1.35) - b.spin) * std::min(1., dt * 4);
  b.yaw += b.spin * dt;
  // Off the throttle in a sharp bend.
  const double speed = want * (std::abs(turn) > 1 ? 0.45 : 1);
  b.speed += clamp(speed - b.speed, -11 * dt, 9.5 * dt);
  const P to{b.x - std::sin(b.yaw) * b.speed * dt, b.z - std::cos(b.yaw) * b.speed * dt};
  if (wet(to.x, to.z, 1.8) || !wet(b.x, b.z, 1.8))
    b.x = to.x, b.z = to.z;
  else
    b.speed *= std::exp(-6 * dt);
}
std::optional<Marine::Shove> Marine::update(double dt, const P& me, const P& v, double top) {
  for (auto& b : leaving) {
    b.t += dt;
    steer(b, {b.x - std::sin(b.yaw) * 40, b.z + (b.z > me.z ? 40 : -40)}, 13, dt, nullptr);
  }
  std::erase_if(leaving, [&](auto& b) { return b.t >= 25 || distance(b.at(), me) >= 240; });
  if (phase == called) {
    if ((t -= dt) <= 0) {
      phase = chase;
      spawn(me);
      emit(News::chase, {});
    }
    return std::nullopt;
  }
  if (phase != chase) return std::nullopt;
  seconds += dt;
  const double pace = std::hypot(v.x, v.z), c = std::cos(me.yaw), s = std::sin(me.yaw);
  if (seconds >= WARNING && pace >= 2.4 && !warned) {
    warned = true;
    emit(News::fire, {});
  }
  std::optional<Shove> shove;
  for (size_t i = 0; i < boats.size(); i++) {
    Boat& b = boats[i];
    const double gap = distance(b.at(), me), lead = clamp(gap / 26, 0, 1.6);
    // Close in on either side, a little ahead, so the two box the car in.
    const double beside = gap < 34 ? 1 : 0.2, front = gap < 34 ? (i ? 4 : 1) : 0;
    const P goal{me.x + v.x * lead + beside * b.lane * c - front * s, me.z + v.z * lead - beside * b.lane * s - front * c};
    const double reach = distance(b.at(), goal), flat = top * (seconds < SPRINT ? 1.04 : 0.86), want = gap > 34 ? flat : clamp(pace + (reach - 1.5) * 0.9, pace < 3 ? 0 : 3, flat);
    steer(b, goal, want, dt, boats.size() > 1 ? &boats[1 - i] : nullptr);
    // Hull against hull.
    const double near = distance(b.at(), me);
    if (near >= 3.9) continue;
    const double nx = (me.x - b.x) / (near ? near : 1), nz = (me.z - b.z) / (near ? near : 1),
                 closing = -(nx * (v.x + std::sin(b.yaw) * b.speed) + nz * (v.z + std::cos(b.yaw) * b.speed));
    const P out{b.x - nx * (3.95 - near), b.z - nz * (3.95 - near)};
    if (wet(out.x, out.z, 1.7)) b.x = out.x, b.z = out.z;
    if (closing > 0.5) {
      b.speed *= 0.72;
      shove = Shove{{nx * closing * 0.8, nz * closing * 0.8}, {nx, nz}, {me.x - nx * 1.9, me.z - nz * 1.9}, closing};
      emit(News::bump, *shove);
    }
  }
  range = INF;
  for (auto& b : boats) range = std::min(range, util::round(distance(b.at(), me)));
  hold = pace < 2.4 && range < 11 ? hold + dt : 0;
  far = range > FAR ? far + dt : 0;
  if (hold >= HOLD)
    stand(News::bust);
  else if (far >= CLEAR)
    stand(News::lost);
  return shove;
}
std::string Marine::instruction() const {
  if (phase == called) return "River police are on their way";
  if (phase != chase) return "";
  if (hold > 0) return "Hold still · " + std::to_string(int(std::ceil(HOLD - hold))) + "s";
  if (!hull) return "Engine shot out";
  const std::string state = hull < 100 ? "Hull " + std::to_string(int(hull)) + "%" : warned ? "Weave or outrun them" : "Stop now or outrun them";
  return (range > RIFLE.range && warned ? "Out of their range · " : "Police boats · " + state + " · ") + std::to_string(int(range > 10 ? util::round(range / 5) * 5 : range)) +
         " m";
}
