// Port of main.js: starts everything, then moves and draws the game.
#include "../engine/gl.hpp"
#include "../platform/platform.hpp"
#include "asphalt.hpp"
#include "car.hpp"
#include "cinema.hpp"
#include "city.hpp"
#include "clouds.hpp"
#include "collisions.hpp"
#include "damage.hpp"
#include "environment.hpp"
#include "hud.hpp"
#include "mode.hpp"
#include "navigation.hpp"
#include "world.hpp"
#include "wreck.hpp"
#include <algorithm>
#include <cstdio>
#include <cstring>

constexpr double KM = 1.609344;
// What the command line can ask for, for tests and pictures.
struct Options {
  std::string shot, region, sky, time, car = "legend";
  std::vector<double> view; // where the camera is, where it looks and the lens
  double at[3] = {UNSET, 0, 0};
  int w = 1440, h = 810, frames = 0, bench = 0;
  bool forward = false, plain = false; // without the dashboard
  double turn = 0;
};
static Options options;
static void read(int argc, char** argv) {
  for (int i = 1; i < argc; i++) {
    const std::string a = argv[i];
    auto next = [&] { return ++i < argc ? argv[i] : ""; };
    if (a == "--shot")
      options.shot = next();
    else if (a == "--region")
      options.region = next();
    else if (a == "--sky")
      options.sky = next();
    else if (a == "--time")
      options.time = next();
    else if (a == "--car")
      options.car = next();
    else if (a == "--size")
      options.w = std::atoi(next()), options.h = std::atoi(next());
    else if (a == "--frames")
      options.frames = std::atoi(next());
    else if (a == "--bench")
      options.bench = std::atoi(next());
    else if (a == "--forward")
      options.forward = true;
    else if (a == "--turn")
      options.turn = std::atof(next());
    else if (a == "--plain")
      options.plain = true;
    else if (a == "--at")
      for (double& v : options.at) v = std::atof(next());
    else if (a == "--view")
      while (i + 1 < argc && std::strncmp(argv[i + 1], "--", 2)) options.view.push_back(std::atof(next()));
  }
}
static void savePicture(const std::string& file) {
  const int w = platform::width, h = platform::height;
  std::vector<uint8_t> p(size_t(w) * size_t(h) * 3);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glPixelStorei(0x0D05, 1); // GL_PACK_ALIGNMENT
  glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, p.data());
  if (FILE* f = std::fopen(file.c_str(), "wb")) {
    std::fprintf(f, "P6 %d %d 255\n", w, h);
    for (int y = h; y--;) std::fwrite(&p[size_t(y) * size_t(w) * 3], 3, size_t(w), f);
    std::fclose(f);
  }
}

struct Game {
  T::Scene scene;
  T::Camera cam;
  Atmosphere sky{scene};
  Clouds clouds{sky.uniforms};
  Skylight relight{scene, sky};
  PlayerCar ride{scene};
  Pavement pavement = asphalt();
  City town = city(scene, pavement.material, sky.uniforms.phase, sky.uniforms.sunDir, sky.uniforms.time);
  Ocean water{scene};
  T::Object3D cabin = T::Group();
  std::shared_ptr<T::Lamp> lamp = std::make_shared<T::Lamp>();
  Cinema cinema{scene, cam, town.street, pavement, ride.car, cabin, sky, water};
  P vehicle{120 + laneSign * 2.2, 60, 0};
  Model model;
  MovementKeys keys;
  Gears gears;
  double speed = 0, steer = 0, look = 0, pitch = 0, chase = 0;
  bool reverse = false;
  Drive action = Drive::none;
  std::string doing = "Parked"; // what the dial says
  Damage damage;
  Aftermath scars{scene};
  Hud hud;
  int lampsLeft = 2;
  std::map<const T::Node*, T::Vector3> homes; // of the indicators
  std::optional<Motion> motion;               // sliding after a crash, out of control
  double recovery = 0, impactTimer = 0, shake = 0, smoking = 0, seconds = 0;

  Game() {
    cabin->visible = false;
    scene.add(cabin);
    lamp->color = T::Color(0xffefca);
    lamp->distance = 65;
    lamp->angle = 0.56;
    lamp->penumbra = 0.62;
    lamp->decay = 1.2;
    scene.lamps.push_back(lamp);
    sky.climate.set(options.sky.empty() ? world->sky : options.sky);
    if (!options.time.empty()) sky.climate.set(options.time);
    if (!std::isnan(options.at[0])) vehicle = {options.at[0], options.at[1], options.at[2]};
    drive(options.car, -1);
    advance(0);
  }
  bool playing = options.shot.empty() && !options.bench; // tests leave saved cars alone
  void drive(const std::string& id, int color) {
    model = modelOf(id);
    if (model.colors.empty()) model = modelOf("legend"); // nothing has been stolen yet
    ride.set(model.id, color < 0 ? model.colors[0].color : color);
    damage.soft = model.soft;
    if (playing) damage.load(model.id);
    showDamage();
  }
  void advance(double dt) {
    sky.update(scene, dt, water, pavement);
    clouds.paint(sky.climate.seconds, cam.position);
    relight.update(sky.climate.seconds);
  }
  static const char* nameOf(Drive d) { return d == Drive::Drive ? "Drive" : d == Drive::Brake ? "Brake" : d == Drive::Reverse ? "Reverse" : d == Drive::Boost ? "Boost" : "Coast"; }
  void showDamage() {
    if (ride.rig->bend) ride.rig->bend(damage.dents);
    // A lamp goes out when the corner it sits in is crushed.
    lampsLeft = 2;
    for (size_t i = 0; i < ride.rig->beams.size() && i < 2; i++) {
      const double side = i ? 1 : -1;
      const bool gone =
          std::any_of(damage.dents.begin(), damage.dents.end(), [&](const Dent& d) { return d.power > 0.2 && std::hypot(d.x - side * 0.64, d.z + 2.3) < 0.6 + 0.6 * d.power; });
      ride.rig->beams[i]->color = gone ? T::Color(0.03, 0.03, 0.035) : ride.rig->glow;
      if (gone) lampsLeft--;
    }
    // Indicators move with the metal they sit in, or break with it.
    if (!ride.rig->hazards) return;
    for (auto& lamp : ride.rig->hazards->children) {
      const auto home = homes.try_emplace(lamp.get(), lamp->position).first->second;
      const Point3 p = bend({home.x, home.y, home.z}, damage.dents);
      lamp->position.set(p.x, p.y, p.z);
      lamp->visible = std::hypot(p.x - home.x, p.z - home.z) < 0.12;
    }
  }
  void frame(double dt) {
    water.clock->value += dt;
    seconds += dt;
    advance(dt);
    recovery = std::max(0., recovery - dt);
    impactTimer = std::max(0., impactTimer - dt);
    shake *= std::exp(-3.2 * dt);
    if (ride.rig->hazards) ride.rig->hazards->visible = impactTimer > 0 && std::sin(seconds * 9) > 0;
    move(dt);
    wearAndTear(dt);
    ride.roll(speed * dt / 3.6 * (reverse ? -1 : 1), steer);
    ride.rig->shine(action);
    ride.rig->light->color = T::Color(action == Drive::Brake ? 0xffabb0 : 0xff2034).multiplyScalar(action == Drive::Brake ? 6 : 2.2);
    pavement.vehicle->value.set(vehicle.x, vehicle.z, vehicle.yaw, action == Drive::Brake ? 2.6 : 0.64);
    draw();
    if (options.plain) return;
    screen.scale = platform::density;
    screen.w = platform::width / screen.scale;
    screen.h = platform::height / screen.scale;
    hud.draw(dt, vehicle, {std::min(1., speed / (model.top * KM)), int(util::round(speed / KM)), doing}, limitAt(vehicle), std::string(world->city) + "\n" + sky.climate.label,
             damage, nullptr, {});
  }
  // Which way the kerb pushes back: towards wherever there still is road.
  static Touch kerb(P car) {
    double nx = 0, nz = 0;
    for (int i = 0; i < 24; i++) {
      const double a = i * PI / 12;
      if (!road(car.x + std::cos(a) * 0.9, car.z + std::sin(a) * 0.9)) continue;
      nx += std::cos(a);
      nz += std::sin(a);
    }
    double l = std::hypot(nx, nz);
    if (!l) l = 1;
    nx /= l, nz /= l;
    // The corner that reaches furthest over the edge.
    const double c = std::cos(car.yaw), s = std::sin(car.yaw);
    P corners[4];
    double deep[4], most = -INF;
    for (int i = 0; i < 4; i++) {
      const double r = i < 2 ? -1 : 1, b = i % 2 ? 1 : -1;
      corners[i] = {car.x + r * 1.05 * c + b * 2.35 * s, car.z - r * 1.05 * s + b * 2.35 * c};
      deep[i] = -(corners[i].x - car.x) * nx - (corners[i].z - car.z) * nz;
      most = std::max(most, deep[i]);
    }
    P at;
    int n = 0;
    for (int i = 0; i < 4; i++)
      if (deep[i] > most - 0.3) at.x += corners[i].x, at.z += corners[i].z, n++;
    return {{nx, nz}, {at.x / n, at.z / n}};
  }
  // True when it was a real crash, and not just a brush along something.
  bool impact(const Touch& touch) {
    const int way = reverse ? -1 : 1;
    const P going = motion ? P{motion->vx, motion->vz} : velocity(vehicle.yaw, speed / 3.6 * way);
    const Rebound hit = rebound(vehicle, nullptr, going, {}, touch, 1);
    const double closing = hit.closing;
    const auto result = accident(speed, vehicle, nullptr, reverse, &touch.normal);
    const P ahead = velocity(vehicle.yaw, way);
    // Brushing along something costs paint and speed, not control of the car.
    if (closing < 2.5) {
      const double was = speed, along = (going.x + touch.normal.x * closing) * ahead.x + (going.z + touch.normal.z * closing) * ahead.z;
      speed = motion ? 0 : std::max(0., std::min(speed, along * 3.6 * 0.985));
      motion.reset();
      if (was > 14) {
        scars.scrape(touch.at, touch.normal, 3, speed / 14);
        shake = std::max(shake, 0.14);
        const Dent here = dentOn(vehicle, touch, 2);
        if (std::none_of(damage.dents.begin(), damage.dents.end(), [&](const Dent& d) { return std::hypot(d.x - here.x, d.z - here.z) < 0.9; })) {
          damage.hit(vehicle, touch, 2.6);
          showDamage();
        }
      }
      if (speed < 2) {
        speed = 0;
        if (!impactTimer) hud.say("Road edge · S to reverse");
      }
      return false;
    }
    damage.hit(vehicle, touch, closing * 0.8);
    showDamage();
    scars.burst(touch, closing, {ride.paint, 0x8a8782});
    shake = std::max(shake, std::min(1., closing / 14));
    // A light hit leaves the driver in control. A hard one does not.
    const double rest = hit.a.vx * ahead.x + hit.a.vz * ahead.z;
    if (!motion && closing < 5 && rest > 5)
      speed = std::min(speed, rest * 3.6);
    else {
      motion = hit.a;
      speed = 0;
      reverse = false;
      gears.clear();
    }
    impactTimer = std::max(impactTimer, closing > 7 ? 9. : 4.);
    hud.say(std::string(result ? result->label : "Collision") + " · Road edge");
    return true;
  }
  // The car slides until the tyres grip, leaving rubber on the road.
  void skidding(double dt) {
    auto tyres = [&] {
      std::vector<P> list;
      for (auto& w : ride.rig->wheels) {
        const double x = w->position.x, z = w->position.z, c = std::cos(vehicle.yaw), s = std::sin(vehicle.yaw);
        list.push_back({vehicle.x + x * c + z * s, vehicle.z - x * s + z * c});
      }
      return list;
    };
    const auto before = tyres();
    const P to = slide(vehicle, *motion, dt);
    if (!road(to.x, to.z)) {
      const Touch edge = kerb(vehicle);
      const double into = -(motion->vx * edge.normal.x + motion->vz * edge.normal.z);
      if (into > 2.5)
        impact(edge);
      else {
        motion->vx += edge.normal.x * into;
        motion->vz += edge.normal.z * into;
        motion->spin *= 0.6;
        if (std::hypot(motion->vx, motion->vz) < 0.4) motion.reset();
      }
    } else
      vehicle = to;
    const auto after = tyres();
    for (size_t i = 0; i < before.size(); i++) scars.skid(before[i], after[i], 0.62);
    if (motion && motion->still) motion.reset();
    if (!motion) recovery = std::max(recovery, 0.5);
  }
  // Smoke from a ruined engine bay.
  void wearAndTear(double dt) {
    const double total = damage.total();
    smoking -= dt;
    if (total > 0.3 && damage.front() > 0.5 && smoking <= 0) {
      const bool bad = total > 0.7;
      const double s = std::sin(vehicle.yaw), c = std::cos(vehicle.yaw), x = (util::random() - 0.5) * 0.7;
      smoking = bad ? 0.09 : 0.2;
      scars.puff({vehicle.x + x * c - 1.6 * s, 0.85, vehicle.z - x * s - 1.6 * c}, bad ? 0.12 : 0.85, bad ? 0.42 : 0.2);
    }
    scars.update(dt, sky.climate.day);
  }
  void move(double dt) {
    auto [forward, turn, pressed] = keys.sample();
    if (options.forward) forward = 1;
    double wheel = options.turn ? options.turn : turn;
    const Drive pedal = gears.step(forward > 0, forward < 0, speed == 0, false, dt);
    if (motion || recovery > 0) {
      speed = 0;
      action = Drive::Coast;
      doing = "Impact";
      if (motion) skidding(dt);
      return;
    }
    const bool back = pedal == Drive::Reverse;
    const Drive input = back || pedal == Drive::none ? Drive::Coast : pedal;
    if (speed == 0) reverse = back;
    if (reverse && input == Drive::Drive)
      speed = std::max(0., speed - 35 * dt), action = Drive::Brake;
    else if (reverse && back)
      speed = std::min(22., speed + 11 * dt), action = Drive::Reverse;
    else {
      action = input;
      doing = input == Drive::Coast && speed == 0 ? "Parked" : "";
      speed = util::clamp(speed + dt * (input == Drive::Brake ? -35 * model.stop : input == Drive::Drive ? 18 * model.go : -7), 0, model.top * KM);
    }
    if (doing != "Parked" || action != Drive::Coast || speed) doing = nameOf(action);
    // A bent car is slower and wants to go its own way.
    const double pace = damage.pace();
    if (pace < 1) speed = std::min(speed, model.top * KM * pace * pace);
    if (speed > 8) wheel += damage.pull();
    steer += (wheel - steer) * (1 - std::exp(-9 * dt));
    const double meters = speed * dt / 3.6 * (reverse ? -1 : 1);
    const int slices = std::max(1, int(std::ceil(std::abs(meters))));
    for (int i = 0; i < slices; i++) {
      const double delta = meters / slices, yaw = vehicle.yaw + steer * delta * 0.19 * std::min(1.12, model.grip) / (1 + std::pow(speed / (38 * model.grip), 2));
      const P to{vehicle.x - std::sin(yaw) * delta, vehicle.z - std::cos(yaw) * delta, yaw};
      if (road(to.x, to.z)) {
        vehicle = to;
        continue;
      }
      const Touch edge = kerb(vehicle);
      if (impact(edge))
        doing = "Impact";
      else if (speed) {
        // Along the kerb, and the kerb turns the wheels with it.
        const double face = std::atan2(-edge.normal.x, -edge.normal.z) + (reverse ? PI : 0), side = angle(vehicle.yaw - face) < 0 ? -1 : 1, run = face + side * PI / 2,
                     step = std::abs(delta) * (reverse ? -1 : 1);
        const P along{vehicle.x - std::sin(run) * step + edge.normal.x * 0.02, vehicle.z - std::cos(run) * step + edge.normal.z * 0.02,
                      vehicle.yaw + angle(run - vehicle.yaw) * std::min(1., dt * 4)};
        if (road(along.x, along.z)) vehicle = along;
      } else
        doing = "Parked";
      break;
    }
  }
  void draw() {
    const double a = vehicle.yaw, sin = std::sin(a), cos = std::cos(a);
    ride.car->position.set(vehicle.x, 0, vehicle.z);
    ride.car->rotation.set(0, a, 0);
    const double range = 6.5 + chase * 5;
    cam.position.set(vehicle.x + range * std::sin(a + look), 2.45 + chase * 1.35, vehicle.z + range * std::cos(a + look));
    T::Euler turn;
    turn.yawFirst = true;
    double roll = 0;
    if (shake > 0.004) {
      cam.position.x += std::sin(seconds * 71) * 0.11 * shake;
      cam.position.y += std::sin(seconds * 93) * 0.08 * shake;
      roll = std::sin(seconds * 57) * 0.02 * shake;
    }
    turn.set(pitch - 0.19 - chase * 0.045, a + look, roll);
    cam.quaternion.setFromEuler(turn);
    cam.fov = 58 + std::min(10., speed * 0.025);
    if (auto& v = options.view; v.size() >= 6) {
      cam.position.set(v[0], v[1], v[2]);
      cam.lookAt({v[3], v[4], v[5]});
      if (v.size() > 6) cam.fov = v[6];
    }
    cam.near = 0.35;
    cam.aspect = double(platform::width) / platform::height;
    cam.updateProjectionMatrix();
    cam.updateMatrixWorld();
    const bool beams = sky.climate.day < 0.43 || sky.climate.fog > 0.45 || sky.climate.rain > 0.45;
    const double glare = lampsLeft == 2 ? 1 : lampsLeft == 1 ? 0.55 : 0.03;
    lamp->intensity = beams ? lamp->intensity + (620 * glare - lamp->intensity) * 0.12 : 0;
    lamp->position.set(vehicle.x - 2.45 * sin, 0.72, vehicle.z - 2.45 * cos);
    lamp->direction = T::Vector3{-11.55 * sin, -0.72, -11.55 * cos}.normalize();
    water.bed->visible = false;
    sky.position(scene, cam.position, false, cam.direction());
    town.update(cam.position, sky.climate.seconds, cinema.saving, sky.climate.hour);
    T::renderer.width = platform::width;
    T::renderer.height = platform::height;
    cinema.render();
  }
};

int main(int argc, char** argv) {
  read(argc, argv);
  const double begin = platform::now();
  auto lap = [&](const char* what) {
    if (!options.shot.empty() || options.bench) std::printf("%6.2f s  %s\n", platform::now() - begin, what), std::fflush(stdout);
  };
  if (!platform::open("Racer Legends", options.w, options.h, options.shot.empty())) return 1;
  if (!loadGL(platform::gl)) {
    platform::message("Racer Legends", "This computer's graphics driver has no OpenGL 3.3.");
    return 1;
  }
  T::renderer.start();
  lap("window");
  Region r = Region::uk;
  for (int i = 0; i < 4; i++)
    if (options.region == worlds[i].key) r = Region(i);
  startWorld(r);
  startCareer();
  startHouses();
  startModels();
  lap("map");
  Game game;
  lap("city");
  platform::events.key = [&](Key k, bool down, bool again) {
    if (again) return;
    if (k == Key::F11 && down) platform::fullscreen(!platform::isFullscreen());
    down ? game.keys.press(k) : game.keys.release(k);
  };
  platform::events.focus = [&](bool on) {
    if (!on) game.keys.clear();
  };
  if (!options.shot.empty()) {
    for (int i = 0; i < std::max(2, options.frames); i++) game.frame(1.0 / 30);
    lap("frames");
    savePicture(options.shot);
    std::printf("%d draws, %d triangles, %d programs, GL error %x\n", T::renderer.draws, T::renderer.triangles, T::renderer.programs, glGetError());
    platform::close();
    return 0;
  }
  double last = platform::now(), first = 0;
  int count = 0;
  while (platform::pump()) {
    const double now = platform::now(), dt = std::min(0.18, now - last);
    last = now;
    game.frame(dt);
    platform::swap(!options.bench);
    if (!options.bench) continue;
    if (++count == 60) first = platform::now(), T::renderer.draws = T::renderer.triangles = 0;
    if (count == 60 + options.bench) {
      std::printf("%.1f fps, %.1f ms on the graphics card, %d draws and %d triangles per frame\n", options.bench / (platform::now() - first), game.cinema.cost,
                  T::renderer.draws / options.bench, T::renderer.triangles / options.bench);
      break;
    }
  }
  platform::close();
}
