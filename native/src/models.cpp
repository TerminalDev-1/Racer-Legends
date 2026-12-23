// Port of models.js.
#include "models.hpp"
#include "world.hpp"

const std::vector<Model>& models = showroom;
std::vector<Model> hired;
const Model& patrolcar = patrolModel;
Model stolen;
// Cars that turn up but are never for sale: the taxi and the smuggler's van.
void startModels() {
  hired = hire;
  const int cab[][2] = {{0x15171a, 0x16181b}, {0xe9c53a, 0x16181b}, {0x17181a, 0xf2b90c}, {0xf0b21a, 0x16181b}};
  hired[0].colors[0].color = cab[int(region)][0];
  hired[0].look.band = cab[int(region)][1];
  stolen = {};
  stolen.id = "stolen";
}
// A car taken off the street keeps the body and the paint it had in traffic,
// and drives like the nearest car of that kind. Traffic comes in four shapes.
const Model& steal(const std::string& kind, int color) {
  struct Shape {
    const char *kind, *like, *name;
    Look look;
  };
  static const Shape shapes[] = {
      {"sedan", "taxi", "saloon", {.wheel = {0.33, 0.21, 10}, .rim = 0xb9bec2, .lamps = "round", .tail = "blocks", .grille = "wide"}},
      {"hatch", "pike", "hatchback", {.wheel = {0.33, 0.22, 7}, .rim = 0xc2c6ca, .lamps = "blade", .tail = "bar"}},
      {"suv", "fenland", "SUV", {.wheel = {0.33, 0.24, 6}, .rim = 0x8b9094, .lamps = "wide", .tail = "stack", .grille = "plain"}},
      {"van", "van", "van", {.wheel = {0.33, 0.23, 6}, .rim = 0x8b9094, .lamps = "wide", .tail = "stack", .grille = "plain"}},
  };
  const Shape* shape = util::find(shapes, [&](auto& s) { return s.kind == kind; });
  if (!shape) shape = &shapes[0];
  stolen = modelOf(shape->like);
  stolen.id = "stolen";
  stolen.name = std::string("Stolen ") + shape->name;
  stolen.kind = "Taken off the street";
  stolen.price = 0;
  stolen.top = std::min(stolen.top, 132.0);
  stolen.colors = {{"Original paint", color}};
  stolen.spec = streetShapes.at(shape->kind);
  stolen.look = shape->look;
  return stolen;
}
const Model& modelOf(const std::string& id) {
  if (id == patrolcar.id) return patrolcar;
  if (id == "stolen") return stolen;
  for (auto& m : models)
    if (m.id == id) return m;
  for (auto& m : hired)
    if (m.id == id) return m;
  return models[1];
}
