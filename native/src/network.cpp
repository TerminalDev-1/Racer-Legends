#include "network.hpp"
#include "districts.hpp"
#include "world.hpp"

double cityEast, SHIFT;
P junction, motorwayEnd, airport;
std::vector<Link> links;

static double wave(double x) {
  const double s = std::sin(PI * util::clamp(x, 0, 1));
  return s * s;
}
static double spine(double x) {
  static const double variants[] = {1, -1.2, 0.63, -0.83};
  return variants[int(region)] * (118 * wave((x - SHIFT - 880) / 1440) - 86 * wave((x - SHIFT - 2380) / 1560));
}
// Sampled once, so rendering, collision, steering and the phone draw identical
// bends.
template <class Curve> static Link link(double start, double end, int dir, double width, std::vector<double> lanes, Curve curve) {
  Link l{start, end, dir, width, std::move(lanes), {}, "", {}, {}};
  for (double x = start; x <= end; x += 20) l.nodes.push_back({x, curve(x)});
  return l;
}
double Link::at(double x) const {
  const double t = util::clamp((x - start) / 20, 0, double(nodes.size()) - 1);
  const P &a = nodes[size_t(std::floor(t))], &b = nodes[size_t(std::ceil(t))];
  return a.z + (b.z - a.z) * std::fmod(t, 1);
}
bool divided(double x, const Link& edge) { return x > 860 + SHIFT && x < (edge.name.empty() ? 4080 + SHIFT : edge.end - 140); }
const Link* segment(double x, double z, double margin) {
  for (auto& edge : links) {
    if (x < edge.start || x > edge.end + (!edge.dir ? 6 : 0)) continue;
    const double offset = z - edge.at(x);
    if (std::abs(offset) > edge.width - margin) continue;
    if (!edge.dir && divided(x, edge) && std::abs(offset) < 0.38 + margin) continue;
    return &edge;
  }
  return nullptr;
}
Zone roadInfo(double x, double z) {
  const Link* edge = segment(x, z);
  if (edge && edge->dir) return {"Country Road", 60};
  if (!edge && onEstate(x, z)) return {names->speedway, 200};
  if (edge && !edge->name.empty()) return {edge->name, divided(x, *edge) ? 70.0 : 30.0};
  return divided(x) ? Zone{world->road, 70} : Zone{region == Region::uk ? "M25 Approach" : "Airport Approach", 30};
}
std::vector<P> expressNodes(P start, P goal, const Link& trunk) {
  const double dir = util::sign(goal.x - start.x);
  if (!dir) return {start, goal};
  const Link* branch = segment(start.x, start.z);
  // A route change on a divided stretch must reach a break in the median.
  if (divided(start.x, trunk)) {
    const double heading = branch && branch->dir ? branch->dir : util::sign(start.z - trunk.at(start.x)) * laneSign;
    if (heading && heading != dir) {
      const double x = heading > 0 ? trunk.end - (trunk.name.empty() ? 200 : 100) : 820 + SHIFT;
      const P turn{x, trunk.at(x) + heading * laneSign * 6};
      auto path = expressNodes(start, turn, trunk), rest = expressNodes(turn, goal, trunk);
      path.insert(path.end(), rest.begin() + 1, rest.end());
      return path;
    }
  }
  std::vector<P> path{start};
  const double lane = laneSign * dir * motorway().lanes[1];
  for (double x = start.x + dir * 20; (goal.x - x) * dir > 8; x += dir * 20) {
    const bool onBranch = branch && branch->dir && x >= branch->start && x <= branch->end;
    path.push_back({x, onBranch ? branch->at(x) : trunk.at(x) + lane});
  }
  path.push_back(goal);
  return path;
}
void startNetwork() {
  const bool uk = region == Region::uk;
  cityEast = uk ? 1440 : 1080;
  SHIFT = cityEast - 720;
  junction = {cityEast, 0};
  motorwayEnd = {4320 + SHIFT, 0};
  // Kingston's Terminal 1 stands in the middle of the new east side, on Terminal
  // Way, a few minutes from the High Street.
  airport = uk ? P{847, 60} : P{motorwayEnd.x, laneSign * 7.0};
  links.clear();
  links.push_back(link(cityEast, motorwayEnd.x, 0, 12, {2.6, 6.2, 9.8}, spine));
  // The two one-way slip roads diverge on the outside of each carriageway.
  for (int dir : {1, -1})
    links.push_back(link(1080 + SHIFT, 3660 + SHIFT, dir, 4, {0}, [dir](double x) {
      return spine(x) + dir * laneSign * (10 + 245 * wave((x - SHIFT - 1080) / 2580) + 58 * wave((x - SHIFT - 1480) / 900));
    }));
  // Both bypasses meet the outer district at grade, with room to turn before the
  // divider.
  if (uk)
    for (auto [name, z, bend] : {std::tuple{"A3 Kingston Bypass", -960.0, -125.0}, std::tuple{"M3 Richmond Link", -1920.0, 165.0}}) {
      Link l = link(cityEast, 2400 + SHIFT, 0, 12, {2.6, 6.2, 9.8}, [z = z, bend = bend](double x) { return z + bend * wave((x - SHIFT - 840) / 1440) + 42 * wave((x - SHIFT - 880) / 680); });
      l.name = name;
      l.west = {cityEast, z};
      l.east = {2400 + SHIFT, z};
      links.push_back(std::move(l));
    }
}
