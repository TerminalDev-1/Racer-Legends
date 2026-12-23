#include "directions.hpp"
#include "network.hpp"
#include "world.hpp"
#include <queue>
#include <unordered_map>

static P snapped(P car, double x, double z) { return {x, z, car.yaw}; }
// Outside town, a turn means the next slip road on this side.
static std::optional<Route> onTheMotorway(P car, const Order& request, double speed) {
  const Link* edge = segment(car.x, car.z);
  const int dir = -int(util::sign(std::sin(car.yaw))), side = request.side == "right" ? 1 : -1;
  if (!edge || !dir || request.mode == "Landmark" || request.building) return std::nullopt;
  if (request.mode == "Turn") {
    if (edge != &motorway() || side != laneSign) return std::nullopt;
    const Link* slip = util::find(links, [&](auto& l) { return l.dir == dir; });
    const double merge = dir > 0 ? slip->start : slip->end, left = (merge - car.x) * dir;
    if (left < 25 || left > 420) return std::nullopt;
    std::vector<P> points{car};
    for (double x = car.x + dir * 10; (x - merge) * dir < 260; x += dir * 10)
      points.push_back({x, (x - merge) * dir < 0 ? edge->at(x) + laneSign * dir * edge->lanes[2] : slip->at(x)});
    Route turn = followRoad("Turn " + request.side, points);
    turn.through = true;
    turn.limit = 18;
    return turn;
  }
  if (request.mode != "Park" || (!edge->dir && side != laneSign)) return std::nullopt;
  const double metres = 30 + std::pow(speed / 3.6, 2) / 10, offset = car.z - edge->at(car.x);
  std::vector<P> points{car};
  for (int n = 1; n <= 10; n++) {
    const double x = car.x + dir * metres * n / 10, z = edge->at(x) + offset + (dir * side * (edge->width - 1.5) - offset) * n / 10;
    if (!road(x, z)) return std::nullopt;
    points.push_back({x, z});
  }
  return followRoad("Parking · " + request.side, points);
}
std::optional<Route> nearby(P car, const Order& request, const std::vector<Block4>& buildings, double speed) {
  if (car.x > 728 && !district(car.x, car.z)) return onTheMotorway(car, request, speed);
  // The next junction and kerb in the car's own street.
  const double yaw = util::round(car.yaw / (PI / 2)) * PI / 2, fx = -util::round(std::sin(yaw)), fz = -util::round(std::cos(yaw)), rx = -fz, rz = fx;
  const double side = request.side == "right" ? 1 : -1, center = fx ? snap(car.z) * rz : snap(car.x) * rx, start = fx * car.x + fz * car.z;
  auto point = [&](double advance, double lateral) { return snapped({}, fx * (start + advance) + rx * (center + lateral), fz * (start + advance) + rz * (center + lateral)); };
  auto open = [](P p) { return road(p.x, p.z); };
  const double clearance = std::pow(speed / 3.6, 2) / 12;
  if (request.mode == "Turn") {
    const double junction = std::ceil((start + std::max(8., clearance + 8)) / block) * block - start;
    const P end = point(junction - side * laneSign * 2.2, side * 24);
    if (!open(end)) return std::nullopt;
    std::vector<P> points{car};
    if (junction > 55) points.push_back(point(junction - 34, laneSign * 2.2));
    points.push_back(point(junction - side * laneSign * 2.2, laneSign * 2.2));
    points.push_back(end);
    Route nav = followRoad("Turn " + request.side, points);
    nav.through = true;
    nav.limit = util::clamp(speed / 3.6, 8, 19);
    return nav;
  }
  if (request.mode == "Landmark")
    // The next one on this street. Most junctions have lights instead.
    for (double stop = std::ceil((start + clearance + 16) / block) * block - start - 14;; stop += block) {
      const P goal = point(stop, laneSign * 2.2), junction = point(stop + 14, 0);
      if (!open(goal) || !open(junction)) return std::nullopt;
      if (stopSigned(snap(junction.x), snap(junction.z))) return followRoad("Stop sign", {car, goal});
    }
  double advance = 20 + clearance;
  if (request.building) {
    double best = INF;
    for (auto& b : buildings) {
      const double along = fx * b.x + fz * b.z - start, across = side * (rx * b.x + rz * b.z - center);
      if (along > clearance + 6 && along <= 180 && across > 9 && across < 48) best = std::min(best, along);
    }
    if (best == INF) return std::nullopt;
    advance = best;
  } else if (std::abs(start + advance - snap(start + advance)) < 16)
    advance += 32;
  const P goal = point(advance, side * 7.55);
  if (!open(goal)) return std::nullopt;
  std::vector<P> points{car};
  if (advance > 42) points.push_back(point(advance - 30, laneSign * 2.2));
  points.push_back(point(advance - std::min(18., advance * 0.65), side * 4));
  points.push_back(point(advance - 3, side * 7.55));
  points.push_back(goal);
  return followRoad("Parking · " + request.side, points);
}

// A search over a grid of two metres. It favours progress along the avenues.
std::optional<Route> footpath(P from, const std::string& name, const std::function<bool(double, double)>& allowed, std::optional<P> to) {
  const P goal = to ? *to : name == "Garage" ? P{133, -60} : *placeOf(name);
  auto free = [&](P a, P b) {
    const int n = int(std::ceil(distance(a, b) / 0.65));
    for (int i = 1; i <= n; i++)
      if (!allowed(a.x + (b.x - a.x) * i / n, a.z + (b.z - a.z) * i / n)) return false;
    return true;
  };
  struct Step {
    P at;
    double g;
    int parent;
  };
  struct Open {
    double f;
    int step;
    bool operator<(const Open& o) const { return f > o.f || (f == o.f && step > o.step); }
  };
  std::vector<Step> steps{{{from.x, from.z}, 0, -1}};
  std::priority_queue<Open> open;
  std::unordered_map<long long, double> cost;
  auto key = [](P p) { return (long long)std::llround(p.x) * 100000 + std::llround(p.z); };
  auto add = [&](P p, int parent, double g) {
    auto [it, fresh] = cost.try_emplace(key(p), g);
    if (!fresh && it->second <= g) return;
    it->second = g;
    steps.push_back({p, g, parent});
    open.push({g + 1.14 * (std::abs(goal.x - p.x) + std::abs(goal.z - p.z)), int(steps.size()) - 1});
  };
  if (distance(from, goal) < 3) return std::nullopt;
  for (double x = util::round(from.x / 2) * 2 - 2; x <= from.x + 3; x += 2)
    for (double z = util::round(from.z / 2) * 2 - 2; z <= from.z + 3; z += 2)
      if (free(from, {x, z})) add({x, z}, 0, distance(from, {x, z}));
  while (!open.empty()) {
    const int at = open.top().step;
    open.pop();
    const Step s = steps[size_t(at)];
    if (cost[key(s.at)] < s.g) continue;
    if (distance(s.at, goal) < 3) {
      std::vector<P> stops;
      for (int i = at; i >= 0; i = steps[size_t(i)].parent) stops.push_back(steps[size_t(i)].at);
      std::reverse(stops.begin(), stops.end());
      Route r;
      r.name = name;
      r.foot = true;
      r.path = {{from.x, from.z, 0}};
      // Straight on for as far as nothing is in the way.
      for (size_t i = 0; i + 1 < stops.size();) {
        size_t j = std::min(stops.size() - 1, i + 40);
        while (j > i + 1 && !free(stops[i], stops[j])) j--;
        r.length += distance(stops[i], stops[j]);
        if (r.length > r.path.back().s) r.path.push_back({stops[j].x, stops[j].z, r.length});
        i = j;
      }
      r.goal = r.path.back();
      return r;
    }
    for (const auto& [dx, dz] : {std::pair{2, 0}, {-2, 0}, {0, 2}, {0, -2}}) {
      const P next{s.at.x + dx, s.at.z + dz};
      const auto it = cost.find(key(next));
      if ((it == cost.end() || it->second > s.g + 2) && free(s.at, next)) add(next, at, s.g + 2);
    }
  }
  return std::nullopt;
}
bool followFootpath(Walker& w, Route& nav, double dt) {
  const auto [rate, stride] = gait(w);
  const double moved = std::min(nav.length - nav.s, stride * rate * dt);
  nav.s += moved;
  while (nav.index + 1 < nav.path.size() && nav.path[nav.index].s < nav.s) nav.index++;
  const auto &a = nav.path[nav.index - 1], &b = nav.path[nav.index];
  const double t = (nav.s - a.s) / (b.s - a.s);
  w.x = a.x + (b.x - a.x) * t;
  w.z = a.z + (b.z - a.z) * t;
  w.yaw = bearing(a, b);
  w.progress += moved / stride;
  while (w.progress >= 1 - 1e-9) {
    w.progress = std::max(0., w.progress - 1);
    w.steps++;
  }
  w.bob = 0.021 * std::sin(PI * w.progress);
  if (nav.length - nav.s >= 1e-9) return false;
  w.stop();
  if (nav.name == "Garage") w.yaw = -PI / 2;
  return true;
}

static std::string whole(double n) { return std::to_string(int(util::round(n))); }
std::string describe(const Order& a) {
  const auto& m = a.mode;
  if (m == "Navigate") return (a.travel == "walk" ? "Walk to " : a.travel == "run" ? "Run to " : "Go to ") + a.destination;
  if (m == "Turn" || m == "Side") return "Turn " + a.side;
  if (m == "Adjust") return (a.delta > 0 ? "+" : "") + whole(a.delta) + " mph";
  if (m == "Target" || m == "Number") return whole(a.mph) + " mph";
  if (m == "Steps") return (a.run ? "Run " : "Walk ") + whole(a.count) + " steps";
  if (m == "Park") return "Park" + (a.side.empty() ? "" : " " + a.side);
  for (auto [mode, text] : {std::pair{"Exit", "Get out"}, {"Enter", "Get in"}, {"Phone", "Open GPS"}, {"Hide", "Hide GPS"}, {"Landmark", "Stop sign"}, {"Hold", "Hold speed"}})
    if (m == mode) return text;
  return m == "Ask" ? "Clarify " + a.topic : m;
}
void Conversation::clear() {
  queue.clear();
  question.reset();
}
Order Conversation::contextual(Order a) {
  const auto asked = question;
  if (a.mode == "Number") {
    if (!asked || asked->topic != "speed") return "Unconfirmed";
    question.reset();
    Order o("Target");
    o.mph = a.mph;
    return o;
  }
  if (a.mode == "Side") {
    question.reset();
    Order o = asked && asked->mode == "Park" ? *asked : Order("Turn");
    o.side = a.side;
    return o;
  }
  if (a.mode == "ContinueTrip" || a.mode == "RepeatPlace") {
    Order o(last.empty() ? "Ask" : "Navigate");
    (last.empty() ? o.topic : o.destination) = last.empty() ? "destination" : last;
    o.travel = a.travel;
    if (last.empty()) return o;
    a = o;
  }
  if (a.mode == "Navigate" && a.travel == "auto" && asked && asked->topic == "destination" && !asked->travel.empty()) a.travel = asked->travel;
  return a;
}
std::optional<Order> Conversation::next() {
  if (queue.empty()) return std::nullopt;
  const Order first = queue.front();
  queue.erase(queue.begin());
  return contextual(first);
}
std::optional<Order> Conversation::resolve(Order a, bool busy) {
  if (a.mode == "Replace") {
    clear();
    const double said = a.actions[0].mph;
    const bool number = a.actions[0].mode == "Number";
    a = Order(a.actions[0]);
    if (number) a = Order("Target"), a.mph = said;
  }
  if (a.mode == "Then") {
    const Order inside = a.actions[0];
    if (busy || !queue.empty()) {
      if (inside.actions.empty())
        queue.push_back(inside);
      else
        util::append(queue, inside.actions);
      return "Queued";
    }
    a = inside;
  }
  if (a.mode == "Sequence") {
    clear();
    queue = a.actions;
    return next();
  }
  const bool answering =
      question && ((question->topic == "speed" && (a.mode == "Number" || a.mode == "Target")) || (question->topic == "destination" && a.mode == "Navigate") || a.mode == "Side");
  a = contextual(a);
  static const Words changes{"Cancel", "Stop", "Clear", "Restart", "Exit", "Enter", "Navigate", "Turn",   "Park",   "Landmark",
                             "Steps",  "Walk", "Run",   "Back",    "Ask",  "Boost", "Drive",    "Target", "Adjust", "Hold"};
  if (util::has(changes, a.mode)) {
    // Answering a question carries on with what was planned already.
    if (answering)
      question.reset();
    else
      clear();
  }
  return a;
}
