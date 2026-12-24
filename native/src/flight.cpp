#include "flight.hpp"
#include "career.hpp"
#include "greenery.hpp"
#include "room.hpp"

static double smooth(double t) { return util::smoothstep(t, 0, 1); }
Film::Film(double ambient, bool saving) : sun(T::Vector3(-0.94, 0.205, -0.16).normalize()), sky(sun, saving) {
  scene.sunDirection = sun;
  scene.sunColor = T::Color(0xffc386);
  scene.sunIntensity = 4.1;
  scene.sky = T::Color(0xc4dfff), scene.ground = T::Color(0x8890a9), scene.ambient = ambient;
  scene.environmentIntensity = 0;
  camera.far = 5000;
}
// ---- Materials --------------------------------------------------------------------
// Shared sky reflections, with separate panelling for the cylindrical fuselage
// and the swept wings. Local metres follow the aircraft.
static void airframe(T::Node& plane, const T::Node* hull, const std::vector<T::Node*>& wings, const T::Vector3& sun) {
  const auto solar = T::ref(sun);
  for (auto& mesh : plane.children) {
    mesh->castShadow = mesh->receiveShadow = true;
    const bool wing = util::has(wings, mesh.get()), body = mesh.get() == hull;
    T::Material& m = *mesh->materials[0];
    m.metalness = 0.24;
    m.roughness = wing ? 0.33 : 0.24;
    m.onBeforeCompile = [solar, wing, body](T::Shader& s) {
      s.uniforms["solar"] = solar;
      s.vertexShader = "varying vec3 localPoint;\n" + T::replaced(s.vertexShader, "#include <begin_vertex>", "#include <begin_vertex>\nlocalPoint=position;");
      std::string light = R"(
        vec3 reflected=reflect(-normalize(vViewPosition),normal);
        vec3 r=normalize((vec4(reflected,0.)*viewMatrix).xyz);
        float fresnel=pow(1.-clamp(dot(normal,normalize(vViewPosition)),0.,1.),4.);
        float mu=max(0.,dot(r,solar));
        vec3 reflection=mix(vec3(.09,.13,.18),vec3(.5,.72,1.0),smoothstep(-.25,.12,r.y));
        reflection+=vec3(1.,.64,.28)*(pow(mu,28.)*.9+pow(mu,185.)*2.);
        outgoingLight+=reflection*(.06+.44*fresnel);)";
      if (body)
        light += R"(
          float joint=abs(fract(localPoint.z/1.68+.5)-.5);
          outgoingLight*=.87+.13*smoothstep(0.,max(.01,fwidth(joint)),joint);)";
      if (wing)
        light += R"(
          float span=abs(localPoint.x);
          float chord=(localPoint.z+3.-span*.475)/(6.7-.31875*span);
          float seam=min(abs(chord-.21),abs(chord-.74));
          float joint=abs(fract(span*.4)-.5);
          float groove=min(seam*4.,joint);
          outgoingLight*=.73+.27*smoothstep(.001,.012+fwidth(groove),groove);
          outgoingLight*=mix(vec3(.7,.77,.86),vec3(1.),step(.21,chord));
          outgoingLight+=vec3(.4,.29,.21)*(1.-smoothstep(.015,.05,chord));)";
      s.fragmentShader = "varying vec3 localPoint; uniform vec3 solar;\n" + T::replaced(s.fragmentShader, "#include <opaque_fragment>", light + "\n#include <opaque_fragment>");
    };
  }
}
T::Mat groundMaterial(bool runway) {
  const auto mat = T::MeshStandardMaterial({.roughness = runway ? 0.77 : 1});
  mat->onBeforeCompile = [runway](T::Shader& s) {
    s.vertexShader = "varying vec2 ground;\n" + T::replaced(s.vertexShader, "#include <begin_vertex>", "#include <begin_vertex>\nground=(modelMatrix*vec4(position,1.)).xz;");
    s.fragmentShader = "varying vec2 ground;\n" + T::replaced(s.fragmentShader, "#include <color_fragment>",
                                                              std::string(R"(
    float x=abs(ground.x);
    float z=ground.y;
    vec2 cell=floor(ground*11.);
    float grit=fract(sin(dot(mod(cell,4096.),vec2(17.31,37.91)))*2741.);)") +
                                                                  (runway ? R"(
      float marks=max(1.-smoothstep(.13,.22,abs(x-23.5)),
        (1.-smoothstep(.32,.4,x))*step(11.,mod(z,25.)));
      float rubber=exp(-.8*pow(abs(x-2.7),2.))*(.27+.17*sin(z*.065)+.14*cos(x*17.));
      float slab=step(.985,fract(z*.125))*.16;
      diffuseColor.rgb=mix(vec3(.083,.091,.107),vec3(.82,.8,.71),marks)*(.76+.46*grit-rubber-slab);)"
                                                                          : R"(
      float stripe=step(.5,fract(z*.069));
      float taxi=1.-smoothstep(8.,8.3,abs(x-89.));
      float line=1.-smoothstep(.08,.18,abs(x-89.));
      vec3 grass=vec3(.135,.155,.046)*(.63+.52*grit+stripe*.115+.08*sin(z*.17+ground.x*.08));
      diffuseColor.rgb=mix(grass,mix(vec3(.105),vec3(.82,.52,.08),line),taxi);)"));
  };
  return mat;
}
// ---- The airliner -------------------------------------------------------------------
constexpr int WHITE = 0xf2f4f7, NAVY = 0x102e53, ORANGE = 0xff692d;
// Parts of the same colour share their paint, so they can be drawn in one go.
struct Kit {
  std::map<int, T::Mat> paint;
  T::Object3D operator()(const T::Object3D& parent, const T::Geometry& geo, int color, double x, double y, double z, double w = 1, double h = 1, double d = 1, bool own = false) {
    T::Mat fresh;
    T::Mat& m = own ? fresh : paint[color];
    if (!m) m = T::MeshStandardMaterial({.color = color, .metalness = 0.14, .roughness = 0.42});
    const auto mesh = T::Mesh(geo, m);
    mesh->position.set(x, y, z);
    mesh->scale.set(w, h, d);
    parent->add(mesh);
    return mesh;
  }
};
T::Object3D jet() {
  const auto cube = T::BoxGeometry(), sphere = T::SphereGeometry(1, 32, 18);
  const auto plane = T::Group();
  Kit part;
  part(plane, T::CylinderGeometry(2, 2, 22, 40).rotateX(PI / 2), WHITE, 0, 0, 0, 1, 1, 1, true)->name = "hull";
  part(plane, sphere, WHITE, 0, 0, -11, 2, 2, 4.3);
  part(plane, sphere, WHITE, 0, 0, 11, 2, 2, 6.1);
  part(plane, sphere, 0x142237, 0, 0.8, -13.34, 1.58, 0.42, 1.68);
  part(plane, T::ExtrudeGeometry({{0, 0}, {-5, 5.5}, {-6.8, 5.5}, {-6, 0}}, 0.19).rotateY(PI / 2), NAVY, -0.095, 1.38, 9);
  part(plane, cube, ORANGE, 0, 6.38, 14.62, 0.208, 0.32, 2.18)->rotation.x = 0.1;
  for (const double side : Each{-1, 1}) {
    for (int i = -12; i <= 12; i++) part(plane, sphere, NAVY, side * 1.98, 0.35, i * 0.84, 0.048, 0.185, 0.135);
    part(plane, cube, NAVY, side * 1.97, -0.29, 0, 0.05, 0.23, 21.9);
    // Matching tail stripes and position lights stand out against the light.
    for (int k = 0; k < 3; k++) part(plane, cube, k == 2 ? ORANGE : WHITE, side * 0.109, 3.65, 12.52 + k * 0.62, 0.028, 1.62, 0.28)->rotation.x = 0.62;
    const auto light = part(plane, sphere, WHITE, side * 16, 0.19, 4.65, 0.115, 0.085, 0.135, true);
    light->material()->emissive = T::Color(side == 1 ? 0x12ff96 : 0xff220a).multiplyScalar(4);
    part(plane, T::ExtrudeGeometry({{0, 0}, {side * 6.5, -3.3}, {side * 6.5, -4.4}, {0, -3}}, 0.15).rotateX(-PI / 2), WHITE, 0, 0.52, 11.4)->rotation.z = side * 0.1;
    const auto panel = part(plane, T::ExtrudeGeometry({{0, 3}, {side * 16, -4.6}, {side * 16, -6.2}, {0, -3.7}}, 0.22).rotateX(-PI / 2), WHITE, 0, -0.73, 0, 1, 1, 1, true);
    panel->rotation.z = side * 0.054;
    panel->name = "wing";
    for (const double far : Each{4, 7, 10, 13}) part(plane, sphere, 0xd7deeb, side * far, -0.76 + far * 0.054, 3.42 + far * 0.15, 0.13, 0.14, 1.14);
    part(plane, T::TorusGeometry(1.023, 0.064, 8, 32), 0xb0bcc4, side * 5.8, -1.38, 0.92);
    part(plane, sphere, 0x262735, side * 5.8, -1.38, 0.93, 0.93, 0.93, 0.17);
    part(plane, sphere, 0x666678, side * 5.8, -1.38, 0.94, 0.37, 0.37, 0.55);
    // A slim fin that carries on where the wing ends.
    part(plane, T::ExtrudeGeometry({{-4.65, 0}, {-5.75, 1.75}, {-6.45, 1.75}, {-6.2, 0}}, 0.09).rotateY(PI / 2), ORANGE, side * 15.96 - 0.045, 0.12, 0);
    part(plane, T::CylinderGeometry(1, 1.1, 3.65, 32).rotateX(PI / 2), NAVY, side * 5.8, -1.38, -0.9);
    part(plane, sphere, 0x1b1d27, side * 5.8, -1.38, -2.74, 1, 0.99, 0.16);
    part(plane, T::TorusGeometry(1.04, 0.09, 8, 40), WHITE, side * 5.8, -1.38, -2.73);
    part(plane, cube, NAVY, side * 5.8, -0.72, -0.4, 0.38, 0.88, 2);
  }
  return plane;
}
Airliner::Airliner(const World& destination, bool saving) : Film(1.45, saving), to(destination) {
  camera.fov = 61, camera.near = 0.035;
  const auto cube = T::BoxGeometry();
  Kit part;
  scene.add(plane), scene.add(cabin);
  const T::Node* hull = nullptr;
  std::vector<T::Node*> wings;
  for (auto& o : plane->children) {
    if (o->name == "hull") hull = o.get();
    if (o->name == "wing") wings.push_back(o.get());
  }
  airframe(*plane, hull, wings, sun);
  // The wing can be seen from the seat, too.
  for (auto& o : plane->children)
    if (o->name == "wing" || std::abs(o->position.x) > 15) {
      const auto twin = T::Mesh(o->geometry, o->materials);
      twin->position = o->position, twin->scale = o->scale, twin->rotation = o->rotation;
      cabin->add(twin);
    }
  shadow = T::Mesh(T::PlaneGeometry(46, 40),
                   T::ShaderMaterial("varying vec2 p; void main(){p=position.xy;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}",
                                     "varying vec2 p; uniform float fade; void main(){float hull=length(p/vec2(3.2,17.)); float wing=length(vec2(p.x/16.,(p.y+abs(p.x)*.35)/3.)); "
                                     "gl_FragColor=vec4(.006,.012,.02,fade*(1.-smoothstep(.48,1.22,min(hull,wing))));}",
                                     {{"fade", fade}}, {.transparent = true, .depthWrite = false}));
  shadow->rotation.x = -PI / 2;
  shadow->position.set(2, 0.045, 0);
  scene.add(shadow);
  plane->add(wheels);
  for (const auto& [x, z] : {std::pair{0., -10.}, {2., 2.}, {-2., 2.}}) {
    part(wheels, cube, NAVY, x, -2.17, z, 0.12, 0.98, 0.13);
    part(wheels, T::CylinderGeometry(0.39, 0.39, 0.5, 20).rotateZ(PI / 2), 0x13151c, x, -2.63, z);
  }
  const auto pad = T::RoundedBoxGeometry(1, 1, 1, 3, 0.14);
  const auto box = [&](int color, double x, double y, double z, double w, double h, double d) { return part(cabin, cube, color, x, y, z, w, h, d, color == 0xffe5b9); };
  box(0x364050, 0, 0, 0, 4, 0.12, 13);
  part(cabin, cube, 0xeeeade, 0, 2.25, 0, 4, 0.12, 13, true)->material()->emissive = T::Color(0x5a5648); // the light along the shelves reaches up here
  box(0xbfcbd2, 0, 1, -6.45, 4, 2.3, 0.12);
  for (const double side : Each{-1, 1}) {
    for (const double y : Each{0.43, 1.84}) box(WHITE, side * 1.82, y, 0, 0.14, 0.91, 13);
    box(NAVY, side * 1.56, 2, 0, 0.65, 0.45, 13);
    box(0xffe5b9, side * 1.25, 1.8, 0, 0.12, 0.08, 13)->material()->emissive = T::Color(0xffd798);
    for (int i = -6; i <= 6; i++) {
      box(WHITE, side * 1.82, 1.12, i + 0.5, 0.14, 0.6, 0.4);
      for (const double col : Each{0.75, 1.37}) {
        const double x = side * col;
        part(cabin, pad, NAVY, x, 0.84, i + 0.31, 0.57, 1.12, 0.17);
        part(cabin, pad, 0x304e76, x, 0.44, i, 0.57, 0.15, 0.58);
        part(cabin, pad, 0xcee1df, x, 1.28, i + 0.31, 0.46, 0.25, 0.19);
        if (i >= -5 && i <= -3 && col == 0.75) {
          Passenger p{std::make_unique<Pedestrian>(cabin, "passenger" + std::to_string(passengers.size() % 6), 0), {}};
          p.who.x = x, p.who.z = i, p.who.pose = Pose::seated;
          passengers.push_back(std::move(p));
        }
      }
    }
  }
  const auto place = [&](const T::Mat& m, double x, double y, double z, double w, double h, double d) {
    const auto o = T::Mesh(cube, m);
    o->position.set(x, y, z), o->scale.set(w, h, d);
    scene.add(o);
    return o;
  };
  const auto plain = [&](int color) { return T::MeshStandardMaterial({.color = color, .metalness = 0.14, .roughness = 0.42}); };
  place(groundMaterial(false), 0, -1.25, -1200, 6000, 2, 6500);
  const auto asphalt = groundMaterial(true);
  const auto lampGlow = plain(0xffde88);
  lampGlow->emissive.setRGB(2, 1.18, 0.48);
  const auto hangar = plain(0x9ca5af), glazing = plain(0x273e50), eaves = plain(0xdcdada), post = plain(0xb5c5cf);
  for (const double z : Each{0, -2300}) {
    place(asphalt, 0, -0.07, z, 52, 0.14, 1100);
    for (int i = -26; i <= 26; i++)
      for (const double s : Each{-1, 1}) place(lampGlow, s * 24, 0.1, z + i * 20, 0.34, 0.15, 0.34);
    // Hangars and terminal glazing along the taxiway break up the skyline.
    for (int i = -4; i <= 4; i++) {
      const double at = z + 100 * i;
      place(hangar, -172, 6, at, 52, 12, 86);
      place(glazing, -145, 7, at, 2, 6, 86);
      place(eaves, -167, 12, at, 64, 0.9, 91);
      for (int j = -4; j <= 4; j++) place(post, -143, 6, at + j * 10, 0.55, 12, 0.38);
    }
  }
  const auto facade = T::MeshStandardMaterial({});
  facade->onBeforeCompile = [](T::Shader& s) {
    s.vertexShader = "varying vec3 wall;\n" + T::replaced(s.vertexShader, "#include <begin_vertex>", "#include <begin_vertex>\nwall=(instanceMatrix*vec4(position,1.)).xyz;");
    s.fragmentShader = "varying vec3 wall;\n" + T::replaced(s.fragmentShader, "#include <color_fragment>", R"(
      vec2 p=fract(vec2(wall.x+wall.z,wall.y)/vec2(3.,3.7));
      if(abs(normalize(cross(dFdx(wall),dFdy(wall))).y)<.2 && p.y>.27 && p.x>.15)
        diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.04,.09,.14),.75);)");
  };
  constexpr int COUNT = 4600;
  const auto blocks = T::InstancedMesh(cube, facade, COUNT);
  static const int walls[] = {0x9fa9af, 0xd8c2aa, 0xad9381, 0x577289};
  for (int i = 0; i < COUNT; i++) {
    const double x = (i % 80 - 40) * 36 + 6 * std::sin(i * 23), z = 500 - std::floor(i / 80) * 60, h = 5 + std::pow(std::sin(i * 231.4), 4) * 48;
    const bool clear = std::abs(x) < 260;
    blocks->setMatrixAt(i, T::Matrix4().compose({x, clear ? -5 : h / 2, z}, {}, {22, clear ? 0.01 : h, 37}));
    blocks->setColorAt(i, T::Color(walls[i % 4]));
  }
  blocks->frustumCulled = false;
  scene.add(blocks);
  gather(*cabin);
  gather(*scene.root);
}
bool Airliner::frame(double t) {
  const double flying = std::max(0., t - 4), u = std::min(1., flying / 20);
  const double altitude = 3 + 383 * smooth((u - 0.12) / 0.255) * smooth((0.88 - u) / 0.255);
  const double z = -2300 * (u - (std::sin(u * PI * 2) * 0.55) / (PI * 2));
  plane->position.set(0, altitude, z);
  const double lift = smooth((altitude - 3) / 20);
  wheels->visible = altitude < 30;
  shadow->position.z = z;
  fade->value = 0.65 * (1 - lift);
  plane->rotation.x = 0.15 * lift * std::sin(PI * 2 * u);
  plane->rotation.z = 0.17 * lift * std::sin(PI * 4 * u);
  scene.sunIntensity = 4.1 - 2.45 * smooth((altitude - 92) / 52) * smooth((258 - altitude) / 60);
  const bool seat = t < 4 || (u > 0.425 && u < 0.615);
  plane->visible = !seat;
  cabin->visible = seat;
  if (seat) {
    cabin->position.set(0, altitude, z);
    for (auto& p : passengers) p.look->draw(&p.who, true, t);
    const double sit = smooth((t - 2.1) / 1.6);
    camera.position.set(-1.37 * sit - 0.26 * smooth((t - 4) / 0.4), altitude + 1.66 - 0.52 * smooth((t - 3.1) / 0.7),
                        z + 1.5 - 3.5 * smooth(t / 2.1) - 0.14 * smooth((t - 4) / 0.4));
    T::Euler turn;
    turn.yawFirst = true;
    turn.set(t < 4 ? -0.1 : -0.105, sit * (t < 4 ? 0.36 : 1.89 + 0.055 * std::sin(t * 1.3)), 0.035 * std::sin(t));
    camera.quaternion.setFromEuler(turn);
  } else {
    camera.position.set(31, altitude + 5.5 + 1.8 * std::cos(u * 9), z + 20 + 7 * std::cos(6 * u));
    camera.lookAt({0, altitude + 1.1, z - 1});
  }
  caption = std::string(world->code) + "  →  " + to.code + "     /     " +
            (t < 4      ? "Seat 4A"
             : u < 0.35 ? "Take-off"
             : u < 0.7  ? "In flight"
             : u < 0.9  ? "Landing"
                        : std::string("Welcome to ") + to.city);
  sky.render(scene, camera, t);
  return t > 24.5;
}
// ---- The flight nobody knows about ----------------------------------------------------
constexpr double SHOTS[] = {4.4, 5.6, 9, 7.4};
std::pair<int, double> Passage::shot(double t) {
  int i = 0;
  while (i < 3 && t >= SHOTS[i]) t -= SHOTS[i++];
  return {i, t};
}
Passage::Passage(int paint, bool saving) : Film(1.3, saving) {
  camera.fov = 50, camera.near = 0.04;
  const auto mat = [](int color, double roughness = 0.8, double metalness = 0) {
    return T::MeshStandardMaterial({.color = color, .metalness = metalness, .roughness = roughness});
  };
  const auto cube = T::BoxGeometry();
  const auto make = [&](const T::Object3D& parent, const T::Mat& m, double x, double y, double z, double w, double h, double d, const T::Geometry& geo = {}) {
    const auto o = T::Mesh(geo ? geo : cube, m);
    o->position.set(x, y, z);
    o->scale.set(w, h, d);
    parent->add(o);
    return o;
  };
  const auto ground = scene.root;
  // Two coasts and the sea between them.
  const auto field = groundMaterial(false);
  make(ground, field, 0, -1.02, 330, 5000, 2, 1200);
  make(ground, field, 0, -1.02, -2800, 5000, 2, 1400);
  const auto sea = T::MeshStandardMaterial({.color = 0x0c3242, .metalness = 0.1, .roughness = 0.24});
  sea->onBeforeCompile = [](T::Shader& s) {
    s.vertexShader = "varying vec3 spot;\n" + T::replaced(s.vertexShader, "#include <begin_vertex>", "#include <begin_vertex>\nspot=(modelMatrix*vec4(position,1.)).xyz;");
    s.fragmentShader = "varying vec3 spot;\n" + T::replaced(s.fragmentShader, "#include <normal_fragment_maps>", R"(
        vec2 q=spot.xz;
        float away=1./(1.+length(vViewPosition)*.006);
        vec2 n=vec2(sin(q.x*.31+q.y*.17)+.7*sin(q.x*.9-q.y*.6)+.5*sin(q.y*2.1+q.x*1.3),cos(q.y*.27-q.x*.12)+.7*cos(q.y*.8+q.x*.5)+.5*cos(q.x*2.3-q.y*1.1));
        normal=normalize(normal+(viewMatrix*vec4(n.x*.06*away,0.,n.y*.06*away,0.)).xyz);)");
  };
  make(ground, sea, 0, -1.6, -1180, 6000, 2, 2000);
  const auto sand = mat(0xc9b183, 1);
  for (const double z : Each{-262, -2110}) make(ground, sand, 0, -0.85, z, 5000, 2, 34);
  const auto dirt = mat(0x9a7c55, 1), rut = mat(0x7c6242, 1), flare = T::MeshBasicMaterial({.color = T::Color(4, 2.2, 0.7)});
  for (const double z : Each{0, -2360}) {
    make(ground, dirt, 0, -0.02, z, 16, 0.06, 430);
    for (const double x : Each{-1.6, 1.6}) make(ground, rut, x, 0.012, z, 0.8, 0.02, 430);
    for (int i = -10; i <= 10; i++)
      for (const double s : Each{-1, 1}) make(ground, flare, s * 8.6, 0.16, z + i * 20, 0.16, 0.3, 0.16);
  }
  // Trees, the tin hangar, and a few houses a long way off.
  int64_t seed = 11;
  const auto r = [&] { return double(seed = seed * 16807 % 2147483647) / 2147483647; };
  // The same trees as in the city.
  const Plant tree = crown(r, breeze, T::ref(0.0));
  const auto leaves = T::InstancedMesh(tree.geometry, tree.material, 900), trunk = T::InstancedMesh(tree.trunk, mat(0x6b5a49, 1), 900);
  for (int i = 0; i < 900; i++) {
    const double end = i % 2 ? -2400 : 60, side = r() < 0.5 ? -1 : 1, far = r(), x = side * (20 + far * far * 420), z = end + (r() - 0.5) * 520, h = 2.6 + r() * 1.6,
                 spread = 5.2 + r() * 3;
    const auto turn = T::Quaternion().setFromAxisAngle({0, 1, 0}, r() * 6);
    const bool inside = std::abs(x + 34) < 20 && std::abs(z - 34) < 20; // where the hangar stands
    const double there = inside ? 0 : 1;
    trunk->setMatrixAt(i, T::Matrix4().compose({x, 0, z}, turn, {there, h * there, there}));
    leaves->setMatrixAt(i, T::Matrix4().compose({x, h + spread * 0.33, z}, turn, {spread * there, spread * 0.9 * there, spread * there}));
    const double tone = 0.75 + r() * 0.35;
    leaves->setColorAt(i, T::Color(tone, tone, tone));
  }
  for (auto& m : {leaves, trunk}) m->frustumCulled = false, scene.add(m);
  const auto tin = mat(0x8d979a, 0.5, 0.5);
  tin->side = T::DoubleSide;
  make(ground, tin, -34, 0, 34, 1, 1, 1, T::CylinderGeometry(9, 9, 26, 26, 1, false, PI / 2, PI).rotateX(PI / 2).rotateZ(-PI / 2));
  const T::Mat houses[] = {mat(0xd8c7a4, 0.95), mat(0xb98f6b, 0.95), mat(0xc9c3b6, 0.95)};
  for (int i = 0; i < 70; i++) {
    const double x = (r() - 0.5) * 900, z = -2560 - r() * 260, w = 7 + r() * 9, h = 6 + r() * 12;
    make(ground, houses[i % 3], x, 3, z, w, h, 7 + r() * 9);
  }
  gather(*scene.root);
  scene.add(plane.root);
  shadow = T::Mesh(T::PlaneGeometry(17, 13),
                   T::ShaderMaterial("varying vec2 p;void main(){p=position.xy;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}",
                                     "varying vec2 p;uniform float fade;void main(){float hull=length(p/vec2(1.1,6.));float "
                                     "wing=length(vec2(p.x/8.2,(p.y-.5)/1.3));gl_FragColor=vec4(.01,.012,.016,fade*.6*(1.-smoothstep(.5,1.1,min(hull,wing))));}",
                                     {{"fade", fade}}, {.transparent = true, .depthWrite = false}));
  shadow->rotation.x = -PI / 2;
  scene.add(shadow);
  // Dust behind the wheels.
  Canvas spot(32, 32);
  auto glow = spot.createRadialGradient(16, 16, 0, 16, 16, 16);
  glow.addColorStop(0, "#ffffff");
  glow.addColorStop(1, "#ffffff00");
  spot.fillStyle = glow;
  spot.fillRect(0, 0, 32, 32);
  const auto soft = T::CanvasTexture(spot);
  for (int i = 0; i < 26; i++) {
    const auto m = T::MeshBasicMaterial({.color = 0xcfb58b, .map = soft, .opacity = 0, .transparent = true, .depthWrite = false});
    puffs.push_back({T::Mesh(T::PlaneGeometry(1, 1), m), m});
    scene.add(puffs.back().o);
  }
  // ---- Inside, next to him --------------------------------------------------------------
  scene.add(cabin);
  const auto trim = mat(0x2b2c2d, 0.7), board = mat(0x191b1d, 0.55, 0.2), hide = mat(0x4a382a, 0.8), white = mat(0xcfccc0, 0.5, 0.2), steel = mat(0x7f868a, 0.4, 0.7);
  make(cabin, board, 0, 1.78, -1.86, 1.62, 0.5, 0.12)->rotation.x = -0.18;
  make(cabin, trim, 0, 2.05, -1.94, 1.66, 0.06, 0.34);
  make(cabin, trim, 0, 1.25, -1.95, 1.72, 1.1, 0.06);
  make(cabin, hide, 0, 0.93, -0.6, 1.76, 0.06, 2.9);
  Canvas p(1024, 320);
  p.fillStyle = "#151719";
  p.fillRect(0, 0, 1024, 320);
  for (int i = 0; i < 12; i++) {
    const double x = 90 + i % 6 * 165 + (i % 6 > 2 ? 22 : 0), y = i < 6 ? 88 : 230;
    p.fillStyle = "#050607";
    p.beginPath();
    p.arc(x, y, 58, 0, 7);
    p.fill();
    p.lineWidth = 5;
    p.strokeStyle = "#54595c";
    p.stroke();
    if (i == 1) {
      p.save();
      p.beginPath();
      p.arc(x, y, 52, 0, 7);
      p.clip();
      p.fillStyle = "#2f7fb8";
      p.fillRect(x - 60, y - 60, 120, 62);
      p.fillStyle = "#7a5631";
      p.fillRect(x - 60, y + 2, 120, 60);
      p.fillStyle = "#ffffff";
      p.fillRect(x - 30, y, 60, 4);
      p.restore();
      continue;
    }
    p.strokeStyle = "#e9e6d6";
    for (int k = 0; k < 24; k++) {
      const double a = k / 24. * PI * 2, l = k % 4 ? 46 : 40;
      p.lineWidth = k % 4 ? 2 : 4;
      p.beginPath();
      p.moveTo(x + std::cos(a) * l, y + std::sin(a) * l);
      p.lineTo(x + std::cos(a) * 52, y + std::sin(a) * 52);
      p.stroke();
    }
    p.strokeStyle = i % 3 ? "#ffb13b" : "#ff5a3b";
    p.lineWidth = 5;
    const double a = i * 1.7 + 0.6;
    p.beginPath();
    p.moveTo(x, y);
    p.lineTo(x + std::cos(a) * 40, y + std::sin(a) * 40);
    p.stroke();
  }
  const auto dialLight = T::MeshStandardMaterial({.map = T::CanvasTexture(p, true, 8), .roughness = 0.4});
  dialLight->onBeforeCompile = [](T::Shader& s) { T::patch(s.fragmentShader, "#include <emissivemap_fragment>", "totalEmissiveRadiance+=.35*texture(map,vMapUv).rgb;"); };
  const auto dials = make(cabin, dialLight, 0, 1.79, -1.795, 1, 1, 1, T::PlaneGeometry(1.5, 0.47));
  dials->rotation.x = -0.18;
  // Pillars, roof, sides and the bonnet outside.
  for (const double s : Each{-1, 1}) {
    make(cabin, trim, s * 0.8, 2.45, -1.98, 0.07, 0.96, 0.09)->rotation.x = 0.5;
    make(cabin, white, s * 0.88, 1.5, -0.6, 0.05, 1.1, 2.9);
    make(cabin, trim, s * 0.87, 2.08, -0.6, 0.08, 0.06, 2.9);
    make(cabin, trim, s * 0.86, 2.4, -0.82, 0.06, 0.7, 0.09);
    make(cabin, white, s * 0.8, 2.83, -0.6, 0.14, 0.14, 2.9);
    make(cabin, hide, s * 0.42, 1.28, -0.62, 0.52, 0.12, 0.5);
    make(cabin, hide, s * 0.42, 1.62, -0.36, 0.5, 0.62, 0.1)->rotation.x = -0.1;
    // Two sets of controls.
    make(cabin, steel, s * 0.42, 1.72, -1.62, 0.04, 0.04, 0.42);
    make(cabin, board, s * 0.42, 1.74, -1.4, 0.15, 0.15, 0.15, T::TorusGeometry(1, 0.12, 10, 26, PI * 1.2).rotateZ(PI * 0.9));
  }
  make(cabin, trim, 0, 2.45, -2.02, 0.045, 0.96, 0.06)->rotation.x = 0.5;
  make(cabin, white, 0, 2.9, -0.6, 1.7, 0.06, 2.9);
  make(cabin, steel, 0, 1.62, -1.6, 0.16, 0.2, 0.3);
  for (const auto& [x, c] : {std::pair{-0.05, 0xd8d8d8}, {0., 0x2050c8}, {0.05, 0xc82020}}) make(cabin, mat(c, 0.4), x, 1.77, -1.52, 0.03, 0.05, 0.05);
  make(cabin, mat(0xd8d5ca, 0.42, 0.25), 0, 1.72, -3.3, 0.62, 0.6, 1.5, T::SphereGeometry(1, 30, 18));
  const auto blur = make(cabin, T::MeshBasicMaterial({.color = 0x14171a, .opacity = 0.12, .side = T::DoubleSide, .transparent = true, .depthWrite = false}), 0, 1.7, -4.72, 1.34,
                         1.34, 1, T::CircleGeometry(1, 40));
  blur->renderOrder = 3;
  gather(*cabin);
  him = std::make_unique<Pedestrian>(cabin, "smuggler", 0);
  // In a plane the pilot always sits on the left.
  pilot.x = -0.42, pilot.z = -0.62, pilot.pose = Pose::seated, pilot.lift = 0.84;
  auto lamp = std::make_shared<T::Lamp>();
  lamp->color = T::Color(0xffb570);
  lamp->intensity = 1.6, lamp->distance = 4, lamp->decay = 1.6;
  scene.lamps.push_back(lamp);
  taxi.set("taxi", paint);
  taxi.car->position.set(5.6, 0, -2443);
  taxi.car->rotation.y = -0.5 + PI;
}
bool Passage::frame(double total) {
  const double dt = util::clamp(total - was, 0, 0.1);
  was = total;
  const auto [i, t] = shot(total);
  T::Node& p = *plane.root;
  plane.spin(dt, i == 3 ? std::max(0.25, 1 - t / 7) : 1);
  const bool inside = i == 2;
  p.visible = !inside;
  cabin->visible = inside;
  taxi.car->visible = i == 3;
  p.rotation.yawFirst = true;
  p.rotation.set(0, 0, 0);
  double dust = 0;
  if (i == 0) {
    // Past the camera and off the ground.
    const double up = std::max(0., t - 2.7);
    p.position.set(0, 1.5 * up * up + 0.02 * std::sin(t * 31) * (up ? 0 : 1), 62 - 7.2 * t * t);
    p.rotation.x = 0.13 * smooth(up * 1.6);
    p.rotation.z = 0.012 * std::sin(t * 9);
    dust = up ? std::max(0., 1 - up * 2) : 1;
    camera.fov = 44;
    camera.position.set(7.4, 1.35, 8);
    camera.lookAt({p.position.x, p.position.y + 1.9, p.position.z});
  } else if (i == 1) {
    p.position.set(0, 34 + t * 15, -190 - t * 62);
    p.rotation.x = 0.16 + 0.02 * std::sin(t * 1.3);
    p.rotation.z = 0.1 * std::sin(t * 0.8);
    camera.fov = 50;
    camera.position.set(13 - t * 1.1, p.position.y + 3.2 + t * 0.4, p.position.z + 15 - t * 2);
    camera.lookAt({0, p.position.y + 1.8, p.position.z - 1});
  } else if (i == 2) {
    const double y = 300 + 2 * std::sin(t * 0.7);
    cabin->position.set(0, y, -980 - t * 58);
    cabin->rotation.yawFirst = true;
    cabin->rotation.set(0.012 * std::sin(t * 1.1), 0, 0.035 * std::sin(t * 0.6));
    // Both hands on the wheel, wherever that has flown to.
    cabin->updateWorldMatrix();
    for (const int s : {0, 1}) pilot.reach[s] = cabin->localToWorld({-0.42 + (s ? 0.13 : -0.13), 1.68, -1.37});
    him->draw(&pilot, true, total);
    const double turn = smooth((t - 2.2) / 1.4) * (1 - smooth((t - 6.4) / 1.4));
    camera.fov = 62;
    camera.position.set(0.34, y + 2.42 + 0.004 * std::sin(t * 43), cabin->position.z + 0.02);
    T::Euler look;
    look.yawFirst = true;
    look.set(-0.12 - 0.02 * turn, 0.08 + 0.5 * turn, cabin->rotation.z);
    camera.quaternion.setFromEuler(look);
  } else {
    // Over the trees, down, and up to the taxi.
    const double down = 3, y = t < down ? 17 * std::pow(1 - smooth(t / down), 1.15) : 0.02 * std::sin(t * 27) * std::max(0., 1 - (t - down) / 3);
    const double roll = std::max(0., t - down), run = std::min(roll, 3.9);
    p.position.set(0, y, -2288 - 36 * std::min(t, down) - (36 * run - 4.6 * run * run) + 88);
    p.rotation.x = t < down ? -0.05 + 0.12 * smooth((t - 1.6) / 1.2) : 0.07 * std::exp(-3 * roll);
    p.rotation.z = t < down ? 0.05 * std::sin(t * 2.1) : 0;
    dust = roll > 0 && roll < 3.2 ? 1 - roll / 3.4 : 0;
    camera.fov = 40;
    camera.position.set(8.6, 1.5, -2449);
    camera.lookAt({1.6, 1.7 + y * 0.45, std::max(p.position.z, -2380.)});
  }
  // The lamp over the instruments hangs in the cabin.
  scene.lamps[0]->intensity = inside ? 1.6 : 0;
  scene.lamps[0]->position = cabin->position + T::Vector3(0.1, 2.3, -1.1);
  shadow->visible = !inside && p.position.y < 24 && i != 1;
  shadow->position.set(1.8 + p.position.y * 2, 0.05, p.position.z);
  fade->value = std::max(0., 1 - p.position.y / 16);
  for (size_t k = 0; k < puffs.size(); k++) {
    const double u = std::fmod(total * 1.4 + double(k) / double(puffs.size()), 1);
    auto& [o, m] = puffs[k];
    m->opacity = dust * 0.3 * (1 - u);
    o->visible = m->opacity > 0.01;
    o->position.set((k % 2 ? 1.5 : -1.5) + (double(k % 5) - 2) * 0.5 * u, 0.3 + u * 1.7, p.position.z + 1 + u * 17);
    o->scale.setScalar(1 + u * 4.5);
    o->face(camera.quaternion);
  }
  camera.near = inside ? 0.04 : 0.6;
  breeze->value = total;
  sky.render(scene, camera, total);
  return total >= SHOTS[0] + SHOTS[1] + SHOTS[2] + SHOTS[3];
}
