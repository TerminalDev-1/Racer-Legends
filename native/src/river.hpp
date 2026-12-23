#pragma once
// Port of river.js: where the water is, what stands in it, and the ways in and
// out. Drawing, driving, boating and the police all read it from here.
#include "../engine/util.hpp"
#include <optional>

constexpr double WATER = -2.6, // how far the surface lies below the street
    BED = -9.5,
                 EAST = -14.6, // the railing on the town side
    NORTH = -2392,
                 SPAN = 42; // metres between the piers of a bridge
extern double WEST, RIVER_SOUTH;
struct Grid {
  double west, east, north, south;
};
// Across the river, on the far bank. Only Kingston has one.
extern const Grid wick;
bool hasWick();
struct Bridge {
  double z;
  const char* name;
};
extern std::vector<Bridge> bridges;
const Bridge* bridgeAt(double x, double z, double r = 0);

// Ramps down to the water, wide enough for a car, with a gap in the railing.
constexpr double SLIP = 4, // half the width
    RUN = 20;              // metres from the railing to the foot
struct Slip {
  double z, x;
  int out;
};
extern std::vector<Slip> slips;
struct OnSlip {
  const Slip* slip;
  double along; // 0 at the railing, 1 at its foot
};
std::optional<OnSlip> slipAt(double x, double z, double r = 0);
double slipHeight(double along);

// Everything solid in the water, as boxes of half sizes.
struct Box2 {
  double x, z, w, l;
};
extern std::vector<Box2> riverObstacles;
extern Box2 berth; // of the container ship, in full sizes
bool afloat(double x, double z, double r = 1.6);

// The railing in front of a car, if it is heading for the water fast enough to
// go through. `v` is metres per second along `yaw`.
constexpr double BREAK = 4;
struct Launch {
  P normal, hit;
  double toward;
  const Bridge* bridge;
};
std::optional<Launch> launch(P car, double v, bool reverse = false);

// The very same swell that the shader draws, so a hull rides what you see.
struct Wave {
  double x, z, length, amp, speed, k;
};
extern Wave waves[4];
struct Surface {
  double y, sx, sz;
};
Surface surface(double x, double z, double t, double rough = 0);
const Slip& landing(double x, double z);
void startRiver();
