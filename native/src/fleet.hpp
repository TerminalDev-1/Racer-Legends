#pragma once
// Port of fleet.js: everything that belongs to boats. The hull that folds out from
// under the player's car, the police boats, spray, wakes, bubbles and the camera
// work of the dive.
#include "car.hpp"
#include "marine.hpp"
#include "water.hpp"

struct Fleet {
  Fleet(T::Scene& scene, Ocean& water);
  void splash(const P& at, double power);
  // The hull: `k` is how far it is out.
  void hull(const PlayerCar& car, double k);
  // Every frame: who is on the water, and how light it is.
  struct Scenery {
    const Marine::Boat* me = nullptr;
    std::vector<Marine::Boat> police;
    double light = 1, rough = 0, time = 0;
    bool sinking = false, unfolding = false, under = false;
  };
  void update(double dt, double clock, const Scenery& now);
  T::Vector3 at{0, -50, 0}; // where the car is, for the bubbles
  // The shots of the dive.
  struct Shot {
    T::Vector3 from, look;
    double fov;
  };
  static Shot shot(const Voyage& sea, const P& vehicle);

private:
  struct Drop {
    double x, y, z, vx, vy, vz, size, grow, life, fall, a, seed, t = 0;
  };
  // Soft discs facing the camera.
  struct Discs {
    T::Object3D mesh;
    T::Ref<double> light;
    std::vector<std::optional<Drop>> list;
    size_t next = 0;
    int live = 0;
    void add(const Drop& d);
    std::vector<float>& at() { return mesh->geometry->extra[0].data; }
    std::vector<float>& look() { return mesh->geometry->extra[1].data; }
    void put(size_t i, double x, double y, double z, double size, double alpha, double seed);
    void send();
    void settle(double dt, const std::function<bool(const Drop&)>& gone);
  };
  // A ribbon on the surface behind every boat, wider and fainter as it ages.
  struct Wake {
    struct Point {
      double x, z, yaw, v, t = 0;
    };
    T::Object3D mesh;
    std::vector<Point> line;
    void update(const Marine::Boat* boat, double dt, double clock, double rough);
  };
  struct Patrol {
    T::Object3D root, halo;
    T::Mat blue[2];
  };
  T::Scene& scene;
  Ocean& water;
  T::Mat carbon, tube, steel, strip, port, starboard, enamel;
  T::Object3D under = T::Group(), keel = T::Group(), bow = T::Group(), jets = T::Group();
  struct Wing {
    T::Object3D arm;
    double side;
  };
  std::vector<Wing> wings;
  std::map<const T::Node*, double> dry; // how high the wheels sit on the road
  std::vector<Patrol> squad;
  Discs spray, bubbles, silt;
  Wake wakes[4];
  T::Object3D shafts;
  T::Ref<double> depthClock = T::ref(0.0), depthLight = T::ref(1.0);
  T::Ref<T::Vector3> centre = T::ref<T::Vector3>({});
  T::Ref<T::Vector2> lean = T::ref<T::Vector2>({});
  double throwing = 0, breath = 0;
  T::Object3D part(const T::Object3D& parent, const T::Geometry& g, const T::Mat& m, double x = 0, double y = 0, double z = 0, double rx = 0, double ry = 0, double rz = 0);
  Patrol patrolBoat();
  Discs discs(int count, const char* look);
};
