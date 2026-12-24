#include "minimap.hpp"
#include "navigation.hpp"

T::Geometry arrow() {
  T::Shape s;
  s.moveTo(0, 0);
  for (const auto& [x, y] : {std::pair{0.62, 0.72}, {0.25, 0.72}, {0.25, 1.5}, {-0.25, 1.5}, {-0.25, 0.72}, {-0.62, 0.72}}) s.lineTo(x, y);
  return T::ExtrudeGeometry(s, {.depth = 0.26, .bevelThickness = 0.05, .bevelSize = 0.05, .bevelSegments = 2}).translate(0, 0, -0.13);
}
// A flat pointer for cars, nose towards -z.
static T::Geometry pointer() {
  T::Shape s;
  s.moveTo(0, 1);
  s.lineTo(0.72, -0.8), s.lineTo(0, -0.42), s.lineTo(-0.72, -0.8);
  return T::ExtrudeGeometry(s, {.depth = 0.3, .bevelThickness = 0.08, .bevelSize = 0.06, .bevelSegments = 2}).rotateX(-PI / 2);
}
// The far end of the map fades away between these two distances.
static T::Mat faded(T::Mat m) {
  m->fog = true;
  m->onBeforeCompile = [](T::Shader& s) { T::patch(s.fragmentShader, "veil=1.-exp(-fogTint.w*fogTint.w*depth*depth)", "veil=smoothstep(330.,560.,depth)"); };
  return m;
}
Minimap::Minimap(const City& town) {
  cam.fov = 38, cam.near = 5, cam.far = 900;
  scene.foggy = true;
  scene.fogColor = T::Color(0xdbe3e8);
  scene.sky = T::Color(0xffffff), scene.ground = T::Color(0x8b9aa6), scene.ambient = 2.2;
  scene.sunColor = T::Color(0xffffff), scene.sunIntensity = 2.3;
  scene.sunDirection = T::Vector3(-0.5, 1, 0.35).normalize();

  // ---- The city, once ----------------------------------------------------------
  constexpr int ROAD = 0xffffff, WATER = 0x79bdea, LAND = 0xbfcbd2;
  struct Sheet {
    double x, y, z, w, l;
  };
  std::map<int, std::vector<Sheet>> sheets;
  const auto sheet = [&](int color, double y, double x, double z, double w, double l) { sheets[color].push_back({x, y, z, w, l}); };
  for (auto& g : grids) {
    sheet(LAND, -0.6, (g.west + g.east) / 2, (g.north + g.south) / 2, g.east - g.west + 26, g.south - g.north + 26);
    for (double x = g.west; x <= g.east; x += block) sheet(ROAD, 0, x, (g.north + g.south) / 2, 16, g.south - g.north + 16);
    for (double z = g.north; z <= g.south; z += block) sheet(ROAD, 0, (g.west + g.east) / 2, z, g.east - g.west + 16, 16);
  }
  sheet(WATER, -0.4, (EAST + WEST) / 2, (NORTH + SOUTH) / 2, EAST - WEST, SOUTH - NORTH);
  for (auto& b : bridges) sheet(ROAD, 0.4, -120, b.z, 226, 16);
  sheet(LAND, -0.6, (estate.west + estate.east) / 2, (estate.north + estate.south) / 2, estate.east - estate.west, estate.south - estate.north);
  const auto batch = [&](const T::Geometry& shape, const T::Mat& m, const std::vector<Sheet>& list) {
    const auto mesh = T::InstancedMesh(shape, m, int(list.size()));
    mesh->frustumCulled = false;
    for (size_t i = 0; i < list.size(); i++) {
      const Sheet& s = list[i];
      mesh->setMatrixAt(int(i), T::Matrix4().compose({s.x, 0, s.z}, {}, {s.w, s.y, s.l}));
    }
    mesh->count = int(list.size());
    scene.add(mesh);
  };
  const auto plane = T::PlaneGeometry(1, 1).rotateX(-PI / 2);
  for (auto& [color, list] : sheets) {
    const auto mesh = T::InstancedMesh(plane, faded(T::MeshBasicMaterial({.color = color})), int(list.size()));
    mesh->frustumCulled = false;
    for (size_t i = 0; i < list.size(); i++) mesh->setMatrixAt(int(i), T::Matrix4().compose({list[i].x, list[i].y, list[i].z}, {}, {list[i].w, 1, list[i].l}));
    mesh->count = int(list.size());
    scene.add(mesh);
  }
  // Motorways are lines through the country, and so is the race circuit.
  const auto strip = [&](const std::vector<P>& nodes, double width) {
    std::vector<double> at;
    std::vector<unsigned> index;
    for (size_t i = 0; i < nodes.size(); i++) {
      const P &p = nodes[i], &a = nodes[i ? i - 1 : 0], &b = nodes[std::min(nodes.size() - 1, i + 1)];
      const double n = std::max(1e-9, distance(a, b)), u = (b.z - a.z) / n * width, v = (b.x - a.x) / n * width;
      at.insert(at.end(), {p.x + u, 0.1, p.z - v, p.x - u, 0.1, p.z + v});
      const unsigned k = unsigned(2 * i);
      if (i) index.insert(index.end(), {k - 2, k - 1, k, k, k - 1, k + 1});
    }
    const auto mesh = T::Mesh(T::BufferGeometry(at, index), faded(T::MeshBasicMaterial({.color = ROAD, .side = T::DoubleSide})));
    mesh->frustumCulled = false;
    scene.add(mesh);
  };
  for (auto& e : links) strip(e.nodes, e.width);
  std::vector<P> loop;
  for (int i = 0; i <= int(std::ceil(circuit.length / 14)); i++) loop.push_back(circuit.at(i * 14));
  strip(loop, 9);
  std::vector<Sheet> blocks;
  for (auto& b : town.buildings)
    if (b.w > 3 && b.l > 3 && b.w < 60 && b.l < 60)
      // The footprints are real. The heights only have to look like a city.
      blocks.push_back({b.x, 5. + int(std::abs(util::round(b.x * 7 + b.z * 13)) * 37) % 11, b.z, b.w, b.l});
  batch(T::BoxGeometry(2, 1, 2).translate(0, 0.5, 0), faded(T::MeshLambertMaterial({.color = 0xe3e9ec})), blocks);

  // ---- Whoever is on it ----------------------------------------------------------
  const auto down = arrow(), nose = pointer();
  me = T::Mesh(nose, faded(T::MeshLambertMaterial({.color = 0x2f7dff, .emissive = 0x0d49b8})));
  me->scale.set(11, 11, 11);
  scene.add(me);
  for (int i = 0; i < 4; i++) {
    Mark m;
    m.material = faded(T::MeshLambertMaterial());
    m.pin = T::Mesh(down, m.material), m.car = T::Mesh(nose, m.material);
    m.pin->rotation.yawFirst = true;
    m.car->scale.set(8, 8, 8);
    scene.add(m.pin), scene.add(m.car);
    marks.push_back(std::move(m));
  }
}
void Minimap::draw(P who, const std::vector<Pin>& list, double time, double alarm, double left, double top, double w, double h) {
  turn = std::isnan(turn) ? who.yaw : turn + util::wrap(who.yaw - turn) * 0.12;
  const double sin = std::sin(turn), cos = std::cos(turn);
  // A bit behind and well above, looking over the car at what is coming.
  cam.position.set(who.x + 168 * sin, 252, who.z + 168 * cos);
  cam.lookAt({who.x - 6 * sin, 0, who.z - 6 * cos});
  cam.aspect = w / h;
  cam.updateProjectionMatrix();
  cam.updateMatrixWorld();
  me->position.set(who.x, 3, who.z);
  me->rotation.y = who.yaw;
  struct Named {
    size_t i;
    double x, y;
    bool on, far;
  };
  std::vector<Named> named;
  const auto shown = [&](double x, double y, double z) { return T::Vector3(x, y, z).applyMatrix4(cam.matrixWorldInverse); };
  for (size_t i = 0; i < marks.size(); i++) {
    Mark& m = marks[i];
    m.pin->visible = m.car->visible = i < list.size();
    if (i >= list.size()) continue;
    const Pin& c = list[i];
    const double dx = c.at.x - who.x, dz = c.at.z - who.z;
    // Off the map, the arrow waits at its edge and points the way.
    const auto fits = [&](double k) {
      T::Vector3 p = shown(who.x + dx * k, 20, who.z + dz * k);
      if (p.z > -20) return false;
      p.applyMatrix4(cam.projectionMatrix);
      return std::abs(p.x) < 0.84 && p.y < 0.7 && p.y > -0.74;
    };
    double k = 1;
    if (!fits(1)) {
      double lo = 0;
      for (int n = 0; n < 12; n++) (fits((lo + k) / 2) ? lo : k) = (lo + k) / 2;
      k = lo;
    }
    const bool off = k < 1;
    const double x = who.x + dx * k, z = who.z + dz * k, size = c.on ? 25 : 19;
    // Any brighter and the amber bleaches to yellow on the white map.
    m.material->color = T::Color(c.color).multiplyScalar(0.55);
    m.material->emissive = T::Color(c.color).multiplyScalar(c.on ? 0.34 : 0.22);
    m.pin->scale.set(size, size, size);
    if (off) {
      // Flat on the ground, tip outwards.
      m.pin->rotation.set(-PI / 2, std::atan2(dx, dz), 0);
      m.pin->position.set(x, 26, z);
    } else {
      m.pin->rotation.set(0, turn, 0);
      m.pin->position.set(x, 8 + (c.on ? 3.5 * std::abs(std::sin(time * 3.2)) : 0), z);
    }
    m.car->visible = !off;
    m.car->position.set(x, 2, z);
    m.car->rotation.y = std::isnan(c.at.yaw) ? 0 : c.at.yaw;
    const T::Vector3 p = shown(x, off ? 26 : 8 + size * 1.75, z).applyMatrix4(cam.projectionMatrix);
    // A flat map has less room above its first name.
    named.push_back({i, util::clamp(50 + p.x * 50, 12, 88) / 100 * w, std::max(2600 / h, std::min(90., 50 - p.y * 50 + (off ? p.y < -0.3 ? -9 : 17 : 0))) / 100 * h, c.on, off});
  }
  // Two names on one spot: the target keeps its name, or else the first. At the
  // edge of the map an arrow without a name says nothing, so it goes too.
  std::stable_sort(named.begin(), named.end(), [](auto& a, auto& b) { return a.on > b.on; });
  std::vector<Taken> kept;
  std::vector<Named> free;
  for (auto& n : named) {
    Mark& m = marks[n.i];
    const Pin& c = list[n.i];
    const std::string font = std::string("600 ") + (n.on ? "14" : "12") + "px Barlow";
    Canvas ruler(1, 1);
    ruler.font = font;
    m.label.w = ruler.measureText(c.text) + 12, m.label.h = n.on ? 21 : 18;
    char tone[8];
    std::snprintf(tone, sizeof tone, "#%06x", unsigned(c.color));
    m.label.draw(c.text + tone + (n.on ? "!" : ""), [&](Canvas& k) {
      box(k, 0, 0, m.label.w, m.label.h, 5, tone, {{false, 0, 2, 3, 0, "#0b121680"}, {true, 0, 1, 0, 0, "#ffffff80"}});
      k.font = font;
      k.fillStyle = "#14191c";
      k.fillText(c.text, 6, n.on ? 15.5 : 13.2);
    });
    const Taken r{n.x - m.label.w / 2, n.y - m.label.h, n.x + m.label.w / 2, n.y};
    const double room = n.far ? 30 : 2;
    if (util::every(kept, [&](const Taken& o) { return r.right < o.left || r.left > o.right || r.bottom + room < o.top || r.top - room > o.bottom; }))
      kept.push_back(r), free.push_back(n);
    else if (n.far)
      m.pin->visible = false;
  }
  const int W = int(util::round(w * screen.scale)), H = int(util::round(h * screen.scale));
  if (!picture)
    picture = std::make_unique<T::Target>(W, H, T::Texture::half, true, 4);
  else if (picture->width != W || picture->height != H)
    picture->setSize(W, H);
  T::renderer.prepare(scene, cam);
  T::renderer.render(scene, cam, picture.get());
  picture->resolve();
  static const auto map = T::ref<T::Tex>({});
  static const auto place = T::ref<T::Vector4>({}), size = T::ref<T::Vector4>({});
  static const T::Mat glass = T::ShaderMaterial(R"(
    varying vec2 st;uniform vec4 place,size;
    void main(){st=position.xy*.5+.5;vec2 p=vec2(st.x,1.-st.y)*place.zw+place.xy;gl_Position=vec4(p.x/size.x*2.-1.,1.-p.y/size.y*2.,0.,1.);})",
                                                R"(
    varying vec2 st;uniform sampler2D map;uniform vec4 place,size;
    void main(){
     float one=size.w,round_=10.*one;
     vec2 p=abs(st-.5)*place.zw-place.zw*.5+round_;
     float edge=(length(max(p,0.))+min(max(p.x,p.y),0.)-round_)/one;
     vec3 x=min(texture(map,st).rgb,1.);
     // With the siren on, its edge flashes red and blue.
     vec3 rim=st.x<.5?vec3(1.,.08,.12):vec3(.1,.35,1.);
     x=mix(x,rim,smoothstep(-5.,-3.6,edge)*size.z);
     x=mix(12.92*x,1.055*pow(x,vec3(1./2.4))-.055,step(.0031308,x));
     // A little under the frame, so there is no gap in the corners.
     gl_FragColor=vec4(x,1.-smoothstep(1.,2.,edge));
    })",
                                                {{"map", map}, {"place", place}, {"size", size}}, {.transparent = true, .depthWrite = false, .depthTest = false, .fog = false});
  map->value = picture->texture;
  const double k = screen.scale;
  place->value.set(left * k, top * k, w * k, h * k);
  const T::Target* to = screen.target;
  size->value.set(to ? to->width : T::renderer.width, to ? to->height : T::renderer.height, alarm, k);
  T::renderer.quad(glass, to);
  std::reverse(free.begin(), free.end()); // the target on top
  for (auto& n : free) marks[n.i].label.show(left + n.x - marks[n.i].label.w / 2, top + n.y - marks[n.i].label.h);
}
