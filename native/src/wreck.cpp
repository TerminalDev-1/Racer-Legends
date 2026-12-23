#include "wreck.hpp"
#include "glsl/wreck.hpp"
#include <map>
#include <set>

// ---- Bodywork ---------------------------------------------------------------
// `own` is a point of the car before anything hit it, in the car's frame, and
// `harm` is how badly it was hit, from 0 to 1. Both drive the look of the metal.
T::Mat dentable(const T::Mat& material, Dentable how) {
  const auto before = material->onBeforeCompile;
  material->onBeforeCompile = [=](T::Shader& s) {
    if (before) before(s);
    T::patch(s.vertexShader, "#include <begin_vertex>", std::string("#include <begin_vertex>\n") + (how.instanced ? glsl::bendHere : "own=ownAt;harm=harmAt;"));
    s.vertexShader = (how.instanced ? std::string("attribute vec4 dent;") + glsl::crumple : "attribute vec3 ownAt;attribute float harmAt;") + "varying vec3 own;varying float harm;\n" + s.vertexShader;
    T::patch(s.fragmentShader, "#include <color_fragment>", std::string("#include <color_fragment>\nfloat torn=0.;\nif(harm>.015){\n") + (how.glass ? glsl::tornGlass : glsl::tornMetal) + "\n}");
    T::patch(s.fragmentShader, "#include <normal_fragment_begin>", glsl::creases);
    T::patch(s.fragmentShader, "#include <metalnessmap_fragment>", "#include <metalnessmap_fragment>\nroughnessFactor=mix(roughnessFactor,.68,clamp(torn,0.,1.));");
    T::patch(s.fragmentShader, "#include <lights_physical_fragment>", "#include <lights_physical_fragment>\n#ifdef USE_CLEARCOAT\nmaterial.clearcoat*=1.-clamp(torn+.4*harm,0.,1.);\n#endif");
    s.fragmentShader = std::string(glsl::crumple) + "varying vec3 own;varying float harm;\n" + s.fragmentShader;
  };
  return material;
}
struct Corner {
  T::Vector3 at, normal;
  T::Vector2 uv;
};
static Corner middle(const Corner& a, const Corner& b) { return {(a.at + b.at) * 0.5, (a.normal + b.normal) * 0.5, {(a.uv.x + b.uv.x) / 2, (a.uv.y + b.uv.y) / 2}}; }
// Halves the longest edge of every triangle until none is longer than `most`.
static T::Geometry split(const T::Geometry& shape, double most, int rounds) {
  const T::Geometry g = shape->index.empty() ? shape : shape.toNonIndexed();
  const bool normals = !g->normal.empty(), uvs = !g->uv.empty();
  std::vector<Corner> now, next;
  for (int i = 0; i < g.count(); i++) {
    const size_t k = size_t(i);
    Corner c{g.at(i), {}, {}};
    if (normals) c.normal = {g->normal[k * 3], g->normal[k * 3 + 1], g->normal[k * 3 + 2]};
    if (uvs) c.uv = {g->uv[k * 2], g->uv[k * 2 + 1]};
    now.push_back(c);
  }
  bool more = true;
  while (more && rounds-- > 0) {
    more = false;
    next.clear();
    for (size_t i = 0; i < now.size(); i += 3) {
      const Corner &a = now[i], &b = now[i + 1], &c = now[i + 2];
      const double ab = a.at.distanceTo(b.at), bc = b.at.distanceTo(c.at), ac = a.at.distanceTo(c.at);
      if (std::max({ab, bc, ac}) <= most) {
        util::append(next, std::array{a, b, c});
        continue;
      }
      more = true;
      if (ab >= bc && ab >= ac) {
        const Corner m = middle(a, b);
        util::append(next, std::array{a, m, c, m, b, c});
      } else if (bc >= ab && bc >= ac) {
        const Corner m = middle(b, c);
        util::append(next, std::array{a, b, m, m, c, a});
      } else {
        const Corner m = middle(a, c);
        util::append(next, std::array{a, b, m, m, b, c});
      }
    }
    std::swap(now, next);
  }
  auto r = T::BufferGeometry({});
  for (auto& c : now) {
    util::append(r->position, std::array{float(c.at.x), float(c.at.y), float(c.at.z)});
    if (normals) util::append(r->normal, std::array{float(c.normal.x), float(c.normal.y), float(c.normal.z)});
    if (uvs) util::append(r->uv, std::array{float(c.uv.x), float(c.uv.y)});
  }
  return r;
}
std::function<void(const std::vector<Dent>&)> bodyshop(const T::Object3D& car, const std::vector<T::Object3D>& wheels) {
  struct Panel {
    T::Geometry geometry;
    std::vector<float> start;
    T::Matrix4 back;
  };
  std::set<const T::Node*> turning;
  for (auto& w : wheels) {
    turning.insert(w.get());
    for (auto& c : w->children) turning.insert(c.get());
  }
  auto panels = std::make_shared<std::vector<Panel>>();
  std::set<T::Mat> seen;
  car->updateMatrixWorld();
  const T::Matrix4 home = T::Matrix4(car->matrixWorld).invert();
  car->traverse([&](T::Node& mesh) {
    if (!mesh.geometry || mesh.instanced || turning.count(&mesh) || mesh.materials.empty() || mesh.material()->kind >= T::Material::shader) return;
    const auto g = split(mesh.geometry, 0.17, 5);
    const T::Matrix4 at = home * mesh.matrixWorld;
    T::GeometryData::Attribute own{"ownAt", 3, {}, false, 0}, harm{"harmAt", 1, {}, false, 0};
    for (int i = 0; i < g.count(); i++) {
      const T::Vector3 p = g.at(i).applyMatrix4(at);
      util::append(own.data, std::array{float(p.x), float(p.y), float(p.z)});
    }
    harm.data.resize(size_t(g.count()));
    g->extra = {own, harm};
    mesh.geometry = g;
    const T::Mat material = mesh.material();
    if (seen.insert(material).second && material->kind <= T::Material::physical) dentable(material, {.glass = material->color.r < 0.01 && material->metalness == 0.4});
    panels->push_back({g, g->position, T::Matrix4(at).invert()});
  });
  return [panels](const std::vector<Dent>& dents) {
    for (auto& [g, start, back] : *panels) {
      const auto& own = g->extra[0].data;
      auto& harmAt = g->extra[1].data;
      for (int i = 0; i < g.count(); i++) {
        const size_t k = size_t(i) * 3;
        const double x = double(own[k]), y = double(own[k + 1]), z = double(own[k + 2]);
        double harm = 0;
        for (auto& d : dents) {
          const double inward = (x - d.x) * d.nx + (z - d.z) * d.nz, along = (z - d.z) * d.nx - (x - d.x) * d.nz;
          harm = std::max(harm, std::max(0., 1 - std::max(0., inward) / (0.45 + 1.05 * d.power)) * std::exp(-std::pow(along / (0.4 + 0.8 * d.power), 2) - std::pow((y - 0.62) / 0.75, 2)) * (0.3 + 0.7 * d.power));
        }
        harmAt[size_t(i)] = float(harm);
        if (harm < 0.003) std::copy_n(&start[k], 3, &g->position[k]);
        else {
          const auto p = bend({x, y, z}, dents);
          const T::Vector3 q = T::Vector3{p.x, p.y, p.z}.applyMatrix4(back);
          g.setAt(i, q.x, q.y, q.z);
        }
      }
      g->dirty = true;
      g->measured = false;
    }
  };
}
T::Object3D bonnet(const T::Object3D& car, const std::vector<T::Object3D>& wheels, double limit) {
  auto group = T::Group();
  for (auto& mesh : car->children) {
    if (!mesh->geometry || util::has(wheels, mesh) || mesh->geometry->extra.empty()) continue;
    const auto& own = mesh->geometry->extra[0].data;
    // The windscreen and roof are part of the cockpit already.
    float top = 0;
    for (size_t i = 1; i < own.size(); i += 3) top = std::max(top, own[i]);
    if (double(top) > limit) continue;
    // Shares the corners of the car by only naming the ones it shows.
    std::vector<unsigned> ahead;
    for (unsigned i = 0; i < own.size() / 3; i += 3)
      if (std::max({own[i * 3 + 2], own[i * 3 + 5], own[i * 3 + 8]}) < -1.12f) util::append(ahead, std::array{i, i + 1, i + 2});
    if (ahead.empty()) continue;
    auto part = T::Mesh(mesh->geometry, mesh->material());
    part->position = mesh->position;
    part->rotation = mesh->rotation;
    part->scale = mesh->scale;
    part->receiveShadow = true;
    // Its outline moves with every crash.
    part->frustumCulled = false;
    part->only = std::move(ahead);
    group->add(part);
  }
  return group;
}

// ---- What a crash leaves behind ---------------------------------------------
constexpr size_t PIECES = 260, SPARKS = 60, PUFFS = 70, MARKS = 700;
static const T::Matrix4 blank = T::Matrix4().compose({}, {}, {0, 0, 0});
Aftermath::Aftermath(T::Scene& scene) : pieces(PIECES), sparks(SPARKS), puffs(PUFFS) {
  auto root = T::Group();
  scene.add(root);
  // Broken glass, plastic and paint. It flies, bounces and then stays there.
  auto shape = T::BufferGeometry({-0.6, 0, -0.4, 0.7, 0.04, -0.2, 0.1, 0.12, 0.6, -0.6, 0, -0.4, 0.1, 0.12, 0.6, -0.2, -0.08, 0.5}).computeVertexNormals();
  litter = T::InstancedMesh(shape, T::MeshStandardMaterial({.metalness = 0.25, .roughness = 0.3, .side = T::DoubleSide}), int(PIECES));
  litter->castShadow = true;
  spark = T::InstancedMesh(T::BoxGeometry(0.018, 0.018, 0.2), T::MeshBasicMaterial({.color = T::Color(9, 4.2, 1.1)}), int(SPARKS));
  for (auto& mesh : {litter, spark}) {
    mesh->frustumCulled = false;
    for (int i = 0; i < mesh->count; i++) mesh->setMatrixAt(i, blank);
    root->add(mesh);
  }
  // Smoke and dust are soft discs that always face the camera.
  auto disc = T::PlaneGeometry(1, 1);
  disc->extra = {{"at", 4, std::vector<float>(PUFFS * 4), true, 0}, {"look", 3, std::vector<float>(PUFFS * 3), true, 0}};
  smoke = T::InstancedMesh(disc, T::ShaderMaterial(glsl::puffVertex, glsl::puffFragment, {{"daylight", daylight}}, {.transparent = true, .depthWrite = false, .fog = false}), int(PUFFS));
  smoke->frustumCulled = false;
  smoke->renderOrder = 5;
  root->add(smoke);
  // Rubber on the road.
  std::vector<unsigned> idx;
  for (unsigned i = 0; i < MARKS; i++)
    for (unsigned k : {0u, 1u, 2u, 2u, 1u, 3u}) idx.push_back(i * 4 + k);
  auto rubber = T::BufferGeometry(std::vector<double>(MARKS * 12), idx);
  rubber->extra = {{"ink", 2, std::vector<float>(MARKS * 8), false, 0}};
  tracks = T::Mesh(rubber, T::ShaderMaterial("attribute vec2 ink;varying vec2 tone;void main(){tone=ink;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}",
                                             "varying vec2 tone;void main(){float edge=1.-smoothstep(.6,1.,abs(tone.y));gl_FragColor=vec4(vec3(.006),tone.x*edge);}", {}, {.side = T::DoubleSide, .transparent = true, .depthWrite = false, .fog = false, .polygonOffset = -2}));
  tracks->frustumCulled = false;
  root->add(tracks);
}
static double any() { return util::random() - 0.5; }
void Aftermath::burst(const Touch& touch, double closing, const std::vector<int>& colors) {
  const auto& [normal, at] = touch;
  const double force = std::min(1., closing / 18);
  const int many = int(util::round(16 + 92 * force));
  for (int i = 0; i < many; i++) {
    const bool glass = i % 3 == 0;
    const double size = glass ? 0.018 + 0.025 * util::random() : 0.03 + 0.11 * std::pow(util::random(), 3), spread = any() * 5.5 * (0.35 + force), out = any() * 6 * force;
    const size_t slot = nextPiece++ % PIECES;
    Piece& p = pieces[slot];
    p.at.x = at.x + any() * 0.8;
    p.at.y = 0.35 + util::random() * 0.6;
    p.at.z = at.z + any() * 0.8;
    p.v.set(-normal.z * spread + normal.x * out, 1 + util::random() * 4 * force, normal.x * spread + normal.z * out);
    p.turn.x = any() * 6, p.turn.y = any() * 6, p.turn.z = any() * 6;
    p.spin = any() * 22;
    p.size = size;
    p.rest = false;
    litter->setColorAt(int(slot), T::Color(glass ? 0xc9e2e6 : i % 3 == 1 ? 0x101214 : colors[size_t(i) % colors.size()]));
  }
  moving = true;
  scrape(at, normal, int(util::round(8 + 34 * force)), 2 + 6 * force);
  for (int i = 0; i < 4 + 7 * force; i++) {
    const double x = at.x + any(), y = 0.5 + util::random() * 0.5, z = at.z + any(), vx = any() * 2, vz = any() * 2;
    puff({x, y, z}, 0.6, 0.34 * (0.4 + force), vx, vz);
  }
}
void Aftermath::scrape(P at, P normal, int many, double pace) {
  for (int i = 0; i < many; i++) {
    Spark& s = sparks[nextSpark++ % SPARKS];
    s.at.set(at.x, 0.3 + util::random() * 0.4, at.z);
    s.v.x = normal.x * util::random() * pace - normal.z * any() * pace * 1.7;
    s.v.y = 0.6 + util::random() * pace * 0.45;
    s.v.z = normal.z * util::random() * pace + normal.x * any() * pace * 1.7;
    s.life = 0.28 + util::random() * 0.4;
  }
}
void Aftermath::puff(const T::Vector3& at, double light, double alpha, double vx, double vz) {
  const double span = 1.7 + util::random() * 1.3;
  puffs[nextPuff++ % PUFFS] = {at, light, alpha, vx, vz, 0, span, util::random() * 6};
}
void Aftermath::skid(P from, P to, double strength) {
  const double dx = to.x - from.x, dz = to.z - from.z, l = std::hypot(dx, dz);
  if (l < 0.015 || l > 3) return;
  const double w = 0.12 / l;
  const int i = int(nextMark++ % MARKS) * 4;
  const auto& g = tracks->geometry;
  g.setAt(i, from.x - dz * w, 0.016, from.z + dx * w);
  g.setAt(i + 1, from.x + dz * w, 0.016, from.z - dx * w);
  g.setAt(i + 2, to.x - dz * w, 0.016, to.z + dx * w);
  g.setAt(i + 3, to.x + dz * w, 0.016, to.z - dx * w);
  const float s = float(strength), ink[] = {s, -1, s, 1, s, -1, s, 1};
  std::copy(ink, ink + 8, &g->extra[0].data[size_t(i) * 2]);
  g->dirty = true;
}
void Aftermath::update(double dt, double day) {
  daylight->value = day;
  T::Node place;
  if (moving) {
    moving = false;
    for (size_t i = 0; i < PIECES; i++) {
      Piece& p = pieces[i];
      if (p.rest) continue;
      moving = true;
      p.v.y -= 9.8 * dt;
      p.at.add(p.v * dt);
      if (p.at.y < 0.03) {
        p.at.y = 0.03;
        p.v.y = std::abs(p.v.y) * 0.28;
        p.v.x *= 0.55;
        p.v.z *= 0.55;
        p.spin *= 0.5;
        p.rest = std::hypot(p.v.x, p.v.z) < 0.25;
        if (p.rest) p.turn.x = util::random() * 0.5, p.turn.z = util::random() * 0.4;
      }
      p.turn.x += p.spin * dt;
      p.turn.y += p.spin * 0.6 * dt;
      place.position = p.at;
      place.rotation.set(p.turn.x, p.turn.y, p.turn.z);
      place.scale.set(p.size, p.size, p.size);
      litter->setMatrixAt(int(i), place.local());
    }
  }
  bool lit = false;
  for (size_t i = 0; i < SPARKS; i++) {
    Spark& s = sparks[i];
    if (s.life < -1) continue;
    lit = true;
    s.life -= dt;
    if (s.life <= 0) {
      s.life = -2;
      spark->setMatrixAt(int(i), blank);
      continue;
    }
    s.v.y -= 9.8 * dt;
    s.at.add(s.v * dt);
    s.at.y = std::max(0.02, s.at.y);
    place.position = s.at;
    place.lookAt(s.at.x + s.v.x, s.at.y + s.v.y, s.at.z + s.v.z);
    const double k = std::min(1., s.life * 4);
    place.scale.set(k, k, k);
    spark->setMatrixAt(int(i), place.local());
  }
  spark->visible = lit;
  bool foggy = false;
  auto& at = smoke->geometry->extra[0].data;
  auto& look = smoke->geometry->extra[1].data;
  for (size_t i = 0; i < PUFFS; i++) {
    Puff& p = puffs[i];
    if (!p.span) continue;
    p.age += dt;
    const double t = p.age / p.span;
    if (t >= 1) {
      look[i * 3] = 0;
      continue;
    }
    foggy = true;
    p.at.x += (p.vx + 0.25) * dt;
    p.at.y += (0.95 - 0.4 * t) * dt;
    p.at.z += p.vz * dt;
    at[i * 4] = float(p.at.x), at[i * 4 + 1] = float(p.at.y), at[i * 4 + 2] = float(p.at.z), at[i * 4 + 3] = float(0.45 + 1.9 * t);
    look[i * 3] = float(p.alpha * std::min(1., t * 7) * std::pow(1 - t, 1.3)), look[i * 3 + 1] = float(p.turn + t * 0.7), look[i * 3 + 2] = float(p.light);
  }
  smoke->visible = foggy;
  if (foggy) smoke->geometry->dirty = true;
}
void Aftermath::clear() {
  pieces.assign(PIECES, {}), sparks.assign(SPARKS, {}), puffs.assign(PUFFS, {});
  nextPiece = nextSpark = nextPuff = nextMark = 0;
  std::fill(smoke->geometry->extra[1].data.begin(), smoke->geometry->extra[1].data.end(), 0.f);
  smoke->geometry->dirty = true;
  for (auto& mesh : {litter, spark})
    for (int i = 0; i < mesh->count; i++) mesh->setMatrixAt(i, blank);
  std::fill(tracks->geometry->extra[0].data.begin(), tracks->geometry->extra[0].data.end(), 0.f);
  tracks->geometry->dirty = true;
}
