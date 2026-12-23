#pragma once
// Port of gunfire.js and ballistics.js: shooting, for whoever does it, and what
// it looks like. No luck in here: a shooter aims at where the target will be if
// it carries on as it did half a moment ago, and the rounds of a burst always
// fan out the same way. Keep changing direction and they miss, get out of range
// and they stop.
#include "../engine/graphics.hpp"
#include "../engine/util.hpp"
#include <functional>
#include <map>

struct Gunfire {
  enum Team { player, police };
  struct Gun {
    double range;
    int burst;
    double every, pause, spread;
    Team team;
    double power, speed = 85, lag = 0.55; // slow enough to see coming, and how far behind the aim is
  };
  struct Point {
    double x, y, z, vx = 0, vz = 0;
  };
  struct Bullet {
    double x, y, z, vx, vy, vz, speed, left;
    Team team;
    double power;
  };
  struct Strike {
    double x, y, z, nx, nz, power;
  };
  struct Target {
    double x, z, r;
    Team team;
    std::function<void(const Strike&)> hit;
  };
  enum class News { shot, wall, hit, miss };
  std::function<void(News what, const T::Vector3& at)> emit = [](auto, auto&) {};
  std::vector<Bullet> bullets;
  void reset() { bullets.clear(), guns.clear(); }
  // Call it every frame for everybody with a gun out. True while in range.
  bool aim(const void* who, const Point& from, const Point& target, const Gun& gun, double dt);
  void fire(const Point& from, const Point& target, const Gun& gun, int shot = 0, double vx = 0, double vz = 0);
  // `blocked` says where a wall is.
  void update(double dt, const std::vector<Target>& targets, const std::function<bool(double, double)>& blocked);

private:
  struct Hold {
    double t, vx, vz;
    int shot = 0;
    bool fresh = true;
  };
  std::map<const void*, Hold> guns;
};
// Glowing streaks, flashes at the muzzle, and sparks or little fountains where a
// round comes down.
struct Ballistics {
  explicit Ballistics(T::Scene& scene);
  void flash(const T::Vector3& p) { puff(p, 0xffc56a, 1.1, 0.07); }
  void sparks(const T::Vector3& p);
  void plop(const T::Vector3& p);
  void update(double dt, const std::vector<Gunfire::Bullet>& bullets, bool visible = true);

private:
  struct Puff {
    T::Object3D sprite;
    double t = 1, life = 1, vx = 0, vy = 0, vz = 0;
  };
  T::Object3D streaks;
  std::vector<Puff> puffs;
  size_t next = 0;
  void puff(const T::Vector3& p, int color, double size, double life, double vy = 0, double spread = 0);
};
