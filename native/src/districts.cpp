#include "districts.hpp"
#include "world.hpp"

double EDGE, SOUTH;
static const LocalNames locals[4] = {
    {"Thames Docks", "Surbiton Night Market", "Cromwell Road Bus Station", "Kingston Hospital", "Kingston Police Station", "Vic’s Scrapyard", "Riverside Funfair", "Thunder Mile",
     "Surbiton Fire Station", "Kingsmeadow Stadium", "Tolworth Lake", "Thames Speedway", "THAMES TRADER"},
    {"Ravi Dry Port", "Food Street", "Lari Adda", "Mayo Hospital", "Civil Lines Police Station", "Bilal Ganj Scrapyard", "Joyland", "Toofan", "Rescue Station", "Gaddafi Stadium",
     "Greater Iqbal Lake", "Ravi Speedway", "RAVI STAR"},
    {"Sassoon Docks", "Chor Bazaar", "Dadar Bus Depot", "KEM Hospital", "Colaba Police Station", "Kurla Scrapyard", "Juhu Funfair", "Monsoon", "Byculla Fire Station",
     "Wankhede Stadium", "Powai Lake", "Marine Speedway", "KONKAN QUEEN"},
    {"Red Hook Terminal", "Canal Street Market", "Port Authority", "Bellevue Hospital", "One Police Plaza", "Willets Point Scrapyard", "Coney Island", "Cyclone",
     "Engine 54 Firehouse", "Yankee Stadium", "Prospect Lake", "Hudson Speedway", "HUDSON TRADER"},
};
const LocalNames* names = &locals[0];

// Streets in the new quarter, from the river inland and from the old edge down.
using Names = std::vector<const char*>;
static const Names streets[4][2] = {
    {{"Thames Walk", "Garden Lane", "Station Road", "Hotel Drive", "Museum Lane", "Hangar Lane", "South Circular"},
     {"Dock Road", "Ewell Road", "Hook Road", "Lakeside", "Fairfield Way", "Speedway Road"}},
    {{"Ravi Road", "Circular Road", "Mall Road", "Jail Road", "Ferozepur Road", "Canal Bank Road", "Multan Road", "Raiwind Road", "Defence Road", "Ring Road"},
     {"Port Road", "Gowalmandi Road", "Abbot Road", "Lake Road", "Joyland Road", "Speedway Road"}},
    {{"Marine Drive", "Colaba Causeway", "MG Road", "Hill Road", "Linking Road", "SV Road", "LBS Marg", "Link Road", "Eastern Express", "Palm Beach Road"},
     {"Dock Road", "Mohammed Ali Road", "Tilak Road", "Powai Road", "Juhu Tara Road", "Speedway Road"}},
    {{"West Street", "Broadway", "Hudson Street", "Canal Street", "Bowery", "Lafayette Street", "Flatbush Avenue", "Ocean Parkway", "Bedford Avenue", "Atlantic Avenue"},
     {"Van Brunt Street", "Grand Street", "Delancey Street", "Prospect Drive", "Surf Avenue", "Speedway Road"}},
};
std::string streetName(bool vertical, double i, double z) {
  const Names* s = streets[int(region)];
  return vertical ? util::pick(s[0], i) : util::pick(s[1], util::round((z - EDGE) / 120) - 1);
}

// Each block by its middle, with the point on the street its name leads to.
static double row(int n) { return EDGE + 60 + 120 * n; }
std::vector<Quarter> quarter;
const Quarter& blockOf(const std::string& kind) {
  for (auto& q : quarter)
    if (q.kind == kind) return q;
  return quarter.front();
}
std::string quarterAt(double x, double z) {
  for (auto& q : quarter)
    if (q.x == x && q.z == z) return q.kind;
  return "";
}
std::vector<P> lakes;
std::vector<Place> newPlaces;

static const Yard plans[] = {
    // Containers are 12.2 by 2.44 m.
    {"docks", {{'e', 0}, {'s', 8}},
     {{-20, -41, 38, 5, 3}, {26, -41, 26, 5, 2}, {-43.4, -8, 5, 38, 4}, {-43.4, 32, 5, 26, 2}, {-14, 41, 26, 5, 3}, {36, 41, 13, 5, 2}, {40, -24, 5, 13, 1}}},
    {"docks2", {{'n', 8}, {'e', 0}},
     {{-26, 34, 38, 18, 0}, {-43.4, -22, 5, 38, 3}, {-22, -18, 13, 5, 2}, {-22, -4, 26, 5, 3}, {16, 20, 26, 5, 2}, {27, -30, 13, 5, 3}, {34, 36, 13, 5, 1}}},
    {"scrap", {{'e', 0}, {'w', 0}}, {{-25, -34, 34, 16}, {22, -36, 24, 12}, {-30, 32, 22, 20}, {6, 36, 18, 12}, {34, 30, 14, 18}, {-4, -8, 7, 7}}},
    {"bus", {{'w', 0}, {'e', 0}},
     {{0, -36, 80, 16}, {0, 20, 60, 5}, {0, 36, 60, 5}, {0, -14, 60, 5}, {-14, -18.2, 11.4, 2.8}, {12, -18.2, 11.4, 2.8}, {-6, 24.4, 11.4, 2.8}, {14, 15.8, 11.4, 2.8}}},
    {"police", {{'w', 0}}, {{14, 0, 56, 74}, {-14.8, -30, 3, 6}, {-36, -36.9, 4.9, 2.1}, {-36, -33.5, 4.9, 2.1}, {-36, -26.7, 4.9, 2.1}, {-36, -19.9, 4.9, 2.1}}},
    {"hospital", {{'e', 0}}, {{-14, 0, 58, 78}, {34, -34, 2.2, 5}, {34, 32, 2.2, 5}}},
    {"fire", {{'e', 0}}, {{-16, 0, 52, 66}, {27, -24, 9, 2.8}, {27, -36, 9, 2.8}}},
};
std::vector<Yard> yards;
// Whether a point is on open ground inside a yard or on the ramp of a gate.
const Yard* yardAt(double x, double z, double r) {
  constexpr double GATE = 7;
  const double mx = std::floor(x / 120) * 120 + 60, mz = std::floor(z / 120) * 120 + 60;
  const Yard* y = nullptr;
  for (auto& o : yards)
    if (o.x == mx && o.z == mz) y = &o;
  if (!y) return nullptr;
  const double u = x - y->x, v = z - y->z;
  if (std::abs(u) > HALF - r || std::abs(v) > HALF - r) {
    for (auto& g : y->gates) {
      const double out = g.side == 'e' ? u : g.side == 'w' ? -u : g.side == 's' ? v : -v, along = g.side == 'e' || g.side == 'w' ? v : u;
      if (out > 0 && std::abs(along - g.at) < GATE - r) return y;
    }
    return nullptr;
  }
  for (auto& s : y->solid)
    if (std::abs(u - s.u) < s.w / 2 + r && std::abs(v - s.v) < s.l / 2 + r) return nullptr;
  return y;
}

// ---- The circuit -----------------------------------------------------------
Circuit circuit;
constexpr double CELL = 24;
static long long cellOf(double cx, double cz) { return (long long)(cx * 10000 + cz); }
static double mix4(double a, double b, double c, double d, double t) {
  return 0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t * t * t);
}
P Circuit::at(double s) const {
  const size_t count = nodes.size();
  const double t = std::fmod(std::fmod(std::fmod(s, length) + length, length) / step, double(count)), i = std::floor(t);
  const Node &p = nodes[size_t(i)], &q = nodes[(size_t(i) + 1) % count];
  return {p.x + (q.x - p.x) * (t - i), p.z + (q.z - p.z) * (t - i), std::atan2(p.x - q.x, p.z - q.z)};
}
double Circuit::bend(double s) const { return util::wrap(at(s + 6).yaw - at(s - 6).yaw) / 12; }
std::optional<Circuit::Near> Circuit::nearest(double x, double z) const {
  std::optional<Near> best;
  auto cell = cells.find(cellOf(std::floor(x / CELL), std::floor(z / CELL)));
  if (cell == cells.end()) return best;
  for (int i : cell->second) {
    const Node &p = nodes[size_t(i)], &q = nodes[size_t(i + 1) % nodes.size()];
    const double ux = q.x - p.x, uz = q.z - p.z, t = util::clamp(((x - p.x) * ux + (z - p.z) * uz) / (ux * ux + uz * uz), 0, 1), dx = x - p.x - ux * t, dz = z - p.z - uz * t,
                 d = std::hypot(dx, dz), side = util::sign(ux * dz - uz * dx);
    if (!best || d < best->d) best = Near{d, p.s + t * step, side ? side : 1};
  }
  return best;
}
static void layCircuit() {
  // Control points in metres from the old city corner, clockwise from the line.
  static const double outline[][2] = {{250, 130}, {340, 130}, {440, 130}, {540, 130}, {640, 137}, {716, 176}, {728, 248}, {676, 300}, {596, 290}, {530, 246}, {456, 232}, {404, 272}, {424, 336},
                                      {508, 366}, {556, 420}, {512, 478}, {408, 492}, {296, 486}, {190, 470}, {104, 420}, {82, 346},  {116, 290}, {150, 242}, {132, 192}, {168, 144}};
  constexpr int n = int(std::size(outline));
  std::vector<P> raw;
  for (int i = 0; i < n; i++)
    for (int j = 0; j < 40; j++) {
      auto o = [&](int k, int axis) { return outline[(i + k + n) % n][axis] + (axis ? SOUTH : 0); };
      raw.push_back({mix4(o(-1, 0), o(0, 0), o(1, 0), o(2, 0), j / 40.0), mix4(o(-1, 1), o(0, 1), o(1, 1), o(2, 1), j / 40.0)});
    }
  // Even steps of about four metres.
  double total = 0;
  std::vector<double> reach;
  for (size_t i = 0; i < raw.size(); i++) {
    const P& q = raw[(i + 1) % raw.size()];
    reach.push_back(total);
    total += std::hypot(q.x - raw[i].x, q.z - raw[i].z);
  }
  const int count = int(util::round(total / 4));
  circuit = Circuit();
  size_t i = 0;
  for (int k = 0; k < count; k++) {
    const double s = (k * total) / count;
    while (i < raw.size() - 1 && reach[i + 1] <= s) i++;
    const P &p = raw[i], &q = raw[(i + 1) % raw.size()];
    const double t = (s - reach[i]) / ((i + 1 < reach.size() ? reach[i + 1] : total) - reach[i]);
    circuit.nodes.push_back({p.x + (q.x - p.x) * t, p.z + (q.z - p.z) * t, s});
  }
  circuit.length = total;
  circuit.step = total / count;
  for (int k = 0; k < count; k++)
    for (int u = -1; u <= 1; u++)
      for (int v = -1; v <= 1; v++) circuit.cells[cellOf(std::floor(circuit.nodes[size_t(k)].x / CELL) + u, std::floor(circuit.nodes[size_t(k)].z / CELL) + v)].push_back(k);
}
Area paddock, estate;
static P entryTo() { return {360, SOUTH + 130}; }
// Where a car can go: the track and its verge, the road in and the paddock.
bool speedway(double x, double z, double r) {
  if (z < SOUTH + 5 || z > SOUTH + 540 || x < 20 || x > 800) return false;
  const P entry = entryTo();
  if (std::abs(x - entry.x) < 7.7 - r && z < entry.z) return true;
  if (x > entry.x && x < paddock.east - r && z > paddock.north + r && z < paddock.south - r && x < paddock.east) {
    if (x > paddock.west + r) return true;
    if (std::abs(z - (paddock.north + paddock.south) / 2) < 8 - r) return true;
  }
  auto near = circuit.nearest(x, z);
  return near && near->d < VERGE - r;
}
// The whole estate, for walking about, the terrain and the map.
bool onEstate(double x, double z, double r) { return x > estate.west + r && x < estate.east - r && z >= estate.north - 1 && z < estate.south - r; }
// Back to the gate from anywhere on the circuit, the way the cars go round.
std::vector<P> wayOut(double x, double z) {
  const P entry = entryTo();
  if (std::abs(x - entry.x) < 7.7 && z < entry.z - 14) return {{x, z}, {360, SOUTH}};
  if (x > entry.x && x < paddock.east + 1 && z < paddock.south + 1 && z > paddock.north - 1) {
    const double mid = (paddock.north + paddock.south) / 2;
    return {{x, z}, {382, mid}, {360, mid}, {360, SOUTH}};
  }
  auto near = circuit.nearest(x, z);
  const double home = circuit.nearest(entry.x, entry.z)->s, from = near ? near->s : home, left = std::fmod(std::fmod(home - from, circuit.length) + circuit.length, circuit.length);
  std::vector<P> path{{x, z}};
  for (double d = 24; d < left - 12; d += 12) {
    const P p = circuit.at(from + d);
    path.push_back({p.x, p.z});
  }
  path.push_back({360, entry.z - 16});
  path.push_back({360, SOUTH});
  return path;
}
void startDistricts() {
  EDGE = region == Region::uk ? 960 : 360;
  SOUTH = EDGE + 720;
  names = &locals[int(region)];
  const LocalNames& n = *names;
  struct Plan {
    const char* kind;
    double x;
    int row;
    double stop;
    const char* name;
  };
  // The second block of the docks has no name of its own, and no stop.
  const Plan list[] = {{"docks", 60, 1, 120, n.docks}, {"docks2", 60, 2, 0, ""}, {"market", 300, 0, 360, n.market}, {"bus", 540, 0, 480, n.bus}, {"hospital", 420, 1, 480, n.hospital},
                       {"police", 660, 1, 600, n.police}, {"scrap", 180, 2, 240, n.scrap}, {"fair", 420, 3, 360, n.fair}, {"coaster", 540, 3, 600, n.coaster}, {"fire", 660, 3, 720, n.fire},
                       {"stadium", 180, 4, 240, n.stadium}};
  quarter.clear();
  // By the kerb on their own side of the avenue.
  for (auto& q : list) quarter.push_back({q.kind, q.x, row(q.row), q.stop != 0, {q.stop + util::sign(q.x - q.stop) * 4.6, row(q.row)}, q.name});
  lakes = {{420, row(2)}, {540, row(2)}};
  newPlaces.clear();
  for (auto& q : quarter)
    if (q.stops) newPlaces.push_back({q.name, q.stop});
  newPlaces.push_back({n.lake, {480, row(2)}});
  newPlaces.push_back({n.speedway, {360, SOUTH}});
  yards.assign(std::begin(plans), std::end(plans));
  for (auto& y : yards) {
    y.x = blockOf(y.kind).x;
    y.z = blockOf(y.kind).z;
  }
  layCircuit();
  paddock = {372.7, 452, SOUTH + 34, SOUTH + 98};
  estate = {30, 790, SOUTH + 9, SOUTH + 540};
}
