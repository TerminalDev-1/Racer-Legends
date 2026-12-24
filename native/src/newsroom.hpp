#pragma once
// Port of newsroom.js. What Racer Legends News reports. Every story is something
// that happened in the game, and when the police are after somebody it is on air
// live.
#include "movement.hpp"
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

struct Report {
  std::string id, kind, kicker, headline, text, clock;
  std::optional<P> at; // where the helicopter has to look for it
  double now = -99;
};
struct Newsroom {
  // The first five fit any story. The others belong to a trial, and to losing
  // the police on the water.
  struct Facts {
    std::string name;
    std::optional<P> at;
    bool sea = false, free = false;
    int nights = 0;
    double amount = 0;
  };
  enum Kind { dive, boats, fire, chase, robbery, burglary, lost, arrest, trial, crash, thunder, abroad, shootout };
  struct Live {
    std::string title, kind; // car, boat, foot or guns
    double t = 0;
  };
  struct Slot { // what is on air
    enum Shot { anchor, photo, live, weather } shot = anchor;
    int who = 0; // which of the two at the desk, or 2 in the helicopter
    Report story;
    std::string says;
    double length = 0, t = 0;
  };
  enum class News { story, live, over, slot };
  Newsroom();
  std::function<void(News)> emit = [](News) {};
  std::vector<Report> stories;
  std::optional<Live> live;
  const Report& report(Kind kind, const Facts& facts, const std::string& clock);
  // The helicopter is over whoever is running, or nobody when `title` is empty.
  void follow(const std::string& title, const std::string& kind = "car");
  std::vector<Report> rundown() const;
  const Slot& program();
  void update(double dt);

private:
  std::optional<Slot> slot;
  size_t at = 0, spoken = 0;
  double now = 0;
  Slot next();
  void store() const;
};
