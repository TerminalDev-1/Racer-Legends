#pragma once
// Port of people.js: what people look like. The shapes were sculpted by
// tools/sculpt and are kept in public/people.bin. This loads them and puts them
// on the joints that pedestrian moves, in more or less detail depending on how
// close they are.
#include "locomotion.hpp"
#include "wardrobe.hpp"

T::Geometry shape(const std::string& name, int level);
bool sculpted(const std::string& name);

constexpr double HIP = 0.955, BODY = 0.025; // above the hip
constexpr double HEAD[3] = {0, 0.528, -0.018};
struct ArmSizes {
  double x = 0.18, y = 0.42, upper = 0.292;
};
struct LegSizes {
  double x = 0.094, thigh = 0.43, shin = 0.417;
};
constexpr ArmSizes ARM;
constexpr LegSizes LEG;
constexpr double WRIST = 0.245;
constexpr double shoulders(bool woman) { return woman ? 0.156 : ARM.x; }
// How the joints stood while the shapes were made, the other way round.
const std::vector<T::Matrix4>& atRest(bool woman);
// The joints of somebody, standing up straight.
Puppet puppet(bool woman);
// Where the pictures are taken from. Whoever is close gets all the detail.
void watch(const T::Camera* camera);

enum class Grip { relaxed, flat, grip };
struct Figure {
  // `who` says which face, hair and clothes. `keen` above 1 saves detail.
  Figure(const Puppet& rig, const Who& who, double keen = 1);
  // Every frame: how much detail, whether they talk, and their eyes.
  void update(double time, bool talking, bool asleep);
  // What the fingers do: relaxed, flat, or closed around something.
  void grip(int hand, Grip how);
  void carry(bool on);

private:
  struct Part {
    std::string name;
    T::Object3D m;
    int last;
  };
  T::Object3D root;
  double keen;
  std::vector<Part> parts;
  std::vector<T::Object3D> eyes, lids;
  int hands[2] = {-1, -1}, pack = -1, level = -1;
  Grip grips[2] = {Grip::relaxed, Grip::relaxed};
  bool packed = true;
  Talk speak = T::ref(0.0);
  void fit(const Part& p);
};
