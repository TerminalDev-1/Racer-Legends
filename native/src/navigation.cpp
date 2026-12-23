#include "navigation.hpp"
#include "world.hpp"

double east, south;
std::vector<Grid> grids;
std::vector<Place> places;
std::vector<Hood> hoods;

const Grid* district(double x, double z, double r) {
  for (auto& g : grids)
    if (x >= g.west - 9 + r && x <= g.east + 9 - r && z >= g.north - 9 + r && z <= g.south + 9 - r) return &g;
  return nullptr;
}
// Block centres, shared by the city mesh and the phone.
bool parkAt(double x, double z) {
  const bool uk = region == Region::uk;
  if (uk) {
    if ((x == 180 && z == 660) || (x == 420 && z == 780) || (x == 4500 + SHIFT && z == -60)) return true;
    if (x >= 2400 + SHIFT && (x == 2700 + SHIFT || z == -1500)) return true;
    // Eastside Park, around the Kingston Eye, and the green at the end of Elmwood.
    if ((x == 1140 && (z == -540 || z == -660)) || (x == 1020 && z == -660) || (x == 1260 && z == -540) || (x == 1380 && z == 900)) return true;
    if (x < 0 && ((x <= -660 && z >= 60 && z <= 420) || (x == -900 && z < -900) || (x == -420 && z == -900) || (x == -300 && z == -1260))) return true;
  }
  if (x == 420 && z == -300) return true;
  for (auto& l : lakes)
    if (l.x == x && l.z == z) return true;
  // Squares on the newer side of the other cities.
  if (!uk && ((x == 900 && (z == -540 || z == 300)) || (x == 1020 && z == -1260))) return true;
  return (region == Region::pk && x == 180 && z == -420) || (region == Region::in && x == 300 && z == -660) || (region == Region::us && x == 420 && z == -420);
}
const P* placeOf(const std::string& name) {
  for (auto& p : places)
    if (p.name == name) return &p.at;
  return nullptr;
}
static const char* const crossNames[] = {"Alder Road",  "Beech Grove", "Cedar Way",   "Linden Road", "Maple Drive",     "Oak Lane",   "Rowan Road",
                                         "Willow Walk", "Hazel Close", "Laurel Road", "Poplar Way",  "Sycamore Street", "Holly Lane"};
const Hood* neighbourhood(double x, double z) {
  for (auto& h : hoods)
    if (x > h.west - 8 && x < h.east + 8 && z > h.north - 8 && z < h.south + 8) return &h;
  return nullptr;
}
const Hood* hoodBlock(double x, double z) {
  for (auto& h : hoods)
    if (x > h.west && x < h.east && z > h.north && z < h.south) return &h;
  return nullptr;
}
bool stopSigned(double x, double z) { return std::fmod(std::fmod((x + z) / block, 3) + 3, 3) == 2; }
bool inside(double x, double z, double r) {
  if (bridgeAt(x, z, r)) return true;
  if (x > east && segment(x, z, r)) return true;
  return district(x, z, r) || onEstate(x, z, r);
}
bool road(double x, double z) {
  if (x < -7 && x > -233)
    for (auto& b : bridges)
      if (std::abs(z - b.z) <= 7.7) return true;
  if (x > east + 7.6 && segment(x, z, 1.05)) return true;
  if (z > EDGE && (yardAt(x, z) || speedway(x, z, 0.9))) return true;
  return district(x, z, 1.2) && std::min(std::abs(x - snap(x)), std::abs(z - snap(z))) <= 7.7;
}
Zone zone(P at) {
  const double x = at.x, z = at.z, yaw = util::or0(at.yaw), offX = std::abs(x - snap(x)), offZ = std::abs(z - snap(z));
  const bool uk = region == Region::uk, along = std::abs(std::cos(yaw)) > 0.7;
  const Bridge* bridge = bridgeAt(x, z);
  const Grid* here = district(x, z);
  if (z > south + 9) return roadInfo(x, z);
  if (z > EDGE + 60 && (!uk || x <= 728) && x <= east + 8) {
    const bool vertical = offX < offZ || (offX < 8 && along);
    return {streetName(vertical, std::max(0.0, snap(x) / block), std::max(EDGE + 120, snap(z))), x > 60 ? 30.0 : 40.0};
  }
  if (bridge) return {bridge->name, 30};
  if (hasWick() && x < -200) {
    static const char* const down[] = {"Sandy Lane", "Park Road", "Church Grove", "Station Road", "High Street, Hampton Wick", "Lower Teddington Road", "Barge Walk"};
    static const char* const across[] = {"Ferry Road",    "Broom Water",         "Manor Road",   "Twickenham Road", "Kingston Lane",  "Teddington Bridge Road", "Bushy Park Road",
                                         "Hampton Road",  "Vicarage Road",       "Seymour Road", "Glamorgan Road",  "Cedars Road",    "Kingston Bridge Road",   "School Lane",
                                         "Cross Street",  "Warner Avenue",       "Home Park Road", "Pavilion Terrace", "Longwater Road", "Seething Wells Lane",  "Portsmouth Way"};
    const bool vertical = offX < offZ || (offX < 8 && along);
    return {vertical ? util::pick(down, (snap(x) + 960) / 120) : util::pick(across, (snap(z) + 1800) / 120), vertical && x > -250 ? 40.0 : 30.0};
  }
  if (uk && here == &grids[2]) return {std::abs(z) < 8 ? "Hounslow High Street" : "Bath Road", 30};
  if (uk && x > 728 && x <= east + 8 && here == &grids[0]) {
    static const char* const down[] = {"Eastern Avenue", "Terminal Way", "Eden Street", "Orchard Road", "Kingsway", "Elm Avenue", "Eastern Parkway"};
    constexpr double n = double(std::size(crossNames));
    const std::string name = offX < offZ ? util::pick(down, (snap(x) - 720) / block) : util::pick(crossNames, std::fmod(std::fmod((snap(z) + 2400) / block, n) + n, n));
    return {name, neighbourhood(x, z) ? 20.0 : z < -1200 ? 50.0 : 30.0};
  }
  if (uk && x <= east + 8 && z > 360 && z <= EDGE + 60) {
    static const char* const down[] = {"Thames Walk", "Garden Lane", "Station Road", "Hotel Drive", "Museum Lane", "Hangar Lane", "South Circular"};
    static const char* const across[] = {"South Road", "Seething Wells Road", "Lido Drive", "Riverside Road", "Museum Way", "Southern Avenue"};
    return {offX < offZ ? util::pick(down, snap(x) / block) : util::pick(across, snap(z) / block - 3), 30};
  }
  if (grids.size() > 1 && here == &grids[1]) {
    static const char* const down[] = {"Palace Road", "Station Road", "Park Lane", "Queens Road", "High Road", "London Road"};
    static const char* const across[] = {"Whitton Road",    "Rugby Road",    "Richmond Road",  "Manor Road",      "Broad Street", "Park Road",
                                         "Chestnut Avenue", "Victoria Road", "Claremont Road", "Portsmouth Road", "South Lane"};
    return {offX < offZ ? util::pick(down, (snap(x) - 2400 - SHIFT) / 120) : util::pick(across, (snap(z) + 2040) / 120), 30};
  }
  if (x > east + 8) return roadInfo(x, z);
  // At a junction the direction of travel decides which road counts.
  const bool avenue = offX <= 7.7 ? offZ > 7.7 || along : offZ > 7.7;
  if (x > 472 && x < 728 && z > -8) return {"Old Town", 20};
  if (x > 232 && x < 488 && z > -488 && z < -232) return {"City Center", 20};
  if (!avenue) return {"the cross streets", 30};
  if (x < 60) return {world->river, 40};
  return z < -1200 ? Zone{"the northern avenues", 50} : Zone{"the avenues", 30};
}

static P mix(P a, P b, double t) { return {a.x + (b.x - a.x) * t, a.z + (b.z - a.z) * t}; }
static bool same(P a, P b) { return a.x == b.x && a.z == b.z; }
static void join(std::vector<P>& path, const std::vector<P>& more, size_t skip = 0) { path.insert(path.end(), more.begin() + std::ptrdiff_t(std::min(skip, more.size())), more.end()); }

Route route(P start, const std::string& name) {
  const P goal = *placeOf(name);
  // Places halfway along an avenue: stop at the kerb outside.
  if (std::fmod(goal.z, block) != 0 && district(goal.x, goal.z)) {
    const double avenue = snap(goal.x);
    if (distance(start, goal) < 0.01) return followRoad(name, {start});
    const P entry{avenue, (start.z < goal.z ? std::floor(goal.z / block) : std::ceil(goal.z / block)) * block};
    std::vector<P> points = std::abs(start.x - avenue) <= 7.7 ? std::vector<P>{start} : streetNodes(start, entry);
    const P from = points.back();
    const double way = util::sign(from.z - goal.z);
    if (std::abs(from.z - goal.z) > 25) {
      points.push_back({avenue + laneSign * way * 2.2, goal.z + way * 20});
      // Straighten along the kerb before stopping at the departures doors.
      if (name == "Airport") points.push_back({goal.x, goal.z + way * 6});
    }
    points.push_back(goal);
    return followRoad(name, points);
  }
  return followRoad(name, streetNodes(start, goal));
}
std::vector<P> streetNodes(P start, P goal) {
  const bool uk = region == Region::uk;
  const Grid *from = district(start.x, start.z), *to = district(goal.x, goal.z), *far3 = hasWick() ? &grids[3] : nullptr;
  if (!from && bridgeAt(start.x, start.z)) {
    const double z = bridgeAt(start.x, start.z)->z;
    const bool west = far3 && to == far3;
    const double way = west ? -1 : 1, lane = z + way * laneSign * 2.2;
    const P shore{west ? -240.0 : 0.0, z, PI / 2};
    const auto rest = streetNodes(shore, goal);
    std::vector<P> path{start};
    if (std::abs(shore.x - start.x) > 40) path.push_back({start.x + way * 20, lane});
    if (rest.size() > 1) {
      path.push_back({shore.x, lane});
      join(path, rest, 1);
    } else
      path.push_back(goal);
    return path;
  }
  if (!from) {
    if (onEstate(start.x, start.z)) {
      auto path = wayOut(start.x, start.z);
      const P last = path.back();
      join(path, streetNodes({last.x, last.z, 0}, goal), 1);
      return path;
    }
    const Link* edge = segment(start.x, start.z);
    const bool named = edge && !edge->name.empty();
    if (!named && !uk && same(goal, airport)) return expressNodes(start, goal);
    const P exit = named ? (to == &grids[1] ? edge->east : edge->west) : grids.size() > 2 && to == &grids[2] ? motorwayEnd : junction;
    auto path = expressNodes(start, exit, named ? *edge : motorway());
    join(path, streetNodes({exit.x, exit.z, PI / 2}, goal), 1);
    return path;
  }
  // Over the river, by the bridge that costs the least driving.
  if (far3 && from != to && (from == far3 || to == far3)) {
    const double near = from == far3 ? -240 : 0, far = -240 - near, way = util::sign(far - near);
    const P other = from == &grids[0] || from == far3 ? start : junction, last = to == &grids[0] || to == far3 ? goal : junction;
    auto cost = [&](const Bridge& e) { return std::abs(other.z - e.z) + 1.01 * std::abs(last.z - e.z); };
    const Bridge* best = &bridges[0];
    for (auto& b : bridges)
      if (cost(b) < cost(*best)) best = &b;
    const double z = best->z, lane = z + way * laneSign * 2.2;
    const auto rest = streetNodes({far, z, PI / 2}, goal);
    auto path = streetNodes(start, {near, z});
    path.pop_back();
    path.push_back({near, lane});
    path.push_back({near + way * 30, lane});
    path.push_back({far - way * 30, lane});
    if (rest.size() > 1) {
      path.push_back({far, lane});
      join(path, rest, 1);
    } else
      path.push_back(goal);
    return path;
  }
  if (!uk && same(goal, airport)) {
    auto path = streetNodes(start, junction);
    join(path, expressNodes(junction, goal), 1);
    return path;
  }
  if (from != to && to) {
    P entry, exit;
    const Link* trunk = &motorway();
    if (from == &grids[2] || to == &grids[2]) {
      entry = from == &grids[2] ? motorwayEnd : junction;
      exit = from == &grids[2] ? junction : motorwayEnd;
    } else {
      // Break equal-distance ties in favour of the road nearest the destination.
      auto cost = [&](const Link& e) { return std::abs(start.z - e.west.z) + 1.01 * std::abs(goal.z - e.west.z); };
      trunk = bypassesBegin();
      for (auto e = bypassesBegin(); e != bypassesEnd(); e++)
        if (cost(*e) < cost(*trunk)) trunk = e;
      entry = from == &grids[0] ? trunk->west : trunk->east;
      exit = from == &grids[0] ? trunk->east : trunk->west;
    }
    auto path = streetNodes(start, entry);
    join(path, expressNodes(entry, exit, *trunk), 1);
    join(path, streetNodes({exit.x, exit.z, PI / 2}, goal), 1);
    return path;
  }
  const double x = snap(start.x), z = snap(start.z), dx = goal.x - start.x, dz = goal.z - start.z, sx = util::sign(dx), sz = util::sign(dz);
  // An unset yaw compares false, as it does in the original.
  const bool vertical = std::abs(start.x - x) <= 7.7 && (std::abs(start.z - z) > 7.7 || (goal.z != z && (goal.x == x || std::abs(std::cos(start.yaw)) > 0.7)));
  std::vector<P> nodes{{start.x, start.z}}, via;
  // Follow the local lane on long straights, merging gently from a manual start.
  const double laneX = x - sz * laneSign * 2.2, laneZ = z + sx * laneSign * 2.2, crossX = goal.x - sz * laneSign * 2.2, crossZ = goal.z + sx * laneSign * 2.2;
  if (vertical) {
    if (std::abs(dz) > 80) via.push_back({laneX, start.z + sz * 35});
    if (goal.x != x) via.push_back({laneX, crossZ});
    else if (std::abs(dz) > 80) via.push_back({laneX, goal.z - sz * 35});
    if (std::abs(dx) > 80) via.push_back({goal.x - sx * 35, crossZ});
  } else {
    if (std::abs(dx) > 80) via.push_back({start.x + sx * 35, laneZ});
    if (goal.z != z) via.push_back({crossX, laneZ});
    else if (std::abs(dx) > 80) via.push_back({goal.x - sx * 35, laneZ});
    if (std::abs(dz) > 80) via.push_back({crossX, goal.z - sz * 35});
  }
  via.push_back(goal);
  for (auto& p : via)
    if (distance(nodes.back(), p) > 0.001) nodes.push_back(p);
  return nodes;
}
Route followRoad(const std::string& name, const std::vector<P>& waypoints) {
  Route r;
  r.name = name;
  auto& nodes = r.nodes;
  for (auto& w : waypoints)
    if (nodes.empty() || distance(nodes.back(), w) > 0.001) nodes.push_back({w.x, w.z});
  std::vector<P> points{nodes[0]};
  for (size_t i = 1; i + 1 < nodes.size(); i++) {
    const P a = nodes[i - 1], b = nodes[i], c = nodes[i + 1];
    // Start turning inside the junction, clear of the stopped outer lane.
    const bool corner = district(b.x, b.z) && std::abs(b.x - snap(b.x)) < 8 && std::abs(b.z - snap(b.z)) < 8;
    const double radius = std::min({corner ? 6.0 : 13.0, distance(a, b) * 0.48, distance(b, c) * 0.48});
    const P p = mix(b, a, radius / distance(a, b)), q = mix(b, c, radius / distance(b, c));
    for (int j = 0; j <= 12; j++) {
      const double t = j / 12.0;
      points.push_back(mix(mix(p, b, t), mix(b, q, t), t));
    }
  }
  if (nodes.size() > 1) points.push_back(nodes.back());
  for (size_t i = 0; i < points.size(); i++) {
    if (i) r.length += distance(points[i - 1], points[i]);
    r.path.push_back({points[i].x, points[i].z, r.length});
  }
  r.goal = r.path.back();
  for (size_t i = 1; i + 1 < r.path.size(); i++) {
    const P p = r.path[i];
    if (std::abs(angle(bearing(r.path[i - 1], p) - bearing(p, r.path[i + 1]))) > (district(p.x, p.z, -6) ? 0.01 : 0.13)) r.bends.push_back(r.path[i]);
  }
  return r;
}
P Route::at(double to) const {
  size_t i = 1, hi = path.size();
  while (i < hi) {
    const size_t mid = (i + hi) / 2;
    if (path[mid].s < to) i = mid + 1;
    else hi = mid;
  }
  if (i >= path.size()) return path.back();
  const Point &a = path[i - 1], &b = path[i];
  return mix(a, b, (to - a.s) / (b.s - a.s));
}
double autopilot(P& car, Route& nav, double speed, double dt) {
  const double remaining = nav.length - nav.s;
  if (nav.s == 0 && remaining > 0.01) {
    const double delta = angle(bearing(car, nav.at(3)) - car.yaw);
    if (std::abs(delta) > 0.12) {
      car.yaw += util::sign(delta) * std::min(std::abs(delta), dt * 1.6);
      return std::max(0.0, speed - 25 * dt);
    }
  }
  double turnLimit = INF;
  for (auto& p : nav.bends)
    if (p.s >= nav.s) {
      turnLimit = std::sqrt(36 + 7 * (p.s - nav.s));
      break;
    }
  const double target = std::min({std::isnan(nav.limit) ? std::min(60.0, limitAt(car)) * 0.443 : nav.limit, turnLimit, nav.through ? INF : std::sqrt(7 * remaining)});
  const double v = std::max(speed / 3.6 - 6 * dt, std::min(speed / 3.6 + 3.6 * dt, target));
  nav.s = std::min(nav.length, nav.s + v * dt);
  const P pos = nav.at(nav.s);
  const double yaw = bearing(nav.at(std::max(0.0, nav.s - 0.1)), nav.at(std::min(nav.length, nav.s + 3)));
  if (remaining > 0.001) car.yaw += util::clamp(angle(yaw - car.yaw), -2.6 * dt, 2.6 * dt);
  car.x = pos.x;
  car.z = pos.z;
  return nav.s == nav.length && !nav.through ? 0 : v * 3.6;
}
void startNavigation() {
  const bool uk = region == Region::uk;
  east = cityEast;
  south = SOUTH;
  grids = {{0, east, north, south}};
  if (uk) {
    grids.push_back({2400 + SHIFT, 3000 + SHIFT, -2040, -840});
    grids.push_back({motorwayEnd.x, 4680 + SHIFT, -240, 240});
    grids.push_back(wick);
  }
  places.clear();
  // A name that comes back later moves the place, as in the original object.
  auto add = [](const std::string& name, double x, double z) {
    for (auto& p : places)
      if (p.name == name) return void(p.at = {x, z});
    places.push_back({name, {x, z}});
  };
  add("Airport", airport.x, airport.z);
  if (uk) {
    const struct {
      const char* name;
      double x, z;
    } list[] = {{"Big Ben", 117.8, -25}, {"Airport Hotel", 840, 120}, {"South Station", 240, 480}, {"Riverside Gardens", 120, 720}, {"Aviation Museum", 600, 840},
                {"Hounslow", 4440 + SHIFT, 0}, {"Hounslow Heath", 4560 + SHIFT, -120}, {"West End Market", 4560 + SHIFT, 120}, {"Hampton Court", 2520 + SHIFT, -960},
                {"Bushy Park", 2640 + SHIFT, -1440}, {"Twickenham Stadium", 2760 + SHIFT, -1920}, {"Surbiton", 2880 + SHIFT, -1080}, {"Richmond Green", 2520 + SHIFT, -1800},
                {"New Malden", 2880 + SHIFT, -1560}, {"Kingston Eye", 960, -480}, {"Eastside Park", 1200, -600}, {"Elmwood", 1200, 480}, {"Coombe Hill", 1200, -1320},
                {"Eden Walk", 840, -240}, {"Kingston University", 360, 240}, {"Chessington", 600, -2040}, {"Hampton Wick", -480, -360}, {"Teddington Lock", -240, -1200}, {"Home Park", -720, 240}};
    for (auto& p : list) add(p.name, p.x, p.z);
  } else if (region == Region::pk) {
    add("Minar e Pakistan", 240, -240);
    add("Badshahi Mosque", 480, -600);
  } else if (region == Region::in) {
    add("Taj Mahal Palace", 120, -240);
    add("Rajabai Clock Tower", 360, -480);
  }
  static const double sights[5][2] = {{240, 0}, {0, -360}, {360, -240}, {480, -1080}, {120, 0}};
  for (int i = 0; i < 5; i++) add(world->sights[i], sights[i][0], sights[i][1]);
  add("Garage", 127, -60);
  add("City Center", 360, -360);
  add("Marina", 0, -720);
  add("Central Park", 480, -240);
  add("Old Town", 600, 120);
  add("North Pier", 0, -2280);
  add(world->river, 0, 0);
  for (auto& p : newPlaces) add(p.name, p.at.x, p.at.z);
  hoods.clear();
  if (uk) hoods = {{"Elmwood", 960, 1440, 240, 840, false}, {"Coombe Hill", 1080, 1440, -1560, -1200, true}, {"Berrylands", 960, 1440, 1080, 1560, false}};
}
