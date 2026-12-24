#pragma once
// Port of flight.js, flight-materials.js and passage.js: the airliner to another
// country, and the flight nobody knows about.
#include "bushplane.hpp"
#include "car.hpp"
#include "flight-sky.hpp"
#include "pedestrian.hpp"
#include "world.hpp"

T::Object3D jet();
T::Mat groundMaterial(bool runway);
// A film between two countries. `frame` draws it, and returns true once it is over.
struct Film {
  virtual ~Film() = default;
  virtual bool frame(double t) = 0;
  std::string caption;

protected:
  explicit Film(double ambient, bool saving);
  T::Scene scene;
  T::Camera camera;
  T::Vector3 sun;
  FlightSky sky;
};
struct Airliner : Film {
  Airliner(const World& destination, bool saving);
  bool frame(double t) override;

private:
  const World& to;
  T::Object3D plane = jet(), cabin = T::Group(), wheels = T::Group(), shadow;
  T::Ref<double> fade = T::ref(1.0);
  struct Passenger {
    std::unique_ptr<Pedestrian> look;
    Person who;
  };
  std::vector<Passenger> passengers;
};
// Off a dirt strip, up through the clouds next to a man without a name, and down
// again where a taxi is waiting. Four shots.
struct Passage : Film {
  Passage(int paint, bool saving);
  bool frame(double total) override;
  static std::pair<int, double> shot(double t); // which of the four it is, and how far in
  bool spoke = false;
  Person pilot;

private:
  Bushplane plane;
  T::Ref<double> breeze = T::ref(0.0);
  T::Object3D cabin = T::Group(), shadow;
  T::Ref<double> fade = T::ref(1.0);
  struct Puff {
    T::Object3D o;
    T::Mat m;
  };
  std::vector<Puff> puffs;
  std::unique_ptr<Pedestrian> him;
  PlayerCar taxi{scene};
  double was = 0;
};
