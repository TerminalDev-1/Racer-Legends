// Port of hangar.js: somewhere outside the city, a tin hangar at night with one
// plane in it. Nobody says where it is.
#include "bushplane.hpp"
#include "car.hpp"
#include "room.hpp"

constexpr double W = 11.5, D = 14;
// Ribbed tin: eight ribs per sheet, `sheets` of them.
static T::Mat ribs(int color, double sheets) {
  const auto m = T::MeshStandardMaterial({.color = color, .metalness = 0.35, .roughness = 0.55});
  m->onBeforeCompile = [sheets](T::Shader& s) {
    s.vertexShader = "varying float along;\n" + T::replaced(s.vertexShader, "#include <uv_vertex>", "along=uv.x*" + T::fixed(sheets) + ";");
    s.fragmentShader = "varying float along;\nfloat ridge(float u){return .5+.204*sin(u*50.2655);}\n" + T::replaced(s.fragmentShader, "#include <normal_fragment_maps>", R"(
      float h=ridge(along);
      vec2 slope=2.4*vec2(ridge(along+dFdx(along))-h,ridge(along+dFdy(along))-h);
      vec3 sx=normalize(-dFdx(vViewPosition)),sy=normalize(-dFdy(vViewPosition)),r1=cross(sy,normal),r2=cross(normal,sx);
      float det=dot(sx,r1)*(gl_FrontFacing?1.:-1.);
      // Far away the ribs are thinner than a dot, and would only flicker.
      float clear=1.-smoothstep(.02,.06,fwidth(along));
      normal=normalize(mix(normal,normalize(abs(det)*normal-sign(det)*(slope.x*r1+slope.y*r2)),clear));)");
  };
  return m;
}
static T::Tex concrete() {
  Canvas p(1024, 1024);
  p.fillStyle = "#6f706c";
  p.fillRect(0, 0, 1024, 1024);
  int64_t seed = 9;
  const auto r = [&] { return double(seed = seed * 16807 % 2147483647) / 2147483647; };
  for (int i = 0; i < 9000; i++) {
    const double v = 90 + r() * 45, x = r() * 1024, y = r() * 1024, w = 1 + r() * 5;
    p.fillStyle = rgba(v, v, v - 3, 0.22);
    p.fillRect(x, y, w, 1 + r() * 5);
  }
  for (int i = 0; i < 16; i++) {
    const double x = 260 + r() * 520, y = 300 + r() * 520, s = 16 + r() * 60;
    auto g = p.createRadialGradient(x, y, 0, x, y, s);
    g.addColorStop(0, "#100f0e99");
    g.addColorStop(1, "#100f0e00");
    p.fillStyle = g;
    p.fillRect(x - s, y - s, s * 2, s * 2);
  }
  p.strokeStyle = "#1414148c";
  p.lineWidth = 2.5;
  for (int i = 1; i < 5; i++) {
    p.beginPath();
    p.moveTo(i * 204.8, 0);
    p.lineTo(i * 204.8, 1024);
    p.moveTo(0, i * 204.8);
    p.lineTo(1024, i * 204.8);
    p.stroke();
  }
  return T::CanvasTexture(p, true, 8);
}
Rooms hangar() {
  auto made = std::make_unique<Room>(0x04060a, 0x9fb4d2, 0x2a2622, 0.5);
  Room& room = *made;
  T::Scene& scene = room.scene;
  scene.fogColor = T::Color(0x070a10);
  scene.fogDensity = 0.017;
  const auto mat = [](int color, double roughness = 0.7, double metalness = 0) {
    return T::MeshStandardMaterial({.color = color, .metalness = metalness, .roughness = roughness});
  };
  const auto lit = [](double r, double g, double b) { return T::MeshBasicMaterial({.color = T::Color(r, g, b)}); };
  const auto cube = T::BoxGeometry(), cyl = T::CylinderGeometry(0.5, 0.5, 1, 24);
  const auto make = [&](const T::Mat& m, double x, double y, double z, double w, double h, double d, const T::Geometry& geo = {}) {
    const auto o = T::Mesh(geo ? geo : cube, m);
    o->position.set(x, y, z);
    o->scale.set(w, h, d);
    o->castShadow = o->receiveShadow = m->kind != T::Material::basic;
    scene.add(o);
    return o;
  };
  const auto steel = mat(0x3b444b, 0.5, 0.6), wood = mat(0x7a5a36, 0.85), black = mat(0x15171a, 0.6), red = mat(0x8e2a1f, 0.5, 0.2), yellow = mat(0xd2a21f, 0.6),
             blue = mat(0x254a6b, 0.5, 0.3), net = mat(0x59604a, 0.95), banded = mat(0x5d4429, 0.9);
  make(T::MeshStandardMaterial({.map = concrete(), .roughness = 0.62}), 0, -0.05, 0, 2 * W + 1, 0.1, 2 * D + 1);
  // ---- The shell: walls, a round roof on steel arches, and doors ajar -------------
  const auto wall = ribs(0x7c878c, 14);
  for (const double s : Each{-1, 1}) make(wall, s * (W + 0.1), 2, 0, 0.1, 4, 2 * D);
  make(ribs(0x7c878c, 12), 0, 4.5, D, 2 * W, 9, 0.1);
  const auto tin = ribs(0x69747a, 30);
  tin->side = T::DoubleSide;
  const auto roof = make(tin, 0, -0.95, 0, 1, 0.88, 1, T::CylinderGeometry(W + 1.7, W + 1.7, 2 * D, 44, 1, true, -1.12, 2.24).rotateX(PI / 2).rotateZ(PI));
  roof->castShadow = false;
  const auto rib = T::TorusGeometry(W + 1.55, 0.09, 8, 40, 2.24).rotateZ(PI / 2 - 1.12);
  for (double z = -D + 1; z <= D; z += 4.2) {
    make(steel, 0, -0.95, z, 1, 0.88, 1, rib)->castShadow = false;
    for (const double s : Each{-1, 1}) make(steel, s * (W - 0.05), 2, z, 0.16, 4.2, 0.2);
  }
  // The big doors stand open by a few metres, and it is night out there.
  const auto door = ribs(0x5d686e, 7);
  for (const double s : Each{-1, 1}) {
    make(door, s * 8.1, 3.6, -D, 6.9, 7.4, 0.14);
    make(steel, s * 4.7, 3.6, -D + 0.02, 0.16, 7.4, 0.22);
    make(yellow, s * 4.7, 0.9, -D + 0.12, 0.2, 1.8, 0.04);
  }
  make(steel, 0, 7.4, -D, 2 * W, 0.3, 0.4);
  const auto night = T::ShaderMaterial("varying vec2 p;void main(){p=uv;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}",
                                       "varying vec2 p;float h(vec2 v){return fract(sin(dot(v,vec2(12.9,78.2)))*43758.5);}void main(){vec3 "
                                       "c=mix(vec3(.05,.075,.12),vec3(.006,.011,.026),smoothstep(.36,.8,p.y));float "
                                       "tree=.36+.02*h(floor(p.xx*140.))+.018*sin(p.x*40.);if(p.y<tree)c=vec3(.004,.007,.009);gl_FragColor="
                                       "vec4(c,1.);}",
                                       {}, {.fog = false});
  make(night, 0, 6, -58, 1, 1, 1, T::PlaneGeometry(90, 40))->castShadow = false;
  make(mat(0x1a1d1e, 0.95), 0, -0.08, -38, 60, 0.1, 48);
  const auto glow = lit(3.2, 1.9, 0.5);
  for (int i = 0; i < 8; i++)
    for (const double s : Each{-1, 1}) make(glow, s * 6.2, 0.1, -17 - i * 5, 0.13, 0.13, 0.13);
  // ---- The plane, the van, and everything lying about ------------------------------
  const auto plane = std::make_shared<Bushplane>();
  plane->root->position.set(0.6, 0, -3.6);
  scene.add(plane->root);
  const auto van = std::make_shared<PlayerCar>(scene);
  van->set("van", 0x3a3f45);
  van->car->position.set(-6.6, 0, 8.6);
  van->car->rotation.y = PI - 0.12;
  const Tall solid{{0.6, -6.2, 0.75, 2.4}, {0.6, -2.4, 1.0, 2.1}, {0.6, 1.6, 0.6, 2.2}, {-0.95, -3.25, 0.2, 0.5}, {2.15, -3.25, 0.2, 0.5},
                   {-6.6, 8.6, 1.2, 2.8},  {9.9, -1.6, 1.0, 3.1}, {8.6, 8, 1.9, 1.9},   {-9.8, -6.4, 1.2, 2.4},   {5.4, 10.6, 0.6, 0.6}};
  // Steps up to the cabin door.
  for (int i = 0; i < 3; i++) make(steel, 1.75 + i * 0.28, 0.75 - i * 0.28, -2.0, 0.3, 0.05, 0.75);
  for (const double z : Each{-2.36, -1.64}) make(steel, 2.05, 0.42, z, 0.9, 0.04, 0.04)->rotation.z = -0.78;
  // Workbench with a lamp over it.
  make(wood, 9.9, 0.92, -1.6, 1.3, 0.08, 5.6);
  for (const double z : Each{-4.2, -1.6, 1})
    for (const double x : Each{9.4, 10.4}) make(steel, x, 0.46, z, 0.08, 0.92, 0.08);
  make(red, 9.9, 1.12, -3.4, 0.6, 0.34, 0.9);
  make(red, 9.9, 0.4, 0, 0.7, 0.76, 1.1);
  for (int i = 0; i < 9; i++) make(i % 3 ? steel : black, 11.28, 1.6 + i % 2 * 0.3, -3.9 + i * 0.52, 0.04, 0.36 + i % 3 * 0.12, 0.07);
  make(wood, 11.33, 1.8, -1.8, 0.04, 1.3, 5);
  make(black, 9.8, 1.02, -1.4, 0.4, 0.14, 0.3);
  // Crates and barrels, some under a net.
  for (const auto& [x, y, z, s, r] : Rows<5>{{8, 0.55, 7.4, 1.1, 0.1}, {9.3, 0.5, 8.4, 1, -0.2}, {8.1, 1.55, 7.6, 0.9, 0.35}, {8.4, 0.45, 9.2, 0.9, 0.5}}) {
    make(wood, x, y, z, s, s, s)->rotation.y = r;
    for (const double e : Each{-1, 1}) make(banded, x, y + e * s * 0.42, z, s * 1.03, s * 0.1, s * 1.03)->rotation.y = r;
  }
  make(net, 8.5, 0.96, 8.1, 2.6, 0.04, 2.6)->rotation.set(0.06, 0.4, -0.1);
  for (const auto& [x, z, m] : {std::tuple{-9.4, -7.6, blue}, {-10.1, -6.9, red}, {-9.3, -6.6, blue}, {-10., -5.4, blue}, {5.4, 10.6, red}}) {
    make(m, x, 0.45, z, 0.58, 0.9, 0.58, cyl);
    for (const double y : Each{0.3, 0.6}) make(m, x, y, z, 0.61, 0.03, 0.61, cyl);
  }
  // A hose from the drums to the wing, and chocks under the wheels.
  make(black, 0, 0, 0, 1, 1, 1,
       T::TubeGeometry(T::CatmullRomCurve3({{-9.3, 0.9, -6.6}, {-8, 0.1, -5.6}, {-6, 0.05, -5.8}, {-4, 0.05, -4.6}, {-3.4, 1.4, -4}, {-3.4, 3.1, -3.9}}), 60, 0.03, 8));
  for (const double x : Each{-0.95, 2.15})
    for (const double z : Each{-3.75, -2.75}) make(yellow, x, 0.1, z, 0.3, 0.18, 0.16);
  // ---- Light -----------------------------------------------------------------------
  const auto shade = mat(0x15171a, 0.6);
  shade->side = T::DoubleSide;
  std::shared_ptr<T::Lamp> bulb;
  for (const auto& [x, y, z, power, shadow] : Rows<5>{{0.6, 7.2, -3.4, 190, 1}, {-6, 6.6, 6.5, 80, 0}, {9.6, 3, -1.6, 22, 0}}) {
    const auto l = room.lamp(0xffd7a0, power, x, y, z, 24, 1.55);
    l->angle = x > 9 ? 1.0 : 0.95, l->penumbra = 0.75, l->shadows = shadow;
    if (shadow) bulb = l;
    make(shade, x, y + 0.28, z, 0.6, 0.34, 0.6, T::CylinderGeometry(0.22, 0.5, 1, 24, 1, true));
    make(lit(4, 3.1, 1.9), x, y + 0.14, z, 0.16, 0.16, 0.16, T::SphereGeometry(0.5, 14, 10));
    make(black, x, y + 0.9, z, 0.02, 1.2, 0.02);
  }
  // The moon, through the open doors.
  room.sun(0x7fa2dc, 0.8, {3, 8, -20}, 0, 0, 0);
  // ---- Him ---------------------------------------------------------------------------
  const auto him = std::make_shared<Pedestrian>(scene.root, "smuggler");
  const auto man = std::make_shared<Person>();
  man->x = 3.5, man->z = -0.6, man->yaw = PI;
  room.speaker = man.get();
  room.reflections = 0.12;
  room.start = {-1.8, 8, -0.12};
  room.welcome = " · Walk to the plane and press F to get in the passenger seat";
  room.allowed = [=](double x, double z) {
    return std::abs(x) < W - 0.5 && z < D - 0.6 && z > -D + 0.6 &&
           !util::some(solid, [&](auto& s) { return std::abs(x - s[0]) < s[2] + 0.25 && std::abs(z - s[1]) < s[3] + 0.25; });
  };
  const auto talked = std::make_shared<bool>(false);
  room.cue = [=](const std::string& what, auto&) {
    if (what == "talked") *talked = true;
  };
  room.enter = [=](auto&, auto&) { *talked = false; };
  room.spot = [=](const Person& w) {
    // The steps on the right, or the door on the left side of the plane.
    const Chance fly{"fly", "Get in the passenger seat & fly"};
    if (std::hypot(w.x - 2.6, w.z + 2.0) < 3.4 || std::hypot(w.x + 1.4, w.z + 2.0) < 3.0) return fly;
    if (std::hypot(w.x - man->x, w.z - man->z) < 2.4) return *talked ? fly : Chance{"smuggler", "Talk to him"};
    return Chance{};
  };
  const auto was = std::make_shared<double>(0);
  room.draw = [=, &room](Walker& w, T::Camera& cam, bool third, double time, double pitch, double look, const Mood&) {
    (void)van;
    const double dt = util::clamp(time - *was, 0, 0.1);
    *was = time;
    // The lamp over the plane swings a little in the draught.
    bulb->direction = T::Vector3(0.35 * std::sin(time * 0.9), -7.2, 0).normalize();
    plane->spin(dt, 0);
    turnTo(man->yaw, std::atan2(man->x - w.x, man->z - w.z), std::min(1., dt * 4));
    him->draw(man.get(), true, time);
    room.avatar->draw(&w, third, time);
    roomCamera(cam, w, third, pitch, look, {-W + 0.5, W - 0.5, -D + 0.5, D - 0.5});
  };
  return made;
}
