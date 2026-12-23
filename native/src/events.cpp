#include "events.hpp"
#include "world.hpp"

// ---- Roads to race on --------------------------------------------------------
constexpr double STEP = 4;
const Survey::Spot& Survey::pick(double i) const {
  const int n = int(spots.size()), at = int(i);
  return spots[size_t(loop ? ((at % n) + n) % n : std::max(0, std::min(n - 1, at)))];
}
Survey survey(const std::function<P(double)>& at, double length, bool loop) {
  Survey out;
  const int n = int(std::max(2., util::round(length / STEP)));
  out.step = length / n, out.length = length, out.loop = loop;
  for (int i = 0; i < n + (loop ? 0 : 1); i++) {
    const P p = at(i * out.step);
    out.spots.push_back({p.x, p.z, i * out.step});
  }
  const int count = int(out.spots.size());
  for (int i = 0; i < count; i++) {
    const double a = bearing(out.pick(i - 2), out.pick(i)), b = bearing(out.pick(i), out.pick(i + 2));
    const bool flat = !loop && (i < 2 || i > count - 3);
    out.spots[size_t(i)].k = flat ? 0 : util::wrap(b - a) / (2 * out.step);
    out.spots[size_t(i)].yaw = bearing(out.pick(i - (loop || i ? 1 : 0)), out.pick(i + 1));
  }
  return out;
}
Pacing pace(const Survey& road, const Perf& car) {
  const int n = int(road.spots.size());
  Pacing out;
  for (auto& p : road.spots) out.v.push_back(std::min(car.top, std::sqrt(car.grip / std::max(1e-5, std::abs(p.k)))));
  auto at = [&](int i) -> double& { return out.v[size_t((i + n) % n)]; };
  for (int pass = 0; pass < (road.loop ? 2 : 1); pass++) {
    for (int i = n - 2 + (road.loop ? 1 : 0); i >= 0; i--) at(i) = std::min(at(i), std::sqrt(at(i + 1) * at(i + 1) + 2 * car.stop * road.step));
    for (int i = road.loop ? 0 : 1; i < n; i++) at(i) = std::min(at(i), std::sqrt(at(i - 1) * at(i - 1) + 2 * car.go * road.step));
  }
  for (double x : out.v) out.time += road.step / std::max(4., x);
  return out;
}
Route through(P start, const std::vector<P>& stops, const std::string& name) {
  P at = start;
  std::vector<P> nodes{{at.x, at.z}};
  for (const P& stop : stops) {
    const auto leg = streetNodes(at, stop);
    nodes.insert(nodes.end(), leg.begin() + 1, leg.end());
    const P a = nodes.size() > 1 ? nodes[nodes.size() - 2] : at;
    at = {stop.x, stop.z, bearing(a, stop)};
  }
  return followRoad(name, nodes);
}
static std::shared_ptr<const Survey> lap() {
  static const auto road = std::make_shared<const Survey>(survey([](double s) { return circuit.at(s); }, circuit.length, true));
  return road;
}
static double line() { return circuit.nearest(300, SOUTH + 130)->s; }
// Where each car waits on the grid: two by two behind the line.
struct Slot {
  P at;
  double s, lane;
};
static Slot slot(int i) {
  const P p = circuit.at(line() - 6 - i * 7);
  const double off = i % 2 ? 3 : -3;
  return {{p.x + std::cos(p.yaw) * off, p.z - std::sin(p.yaw) * off, p.yaw}, -6. - i * 7, off};
}

// ---- What there is to do -----------------------------------------------------
static double cross(int row) { return SOUTH - 720 + 120 * row; } // the cross streets of the new quarter
static std::optional<Stop> placed(const std::string& name) {
  if (const P* p = placeOf(name)) return Stop{p->x, p->z, name};
  return {};
}
static std::vector<Stop> known(Words list) {
  std::vector<Stop> out;
  for (auto* name : list)
    if (const auto p = placed(name)) out.push_back(*p);
  return out;
}
// Beside the pavement, halfway down the block south of a cross street.
static Stop kerb(double x, int row) { return {x - 4.6, cross(row) + 60, ""}; }
static std::vector<Event> catalogue(Mode mode) {
  const bool c = mode == Mode::criminal, p = mode == Mode::police, a = mode == Mode::anthropic, uk = region == Region::uk;
  const LocalNames& N = *names;
  auto stop = [](const char* name) { return *placed(name); };
  const std::array<int, 3> work{140, 100, 70}, risk{260, 190, 130};
  auto streets = [](std::initializer_list<std::pair<double, int>> list) {
    std::vector<P> out;
    for (auto [x, row] : list) out.push_back({x, cross(row)});
    return out;
  };
  // Junctions of a lap round the South Quarter, and of a longer run north.
  const auto sprint = streets({{240, 4}, {240, 2}, {480, 2}, {480, 5}, {240, 5}, {240, 4}});
  const auto longer = streets({{360, 6}, {360, 3}, {120, 3}, {120, 0}, {480, 0}, {480, 3}, {600, 3}, {600, 6}, {360, 6}});
  const auto far = known({uk ? "Kingston Eye" : "City Center", "Old Town", "Marina", "City Center"});
  std::vector<Event> list;
  auto add = [&](const char* where, const char* id, Event::Kind kind, const std::string& title, const char* line, std::array<int, 3> pay) -> Event& {
    Event e;
    e.kind = kind, e.where = where, e.id = id, e.title = title, e.line = line, e.pay = pay;
    list.push_back(e);
    return list.back();
  };
  // The Speedway has something for everybody.
  if (p)
    add(N.speedway, "track-pursuit", Event::trial, "Pursuit course", "One flying lap in the patrol car. The instructor has a stopwatch and no mercy.", work);
  else {
    Event& race = add(N.speedway, "track-race", Event::race,
                      c   ? "No-plates race"
                      : a ? "Benchmark race"
                          : "Club race",
                      c   ? "Two laps, five cars, nobody asks whose they are."
                      : a ? "Two laps against five rivals who all claim state of the art."
                          : "Two laps against five cars like yours.",
                      c ? std::array{340, 220, 140} : std::array{260, 170, 110});
    race.laps = 2, race.rivals = 5;
    add(N.speedway, "track-lap", Event::trial, a ? "Eval lap" : "Hot lap",
        a ? "One lap, no rivals, a number you can post about." : "One lap against the clock. Your best time stays on the board.", work);
  }
  // The docks.
  if (c)
    add(N.docks, "cargo", Event::cargo, "Night cargo", "Three crates, three drops. Somebody always tips off the police after the first one.", risk).stops =
        known({"Old Town", "Marina", "City Center"});
  if (p)
    add(N.docks, "slalom", Event::slalom, "Skills pan", "Thread the cones. Every one you touch costs two seconds.", work);
  else
    add(N.docks, "smash", Event::smash, "Crate smash", "Twenty crates of recalled toasters. Flatten them all.", {90, 65, 45});
  if (!c && !p)
    add(N.docks, "freight", Event::drops, a ? "GPU run" : "Dock to door",
        a ? "Three racks of very expensive heaters. The training run is waiting." : "Three pallets that should have been there yesterday.", work)
        .stops = known({"Old Town", "Marina", "City Center"});
  // The market.
  if (p)
    add(N.market, "market-call", Event::blue, "Pickpocket calls", "Three traders, three empty tills. Get to each of them fast.", work).stops = {kerb(480, 2), kerb(240, 5),
                                                                                                                                                kerb(600, 4)};
  else
    add(N.market, "food", Event::drops, c ? "Under the counter" : "Hot food run", c ? "It is not samosas. Do not ask, just drive." : "Five orders, one car, and it goes cold.",
        c ? risk : work)
        .stops = {kerb(480, 0), stop(N.bus), stop(N.hospital), kerb(600, 5), stop(N.fair)};
  // Buses and taxis.
  if (p)
    add(N.bus, "fare-dodge", Event::blue, "Trouble on the 65", "A driver needs help at three stops along the route.", work).stops = {kerb(240, 3), kerb(360, 5), kerb(600, 2)};
  else
    add(N.bus, "taxi", Event::fare,
        c   ? "Unlicensed cab"
        : a ? "Robotaxi supervisor"
            : "Taxi shift",
        c   ? "Three fares, no meter, no badge."
        : a ? "The car drives itself. You are here for the lawsuits."
            : "Three passengers. Quick is good, smooth is better.",
        work)
        .fares = {
        {kerb(360, 2), stop(N.fair), "A dad with two kids and a goldfish"},
        {kerb(240, 4), stop(N.hospital), "A nurse who is late for a shift"},
        {kerb(600, 2), far[0], "A tourist with a very old map"},
    };
  // The emergency services.
  add(N.hospital, "blood", p ? Event::blue : Event::drops,
      p   ? "Organ escort"
      : c ? "Quiet patient"
          : "Blood run",
      p   ? "One cooler, right across town, and the clock is a person."
      : c ? "He fell down some stairs. Drop him at two addresses, no names."
          : "Two units of O negative, two clinics, no traffic excuses.",
      c ? risk : std::array{170, 120, 80})
      .stops = known({"City Center", uk ? "Kingston University" : "Old Town"});
  if (p)
    add(N.police, "shout", Event::blue, "Blue-light run", "Four calls across the quarter. Sirens on.", {200, 150, 100}).stops = {stop(N.market), kerb(120, 3), stop(N.stadium),
                                                                                                                                 stop(N.fire)};
  else if (!c)
    add(N.police, "clinic", Event::slalom, "Advanced driving", "The police run a course for the public. Touch nothing.", work);
  else
    add(N.police, "nerve", Event::trial, "Nerve test", "Start outside the station. Lap the quarter before anybody looks up.", risk).street = sprint;
  add(N.fire, "fire", p ? Event::blue : Event::drops,
      p   ? "Kitchen fires"
      : c ? "Hot goods"
          : "Kit run",
      p   ? "Clear the way for the engines. Three addresses."
      : c ? "The hoses fell off a truck. Buyers in three places."
          : "The engine left without half its kit. Catch up with it.",
      work)
      .stops = {kerb(720, 1), kerb(480, 4), kerb(240, 1)};
  // The rest of the quarter.
  if (c)
    add(N.scrap, "order", Event::order, "Stolen to order", "The boss wants one particular car. In one piece.", {320, 230, 150});
  else if (p)
    add(N.scrap, "plates", Event::blue, "Cloned plates", "Three suspicious cars reported near the yard.", work).stops = {kerb(120, 4), kerb(360, 1), kerb(480, 5)};
  else if (const auto old = placed("Old Town"))
    add(N.scrap, "parts", Event::drops, a ? "Legacy code" : "Parts run",
        a ? "Take these old parts out back, and to two other places." : "Two gearboxes and a door. Drop them where they fit.", work)
        .stops = {stop("Garage"), *old};
  if (!p) {
    Event& race = add(N.stadium, "street", Event::race, c ? "Pink-slip sprint" : "Match-day sprint",
                      c ? "Three cars, closed streets, cash on the bonnet." : "The streets are closed for the match. Somebody should use them.",
                      c ? std::array{360, 230, 140} : std::array{240, 160, 100});
    race.street = longer, race.rivals = 3;
  } else
    add(N.stadium, "match", Event::blue, "Match-day patrol", "Three gates, three arguments.", work).stops = {kerb(240, 5), kerb(120, 4), kerb(360, 5)};
  add(N.fair, "strike", Event::strike, "Strongman", "Hit the pad when the light is at the top. Three punches.", {40, 25, 15});
  add(N.coaster, "ride", Event::ride, std::string("Ride the ") + N.coaster, "Front seat. Hold on to your hat.", {0, 0, 0}).price = 5;
  return list;
}

// ---- Cones and crates ----------------------------------------------------------
// Twenty crates in rings on the open ground between the containers.
static constexpr int crates[][2] = {{-30, -28}, {-20, -30}, {-8, -28}, {6, -30}, {18, -28}, {30, -32}, {-34, -14}, {-22, -12}, {-10, -14}, {4, -10},
                                    {18, -14},  {30, -2},   {-32, 6},  {-18, 8}, {-4, 10},  {12, 12},  {26, 14},   {-30, 24},  {-12, 26},  {10, 28}};
// Gates to weave through: the middle of each, with cones on either side.
static constexpr int weave[][2] = {{28, -4}, {16, -18}, {2, -26}, {-14, -22}, {-28, -14}, {-30, 4}, {-18, 14}, {-4, 6}, {8, -4}, {18, 8}, {10, 24}, {-8, 28}, {-26, 26}};

static double rounded(double t) { return util::round(t * 10) / 10; }
static const char* rivalName(int i) {
  static const char* const all[][5] = {{"Chaudhry", "Bhatti", "Qureshi", "Malik", "Durrani"},
                                       {"Halsey", "Okafor", "Brandt", "Mistry", "Pike"},
                                       {"Shetty", "D’Souza", "Kapoor", "Rane", "Iyer"},
                                       {"Moreno", "Kowalski", "Tate", "Nguyen", "Russo"}};
  return all[region == Region::pk ? 0 : region == Region::uk ? 1 : region == Region::in ? 2 : 3][i];
}
static constexpr std::pair<const char*, int> RIDES[] = {{"apex", 0}, {"pike", 1}, {"brute", 2}, {"legend", 1}, {"bramley", 0}};
static constexpr std::pair<const char*, const char*> WANTED[] = {{"hatch", "hatchback"}, {"suv", "SUV"}, {"sedan", "saloon"}, {"van", "van"}};

static const char* const FILE_NAME = "racer-events-v1";
Events::Events(Mode mode, std::function<Perf()> car, Emit emit) : car(std::move(car)), emit(std::move(emit)) {
  if (mode != Mode::chase) list = catalogue(mode);
  Notes notes;
  notes.read(save::get(FILE_NAME).value_or(""));
  for (auto& e : list) {
    if (const P* p = placeOf(e.where); p && !util::some(nodes, [&](const Node& n) { return n.name == e.where; })) nodes.push_back({e.where, p->x, p->z, {}});
    for (auto& n : nodes)
      if (n.name == e.where) n.list.push_back(&e);
    const int runs = int(notes.number(e.id + ".runs"));
    if (runs < 1) continue;
    best[e.id] = {runs, int(notes.number(e.id + ".medal", 3)), int(notes.number(e.id + ".place")), int(notes.number(e.id + ".score")), notes.number(e.id + ".time")};
  }
}
void Events::save() const {
  Notes notes;
  for (auto& [id, b] : best) {
    notes.put(id + ".runs", b.runs);
    notes.put(id + ".medal", b.medal);
    if (b.place) notes.put(id + ".place", b.place);
    if (b.score) notes.put(id + ".score", b.score);
    if (b.time) notes.put(id + ".time", b.time);
  }
  save::set(FILE_NAME, notes.write());
}
Events::Medals Events::medals() const {
  Medals m;
  for (auto& [id, b] : best)
    if (b.medal < 3) m.won[b.medal]++;
  m.of = util::count(list, [](const Event& e) { return e.kind != Event::ride; });
  return m;
}
const Events::Node* Events::near(P p, double r) const {
  const Node* best = nullptr;
  for (auto& n : nodes)
    if (distance(n, p) < (best ? distance(*best, p) : r)) best = &n;
  return best;
}

// ---- Setting off ---------------------------------------------------------------
void Events::begin(const Event& event, P me) {
  const Perf model = car();
  run = std::make_unique<Run>();
  Run& r = *run;
  r.event = &event;
  r.perf = {.top = std::min(75., model.top * 0.447), .grip = 14.5 * std::min(1.15, model.grip), .go = 7.6 * model.go, .stop = 8.8 * model.stop};
  auto timed = [&](double gold, double silver, double bronze) { r.targets = {rounded(gold), rounded(silver), rounded(bronze)}; };
  const Quarter pan = blockOf("docks");
  const P start{pan.x + 42, pan.z, PI / 2};
  if (event.kind == Event::race || event.kind == Event::trial)
    course(event);
  else if (event.kind == Event::smash) {
    for (int i = 0; i < int(std::size(crates)); i++) r.props.push_back({pan.x + crates[i][0], pan.z + crates[i][1], i});
    r.grid = start;
    timed(45, 62, 85);
  } else if (event.kind == Event::slalom) {
    const int n = int(std::size(weave));
    auto at = [&](int i) { return P{pan.x + weave[i][0], pan.z + weave[i][1]}; };
    for (int i = 0; i < n; i++) {
      const P p = at(i);
      const double yaw = bearing(i ? at(i - 1) : start, i < n - 1 ? at(i + 1) : p);
      r.gates.push_back({.x = p.x, .z = p.z, .yaw = yaw, .r = 3.6});
      for (const double s : Each{-1, 1}) r.props.push_back({p.x + std::cos(yaw) * s * 3.1, p.z - std::sin(yaw) * s * 3.1, int(r.props.size())});
    }
    r.grid = start;
    timed(27, 36, 50);
  } else if (event.kind == Event::fare) {
    int i = 0;
    for (auto& f : event.fares) {
      r.gates.push_back({.x = f.from.x, .z = f.from.z, .stop = true, .label = "Pick up " + std::to_string(++i) + " of " + std::to_string(event.fares.size()), .say = f.who});
      r.gates.push_back({.x = f.to.x, .z = f.to.z, .stop = true, .label = "Drop off at " + (f.to.name.empty() ? "the corner" : f.to.name), .say = "Paid"});
    }
  } else if (event.kind == Event::order) {
    const auto old = best.find(event.id);
    const auto [kind, word] = WANTED[(old == best.end() ? 0 : old->second.runs) % int(std::size(WANTED))];
    r.wants = kind, r.word = word;
    r.stage = Run::find;
    const P* yard = placeOf(names->scrap);
    r.gates = {{.x = yard->x, .z = yard->z, .r = 10, .stop = true, .label = std::string("Back to ") + names->scrap}};
    r.left = 240;
  } else if (event.kind == Event::strike)
    r.stage = Run::strike;
  else if (event.kind == Event::ride)
    r.stage = Run::ride;
  else {
    int i = 0;
    for (auto& d : event.stops)
      r.gates.push_back(
          {.x = d.x,
           .z = d.z,
           .stop = true,
           .label = (event.kind == Event::blue ? "Call " : "Drop ") + std::to_string(++i) + " of " + std::to_string(event.stops.size()) + (d.name.empty() ? "" : " · " + d.name)});
  }
  // Drives through town: so many seconds for the road there is to cover.
  if (event.kind == Event::fare || event.kind == Event::drops || event.kind == Event::cargo || event.kind == Event::blue) {
    P at = me;
    double metres = 0;
    for (auto& g : r.gates) {
      metres += through(at, {g}).length;
      at = g;
    }
    const bool blue = event.kind == Event::blue, cargo = event.kind == Event::cargo;
    const double fast = blue ? 23 : cargo ? 18 : 14.5, fair = blue ? 17 : cargo ? 13 : 11.5, slow = blue ? 12 : cargo ? 9 : 8.5, wait = 6. * double(r.gates.size());
    timed(metres / fast + wait, metres / fair + wait, metres / slow + wait);
    r.left = rounded((metres / slow + wait) * 1.5);
  }
  if (r.grid) r.stage = Run::count, r.t = 3.6;
  emit(News::begin, 0);
}
void Events::course(const Event& event) {
  Run& r = *run;
  const bool street = !event.street.empty();
  if (street) {
    const Route way = through({event.street[0].x, event.street[0].z, 0}, {event.street.begin() + 1, event.street.end()}, event.title);
    r.road = std::make_shared<const Survey>(survey([&](double s) { return way.at(s); }, way.length));
  } else
    r.road = lap();
  const Survey& road = *r.road;
  r.laps = event.laps;
  // In town the line is well before the end of the road, to leave room to stop.
  r.total = street ? road.length - 90 : road.length * r.laps;
  r.origin = street ? 0 : line();
  const Pacing own = pace(road, r.perf);
  r.plan = own.v;
  if (street) {
    const Survey::Spot first = road.pick(3);
    r.grid = P{first.x + std::cos(first.yaw) * 2.4, first.z - std::sin(first.yaw) * 2.4, first.yaw};
    r.s = first.s;
    for (size_t i = 1; i + 1 < event.street.size(); i++) r.gates.push_back({.x = event.street[i].x, .z = event.street[i].z, .r = 13});
    const Survey::Spot line = road.pick(util::round(r.total / road.step));
    r.gates.push_back({.x = line.x, .z = line.z, .r = 13, .line = true});
    for (auto& g : r.gates) {
      const Survey::Spot* near = &road.spots[0];
      for (auto& p : road.spots)
        if (distance(p, g) < distance(*near, g)) near = &p;
      g.yaw = near->yaw;
    }
  } else {
    const Slot at = slot(event.rivals);
    r.grid = at.at;
    r.s = at.s;
    const double part = circuit.length / 4;
    for (int k = 1; k <= r.laps * 4; k++) {
      const P p = circuit.at(line() + k * part);
      r.gates.push_back({.x = p.x, .z = p.z, .yaw = p.yaw, .r = 15, .line = k % 4 == 0});
    }
  }
  // How far along the road the car is counts on from the start line.
  const double time = own.time * (r.total / (road.length * r.laps)) * r.laps;
  r.targets = {rounded(time * 1.12 + 2), rounded(time * 1.27 + 3), rounded(time * 1.5 + 4)};
  for (int i = 0; i < event.rivals; i++) {
    Rival o;
    o.index = i;
    o.name = rivalName(i);
    o.ride = RIDES[i].first, o.tint = RIDES[i].second;
    o.skill = 0.88 - i * 0.045;
    if (street)
      o.s = r.s + 9 + i * 8, o.lane = i % 2 ? 2.4 : -2.4;
    else
      o.s = slot(i).s, o.lane = slot(i).lane;
    o.plan = pace(road, {.top = r.perf.top * o.skill, .grip = r.perf.grip * o.skill * o.skill, .go = r.perf.go * (0.86 + 0.03 * (4 - i)), .stop = r.perf.stop * o.skill}).v;
    o.want = o.lane;
    seat(o);
    r.rivals.push_back(o);
  }
  r.room = street ? 3.4 : 5;
}
void Events::seat(Rival& r) const {
  const Survey& road = *run->road;
  const double t = (r.s + run->origin) / road.step, i = std::floor(t), f = t - i;
  const Survey::Spot &a = road.pick(i), &b = road.pick(i + 1);
  r.yaw = a.yaw + util::wrap(b.yaw - a.yaw) * f;
  r.x = a.x + (b.x - a.x) * f + std::cos(r.yaw) * r.lane;
  r.z = a.z + (b.z - a.z) * f - std::sin(r.yaw) * r.lane;
}

// ---- Every frame ---------------------------------------------------------------
void Events::update(double dt, const Player& me) {
  if (!run || dt <= 0) return;
  Run& r = *run;
  const Event& event = *r.event;
  if (me.busted && r.stage != Run::over) return fail("Arrested");
  if (r.stage == Run::count) {
    const double before = std::ceil(r.t);
    r.t -= dt;
    const double now = std::ceil(r.t);
    if (now != before && now > 0 && now <= 3) emit(News::count, int(now));
    if (r.t <= 0) r.stage = Run::going, emit(News::go, 0);
    return;
  }
  if (r.stage == Run::over) {
    r.t += dt;
    for (auto& o : r.rivals) drive(o, dt);
    return;
  }
  if (r.stage == Run::strike || r.stage == Run::ride) {
    r.t += dt;
    return;
  }
  r.time += dt;
  if (!std::isnan(r.left) && (r.left -= dt) <= 0) return fail("Out of time");
  if (r.stage == Run::find) {
    if (me.driving && me.stolen == r.wants) {
      r.stage = Run::going;
      r.time = 0;
      r.bumps = 0;
      const double way = through(me, {r.gates[0]}).length;
      r.targets = {rounded(way / 19 + 8), rounded(way / 14 + 10), rounded(way / 10 + 14)};
      r.left = rounded(r.targets[2] * 1.5);
      emit(News::found, 0);
    }
    return;
  }
  if (r.road) {
    follow(me);
    for (auto& o : r.rivals) drive(o, dt);
    r.place = 1 + util::count(r.rivals, [&](const Rival& o) { return o.done || o.s > r.s; });
  }
  const bool cones = event.kind == Event::slalom;
  for (auto& p : r.props) {
    if (p.down || !me.driving) continue;
    const double dx = p.x - me.x, dz = p.z - me.z, c = std::cos(me.yaw), s = std::sin(me.yaw), across = std::abs(dx * c - dz * s), along = std::abs(-dx * s - dz * c);
    if (across < (cones ? 1.12 : 1.9) && along < (cones ? 2.4 : 2.9) && me.v > 0.5) {
      p.down = true;
      p.vx = me.v * -s, p.vz = me.v * -c;
      r.hits++;
      if (cones) r.time += 2;
      emit(News::prop, int(&p - r.props.data()));
    }
  }
  if (event.kind == Event::smash) {
    if (r.hits == int(r.props.size())) return finish();
    if (r.time > r.targets[2] * 1.6) return fail("Out of time");
    return;
  }
  const Checkpoint* gate = r.next();
  if (!gate) return;
  const double d = distance(*gate, me);
  if (gate->stop) {
    const bool here = d < gate->r && me.driving && me.v < 1.2;
    // Nobody unloads with the police looking on.
    if (here && (event.kind == Event::cargo || event.kind == Event::order) && me.chased) {
      r.note = "Lose the police first";
      r.t = 0;
      return;
    }
    r.note.clear();
    r.t = here ? r.t + dt : 0;
    if (r.t < 1.4) return;
    r.t = 0;
  } else if (d > gate->r) {
    if (cones && r.time > r.targets[2] * 1.8) return fail("Out of time");
    return;
  }
  r.gate++;
  r.lap = std::min(r.laps, 1 + r.gate / 4);
  if (event.kind == Event::cargo && r.gate == 1) emit(News::tipoff, 0);
  if (r.gate == int(r.gates.size())) return finish();
  emit(News::gate, r.gate - 1);
}
// Where the player is along the course, looking only a little way round the
// last known spot so that nobody can cut across the middle.
void Events::follow(const Player& me) {
  Run& r = *run;
  const Survey& road = *r.road;
  const double base = util::round((r.s + r.origin) / road.step);
  double best = base, least = INF;
  for (double i = base - 8; i <= base + 14; i++) {
    const Survey::Spot& p = road.pick(i);
    const double d = (p.x - me.x) * (p.x - me.x) + (p.z - me.z) * (p.z - me.z);
    if (d < least) least = d, best = i;
  }
  if (least < 40 * 40) r.s = best * road.step - r.origin;
  r.off = std::sqrt(least);
}
void Events::drive(Rival& r, double dt) {
  const Survey& road = *run->road;
  const int n = int(road.spots.size()), i = int(std::floor((r.s + run->origin) / road.step)), at = i + 1;
  double goal = r.plan[size_t(road.loop ? ((at % n) + n) % n : std::max(0, std::min(n - 1, at)))];
  if (r.done) {
    // Once past the line they pull up one behind the other.
    const double room = road.loop ? 60 : std::max(0., road.length - 6 - (r.finish - 1) * 8 - r.s);
    goal = std::min(goal, road.loop ? 16 : std::sqrt(12 * room));
  }
  // Anybody in front in the same lane: go round, and only then slow down.
  struct Other {
    double s, lane, v;
  };
  std::vector<Other> others;
  for (auto& o : run->rivals)
    if (&o != &r) others.push_back({o.s, o.lane, o.speed});
  if (!std::isnan(run->lane) && !(run->off > 9)) others.push_back({run->s, run->lane, run->v});
  const Other* ahead = nullptr;
  for (auto& o : others)
    if (o.s > r.s && o.s - r.s < 8 + r.speed * 0.6 + std::max(0., r.speed - o.v) * 0.8 && std::abs(o.lane - r.want) < 2.5 && (!ahead || o.s < ahead->s)) ahead = &o;
  if (ahead) {
    double pick = UNSET;
    for (const double lane : Each{-run->room * 0.8, 0, run->room * 0.8})
      if (util::every(others, [&](const Other& o) { return std::abs(o.lane - lane) > 2.5 || o.s - r.s > 9 + r.speed * 0.8 || r.s - o.s > 6; }) &&
          (std::isnan(pick) || std::abs(lane - r.lane) < std::abs(pick - r.lane)))
        pick = lane;
    if (!std::isnan(pick))
      r.want = pick;
    else if (ahead->s - r.s < 9)
      goal = std::min(goal, std::max(0., ahead->v - 1.5));
  } else {
    // Cut towards the inside of the next bend.
    const double k = road.pick(i + 6).k;
    if (std::abs(k) > 0.008) r.want += (util::clamp(-util::sign(k) * run->room * 0.7, -run->room, run->room) - r.want) * std::min(1., dt * 1.2);
  }
  r.lane += util::clamp(r.want - r.lane, -2.6 * dt, 2.6 * dt) * util::clamp(r.speed / 6, 0.3, 1);
  r.speed = r.speed < goal ? std::min(goal, r.speed + run->perf.go * r.skill * dt * (1 - 0.35 * (r.speed / 75))) : std::max(goal, r.speed - run->perf.stop * 1.25 * dt);
  if (r.stun > 0) {
    r.stun -= dt;
    r.speed = std::max(0., r.speed - 6 * dt);
  }
  r.s += r.speed * dt;
  // Never through the back of anybody.
  for (auto& o : others)
    if (r.s < o.s && o.s - r.s < 5.1 && std::abs(r.lane - o.lane) < 2.25) {
      r.s = o.s - 5.1;
      r.speed = std::min(r.speed, std::max(0., o.v));
    }
  if (!r.done && r.s >= run->total) {
    r.done = run->time;
    r.finish = ++run->crossed;
  }
  seat(r);
}
void Events::sense(const Player& me) {
  if (!run || !run->road) return;
  const Survey::Spot& p = run->road->pick(util::round((run->s + run->origin) / run->road->step));
  run->lane = (me.x - p.x) * std::cos(p.yaw) - (me.z - p.z) * std::sin(p.yaw);
  run->v = me.v;
}
void Events::bump(Rival* rival, double closing) {
  if (!run) return;
  if (!rival) return void(run->bumps++);
  // A push from behind sends them on. Anything else costs them a moment, but
  // leaning on somebody all the way round does not stop them.
  if (rival->s > run->s)
    rival->speed += std::min(4., closing * 0.35);
  else if (!(rival->stun > 0) && closing > 2)
    rival->stun = std::min(1., closing * 0.07);
}
double Events::swing() {
  if (!run || run->stage != Run::strike || run->t < 0.6) return -1;
  const double power = light();
  run->swings.push_back(power);
  run->t = 0;
  if (run->swings.size() == 3) {
    const double best = *std::max_element(run->swings.begin(), run->swings.end());
    run->score = int(util::round(best * 100));
    finish(best > 0.95 ? 0 : best > 0.85 ? 1 : best > 0.7 ? 2 : 3);
  }
  return power;
}
double Events::light() const { return 0.5 - 0.5 * std::cos((run ? run->t : 0) * PI * 2 / 1.1); }

// ---- The end -------------------------------------------------------------------
void Events::finish(int grade) {
  Run& r = *run;
  const Event& event = *r.event;
  const Record old = best.contains(event.id) ? best[event.id] : Record{};
  if (grade < 0) {
    if (event.kind == Event::race) {
      r.place = 1 + util::count(r.rivals, [&](const Rival& o) { return o.done || o.s >= r.s; });
      grade = r.place - 1;
    } else {
      grade = 3;
      for (int i = 2; i >= 0; i--)
        if (r.time <= r.targets[size_t(i)]) grade = i;
    }
    // A rough ride costs a taxi driver the top medal, then the next, and
    // nobody pays full price for a dented car.
    if (event.kind == Event::fare || event.kind == Event::order) grade += std::min(2, r.bumps);
  }
  const int medal = std::min(3, grade);
  const bool improved = medal < old.medal;
  const int full = medal < 3 ? event.pay[size_t(medal)] : 0;
  const bool timed = event.kind != Event::strike && event.kind != Event::ride && event.kind != Event::race;
  Run::Result result;
  result.medal = medal;
  // A medal you already have still pays, but less.
  result.pay = improved ? full : int(util::round(full * 0.4));
  result.improved = improved;
  result.record = event.kind == Event::strike ? r.score > old.score : timed && (!old.time || r.time < old.time);
  result.time = r.time, result.place = r.place, result.won = true;
  Record& now = best[event.id];
  now.runs = old.runs + 1;
  now.medal = improved ? medal : old.medal;
  now.time = timed ? rounded(old.time ? std::min(r.time, old.time) : r.time) : 0;
  now.place = event.kind == Event::race ? std::min(r.place, old.place ? old.place : 99) : 0;
  now.score = event.kind == Event::strike ? std::max(r.score, old.score) : 0;
  save();
  r.stage = Run::over;
  r.t = 0;
  r.result = result;
  emit(News::finish, 0);
}
void Events::fail(const std::string& reason) {
  if (!run) return;
  run->stage = Run::over;
  run->t = 0;
  run->result = {};
  run->result.reason = reason, run->result.time = run->time;
  emit(News::finish, 0);
}
void Events::quit() {
  if (!run) return;
  run.reset();
  emit(News::clear, 0);
}

// ---- What the screen says ------------------------------------------------------
std::string stopwatch(double t) {
  const double s = std::max(0., t);
  char text[24];
  std::snprintf(text, sizeof text, "%d:%02d.%d", int(s / 60), int(std::fmod(s, 60)), int(std::fmod(s * 10, 10)));
  return text;
}
std::string ordinal(int n) {
  static const char* const ends[] = {"th", "st", "nd", "rd"};
  const int i = n % 100 > 10 && n % 100 < 14 ? 0 : n % 10;
  return std::to_string(n) + ends[i < 4 ? i : 0];
}
static std::string of(int n, int all) { return std::to_string(std::min(n, all)) + " of " + std::to_string(all); }
std::string headline(const Run& run) {
  const Event::Kind kind = run.event->kind;
  const int gates = int(run.gates.size());
  if (run.stage == Run::find) return "Steal a " + run.word + " · any street";
  if (!run.note.empty()) return run.note;
  if (kind == Event::race) return run.laps > 1 ? "Lap " + of(run.lap, run.laps) : "Checkpoint " + of(run.gate + 1, gates);
  if (kind == Event::trial) return gates ? "Sector " + of(run.gate + 1, gates) : "";
  if (kind == Event::smash) return of(run.hits, int(run.props.size())) + " crates";
  if (kind == Event::slalom) return "Gate " + of(run.gate + 1, gates) + (run.hits ? " · +" + std::to_string(run.hits * 2) + " s" : "");
  const Checkpoint* gate = run.next();
  return gate ? gate->label : "";
}
std::string reward(const Event& event) { return world->money + std::to_string(event.price ? event.price : event.pay[0]); }
std::string goalOf(const Event& event) {
  return event.kind == Event::race     ? "First past the line"
         : event.kind == Event::strike ? "95 or more for gold"
         : event.kind == Event::ride   ? ""
         : event.kind == Event::order  ? "No damage, no police"
                                       : "Beat the clock";
}

// ---- City Chase: help on the way ------------------------------------------------
Supplies::Supplies()
    : list{{names->scrap, repair, "New bodywork", 0x35c46a},
           {names->docks, stun, "Jammer · Cruisers cut out", 0x4aa3ff},
           {names->market, heat, "New plates · Heat down", 0xffb53a},
           {names->speedway, boost, "Race fuel · 10 seconds", 0xff5a4a},
           {names->fair, lose, "Lost in the crowd", 0xd66bff}} {
  for (auto& s : list)
    if (const P* p = placeOf(s.name)) s.x = p->x, s.z = p->z;
}
void Supplies::restart() {
  for (auto& s : list) s.wait = 0;
}
const Supplies::Supply* Supplies::update(double dt, P me, bool open) {
  const Supply* got = nullptr;
  for (auto& s : list) {
    s.wait = std::max(0., s.wait - dt);
    if (!open || s.wait || distance({s.x, s.z}, me) > 9) continue;
    s.wait = REST;
    got = &s;
  }
  return got;
}
