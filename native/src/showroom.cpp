// Port of showroom.js: Legends Motors. Every car there is, on turntables, with
// its price beside it.
#include "car.hpp"
#include "ledger.hpp"
#include "room.hpp"
#include "world.hpp"

constexpr double W = 15, D = 11.5;
// Where each car stands: x, z and the way its nose points.
static const std::map<std::string, std::array<double, 3>> spots{{"apex", {0, -5.2, PI + 0.6}}, {"vantor", {-9.4, 5.4, -2.1}}, {"legend", {9.4, 5.4, 2.1}},
                                                                {"brute", {-9.6, -0.4, -2.1}}, {"pike", {9.6, -0.4, 2.1}},    {"bramley", {-9.2, -6.4, -2.3}},
                                                                {"fenland", {9.2, -6.4, 2.3}}};
namespace {
struct Shown {
  const Model* model;
  Rig rig;
  double x, z, yaw;
  T::Mat card;
  P at; // the card
};
}
Rooms dealership(const Ledger& ledger) {
  auto made = std::make_unique<Room>(0x20262c, 0xf7fbff, 0x6f6a64, 0.85);
  Room& room = *made;
  T::Scene& scene = room.scene;
  const auto cube = T::BoxGeometry(), disc = T::CylinderGeometry(0.5, 0.5, 1, 48);
  const auto m = [&](int color, double roughness = 0.7, double metalness = 0) { return T::MeshStandardMaterial({.color = color, .metalness = metalness, .roughness = roughness}); };
  const auto white = m(0x7f888f, 0.85);
  const auto black = m(0x14171a, 0.4);
  const auto lime = T::MeshBasicMaterial({.color = 0xcdf23c});
  const auto steel = m(0xb9c0c4, 0.25, 0.8);
  const auto oak = m(0x9d754d, 0.5);
  const auto glow = T::MeshBasicMaterial({.color = T::Color(2.4, 2.3, 2.15)});
  const auto make = [&](const T::Mat& mat, double x, double y, double z, double w, double h, double d, const T::Geometry& geo = {}, double yaw = 0) {
    const auto o = T::Mesh(geo ? geo : cube, mat);
    o->position.set(x, y, z);
    o->scale.set(w, h, d);
    o->rotation.y = yaw;
    o->receiveShadow = true;
    scene.add(o);
    return o;
  };
  // Large polished tiles.
  Canvas tile(256, 256);
  Canvas& pen = tile;
  pen.fillStyle = "#5c6369";
  pen.fillRect(0, 0, 256, 256);
  // Soft mottling, so that the tiles do not look like plastic.
  for (int i = 0; i < 260; i++) {
    const double r = 8 + i * 37 % 30, x = std::fmod(i * 97.3, 256), y = std::fmod(i * 61.7 + i % 7 * 19, 256);
    Paint spot = Canvas::createRadialGradient(x, y, 0, x, y, r);
    spot.addColorStop(0, i % 2 ? "rgba(255,255,255,.035)" : "rgba(20,26,32,.05)");
    spot.addColorStop(1, "rgba(0,0,0,0)");
    pen.fillStyle = spot;
    pen.fillRect(x - r, y - r, r * 2, r * 2);
  }
  pen.strokeStyle = "#3f464c";
  pen.lineWidth = 2;
  pen.strokeRect(0, 0, 256, 256);
  const auto tiles = T::CanvasTexture(tile);
  tiles->repeatX = tiles->repeatY = true;
  tiles->repeat.set(20, 16);
  tiles->anisotropy = 8;
  make(T::MeshStandardMaterial({.map = tiles, .metalness = 0.1, .roughness = 0.16}), 0, -0.05, 0, W * 2, 0.1, D * 2);
  make(white, 0, 3, -D - 0.1, W * 2, 6.4, 0.2);
  for (const double s : Each{-1, 1}) {
    make(white, s * (W + 0.1), 3, 0, 0.2, 6.4, D * 2);
    make(black, s * (W - 0.02), 1.5, 0, 0.06, 3, D * 2);
    make(lime, s * (W - 0.05), 3.04, 0, 0.05, 0.05, D * 2);
  }
  make(black, 0, 6.1, 0, W * 2, 0.1, D * 2);
  // Rings of light over the cars, and strips down the middle.
  for (auto& [id, place] : spots) {
    const auto [x, z, yaw] = place;
    (void)yaw;
    const auto ring = make(glow, x, 5.3, z, 1, 1, 1, T::TorusGeometry(1.9, 0.07, 8, 48));
    ring->rotation.x = PI / 2;
    for (const double s : Each{-1, 1}) make(black, x + s * 1.9, 5.7, z, 0.02, 0.8, 0.02);
  }
  for (const double x : Each{-4.2, 4.2}) make(glow, x, 5.98, 1, 0.18, 0.04, 18);
  // The glass front, with the avenue outside.
  const auto street = T::MeshBasicMaterial({.map = outdoors()});
  make(street, 0, 2.7, D + 0.6, -W * 2, 5.6, 0.02);
  for (double x = -W; x <= W; x += 3) make(black, x, 3, D, 0.12, 6.2, 0.16);
  make(black, 0, 5.75, D, W * 2, 0.5, 0.2);
  make(black, 0, 3.1, D, 3, 0.12, 0.18);
  for (const double s : Each{-1, 1}) make(steel, s * 0.14, 1.2, D - 0.1, 0.05, 1, 0.05);
  // Name on the back wall.
  Canvas title(2048, 256);
  Canvas& t = title;
  t.fillStyle = "#14171a";
  t.fillRect(0, 0, 2048, 256);
  t.fillStyle = "#cdf23c";
  t.font = "italic 900 190px Arial";
  t.textAlign = "center";
  t.fillText("///  LEGENDS MOTORS", 1024, 195, 1980);
  const auto titleMap = T::CanvasTexture(title);
  make(black, 0, 4.4, -D + 0.02, 17, 2.2, 0.06);
  const auto name = T::Mesh(T::PlaneGeometry(16, 2), T::MeshBasicMaterial({.map = titleMap}));
  name->position.set(0, 4.4, -D + 0.07);
  scene.add(name);
  // Reception, with somebody behind it, and a place to wait.
  make(oak, 0, 0.55, -D + 2.0, 4.6, 1.1, 0.7);
  make(black, 0, 1.13, -D + 2.0, 4.8, 0.07, 0.85);
  make(lime, 0, 0.09, -D + 2.37, 4.6, 0.05, 0.03);
  make(black, 1.2, 1.45, -D + 1.9, 0.75, 0.46, 0.04);
  for (const double s : Each{-1, 1}) {
    make(black, s * 13.8, 0.35, -D + 1, 1.6, 0.5, 0.9);
    make(m(0x2f6b48, 0.9), s * 13.8, 1.1, -D + 1, 1.3, 1, 0.7, T::SphereGeometry(0.5, 12, 10));
  }

  room.sun(0xfff1dc, 1.75, {5, 11, 7}, 17, 14, 30);
  // The cars, each with a board beside it on the way in.
  const auto cars = std::make_shared<std::vector<Shown>>();
  for (auto& model : models) {
    const auto it = spots.find(model.id);
    if (it == spots.end()) continue;
    const auto [x, z, yaw] = it->second;
    Rig rig = forge(model.id);
    for (auto& b : rig.beams) b->color.setRGB(1.5, 1.45, 1.35);
    rig.light->color.setRGB(0.9, 0.05, 0.07);
    make(black, x, 0.03, z, 5.7, 0.14, 5.7, disc);
    make(lime, x, 0.085, z, 1, 1, 1, T::TorusGeometry(2.85, 0.025, 6, 64))->rotation.x = PI / 2;
    rig.root->position.set(x, 0.1, z);
    rig.root->rotation.y = yaw;
    scene.add(rig.root);
    const double bx = x ? x - util::sign(x) * 3.15 : 3.3, bz = z + (x ? 1.5 : 1.4);
    make(steel, bx, 0.6, bz, 0.05, 1.2, 0.05, disc);
    const auto board = T::MeshBasicMaterial();
    const auto card = T::Mesh(T::PlaneGeometry(0.86, 0.54), board);
    card->position.set(bx, 1.32, bz);
    card->rotation.yawFirst = true;
    card->rotation.set(-0.35, x ? -util::sign(x) * 0.35 : 0, 0);
    scene.add(card);
    cars->push_back({&model, rig, x, z, yaw, board, {bx, bz}});
  }
  room.refresh = [=, &ledger] {
    for (auto& [model, rig, x, z, yaw, card, at] : *cars) {
      const bool mine = util::has(ledger.cars, model->id);
      rig.paint->color = T::Color(ledger.color(model->id));
      Canvas c(512, 320);
      c.fillStyle = "#101418";
      c.fillRect(0, 0, 512, 320);
      c.fillStyle = "#cdf23c";
      c.fillRect(0, 0, 12, 320);
      c.fillStyle = "#fff";
      c.font = "900 58px Arial";
      c.fillText(model->name, 38, 76, 450);
      c.fillStyle = "#aeb9c2";
      c.font = "30px Arial";
      c.fillText(model->kind, 38, 122, 450);
      c.fillText(std::to_string(int(model->top)) + " mph", 38, 172);
      c.fillStyle = mine ? "#cdf23c" : "#fff";
      c.font = "900 66px Arial";
      c.fillText(mine ? ledger.drives == model->id ? "YOU DRIVE IT" : "YOURS" : world->money + util::thousands(model->price), 38, 272, 450);
      card->map = T::CanvasTexture(c, true, 8);
    }
  };
  const auto staff = std::make_shared<Pedestrian>(scene.root, "clerk");
  Person seller;
  seller.x = -0.4, seller.z = -D + 1.1, seller.yaw = PI;
  Tall tall;
  for (auto& c : *cars) tall.push_back({c.x, c.z, 1.5, 1.5});
  room.reflections = 0.6;
  room.start = {0, D - 1.7, 0};
  room.allowed = [=](double x, double z) {
    return std::abs(x) < W - 0.5 && z > -D + 2.9 && z < D - 0.5 &&
           !util::some(
               *cars,
               [&](auto& c) {
                 const double dx = x - c.x, dz = z - c.z, cos = std::cos(c.yaw), sin = std::sin(c.yaw);
                 return (std::abs(dx * cos - dz * sin) < 1.3 && std::abs(dx * sin + dz * cos) < 2.62) || std::hypot(x - c.at.x, z - c.at.z) < 0.3;
               });
  };
  room.spot = [=, &ledger](const Person& w) {
    if (w.z > D - 2.4 && std::abs(w.x) < 1.6) return Chance{"door", "Leave Legends Motors"};
    Chance best;
    double near = 2.2;
    for (auto& c : *cars) {
      const double d = std::max(0., std::hypot(w.x - c.x, w.z - c.z) - 2.3);
      if (d >= near) continue;
      near = d;
      best = {"car", (util::has(ledger.cars, c.model->id) ? "Your " : "Look at the ") + c.model->name};
      best.car = c.model;
    }
    return best;
  };
  room.enter = [&room](const Door&, const std::vector<int>&) { room.refresh(); };
  // A colour somebody is only looking at.
  room.paint = [=](const std::string& id, int color) {
    for (auto& c : *cars)
      if (c.model->id == id) c.rig.paint->color = T::Color(color);
  };
  room.draw = [=, &room](Walker& w, T::Camera& cam, bool third, double time, double pitch, double look, const Mood& mood) mutable {
    street->color.setRGB(0.06 + mood.day * 0.8, 0.08 + mood.day * 0.78, 0.17 + mood.day * 0.72);
    room.avatar->draw(&w, third, time);
    staff->draw(&seller, true, time);
    roomCamera(cam, w, third, pitch, look, {-W + 0.2, W - 0.2, -D + 0.2, D - 0.2}, tall);
  };
  return made;
}
