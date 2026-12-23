#include "gunfire.hpp"
#include <utility>

bool Gunfire::aim(const void* who, const Point& from, const Point& target, const Gun& gun, double dt) {
  Hold& g = guns.try_emplace(who, Hold{gun.pause * 0.6, target.vx, target.vz}).first->second;
  g.fresh = true;
  const double k = std::min(1., dt / gun.lag), gap = std::hypot(target.x - from.x, target.z - from.z);
  g.vx += (target.vx - g.vx) * k;
  g.vz += (target.vz - g.vz) * k;
  if (gap > gun.range) {
    g.t = std::max(g.t, gun.pause * 0.5);
    g.shot = 0;
    return false;
  }
  g.t -= dt;
  if (g.t > 0) return true;
  fire(from, target, gun, g.shot, g.vx, g.vz);
  g.shot = (g.shot + 1) % gun.burst;
  g.t = g.shot ? gun.every : gun.pause;
  return true;
}
void Gunfire::fire(const Point& from, const Point& target, const Gun& gun, int shot, double vx, double vz) {
  const double t = std::hypot(target.x - from.x, target.z - from.z) / gun.speed, x = target.x + vx * t, z = target.z + vz * t;
  // Left, right and straight on, in turn.
  const double fan = gun.burst > 1 ? (double(shot) / (gun.burst - 1) * 2 - 1) * gun.spread : 0, a = std::atan2(x - from.x, z - from.z) + fan;
  double far = std::hypot(x - from.x, z - from.z);
  if (!far) far = 1;
  bullets.push_back(
      {from.x, from.y, from.z, std::sin(a) * gun.speed, (target.y - from.y) / far * gun.speed, std::cos(a) * gun.speed, gun.speed, gun.range * 1.25, gun.team, gun.power});
  emit(News::shot, {from.x, from.y, from.z});
}
void Gunfire::update(double dt, const std::vector<Target>& targets, const std::function<bool(double, double)>& blocked) {
  std::erase_if(guns, [](auto& g) { return !std::exchange(g.second.fresh, false); });
  std::erase_if(bullets, [&](Bullet& b) {
    const double step = std::min(b.left, b.speed * dt), dx = b.vx / b.speed, dz = b.vz / b.speed;
    const Target* first = nullptr;
    double at = step;
    for (auto& t : targets) {
      if (t.team == b.team) continue;
      const double along = (t.x - b.x) * dx + (t.z - b.z) * dz;
      if (along < -t.r || along > step + t.r * 0.5) continue;
      const double near = std::max(0., along - t.r * 0.6);
      if (std::abs((t.x - b.x) * dz - (t.z - b.z) * dx) < t.r && near < at) first = &t, at = near;
    }
    for (double d = 0; d < at; d += 1.5)
      if (blocked(b.x + dx * d, b.z + dz * d)) {
        emit(News::wall, {b.x + dx * d, b.y, b.z + dz * d});
        return true;
      }
    b.x += dx * at, b.z += dz * at;
    b.y += b.vy / b.speed * at;
    b.left -= step;
    if (first) {
      if (first->hit) first->hit({b.x, b.y, b.z, -dx, -dz, b.power});
      emit(News::hit, {b.x, b.y, b.z});
      return true;
    }
    if (b.left <= 0) emit(News::miss, {b.x, b.y, b.z});
    return b.left <= 0;
  });
}

constexpr int MOST = 48;
Ballistics::Ballistics(T::Scene& scene) {
  streaks =
      T::InstancedMesh(T::BoxGeometry(0.045, 0.045, 1).translate(0, 0, 0.5),
                       T::MeshBasicMaterial({.color = T::Color(6, 3.6, 1.1), .opacity = 0.9, .transparent = true, .depthWrite = false, .blending = T::AdditiveBlending}), MOST);
  streaks->frustumCulled = false;
  streaks->count = 0;
  scene.add(streaks);
  Canvas pen(64, 64);
  Paint fade = Canvas::createRadialGradient(32, 32, 0, 32, 32, 32);
  fade.addColorStop(0, "#ffffff");
  fade.addColorStop(0.3, "#ffd27a90");
  fade.addColorStop(1, "#ff900000");
  pen.fillStyle = fade;
  pen.fillRect(0, 0, 64, 64);
  const T::Tex map = T::CanvasTexture(pen);
  for (int i = 0; i < 40; i++) {
    Puff p{T::Sprite(T::SpriteMaterial({.map = map, .transparent = true, .depthWrite = false, .blending = T::AdditiveBlending}))};
    p.sprite->visible = false;
    scene.add(p.sprite);
    puffs.push_back(std::move(p));
  }
}
void Ballistics::puff(const T::Vector3& at, int color, double size, double life, double vy, double spread) {
  Puff& p = puffs[next++ % puffs.size()];
  const double a = util::random() * 6.283;
  p.sprite->position = at;
  p.sprite->material()->color = T::Color(color);
  p.sprite->scale.set(size, size, size);
  p.t = 0, p.life = life, p.vx = std::cos(a) * spread, p.vz = std::sin(a) * spread, p.vy = vy;
  p.sprite->visible = true;
}
void Ballistics::sparks(const T::Vector3& p) {
  puff(p, 0xffd9a0, 0.8, 0.1);
  for (int i = 0; i < 4; i++) puff(p, 0xff9d40, 0.11, 0.4, 2.5, 3);
}
void Ballistics::plop(const T::Vector3& p) {
  for (int i = 0; i < 3; i++) puff(p, 0x9fb4b8, 0.35, 0.45, 2.6 + i, 0.5);
}
void Ballistics::update(double dt, const std::vector<Gunfire::Bullet>& bullets, bool visible) {
  streaks->count = visible ? std::min(MOST, int(bullets.size())) : 0;
  for (int i = 0; i < streaks->count; i++) {
    const auto& b = bullets[size_t(i)];
    streaks->setMatrixAt(i, T::Matrix4().compose({b.x, b.y, b.z}, T::Quaternion().setFromUnitVectors({0, 0, 1}, T::Vector3(-b.vx, -b.vy, -b.vz).normalize()), {1, 1, 2.6}));
  }
  for (auto& p : puffs) {
    if (!p.sprite->visible) continue;
    p.t += dt;
    if (p.vy) p.vy -= 9 * dt;
    p.sprite->position.x += p.vx * dt, p.sprite->position.y += p.vy * dt, p.sprite->position.z += p.vz * dt;
    p.sprite->material()->opacity = 1 - p.t / p.life;
    p.sprite->visible = visible && p.t < p.life;
  }
}
