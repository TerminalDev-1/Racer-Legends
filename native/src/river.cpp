#include "river.hpp"
#include "districts.hpp"
#include "world.hpp"

double WEST, RIVER_SOUTH;
const Grid wick{-960, -240, -1800, 600};
bool hasWick() { return region == Region::uk; }
std::vector<Bridge> bridges;
std::vector<Slip> slips;
std::vector<Box2> riverObstacles;
Box2 berth;
Wave waves[4];

const Bridge* bridgeAt(double x, double z, double r) {
  if (x < -7 && x > -233)
    for (auto& b : bridges)
      if (std::abs(z - b.z) <= 10.6 - r) return &b;
  return nullptr;
}
std::optional<OnSlip> slipAt(double x, double z, double r) {
  for (auto& s : slips) {
    const double along = (x - s.x) * s.out;
    if (std::abs(z - s.z) <= SLIP - r && along > -7.2 && along < RUN) return OnSlip{&s, along};
  }
  return std::nullopt;
}
double slipHeight(double along) { return along <= 0 ? 0 : ((WATER - 1.1) * std::min(RUN, along)) / RUN; }

// Whether a round hull of radius r floats freely there.
bool afloat(double x, double z, double r) {
  if (z < NORTH + r || z > RIVER_SOUTH - r) return false;
  if (x > EAST - 0.5 - r || x < WEST + 0.5 + r) return false;
  for (auto& o : riverObstacles)
    if (std::abs(x - o.x) < o.w + r && std::abs(z - o.z) < o.l + r) return false;
  return true;
}
std::optional<Launch> launch(P car, double v, bool reverse) {
  const auto [x, z, yaw] = car;
  const double way = reverse ? -1 : 1, vx = -std::sin(yaw) * v * way, vz = -std::cos(yaw) * v * way;
  const Bridge* over = bridgeAt(x, z);
  double nx = 0, nz = 0, at = 0;
  if (over) {
    const double off = z - over->z;
    nz = util::sign(off ? off : vz);
    if (!nz) nz = 1;
    at = over->z;
  } else if (x > EAST && x < -4 && z > NORTH && z < RIVER_SOUTH) {
    nx = -1;
    at = EAST;
  } else if (hasWick() && x < WEST && x > -236 && z > wick.north - 9 && z < wick.south + 9) {
    nx = 1;
    at = WEST;
  } else
    return std::nullopt;
  const double toward = vx * nx + vz * nz, reach = 10.9;
  if (toward < BREAK) return std::nullopt;
  // Where it meets the railing, carrying straight on.
  const double left = nx ? (at - x) * nx : reach - (z - at) * nz;
  if (left < -1) return std::nullopt;
  const double t = std::max(0.0, left) / toward;
  return Launch{{nx, nz}, {nx ? at : x + vx * t, nx ? z + vz * t : at + reach * nz}, toward, over};
}
Surface surface(double x, double z, double t, double rough) {
  double y = 0, sx = 0, sz = 0;
  for (auto& w : waves) {
    const double a = w.amp * (1 + 1.6 * rough), p = (w.x * x + w.z * z) * w.k + t * w.speed, d = a * w.k * std::cos(p);
    y += a * std::sin(p);
    sx += d * w.x;
    sz += d * w.z;
  }
  return {WATER + y, sx, sz};
}
// The nearest place to drive ashore.
const Slip& landing(double x, double z) {
  const Slip* best = &slips[0];
  auto far = [&](const Slip& s) { return std::hypot(s.x - x, s.z - z); };
  for (auto& s : slips)
    if (far(s) < far(*best)) best = &s;
  return *best;
}
void startRiver() {
  static const double wests[] = {-225.4, -167, -900, -167};
  const bool uk = region == Region::uk;
  WEST = wests[int(region)];
  RIVER_SOUTH = SOUTH - 8;
  bridges.clear();
  // Each one carries an ordinary street over the water.
  if (uk) bridges = {{-360, "Kingston Bridge"}, {-1200, "Teddington Bridge"}, {480, "Seething Wells Bridge"}};
  slips.clear();
  for (double z : {78.0, -282.0, -882.0, -1482.0, -2082.0}) slips.push_back({z, EAST, -1});
  if (uk) slips.push_back({558, EAST, -1});
  slips.push_back({SOUTH - 162, EAST, -1});
  if (uk)
    for (double z : {78.0, -882.0, -1482.0}) slips.push_back({z, WEST, 1});
  riverObstacles.clear();
  auto box = [](double x, double z, double w, double l) { riverObstacles.push_back({x, z, w / 2, l / 2}); };
  for (double z : {-780.0, -660.0}) {
    box(-38, z - 39, 46, 5);
    for (double x : {-24.0, -34.0, -44.0, -54.0})
      for (int side : {-1, 1}) box(x, z - 39 + side * 10, 3.4, 11.2);
  }
  box(-61, -2220 - 39, 92, 5);
  // The container ship on its berth beside the docks.
  berth = {-33, blockOf("docks").z + 52, 20, 128};
  box(berth.x, berth.z, berth.w, berth.l);
  for (auto& b : bridges)
    for (double x = EAST - SPAN; x > WEST + 10; x -= SPAN) box(x, b.z, 3.4, 23.5);
  const double salt = region == Region::in ? 1.9 : 1;
  const Wave plain[4] = {{0.28, 0.96, 17, 0.05 * salt, 2.1, 0}, {-0.62, 0.78, 9.3, 0.034 * salt, 1.7, 0}, {0.91, 0.41, 5.6, 0.02 * salt, 1.5, 0}, {-0.25, -0.97, 3.4, 0.011 * salt, 1.25, 0}};
  for (int i = 0; i < 4; i++) {
    waves[i] = plain[i];
    waves[i].k = 2 * PI / plain[i].length;
  }
}
