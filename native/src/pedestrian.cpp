#include "pedestrian.hpp"
#include "navigation.hpp"
#include "river.hpp"

namespace {
double ease01(double x) {
  const double t = util::clamp(x, 0, 1);
  return t * t * (3 - 2 * t);
}
T::Mat metal(int color, double roughness, double metalness) { return T::MeshStandardMaterial({.color = color, .metalness = metalness, .roughness = roughness}); }
struct Stuff {
  T::Mat steel = metal(0xc9d0d6, 0.28, 0.85), gunmetal = metal(0x1b1d21, 0.36, 0.7), polymer = metal(0x0f1012, 0.62, 0), gold = metal(0xd9a94a, 0.28, 0.9),
         glass = metal(0x07090c, 0.08, 0.2);
  T::Mat gauze = T::MeshStandardMaterial({.color = 0xe9e6de, .roughness = 0.95, .side = T::DoubleSide});
  T::Mat dusk = T::ShaderMaterial("varying vec2 st;void main(){st=uv;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}",
                                  "varying vec2 st;void main(){float d=length(st-.5);gl_FragColor=vec4(.015,.02,.035,.46*(1.-smoothstep(.0,.5,d)));}", {},
                                  {.transparent = true, .depthWrite = false});
  T::Geometry blob = T::PlaneGeometry(1.04, 1.34);
};
Stuff& stuff() {
  static Stuff s;
  return s;
}
// Shapes that every person carries (the cuffs, the pistol, the phone) are the
// same for everybody, so they are made once and shared.
template <class Make, class... X>
T::Geometry keep(const char* kind, Make make, X... v) {
  static std::map<std::string, T::Geometry> kept;
  std::string key = kind;
  ((key += "," + std::to_string(v)), ...);
  T::Geometry& g = kept[key];
  if (!g) g = make(v...);
  return g;
}
T::Geometry roundBox(double w, double h, double d, double r) {
  return keep("box", [](double a, double b, double c, double e) { return T::RoundedBoxGeometry(a, b, c, 2, e); }, w, h, d, r);
}
T::Geometry cylinder(double top, double bottom, double h, int around, bool open = false) {
  return keep("cylinder", [](double a, double b, double c, int n, bool o) { return T::CylinderGeometry(a, b, c, n, 1, o); }, top, bottom, h, around, open);
}
T::Geometry torus(double r, double tube, int radial, int tubular, double arc = 2 * PI) {
  return keep("torus", [](double a, double b, int c, int d, double e) { return T::TorusGeometry(a, b, c, d, e); }, r, tube, radial, tubular, arc);
}
T::Object3D part(const T::Object3D& parent, const T::Geometry& shape, const T::Mat& mat, double x = 0, double y = 0, double z = 0) {
  auto m = T::Mesh(shape, mat);
  parent->add(m);
  m->position.set(x, y, z);
  m->castShadow = m->receiveShadow = true;
  return m;
}
T::Object3D box(const T::Object3D& parent, const T::Mat& mat, double x, double y, double z, double w, double h, double d, double r = 0.004) {
  return part(parent, roundBox(w, h, d, r), mat, x, y, z);
}
T::Object3D tube(const T::Object3D& parent, const T::Mat& mat, const std::vector<T::Vector3>& points, double r) {
  static std::map<std::string, T::Geometry> kept;
  std::string key = std::to_string(r);
  for (auto& p : points) key += "," + std::to_string(p.x) + "," + std::to_string(p.y) + "," + std::to_string(p.z);
  T::Geometry& g = kept[key];
  if (!g) g = T::TubeGeometry(T::CatmullRomCurve3(points), 40, r, 8);
  return part(parent, g, mat);
}
// For each pose: how far the palms turn down, then the left and the right hand.
struct Palms {
  double turn;
  Grip left, right;
};
Palms palmsOf(Pose p) {
  constexpr Grip relaxed = Grip::relaxed, flat = Grip::flat, grip = Grip::grip;
  switch (p) {
    case Pose::table:
      return {1.35, relaxed, relaxed};
    case Pose::seated:
      return {1.25, relaxed, relaxed};
    case Pose::ride:
      return {1.3, grip, grip};
    case Pose::surrender:
      return {1.5, flat, flat};
    case Pose::shut:
      return {1.4, flat, flat};
    case Pose::cuffed:
      return {1.5, relaxed, relaxed};
    case Pose::cuffing:
      return {0.5, grip, grip};
    case Pose::escort:
      return {0.4, relaxed, grip};
    case Pose::radar:
      return {0, relaxed, grip};
    case Pose::bagging:
      return {0.9, relaxed, grip};
    case Pose::smash:
      return {0.3, relaxed, grip};
    case Pose::rant:
      return {1, flat, flat};
    case Pose::film:
    case Pose::phone:
      return {0, relaxed, relaxed};
    case Pose::waiting:
      return {1.1, relaxed, relaxed};
    case Pose::lift:
      return {0.9, relaxed, relaxed};
    case Pose::push:
      return {0.2, grip, grip};
    case Pose::punch:
      return {0.9, grip, grip};
    default:
      return {0.4, relaxed, relaxed};
  }
}
// How many of each kind are in a scene, so that no two officers look the same.
int another(const T::Object3D& scene, const std::string& outfit) {
  if (castOf(outfit) < 2) return 0;
  static std::vector<std::tuple<std::weak_ptr<T::Node>, std::string, int>> cast;
  std::erase_if(cast, [](auto& c) { return std::get<0>(c).expired(); });
  for (auto& [where, name, n] : cast)
    if (where.lock() == scene && name == outfit) return ++n;
  cast.push_back({scene, outfit, 0});
  return 0;
}
}

Pedestrian::Pedestrian(const T::Object3D& s, const std::string& outfit, double keen) : Pedestrian(s, dressed(outfit, another(s, outfit)), keen, outfit) {}
Pedestrian::Pedestrian(const T::Object3D& s, const Who& person, double keen, const std::string& outfit)
    : rig(puppet(person.woman)), scene(s), who(person), police(outfit == "police"), booted(person.shoes.part == "boot"), seed(util::random() * 10) {
  const Stuff& k = stuff();
  const auto &root = rig.root, &head = rig.head, &body = rig.body;
  root->name = "person"; // whose joints move, see Room::settle
  scene->add(root);
  // Women are a little shorter. Their shoulders are narrower as it is.
  root->scale.setScalar((who.woman ? 0.945 : 1) * who.tall);
  meter = T::Group();
  if (police) {
    // The speed gun: a barrel along the hand, a grip in it and a screen.
    meter->position.set(-0.018, -0.335, 0);
    rig.limbs[1].hand->add(meter);
    box(meter, k.polymer, 0, 0, 0.012, 0.026, 0.032, 0.1, 0.008);
    box(meter, k.polymer, 0, -0.02, -0.074, 0.074, 0.15, 0.07, 0.012);
    auto lens = part(meter, cylinder(0.03, 0.033, 0.03, 28), k.polymer, 0, -0.107, -0.074);
    part(lens, cylinder(0.026, 0.026, 0.004, 28), k.glass, 0, -0.0155, 0);
    static const T::Mat lit = metal(0x62d9ae, 0.3, 0);
    box(meter, lit, 0, 0.056, -0.074, 0.05, 0.004, 0.034, 0.001);
  }
  for (Limb& l : rig.limbs) {
    // Handcuffs, only there when the pose asks for them.
    l.cuff = T::Group();
    for (const double y : {-0.238, -0.246}) {
      auto loop = T::Mesh(torus(0.0335, 0.0042, 8, 28), k.steel);
      loop->rotation.x = PI / 2;
      loop->position.y = y;
      l.cuff->add(loop);
    }
    if (l.s > 0)
      for (int j = 1; j < 6; j++) {
        auto link = T::Mesh(torus(0.0085, 0.0022, 6, 14), k.steel);
        link->position.set(-0.034 - j * 0.0125, -0.242, 0);
        link->rotation.x = j % 2 ? 0 : PI / 2;
        l.cuff->add(link);
      }
    l.cuff->visible = false;
    l.forearm->add(l.cuff);
  }
  look = std::make_unique<Figure>(rig, who, keen);
  if (who.chain)
    tube(body, k.gold, {{-0.075, 0.5, 0.012}, {-0.078, 0.47, -0.07}, {-0.045, 0.4, -0.132}, {0, 0.365, -0.142}, {0.045, 0.4, -0.132}, {0.078, 0.47, -0.07}, {0.075, 0.5, 0.012}},
         0.0032);
  if (who.stethoscope) {
    tube(body, k.polymer,
         {{-0.04, 0.3, -0.155},
          {-0.07, 0.4, -0.142},
          {-0.086, 0.485, -0.07},
          {-0.06, 0.52, 0.045},
          {0.06, 0.52, 0.045},
          {0.086, 0.485, -0.07},
          {0.075, 0.4, -0.142},
          {0.05, 0.27, -0.16}},
         0.0052);
    part(body, cylinder(0.019, 0.017, 0.011, 24), k.steel, -0.04, 0.29, -0.158)->rotation.x = PI / 2;
  }
  if (who.headset) {
    part(head, torus(0.1, 0.006, 8, 30, PI), k.polymer, 0, 0.165, 0.004)->scale.y = 1.16;
    for (const double side : {-1., 1.}) part(head, cylinder(0.034, 0.03, 0.026, 24), k.polymer, side * 0.094, 0.138, 0.01)->rotation.z = -side * PI / 2;
    tube(head, k.polymer, {{-0.1, 0.128, 0.0}, {-0.1, 0.095, -0.05}, {-0.075, 0.072, -0.1}, {-0.035, 0.07, -0.122}}, 0.0026);
    static const T::Geometry tip = T::SphereGeometry(0.0085, 12, 10);
    part(head, tip, k.polymer, -0.033, 0.07, -0.123);
  }
  if (who.glasses) {
    // Two rims, a bridge and arms that run back over the ears.
    const T::Mat frame = metal(who.glasses, 0.35, 0.15);
    for (const double side : {-1., 1.}) {
      auto rim = part(head, torus(0.0205, 0.0017, 8, 32), frame, side * 0.0318, 0.1462, -0.1045);
      rim->scale.y = 0.86;
      rim->rotation.y = -side * 0.16;
      tube(head, frame, {{side * 0.0515, 0.1505, -0.1005}, {side * 0.0725, 0.1525, -0.066}, {side * 0.0795, 0.1535, -0.02}, {side * 0.0805, 0.15, 0.012}}, 0.0016);
    }
    tube(head, frame, {{-0.0125, 0.149, -0.1065}, {0, 0.1515, -0.109}, {0.0125, 0.149, -0.1065}}, 0.0016);
  }
  if (who.headphones) {
    const T::Mat shell = metal(who.headphones, 0.5, 0.05);
    part(head, torus(0.103, 0.0075, 10, 40, PI), shell, 0, 0.158, 0.006)->scale.y = 1.2;
    for (const double side : {-1., 1.}) {
      part(head, cylinder(0.036, 0.034, 0.02, 28), k.polymer, side * 0.0915, 0.138, 0.008)->rotation.z = -side * PI / 2;
      part(head, cylinder(0.03, 0.036, 0.016, 28), shell, side * 0.1075, 0.138, 0.008)->rotation.z = -side * PI / 2;
    }
  }
  if (who.earrings)
    for (const double side : {-1., 1.}) part(head, torus(0.0088, 0.0014, 8, 24), k.gold, side * 0.0815, 0.1005, 0.006)->rotation.y = PI / 2;
  // What somebody has with them: a coffee, a phone they are reading, or a bag.
  cup = T::Group(), bag = T::Group();
  if (who.carry == Carry::cup) {
    static const T::Mat paper = metal(0xe8e2d6, 0.8, 0), sleeve = metal(0x8a5f3c, 0.9, 0);
    part(cup, cylinder(0.0385, 0.029, 0.108, 24), paper);
    part(cup, cylinder(0.0372, 0.0325, 0.045, 24, true), sleeve, 0, 0.002, 0)->scale.set(1.03, 1, 1.03);
    part(cup, cylinder(0.037, 0.041, 0.013, 24), k.polymer, 0, 0.058, 0);
    root->add(cup);
  }
  if (who.carry == Carry::bag) {
    // Hung from the left hand. It keeps itself upright while the arm swings.
    const T::Mat hide = metal(who.bag, 0.62, 0);
    box(bag, hide, 0, -0.27, 0, 0.1, 0.23, 0.31, 0.018);
    box(bag, hide, 0, -0.172, 0, 0.104, 0.05, 0.316, 0.014);
    box(bag, k.gold, 0.052, -0.2, 0, 0.004, 0.016, 0.03, 0.002);
    for (const double x : {-0.03, 0.03}) tube(bag, hide, {{x, -0.16, -0.085}, {x * 0.7, -0.06, -0.055}, {x * 0.25, -0.004, 0}, {x * 0.7, -0.06, 0.055}, {x, -0.16, 0.085}}, 0.0055);
    root->add(bag);
  }
  // A bandage round the head, for those who needed one.
  bandage = T::Group();
  if (!outfit.empty()) {
    auto wrap = part(bandage, cylinder(0.0985, 0.096, 0.042, 40, true), k.gauze, 0, 0.198, 0.002);
    wrap->scale.z = 1.17;
    wrap->rotation.x = 0.1;
    box(bandage, k.gauze, 0.05, 0.204, -0.098, 0.05, 0.046, 0.016, 0.006)->rotation.y = -0.5;
  }
  bandage->visible = false;
  head->add(bandage);
  shade = part(root, k.blob, k.dusk, 0, 0.013, 0);
  shade->castShadow = false;
  shade->rotation.x = -PI / 2;
  // A phone in the right hand, for whoever needs one.
  mobile = T::Group();
  box(mobile, k.polymer, 0, 0, 0, 0.0085, 0.15, 0.072, 0.004);
  box(mobile, k.glass, -0.0042, 0, 0, 0.0016, 0.144, 0.067, 0.0006);
  for (const double z : {0.018, 0.0}) part(mobile, cylinder(0.006, 0.006, 0.003, 16), k.glass, 0.005, 0.056, z)->rotation.z = PI / 2;
  mobile->position.set(-0.03, -0.35, -0.012);
  rig.limbs[1].hand->add(mobile);
  mobile->visible = false;
  // A pistol in the fist, along the forearm, so it points wherever the arm does.
  pistol = T::Group();
  box(pistol, k.polymer, 0, 0.004, 0.012, 0.025, 0.034, 0.094, 0.007)->rotation.x = 0.2; // in the hand
  box(pistol, k.polymer, 0, -0.052, -0.036, 0.024, 0.128, 0.02, 0.004);                  // the frame
  box(pistol, k.gunmetal, 0, -0.062, -0.058, 0.0255, 0.182, 0.027, 0.004);               // the slide
  auto barrel = part(pistol, cylinder(0.0068, 0.0068, 0.012, 16), k.gunmetal, 0, -0.155, -0.056);
  part(barrel, cylinder(0.0045, 0.0045, 0.013, 12), k.polymer);
  box(pistol, k.polymer, 0, -0.145, -0.074, 0.004, 0.006, 0.006, 0.001); // the sights
  box(pistol, k.polymer, 0, 0.018, -0.074, 0.012, 0.006, 0.006, 0.001);
  for (int i = 0; i < 6; i++) box(pistol, k.polymer, 0, 0.012 - i * 0.005, -0.058, 0.0262, 0.0018, 0.022, 0.0005);
  part(pistol, torus(0.016, 0.0025, 6, 20), k.polymer, 0, -0.036, -0.013)->rotation.y = PI / 2; // the guard
  box(pistol, k.polymer, 0, -0.034, -0.018, 0.005, 0.005, 0.014, 0.001);                        // the trigger
  pistol->position.set(-0.02, -0.333, 0.0);
  rig.limbs[1].hand->add(pistol);
  pistol->visible = false;

  joints = {body, head};
  for (auto& l : rig.limbs)
    for (auto& j : {l.thigh, l.shin, l.foot, l.arm, l.forearm}) joints.push_back(j);
  joints.push_back(rig.hip);
  shown.resize(joints.size());
  root->visible = false;
}
Pedestrian::~Pedestrian() { scene->remove(rig.root); }

// Bend an arm so that its hand ends up at a point in the world.
void Pedestrian::grab(Limb& l, const T::Vector3& at, T::Vector3 pole) {
  rig.body->updateWorldMatrix();
  T::Vector3 goal = rig.body->worldToLocal(at) - l.arm->position;
  constexpr double upper = 0.292, lower = 0.3;
  const double reach = std::min(goal.length(), upper + lower - 0.012);
  goal.normalize();
  const double along = (upper * upper - lower * lower + reach * reach) / (2 * reach), out = std::sqrt(std::max(0., upper * upper - along * along));
  // Elbows point down and a little outwards.
  pole.x *= l.s;
  pole.addScaledVector(goal, -pole.dot(goal)).normalize();
  T::Vector3 elbow = (goal * along).addScaledVector(pole, out);
  goal.multiplyScalar(reach).sub(elbow).normalize();
  const T::Vector3 down{0, -1, 0};
  const T::Quaternion arm = T::Quaternion().setFromUnitVectors(down, elbow.normalize());
  l.arm->face(arm);
  l.forearm->face(T::Quaternion().setFromUnitVectors(down, goal.applyQuaternion({-arm.x, -arm.y, -arm.z, arm.w})));
}

void Pedestrian::draw(Person* who_, bool show, double time) {
  const auto &root = rig.root, &hip = rig.hip, &body = rig.body, &head = rig.head;
  root->visible = who_ && show && !who_->hidden;
  if (!root->visible) {
    clock = 0;
    return;
  }
  Person& w = *who_;
  const Pose pose = w.pose;
  const double dt = clock ? std::max(0., time - clock) : 1;
  clock = time;
  if (pose != posed) {
    posed = pose;
    // A punch is over in a moment, so it gets into its guard faster.
    easing = posed == Pose::punch ? 0.12 : 0.55;
  }
  for (auto& j : joints) j->turned = false, j->rotation.set(0, 0, 0);
  // In police hands.
  const bool caught = w.arrested;
  look->carry(!caught);
  // A punch: out straight in the first half of the swing, back to the guard in the
  // second.
  const double jab = pose == Pose::punch ? std::sin(PI * std::min(1., w.swing / 0.5)) : 0;
  bandage->visible = w.bandage;
  const bool moving = w.remaining != 0, run = moving && w.run, sprint = run && w.sprint;
  talk = dt >= 0.5 ? (w.talking && !moving ? 1 : 0) : talk + ((w.talking && !moving ? 1 : 0) - talk) * (1 - std::exp(-dt * 6));
  const double phase = (w.steps + w.progress) * PI;
  // How far into moving (0 standing, 1 on the move) and how fast (0 walk, 1 run, 2
  // sprint), eased so that nobody snaps from one to the other. The step count stays
  // where it was while they come to a stop.
  go += ((moving ? 1 : 0) - go) * (dt >= 0.5 ? 1 : 1 - std::exp(-dt * 7));
  if (moving) {
    pace += ((w.dash || sprint ? 2 : run ? 1 : 0) - pace) * (dt >= 0.5 ? 1 : 1 - std::exp(-dt * 5));
    cycle = w.steps + w.progress;
  }
  if (go < 0.002) go = 0;
  const bool curb = !road(w.x, w.z) && (w.x < -9 || (district(w.x, w.z) && std::min(std::abs(w.x - snap(w.x)), std::abs(w.z - snap(w.z))) > 9));
  const auto slip = slipAt(w.x, w.z);
  root->position.set(w.x, (curb ? 0.12 : 0.01) + slipHeight(slip ? slip->along : 0), w.z);
  root->rotation.yawFirst = true;
  root->rotation.set(0, w.yaw + (moving ? w.offset : 0), 0);
  if (pose == Pose::asleep) {
    // Flat on the back, with the head where the pillow is.
    root->position = w.bed;
    root->rotation.set(PI / 2, w.bedYaw, 0);
  }
  // Getting up from the ground: sit up first, then feet under and stand.
  const double rise = pose == Pose::down ? util::clamp(w.rise, 0, 1) : 0, sitting = ease01(rise / 0.45), standing = ease01((rise - 0.45) / 0.55);
  if (pose == Pose::down && !rise) {
    // Knocked off their feet: over backwards, and flat on the back.
    const double t = ease01(w.fall);
    root->rotation.set(PI / 2 * t, w.yaw, 0);
    root->position.y += 0.13 * t;
  } else if (rise) {
    // The feet stay where they were; the hips come forward over them.
    const double back = (THIGH + SHIN) * (1 - standing);
    root->position.x += std::sin(w.yaw) * back;
    root->position.z += std::cos(w.yaw) * back;
  }
  root->position.y += w.lift;
  look->update(time, w.talking, pose == Pose::asleep || (pose == Pose::down && w.fall > 0.5 && !(w.rise > 0)));
  // Standing still, the whole body turns to whoever is being aimed at. On the move
  // only the upper half does.
  const std::optional<P> aim = caught ? std::nullopt : w.aim;
  const double toward = aim ? std::atan2(w.x - aim->x, w.z - aim->z) : 0;
  if (aim && !moving) root->rotation.y = toward;
  pistol->visible = w.armed && !w.collapsed && !caught;
  // Walking, running and standing about: see locomotion.
  hip->position.x = 0;
  const double stride0 = std::isnan(w.stride) ? gait(w).stride : w.stride;
  const double stand = locomote(rig, {cycle, go, pace, stride0 / (0.74 + 0.36 * std::min(1., pace) + 0.25 * std::max(0., pace - 1)), time, seed, booted});
  const bool bent = pose == Pose::inspect && util::mod(time * 0.5, 2) > 1;
  for (Limb& l : rig.limbs) {
    const double s = l.s, stride = moving ? s * std::cos(phase) : 0, flex = moving ? std::max(0., s * std::sin(phase)) : 0;
    auto &thigh = l.thigh->rotation, &shin = l.shin->rotation, &foot = l.foot->rotation, &arm = l.arm->rotation, &forearm = l.forearm->rotation;
    l.cuff->visible = pose == Pose::cuffed || pose == Pose::table;
    switch (pose) {
      case Pose::radar:
        arm.set(s > 0 ? 0.92 : 0.53, 0, -s * 0.19);
        forearm.set(s > 0 ? 0.58 : 1.07, 0, s > 0 ? -0.28 : 0.53);
        break;
      case Pose::cuffed: // wrists together behind the back
        arm.set(-0.6 - stride * 0.04, 0, s * 0.02);
        forearm.set(-0.16, 0, -s * 0.74);
        break;
      case Pose::cuffing: // both hands on the wrists of the person in front
        arm.set(0.5, 0, -s * 0.06);
        forearm.set(0.62, 0, -s * 0.3);
        break;
      case Pose::shut: // both palms against the car door
        arm.set(1.05, 0, -s * 0.05);
        forearm.set(0.35, 0, 0);
        break;
      case Pose::escort: // a firm grip on their arm
        if (s < 0) break;
        arm.set(0.28, 0, 0.34);
        forearm.set(0.75, 0, 0.1);
        break;
      case Pose::ride:
        // On a motorcycle: knees round the tank, feet back on the pegs. The hands
        // are put on the grips by `reach`.
        thigh.set(1.02, 0, s * 0.42);
        shin.x = -1.52;
        foot.x = 0.42;
        arm.set(0.9, 0, s * 0.15);
        forearm.set(0.5, 0, 0);
        break;
      case Pose::table:
      case Pose::seated:
        thigh.x = 1.5;
        shin.x = -1.45;
        foot.x = -0.05;
        arm.set(0.62 + w.lean * 0.35, 0, s * (pose == Pose::table ? 0.02 : 0.2));
        forearm.set(0.93 - w.lean * 0.3, 0, -s * (pose == Pose::table ? 0.34 : 0.5));
        break;
      case Pose::surrender: // hands up, and not quite steady
        arm.set(2.55 + 0.03 * std::sin(time * 17 + s), 0, s * 0.42);
        forearm.set(0.5, 0, s * 0.12);
        break;
      case Pose::bagging: {
        // Both hands over the counter, one after the other into the bag.
        const double beat = std::sin(time * 9 + s * 1.4);
        arm.set(0.95 + 0.16 * beat, 0, -s * 0.05);
        forearm.set(0.5 - 0.3 * beat, 0, -s * 0.22);
        break;
      }
      case Pose::smash: // elbow back, then through the glass
        if (s < 0) break;
        arm.set(w.swing < 0.45 ? 1.9 : 0.75, 0, 0.06);
        forearm.set(w.swing < 0.45 ? 1.5 : 0.35, 0, 0);
        break;
      case Pose::punch: {
        // Fists up by the chin. The right one goes straight out.
        const double hit = s > 0 ? jab : 0;
        arm.set(0.95 + 0.62 * hit, 0, s * (0.32 - 0.24 * hit));
        forearm.set(1.9 - 1.78 * hit, 0, -s * (0.55 - 0.45 * hit));
        break;
      }
      case Pose::asleep:
      case Pose::down:
        thigh.x = 0.02;
        shin.x = -0.06;
        foot.x = 0.3;
        arm.set(0.05, 0, s * 0.16);
        forearm.set(0.1, 0, -s * 0.12);
        break;
      case Pose::propped: // leaning back against the car, one arm across the ribs
        thigh.x = 0.3 + 0.06 * s;
        shin.x = -0.2;
        foot.x = -0.08;
        arm.set(s > 0 ? 0.42 : -0.22, 0, s * (s > 0 ? -0.06 : 0.2));
        forearm.set(s > 0 ? 1.15 : 0.35, 0, s > 0 ? -1.05 : 0);
        break;
      case Pose::dizzy: // one hand to the forehead, the other feeling for the car
        thigh.x = 0.22;
        shin.x = -0.26;
        foot.x = 0.04;
        if (s < 0) arm.set(-0.3, 0, -0.3), forearm.set(0.3, 0, 0);
        break;
      case Pose::limp: // the bad leg stays stiff, and an arm stays round the ribs
        if (s < 0) break;
        thigh.x *= 0.45;
        shin.x = -0.1 - 0.2 * flex;
        foot.x = -thigh.x - shin.x;
        arm.set(0.4, 0, -0.06);
        forearm.set(1.15, 0, -1.05);
        break;
      case Pose::inspect: // hands on the head, then bending down to see how bad it is
        if (!bent) break;
        arm.set(0.75, 0, s * 0.1);
        forearm.set(0.35, 0, 0);
        thigh.x = 0.5;
        shin.x = -0.75;
        foot.x = 0.25;
        break;
      case Pose::rant: {
        // Arms out wide, then a finger at whoever did this.
        const double t = util::mod(time * 0.62 + s * 0.04, 2), poke = 0.16 * std::sin(time * 11);
        if (t < 1)
          arm.set(0.62 + 0.12 * std::sin(time * 5), 0, s * 0.62), forearm.set(0.85 + 0.2 * std::sin(time * 5 + s), 0, s * 0.35);
        else if (s > 0)
          arm.set(1.3 + poke, 0, 0.02), forearm.set(0.28 - poke, 0, 0);
        else
          arm.set(-0.12, 0, -0.5), forearm.set(0.5, 0, 1.15);
        break;
      }
      case Pose::film: // a phone held up in both hands
        arm.set(1.02 + 0.02 * std::sin(time * 1.3), 0, -s * 0.16);
        forearm.set(0.82, 0, -s * 0.3);
        break;
      case Pose::phone:
        if (s > 0) break;
        arm.set(0.2 + 0.1 * std::sin(time * 2.2), 0, -0.2);
        forearm.set(0.6 + 0.25 * std::sin(time * 2.9), 0, 0.1);
        break;
      case Pose::still:
        arm.set(0.02, 0, s * 0.1);
        forearm.set(0.12, 0, 0);
        break;
      case Pose::kneel: // on one knee
        thigh.x = s > 0 ? 0.12 : 1.5;
        shin.x = s > 0 ? -1.72 : -1.42;
        foot.x = s > 0 ? 0.2 : -0.08;
        break;
      case Pose::hurt: // down on the ground, one leg stretched out, holding on to it
        thigh.x = s > 0 ? 1.42 : 1.95;
        shin.x = s > 0 ? -0.06 : -1.75;
        foot.x = s > 0 ? 0.1 : -0.18;
        arm.set(s > 0 ? 0.62 : -0.62, 0, s * (s > 0 ? 0.02 : 0.3));
        forearm.set(s > 0 ? 0.42 : 0.12, 0, s > 0 ? -0.2 : 0);
        break;
      case Pose::lift:
        thigh.x = 0.62;
        shin.x = -0.98;
        foot.x = 0.36;
        break;
      case Pose::waiting: // hands folded at the belt
        arm.set(0.16, 0, s * 0.12);
        forearm.set(0.95, 0, -s * 0.85);
        break;
      default:
        break;
    }
    // Talk with the right hand: it eases up into a loose open palm and stays there,
    // with a small beat now and then on a stressed word and quiet stretches in
    // between, never a steady pump. Point when insulted.
    if (s > 0 && talk > 0.01) {
      const bool low = pose == Pose::seated;
      const double t = time + seed, phrase = std::max(0., std::sin(t * 0.83) + 0.6 * std::sin(t * 0.31 + 1.7) - 0.45),
                   beat = std::min(1., phrase) * std::max(0., std::sin(t * 2.6) * std::sin(t * 1.07 + 0.4));
      arm.x += talk * ((low ? 0.03 : 0.14) + 0.06 * beat);
      forearm.x += talk * ((low ? 1.08 : 1.02) + 0.16 * beat - forearm.x);
      forearm.z *= 1 - 0.55 * talk;
    }
    if (s > 0 && w.point > 0 && !moving) {
      const double up = std::min(1., w.point * 2);
      arm.x += (1.32 - arm.x) * up;
      forearm.x += (0.16 - forearm.x) * up;
      forearm.z *= 1 - up;
    }
  }
  meter->visible = pose == Pose::radar;
  if (w.point > 0) w.point -= 1. / 90;
  // Hands that are full: not while running, fighting or under arrest.
  const bool free = pose == Pose::none && !caught && !aim && !w.armed && pace < 0.5 && !(w.air > 0), reading = who.carry == Carry::phone && free && !w.umbrella && !w.look;
  Limb &left = rig.limbs[0], &right = rig.limbs[1];
  cup->visible = who.carry == Carry::cup && free && !w.umbrella;
  bag->visible = who.carry == Carry::bag && pose != Pose::asleep && pose != Pose::down;
  {
    // Which way the palms turn, and what the fingers hold.
    const Palms palms = palmsOf(pose);
    const bool busy = aim || w.hold;
    for (int i = 0; i < 2; i++) {
      const double s = rig.limbs[i].s;
      rig.limbs[i].hand->rotation.y = s * (busy ? 0.1 : s > 0 && w.point > 0 ? 0.75 : s > 0 ? palms.turn + (0.75 - palms.turn) * talk : palms.turn);
      look->grip(i, busy || (s > 0 && pistol->visible) ? Grip::grip
                    : s > 0 && w.point > 0             ? Grip::flat
                    : s > 0                            ? (cup->visible || (w.umbrella && free) ? Grip::grip : palms.right)
                    : bag->visible                     ? Grip::grip
                                                       : palms.left);
    }
  }
  auto at = [&](Limb& l, double y, double x, double z) {
    l.hand->updateWorldMatrix();
    return root->worldToLocal(l.hand->localToWorld({x, y, z}));
  };
  if (cup->visible || reading || (w.umbrella && free)) {
    const double sip = 0.04 * std::sin(time * 1.7);
    if (w.umbrella) {
      right.arm->rotation.set(0.62, 0, 0.1);
      right.forearm->rotation.set(1.62, 0, -0.16);
    } else {
      right.arm->rotation.set(0.3 + 0.4 * sip, 0, 0.1);
      right.forearm->rotation.set((reading ? 1.55 : 1.28) + sip, 0, -0.42);
    }
    right.hand->rotation.y = reading ? 0.35 : 0.1;
  }
  if (reading) head->rotation.x -= 0.34;
  if (cup->visible) cup->position = at(right, -0.345, -0.032, -0.012);
  if (bag->visible) {
    left.arm->rotation.x *= 0.45;
    left.forearm->rotation.x *= 0.4;
    left.arm->rotation.z -= 0.07;
    bag->position = at(left, -0.352, 0.012, 0);
    bag->rotation.x = 0.35 * left.arm->rotation.x;
  }
  // Whoever comes past gets a look.
  if (w.look && pose == Pose::none) {
    head->rotation.y += w.look;
    head->rotation.x += 0.04;
  }
  mobile->rotation.z = pose == Pose::film ? PI / 2 : 0;
  if (pose == Pose::film)
    mobile->position.set(-0.085, -0.375, -0.02);
  else
    mobile->position.set(-0.03, -0.35, -0.012);

  const bool seated = pose == Pose::table || pose == Pose::seated || pose == Pose::ride;
  // A small nod that comes and goes with the sentence, not a bobble.
  const double nod = talk * 0.03 * std::sin((time + seed) * 2.3) * (0.4 + 0.6 * std::abs(std::sin((time + seed) * 0.7)));
  if (pose == Pose::ride) {
    // Tucked forward over the tank, eyes on the road.
    body->rotation.x = -0.42;
    head->rotation.x = 0.34;
  } else if (seated) {
    body->rotation.x = -0.1 - 0.22 * w.lean + 0.008 * std::sin(time * 1.7);
    head->rotation.x = -body->rotation.x * 0.5 + nod;
  } else
    head->rotation.x += nod;
  switch (pose) {
    case Pose::kneel:
      body->rotation.x = -0.56 + 0.025 * std::sin(time * 2.1);
      head->rotation.x = -0.18;
      break;
    case Pose::hurt:
      body->rotation.x = 0.16 + 0.05 * std::sin(time * 2.6);
      head->rotation.set(-0.3 + 0.07 * std::sin(time * 1.3), 0.16 * std::sin(time * 0.8), 0);
      break;
    case Pose::lift:
      body->rotation.x = -0.62 + 0.5 * std::min(1., (w.reach[0] ? w.reach[0]->y : 0) / 0.9);
      break;
    case Pose::push:
      body->rotation.x -= 0.1;
      break;
    case Pose::propped: // breathing hard
      body->rotation.x = -0.3 + 0.035 * std::sin(time * 3.1);
      head->rotation.set(-0.3 + 0.05 * std::sin(time * 0.9), 0.22 * std::sin(time * 0.6), 0);
      break;
    case Pose::dizzy:
      body->rotation.set(-0.12, 0, 0.05 * std::sin(time * 1.6));
      head->rotation.set(-0.32, 0.1 * std::sin(time * 1.1), 0);
      break;
    case Pose::limp:
      body->rotation.x = -0.24;
      body->rotation.z = moving ? 0.07 * std::sin(phase) : 0;
      head->rotation.x = -0.02;
      break;
    case Pose::inspect:
      body->rotation.x = bent ? -0.55 : -0.04;
      head->rotation.set(bent ? 0.1 : -0.28, 0.25 * std::sin(time * 1.4), bent ? 0 : 0.05 * std::sin(time * 3));
      break;
    case Pose::rant:
      body->rotation.x = -0.1 + 0.04 * std::sin(time * 5);
      head->rotation.x = 0.04 + 0.05 * std::sin(time * 7);
      break;
    case Pose::film:
      head->rotation.x = -0.05;
      break;
    case Pose::punch:
      // The shoulder goes in with the fist.
      body->rotation.y += 0.42 * jab;
      head->rotation.y -= 0.3 * jab;
      body->rotation.x -= 0.06 + 0.05 * jab;
      break;
    default:
      break;
  }
  shade->visible = !seated && pose != Pose::asleep && pose != Pose::down && !w.lift;
  const double low = pose == Pose::kneel ? 0.5 : pose == Pose::lift ? 0.8 : pose == Pose::hurt ? 0.15 : bent ? 0.84 : 0;
  hip->position.y = low ? low : seated ? 0.545 : stand;
  // Poses that put the legs somewhere of their own sit square on the hips.
  if (low || seated || pose == Pose::asleep || pose == Pose::down || pose == Pose::propped || pose == Pose::dizzy) {
    hip->rotation.set(0, 0, 0);
    hip->position.x = 0;
    body->rotation.z = 0;
  }
  if (rise) {
    const double tuck = std::sin(PI * standing);
    for (Limb& l : rig.limbs) {
      l.thigh->rotation.set(1.5 * (1 - standing) + 0.45 * tuck, 0, l.s * 0.05);
      l.shin->rotation.set(-1.9 * tuck, 0, 0);
      l.foot->rotation.set(util::clamp(-(l.thigh->rotation.x + l.shin->rotation.x), -0.8, 0.48) * standing, 0, 0);
      // Hands behind on the ground to sit up, then on the knees to stand.
      l.arm->rotation.set(-0.55 * (1 - sitting) + (0.75 * tuck - 0.1) * sitting, 0, l.s * 0.18);
      l.forearm->rotation.set(0.15 + 0.6 * tuck, 0, 0);
    }
    body->rotation.x = PI / 2 * (1 - sitting) - 0.55 * tuck;
    head->rotation.x = -0.35 * (1 - sitting) + 0.2 * tuck;
    hip->position.y = 0.12 + (stand - 0.12) * standing;
  }
  // A jump: legs tuck up on the way, reach down for the ground, then the knees take
  // the landing.
  const double air = std::max(0., w.air);
  if (air || w.land > 0) {
    const double up = air ? std::min(1., w.airTime / 0.16) : 0, reaching = air && w.vy < 0 ? std::min(1., -w.vy / 3.2) : 0, tuck = up * (1 - 0.65 * reaching);
    // The knees give most a moment after touching down, then straighten.
    const double give = air ? 0 : 0.85 * std::sin(PI * util::clamp(1 - w.land, 0, 1));
    hip->rotation.set(0, hip->rotation.y * (1 - up), 0);
    hip->position.x *= 1 - up;
    double ground = 0;
    for (Limb& l : rig.limbs) {
      auto &thigh = l.thigh->rotation, &shin = l.shin->rotation, &foot = l.foot->rotation, &arm = l.arm->rotation, &forearm = l.forearm->rotation;
      const double lead = l.s > 0 ? 1 : 0.6;
      thigh.set(thigh.x + (0.95 * lead - thigh.x) * tuck + 0.68 * give, 0, l.s * 0.04 * tuck);
      shin.set(shin.x + (-1.45 * lead - shin.x) * tuck - 1.25 * give, 0, 0);
      foot.set(air ? foot.x + (-0.35 - foot.x) * tuck : util::clamp(-(thigh.x + shin.x), -0.8, 0.48), 0, 0);
      ground = std::max(ground, THIGH * std::cos(thigh.x) + SHIN * std::cos(thigh.x + shin.x));
      if (pose != Pose::none || aim) continue;
      // Arms swing up with the jump and out for balance.
      const double lift = std::max(tuck, give * 0.5);
      arm.set(arm.x + ((l.s > 0 ? 0.5 : 0.38) - arm.x) * lift, 0, l.s * (0.105 + 0.42 * lift));
      forearm.set(forearm.x + (0.8 - forearm.x) * lift, 0, 0);
    }
    body->rotation.x += -0.1 * tuck - 0.3 * give;
    head->rotation.x += 0.08 * tuck + 0.18 * give;
    hip->position.y = air ? stand : ground + SOLE;
  }
  root->position.y += air;
  shade->position.y = 0.013 - air;
  shade->scale.setScalar(1 - std::min(0.45, air * 0.6));
  if (w.duck) {
    // Bend at the knees and the waist to get under the roof of a car.
    body->rotation.x -= 0.95 * w.duck;
    head->rotation.x -= 0.25 * w.duck;
    for (Limb& l : rig.limbs) {
      l.thigh->rotation.x = 1.05 * w.duck;
      l.shin->rotation.x = -1.65 * w.duck;
      l.foot->rotation.x = 0.6 * w.duck;
    }
    hip->position.y = THIGH * std::cos(1.05 * w.duck) + SHIN * std::cos(0.6 * w.duck) + SOLE;
  }
  // Hands that have to end up at the head: to hold it, or a phone to the ear.
  auto toHead = [&](Limb& l, double x, double y, double z) {
    head->updateWorldMatrix();
    grab(l, head->localToWorld({x, y, z}), pose == Pose::phone ? T::Vector3{0.75, -0.8, -0.55} : T::Vector3{0.5, -1, 0.35});
  };
  if (pose == Pose::dizzy)
    toHead(right, 0.05, 0.2, -0.13);
  else if (pose == Pose::phone)
    toHead(right, 0.112, 0.07, -0.035);
  else if (pose == Pose::inspect && !bent)
    for (Limb& l : rig.limbs) toHead(l, l.s * 0.085, 0.262, 0.01);
  if (aim) {
    // Both hands up at eye level, arms straight, sights on them.
    body->rotation.y = util::clamp(util::wrap(toward - root->rotation.y), -1.35, 1.35);
    body->rotation.x = -0.06;
    head->rotation.set(0, 0, 0);
    for (Limb& l : rig.limbs) {
      const double side = l.s < 0 ? -0.015 : 0.03;
      grab(l, {w.x - std::sin(toward) * 0.5 + std::cos(toward) * side, root->position.y + 1.43 - (l.s < 0 ? 0.03 : 0), w.z - std::cos(toward) * 0.5 - std::sin(toward) * side});
    }
  }
  mobile->visible = reading || pose == Pose::phone || pose == Pose::film;
  for (int i = 0; i < 2; i++)
    if (w.reach[i]) grab(rig.limbs[i], *w.reach[i]);
  if (const Grips* held = w.hold ? w.hold->marks.get() : nullptr) {
    if (pose == Pose::cuffing)
      for (int i = 0; i < 2; i++) grab(rig.limbs[i], held->wrists[i]);
    else if (pose == Pose::escort)
      grab(right, held->elbow);
    else if (pose == Pose::guide)
      grab(right, held->head), grab(left, held->elbow);
  }
  easing = std::max(0., easing - dt);
  // The way from one pose to the next takes a moment.
  const double follow = easing && dt < 0.5 ? 1 - std::exp(-dt * (posed == Pose::punch ? 45 : 10)) : 1;
  for (size_t i = 0; i < joints.size(); i++) {
    T::Quaternion q = joints[i]->facing();
    if (follow < 1) q = T::Quaternion(shown[i]).slerp(q, follow);
    joints[i]->face(shown[i] = q);
  }
  if (follow < 1) hip->position.y = height + (hip->position.y - height) * follow;
  height = hip->position.y;
  // The sights stay level, whatever the wrist has to do for it.
  if (pistol->visible && aim) {
    T::Quaternion hand;
    for (T::Node* n = right.hand.get(); n; n = n->parent) hand = n->facing() * hand;
    T::Euler level;
    level.yawFirst = true;
    pistol->face(T::Quaternion{-hand.x, -hand.y, -hand.z, hand.w} * T::Quaternion().setFromEuler(level.set(PI / 2, toward, 0)));
  } else
    pistol->face({});
  // Where somebody else can take hold of them.
  if (caught) {
    if (!w.marks) w.marks = std::make_shared<Grips>();
    for (int i = 0; i < 2; i++) {
      rig.limbs[i].forearm->updateWorldMatrix();
      w.marks->wrists[i] = rig.limbs[i].forearm->localToWorld({0, -0.2, 0.03});
    }
    w.marks->elbow = left.arm->localToWorld({-0.03, -0.2, 0.03});
    head->updateWorldMatrix();
    w.marks->head = head->localToWorld({0, 0.3, 0.02});
  }
}
