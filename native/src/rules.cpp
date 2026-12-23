#include "rules.hpp"
#include "world.hpp"

constexpr double LINE = 10, // metres from the middle of a junction to where a car must wait
    ROLLING = 3,            // mph that still count as having stopped
    WRONG = 5;              // seconds on the wrong side before it is more than overtaking

std::optional<Junction> ahead(P car) {
  if (!district(car.x, car.z) || bridgeAt(car.x, car.z)) return std::nullopt;
  const bool vertical = std::abs(std::cos(car.yaw)) > 0.7;
  const double across = vertical ? car.x : car.z, s = vertical ? car.z : car.x, street = snap(across);
  if (std::abs(across - street) > 8) return std::nullopt;
  const int dir = (vertical ? std::cos(car.yaw) : std::sin(car.yaw)) > 0 ? -1 : 1;
  // The one being crossed still counts until the car is past its middle.
  const double next = (dir > 0 ? std::ceil((s - 0.01) / block) : std::floor((s + 0.01) / block)) * block, x = vertical ? street : next, z = vertical ? next : street;
  if (!district(x, z) || !road(x, z)) return std::nullopt;
  return Junction{x, z, vertical, dir, (next - s) * dir, stopSigned(x, z), vertical ? (car.x - street) * -dir : (car.z - street) * dir};
}
std::vector<Offence> RoadRules::update(double dt, P car, double mph, double time) {
  std::vector<Offence> found;
  const auto here = ahead(car);
  sign = !here || here->until >= 60 || here->until <= 2 ? Sign::none : here->stop ? Sign::stop : Sign(int(Sign::green) + int(signal(time, here->vertical)));
  // Over the line by a metre is nothing yet. Into the junction is.
  if (entered) {
    const Entered e = *entered;
    const double gone = std::hypot(car.x - e.car.x, car.z - e.car.z), forward = -(car.x - e.car.x) * std::sin(e.car.yaw) - (car.z - e.car.z) * std::cos(e.car.yaw);
    // Turning right on red is legal in New York State after a full stop.
    const bool turns = region == Region::us && e.kind == light && e.stopped;
    if (forward < -1)
      entered.reset(); // backed out again
    else if (gone >= (turns ? 12 : 4.5)) {
      entered.reset();
      if (!turns || std::sin(e.car.yaw - car.yaw) <= 0.7) found.push_back(offence(e.kind, {e.at.x, e.at.z, e.at.vertical ? 0 : PI / 2}));
    }
  }
  if (!here) {
    junction.reset();
    astray = 0;
    return found;
  }
  if (!junction || !junction->same(*here)) junction = here, slowest = INF;
  // Waiting anywhere near the line is fine, also behind another car.
  if (here->until > LINE - 1 && here->until < LINE + 14) slowest = std::min(slowest, mph);
  const double before = junction->until;
  junction = here;
  if (!entered && before > LINE && here->until <= LINE && mph > 2) {
    const bool stopped = slowest <= ROLLING;
    if (here->stop ? !stopped : signal(time, here->vertical) == Light::red) entered = Entered{here->stop ? sign_ : light, car, *here, stopped};
  }
  // Overtaking is fine, living over there is not.
  const bool lost = here->until > 20 && here->until < block - 20 && mph > 10 && here->right * laneSign < -1.2;
  astray = lost ? astray + dt : 0;
  if (astray > WRONG) {
    astray = -25;
    found.push_back(offence(wrong, car));
  }
  return found;
}
double RoadRules::room(P car, double mph, double time) {
  const auto here = ahead(car);
  if (!here) return INF;
  const double left = here->until - LINE - 1.6;
  if (left < -1.2 || left > 70) return INF;
  if (here->stop) {
    if (cleared && cleared->same(*here)) return INF;
    if (left < 1.2 && mph < 1.5) {
      cleared = here;
      return INF;
    }
    return std::max(0., left);
  }
  cleared.reset();
  const Light now = signal(time, here->vertical);
  if (now == Light::green) return INF;
  // Too close to stop for amber without standing on the brakes.
  if (now == Light::amber && left < std::pow(mph * 0.447, 2) / 11) return INF;
  return std::max(0., left);
}
// The same for somebody who thinks ahead: a green light that will be red by the
// time they get there is one to stop at. They may slow down for a bend on the way.
double RoadRules::foresee(P car, double mph, double time) {
  const double now = room(car, mph, time), v = mph * 0.447;
  const auto here = ahead(car);
  if (now < INF || !here || here->stop) return now;
  const double left = here->until - LINE - 1.6;
  if (left < v * v / 9 || left > 70) return now;
  const double arrives = left / std::max(3., std::min(v, (v + 6) / 2)), phase = util::mod(time + (here->vertical ? 0 : 8), 16);
  return phase < 6.7 && phase + arrives + 0.5 > 6.7 ? left : now;
}
Offence RoadRules::offence(Kind kind, P at) {
  const std::string name = zone(at).name;
  if (kind == sign_) return {"Ran a stop sign", "Ignoring a stop sign on " + name, 30};
  if (kind == light) return {"Ran a red light", "Running a red light on " + name, 40};
  return {"Wrong side of the road", "Driving on the wrong side of " + name, 40};
}
