#pragma once
// Port of street.js.
#include "mode.hpp"
#include "traffic.hpp"
#include <functional>

struct Moment {
  int id = 0, times = 0; // how often this person has been stopped before
  std::string city = "town", weather;
  double hour = 12;
  Mode mode = Mode::civilian;
  bool wanted = false, scared = false;
};
std::string chat(const Moment& m);
struct Prey {
  Car* car;
  double d;
};
std::optional<Prey> stealable(const std::vector<Car*>& cars, P w, double reach = 3.4);
P fist(P w, double reach = 0.75);
struct Persona {
  std::string name, who; // the name, and that with a life and a mood
};
Persona persona(int id, bool woman);
// What is going on around a conversation.
struct Around {
  std::string city, time, weather, place, car;
  bool wanted = false;
};
// Why somebody came over, the first thing they say, and what the player might
// say back. `when` keeps each reason to the moments it makes sense in.
struct Reason {
  std::string id;
  std::function<std::string(const Around&)> why, open;
  std::vector<std::string> chips;
  std::function<bool(const Around&)> when;
};
const std::vector<Reason>& reasons();
const Reason* reason(int id, const Around& c);
bool farewell(const std::string& said);
bool hostile(const std::string& said);
struct Retort {
  std::string say;
  bool leave;
};
Retort reply(const std::string& said, const std::string& reason, const std::string& name, int turn);
