#pragma once
// Port of crowd.js: people who walk laps of their block. Positions are a pure
// function of time, so only the blocks near the camera cost anything. Whoever is
// close by is a full person from pedestrian. Everybody further off is drawn in a
// few big batches that bend on the same joints, in the same clothes.
#include "pedestrian.hpp"
#include "umbrella.hpp"
#include <functional>

struct Crowd {
  explicit Crowd(const T::Object3D& scene);
  ~Crowd();
  // Where somebody is on their walk at a given moment.
  using Route = std::function<P(double time)>;
  struct Siren {
    P at;
    double v;
  };
  // `player` is on foot, `crash` is worth a look, `siren` is a police car coming
  // through, and `fair` is how nice the day is.
  void update(const T::Vector3& camera, double time, const Person* player, double fair, const P* crash = nullptr, const Siren* siren = nullptr, double rain = 0);
  // An empty street: nobody is drawn at all.
  void hide();

  // Whoever the player has stopped to talk to, or knocked over.
  struct Meeting {
    enum Kind { talk, knock, approach, back } kind = talk;
    P at, pos, home, away;
    double yaw = 0, left = 0, since = UNSET, last = UNSET, start = 0, stop = 1.3, hold = 45, gone = 0, heading = 0;
    bool talking = false, arrived = false, visiting = false;
  };
  struct Passer {
    int id;
    P at;
    double d;
    bool woman;
  };
  // The person nearest to a spot, if anyone is within reach and on their feet.
  std::optional<Passer> nearest(double x, double z, double reach = 2) const;
  // Stop somebody for a chat. They face `from` and stand there for `seconds`.
  Meeting* talk(const Passer& who, P from, double seconds = 6);
  // A punch: they go over backwards, away from `from`, then run for it.
  void knock(const Passer& who, P from);
  Meeting* meeting(int id);
  const Meeting* meeting(int id) const { return const_cast<Crowd*>(this)->meeting(id); }
  // Somebody walks over to `player` and stops `stop` metres away to talk for up to
  // `hold` seconds. Nobody crosses a road for it.
  Meeting* approach(const Passer& who, P player, double stop = 1.3, double hold = 45);
  // End a chat now. Whoever came over walks back to their route.
  void release(int id);
  // Everyone near a spot who is just walking by, for somebody to come over.
  std::vector<Passer> around(double x, double z, double from, double to) const;
  // Whoever is drawn in full right now, by id: for tags over their heads.
  struct Actor {
    std::unique_ptr<Pedestrian> body;
    Person walker;
    bool busy = false;
  };
  std::map<int, Actor*> cast;

private:
  struct Batch;
  struct Look {
    const Who* who;
    std::string build;
    double tall;
    T::Color colours[5];
    std::vector<std::unique_ptr<Actor>> stage;
  };
  struct Shown {
    int id;
    P at;
    double pace, gait, floor, far;
    bool film, umbrella = false, talking = false;
    Pose pose = Pose::none;
    double fall = 1, rise = 0;
  };
  // Whoever has stopped to look at a crash, and which one they have seen.
  struct Stare {
    P crash, at;
    double since = UNSET, left = 0;
    bool film = false;
  };
  T::Object3D scene;
  Umbrellas brollies;
  std::vector<Look> looks;
  std::map<std::string, std::unique_ptr<Batch>> batches;
  Puppet puppets[2];
  std::map<int, double> lost;
  std::map<int, Stare> staring;
  std::map<int, Meeting> met;
  std::vector<Shown> seen;
  double now = 0;
  const Look& lookOf(int id) const;
};
