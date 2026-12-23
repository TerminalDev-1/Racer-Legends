#include "crowd.hpp"
#include "navigation.hpp"
#include "river.hpp"

namespace {
constexpr double half = 46, lap = half * 8;
P lapPoint(double s, double inset) {
  const double r = half - inset, t = util::mod(util::mod(s, lap) + lap, lap);
  const int side = int(t / (half * 2));
  const double u = (t / (half * 2) - side) * 2 * r - r;
  return side == 0 ? P{r, u, PI} : side == 1 ? P{-u, r, PI / 2} : side == 2 ? P{-r, -u, 0} : P{u, -r, -PI / 2};
}
double hash(double n) {
  const double v = std::sin(n * 127.1) * 43758.5453;
  return v - std::floor(v);
}
double ease01(double t) {
  const double u = util::clamp(t, 0, 1);
  return u * u * (3 - 2 * u);
}
constexpr int BONES = 17, // the twelve that bend, then the head, the feet and the hands
    WIDE = BONES * 3 + 5, ROOM = 170;
constexpr double CLOSE = 26; // metres within which somebody is drawn in full
constexpr size_t FULL = 14;  // and how many of them at most
// Seconds to go over, the whole time down, and to get back up; metres run.
constexpr double FALL = 0.45, KNOCKED = 4, RISE = 1.3, FLED = 40, STROLL = 1.45;

// One build in a single shape: a head, hair and a cut of clothes.
T::Geometry bodyOf(const Who& who) {
  struct Part {
    std::string name;
    float colour;
    int rigid = 0;
    bool flip = false;
  };
  const std::string g = who.woman ? "-f" : "";
  std::vector<Part> list = {{"head-" + who.face, 0, 12}, {"hair-" + who.face + "-" + who.hair, 1, 12}, {"top-" + who.top.part + g, 2}, {"legs-jeans" + g, 3}};
  if (who.top.part == "tee") list.push_back({"arms" + g, 0});
  for (const int s : {0, 1}) list.push_back({"shoe", 4, 13 + s, !s}), list.push_back({"hand-relaxed", 0, 15 + s, !s});
  T::Geometry all;
  all.data = std::make_shared<T::GeometryData>();
  std::vector<float> shade, bone, weight, slot;
  for (auto& [name, colour, rigid, flip] : list) {
    // Hands and shoes are a few pixels from this far, so they stay at the lightest
    // cut. Everything else keeps its rounded outline.
    const T::Geometry part = shape(name, rigid > 12 ? 3 : 2);
    const unsigned first = unsigned(slot.size());
    const size_t n = size_t(part.count());
    const float side = flip ? -1 : 1;
    for (size_t i = 0; i < n; i++) {
      for (size_t k = 0; k < 3; k++) {
        all->position.push_back(part->position[i * 3 + k] * (k ? 1 : side));
        all->normal.push_back(part->normal[i * 3 + k] * (k ? 1 : side));
      }
      shade.push_back(part->extra[0].data[i]);
      for (size_t k = 0; k < 4; k++) {
        bone.push_back(rigid ? k ? 0.f : float(rigid) : part->extra[2].data[i * 4 + k]);
        weight.push_back(rigid ? k ? 0.f : 1.f : part->extra[3].data[i * 4 + k]);
      }
      slot.push_back(colour);
    }
    const auto& c = part->index;
    for (size_t i = 0; i < c.size(); i += 3) util::append(all->index, std::initializer_list<unsigned>{first + c[i], first + c[i + (flip ? 2 : 1)], first + c[i + (flip ? 1 : 2)]});
  }
  all->extra.push_back({"shade", 1, shade});
  all->extra.push_back({"bone", 4, bone});
  all->extra.push_back({"weight", 4, weight});
  all->extra.push_back({"slot", 1, slot});
  return all;
}
const char* const bendHead = R"(
uniform highp sampler2D bones;attribute vec4 bone,weight;attribute float slot,shade;
varying vec3 worn;varying float closed;
vec4 texel(float x){return texelFetch(bones,ivec2(int(x),gl_InstanceID),0);}
mat4 turn(float b){vec4 r=texel(b*3.),s=texel(b*3.+1.),t=texel(b*3.+2.);return transpose(mat4(r,s,t,vec4(0.,0.,0.,1.)));}
mat4 carriedBy(){
 mat4 carry=turn(bone.x)*weight.x;
 if(weight.y>0.)carry+=turn(bone.y)*weight.y;
 if(weight.z>0.)carry+=turn(bone.z)*weight.z;
 if(weight.w>0.)carry+=turn(bone.w)*weight.w;
 return carry;
}
)";
// How far somebody turns their head towards the player as they come past.
double glance(int id, P p, const Person* player) {
  if (!player || hash(id + 91) > 0.7) return 0;
  const double dx = player->x - p.x, dz = player->z - p.z, far = std::hypot(dx, dz), side = util::wrap(std::atan2(-dx, -dz) - p.yaw);
  if (std::abs(side) > 1.9) return 0;
  return util::clamp(side, -1, 1) * 0.85 * ease01((6.5 - far) / 2.5) * ease01((1.9 - std::abs(side)) / 0.5);
}
// The walk of a pedestrian, without everything else that one can do.
void stride(Puppet& j, P at, double floor, double gait, double pace, bool film, bool umbrella, int id, double tall, double time) {
  const bool run = pace > 2;
  j.root->position.set(at.x, floor, at.z);
  j.root->rotation.y = at.yaw;
  j.root->scale.setScalar(tall);
  j.hip->position.y = locomote(j, {gait, pace > 0 ? 1. : 0., run ? 1. : 0., run ? 1.05 : 1, time, double(id % 10)});
  if (film)
    for (Limb& l : j.limbs) {
      l.arm->rotation.set(1.02, 0, -l.s * 0.16);
      l.forearm->rotation.set(0.82, 0, -l.s * 0.3);
    }
  if (umbrella) {
    j.limbs[1].arm->rotation.set(0.62, 0, 0.1);
    j.limbs[1].forearm->rotation.set(1.62, 0, -0.16);
  }
  j.root->updateMatrixWorld();
}
}

// The bones of everybody in a batch are in a texture, with the colours they wear
// behind them.
struct Crowd::Batch {
  T::Tex map = std::make_shared<T::Texture>();
  T::Object3D mesh;
  int count = 0;
  Batch(const T::Object3D& scene, const Who& who) {
    map->width = WIDE, map->height = 1;
    map->format = T::Texture::floats;
    map->mipmaps = false, map->nearest = map->changing = true;
    map->pixels.resize(size_t(WIDE) * ROOM * 16);
    auto m = T::MeshStandardMaterial({.roughness = 0.82});
    m->uniforms = {{"bones", T::ref(map)}};
    m->onBeforeCompile = [](T::Shader& s) {
      s.vertexShader = bendHead + s.vertexShader;
      T::patch(s.vertexShader, "#include <beginnormal_vertex>",
               "mat4 carry=carriedBy();objectNormal=mat3(carry)*normal;worn=texel(" + std::to_string(BONES * 3) + ".+slot).rgb;closed=shade;");
      T::patch(s.vertexShader, "#include <begin_vertex>", "transformed=(carry*vec4(position,1.)).xyz;");
      s.fragmentShader = "varying vec3 worn;varying float closed;\n" + s.fragmentShader;
      T::patch(s.fragmentShader, "#include <color_fragment>", "diffuseColor.rgb*=worn*(.55+.45*closed);");
      T::patch(s.fragmentShader, "#include <lights_fragment_end>", "reflectedLight.indirectDiffuse*=closed;reflectedLight.indirectSpecular*=closed*closed;");
    };
    m->onBeforeShadow = [u = m->uniforms](T::Shader& s) {
      s.uniforms = u;
      s.vertexShader = bendHead + s.vertexShader;
      T::patch(s.vertexShader, "#include <begin_vertex>", "transformed=(carriedBy()*vec4(position,1.)).xyz;");
    };
    mesh = T::Mesh(bodyOf(who), m);
    mesh->frustumCulled = mesh->visible = false;
    mesh->castShadow = mesh->receiveShadow = true;
    mesh->noReflection = true;
    scene->add(mesh);
  }
  // Takes the place of the joints as they are right now.
  void add(const Puppet& j, const std::vector<T::Matrix4>& inverses, const T::Color* colours) {
    float* to = reinterpret_cast<float*>(map->pixels.data()) + size_t(count++) * WIDE * 4;
    auto put = [&](const T::Matrix4& m) {
      for (int r = 0; r < 3; r++)
        for (int c = 0; c < 4; c++) *to++ = float(m.e[c * 4 + r]);
    };
    size_t i = 0;
    auto bend = [&](const T::Object3D& o) { put(o->matrixWorld * inverses[i++]); };
    bend(j.hip), bend(j.body);
    for (auto& l : j.limbs)
      for (auto* b : {&l.thigh, &l.shin, &l.foot, &l.arm, &l.forearm}) bend(*b);
    put(j.head->matrixWorld);
    for (auto& l : j.limbs) put(l.foot->matrixWorld);
    for (auto& l : j.limbs) put(l.forearm->matrixWorld);
    for (int c = 0; c < 5; c++) *to++ = float(colours[c].r), *to++ = float(colours[c].g), *to++ = float(colours[c].b), to++;
  }
  void done() {
    mesh->visible = count > 0;
    mesh->copies = count;
    map->height = std::max(1, count);
    if (count) map->dirty = true;
  }
};

Crowd::Crowd(const T::Object3D& s) : scene(s), brollies(s, ROOM), puppets{puppet(false), puppet(true)} {
  for (auto& who : passers) {
    Look l;
    l.who = &who;
    l.build = who.face + "," + who.hair + "," + who.top.part + (who.woman ? ",f" : "");
    l.tall = (who.woman ? 0.945 : 1) * who.tall;
    const Cloth& top = who.top.look;
    const int worn[] = {who.skin, who.hairColour, top.color, who.legs.look.color, who.shoes.look.color};
    for (int i = 0; i < 5; i++) l.colours[i] = T::Color(worn[i]);
    // Stripes and checks blur into one colour from this far.
    if (top.pattern && top.pattern < 3) l.colours[2].lerp(T::Color(top.second), 0.35);
    if (auto& b = batches[l.build]; !b) b = std::make_unique<Batch>(scene, who);
    looks.push_back(std::move(l));
  }
}
Crowd::~Crowd() = default;
const Crowd::Look& Crowd::lookOf(int id) const { return looks[size_t(hash(id + 3) * double(looks.size()))]; }

void Crowd::update(const T::Vector3& camera, double time, const Person* player, double fair, const P* crash, const Siren* siren, double rain) {
  const int each = fair > 0.5 ? 11 : 6;
  seen.clear();
  now = time;
  auto near = [&](P p) { return seen.size() < size_t(ROOM) && std::hypot(p.x - camera.x, p.z - camera.z) < 95; };
  auto show = [&](int id, P p, double pace, double gone, bool film = false) -> Shown* {
    if (!near(p)) return nullptr;
    // The road, the pavement, or the grass beside a motorway.
    const double floor = road(p.x, p.z) ? 0.02 : district(p.x, p.z) || bridgeAt(p.x, p.z) ? 0.11 : -0.09;
    seen.push_back({id, p, pace, (pace ? gone / (pace > 2 ? 1.15 : 0.74) : 0) + hash(id) * 9 + 50, floor, std::hypot(p.x - camera.x, p.z - camera.z), film});
    return &seen.back();
  };
  // One stretch of a walk off their usual route: towards the player, or back.
  auto stroll = [&](Meeting& m, P to, double dt) {
    const double dx = to.x - m.pos.x, dz = to.z - m.pos.z, d = std::hypot(dx, dz), s = std::min(d, STROLL * dt);
    if (d > 1e-6) {
      m.pos.x += dx / d * s;
      m.pos.z += dz / d * s;
      m.heading = std::atan2(-dx, -dz);
    }
    m.gone += s;
    return d - s;
  };
  auto step = [&](const Route& walk, int id, double pace) {
    if (auto it = met.find(id); it != met.end()) {
      Meeting& m = it->second;
      if (std::isnan(m.since)) m.since = time;
      const double dt = std::min(0.1, time - util::orElse(m.last, time));
      m.last = time;
      auto strolling = [&] { show(id, {m.pos.x, m.pos.z, m.heading}, STROLL, m.gone); };
      // Somebody who has spotted the player and comes over to talk.
      if (m.kind == Meeting::approach) {
        const double far = player ? std::hypot(player->x - m.pos.x, player->z - m.pos.z) : INF;
        if (far > 30 || time - m.since > 25)
          m.kind = Meeting::back, m.since = time;
        else if (far <= m.stop) {
          m.kind = Meeting::talk;
          m.since = time;
          m.at = m.pos;
          m.yaw = std::atan2(m.pos.x - player->x, m.pos.z - player->z);
          m.left = m.hold;
          m.talking = false;
          m.arrived = true;
        } else {
          stroll(m, player->at(), dt);
          return strolling();
        }
      }
      // Done talking, a few steps back to where they left their route.
      if (m.kind == Meeting::talk && m.visiting && time - m.since >= m.left) m.kind = Meeting::back, m.since = time, m.pos = m.at;
      if (m.kind == Meeting::back) {
        if (stroll(m, m.home, dt) > 0.05) return strolling();
        lost[id] += time - m.start;
        met.erase(it);
      } else {
        const double t = time - m.since;
        if (m.kind == Meeting::talk && t < m.left) {
          if (Shown* s = show(id, {m.at.x, m.at.z, m.yaw}, 0, 0)) s->talking = m.talking;
          return;
        }
        if (m.kind == Meeting::knock) {
          // Over, flat for a moment, back up, and away from whoever did it.
          if (t < KNOCKED) {
            if (Shown* s = show(id, {m.at.x, m.at.z, m.yaw}, 0, 0)) {
              s->pose = Pose::down;
              s->fall = std::min(1., t / FALL);
              s->rise = std::max(0., (t - (KNOCKED - RISE)) / RISE);
            }
            return;
          }
          const double ran = std::min(FLED, (t - KNOCKED) * 4.6);
          if (ran < FLED) {
            show(id, {m.at.x + m.away.x * ran, m.at.z + m.away.z * ran, std::atan2(-m.away.x, -m.away.z)}, 4.6, ran);
            return;
          }
          // Gone until the player has moved on.
          if (!player || std::hypot(player->x - m.at.x, player->z - m.at.z) < 70) return;
        }
        // Back to their walk from the very spot they stopped at.
        lost[id] += t;
        met.erase(it);
      }
    }
    auto gone = lost.find(id);
    const double strolled = time - (gone == lost.end() ? 0 : gone->second);
    auto stare = staring.find(id);
    if (stare != staring.end() && !std::isnan(stare->second.since)) {
      Stare& s = stare->second;
      if (crash && crash->x == s.crash.x && crash->z == s.crash.z && time - s.since < s.left) {
        show(id, {s.at.x, s.at.z, std::atan2(s.at.x - crash->x, s.at.z - crash->z)}, 0, 0, s.film && time - s.since > 1.5);
        return;
      }
      // Seen enough: on from the very same spot.
      lost[id] += time - s.since;
      s.since = UNSET;
      return;
    }
    P p = walk(strolled);
    if (!near(p)) return;
    if (crash && (stare == staring.end() || stare->second.crash.x != crash->x || stare->second.crash.z != crash->z) && std::hypot(p.x - crash->x, p.z - crash->z) < 21)
      staring[id] = {*crash, p, time, 14 + hash(id + 51) * 16, hash(id + 53) < 0.6};
    // Back from the road when a police car comes past in a hurry.
    if (siren) {
      const double dx = p.x - siren->at.x, dz = p.z - siren->at.z, s = std::sin(siren->at.yaw), c = std::cos(siren->at.yaw), ahead = -dx * s - dz * c, side = dx * c - dz * s;
      const double away = ease01(1 - std::abs(side) / 24) * ease01((46 - ahead) / 24) * ease01((ahead + 16) / 12) * std::min(1., siren->v / 8) * 0.5;
      p.x += util::sign(side) * c * away;
      p.z -= util::sign(side) * s * away;
    }
    // Make room for the player instead of walking through them, and more of it for
    // somebody at full speed.
    if (player) {
      const double dx = p.x - player->x, dz = p.z - player->z, d = std::hypot(dx, dz), room = player->sprint && player->remaining ? 1.5 : 1.1;
      if (d < room) p.x += dx / (d ? d : 1) * (room - d), p.z += dz / (d ? d : 1) * (room - d);
    }
    show(id, p, pace, strolled * pace);
  };
  for (const Grid& g : grids)
    for (double bx = g.west + 60; bx < g.east; bx += block) {
      if (std::abs(bx - camera.x) > 150) continue;
      for (double bz = g.north + 60; bz < g.south; bz += block) {
        if (std::abs(bz - camera.z) > 150) continue;
        const int first = int(bx * 7 + bz * 13);
        // The garage forecourt stays clear.
        const bool garage = bx == 180 && bz == -60;
        for (int i = 0; i < each; i++) {
          const int id = first + i * 31, way = i % 2 ? 1 : -1;
          const double pace = 1.15 + hash(id) * 0.45, start = hash(id + 1) * lap;
          const Route walk = [=](double t) {
            const P p = lapPoint(start + way * pace * t, i % 2 ? 0 : 0.55);
            return P{bx + p.x, bz + p.z, p.yaw + (way > 0 ? 0 : PI)};
          };
          if (garage) {
            auto gone = lost.find(id);
            const P p = walk(time - (gone == lost.end() ? 0 : gone->second));
            if (p.x < bx - 40 && std::abs(p.z - bz) < 18) continue;
          }
          step(walk, id, pace);
        }
      }
    }
  // Joggers and strollers along the seafront promenade.
  auto strip = [&](int count, int first, double x, double from, double to) {
    for (int i = 0; i < count; i++) {
      const bool jogger = i % 3 == 0;
      const double pace = jogger ? 3.1 : 1.25, length = to - from - 40, start = hash(i + first - 500) * length;
      const int way = i % 2 ? 1 : -1;
      step(
          [=](double t) {
            const double s = util::mod(util::mod(start + pace * t, length) + length, length);
            return P{x + (jogger ? 1 : 0), way > 0 ? from + 20 + s : to - 20 - s, way > 0 ? PI : 0};
          },
          i + first, pace);
    }
  };
  if (camera.x < 90 && camera.x > -120) strip(34, 900, -11.7, north, south);
  if (hasWick() && camera.x < -130) strip(30, 1000, -229.3, wick.north, wick.south);
  // And over the bridges, on both pavements.
  if (camera.x < 60 && camera.x > -300)
    for (int k = 0; k < int(bridges.size()); k++) {
      const double z = bridges[size_t(k)].z;
      if (std::abs(z - camera.z) > 110) continue;
      for (int i = 0; i < 14; i++) {
        const int way = i % 2 ? 1 : -1;
        const double pace = 1.2 + hash(i + 70 * k) * 0.4, start = hash(i + 1500 + 20 * k) * 214;
        step(
            [=](double t) {
              const double s = util::mod(util::mod(start + pace * t, 214) + 214, 214);
              return P{way > 0 ? -13 - s : -227 + s, z + way * 9.95, way * PI / 2};
            },
            i + 1100 + 20 * k, pace);
      }
    }

  // The nearest few are drawn in full. Once they are, they stay so a little longer,
  // so that nobody flickers between the two.
  std::sort(seen.begin(), seen.end(), [](const Shown& a, const Shown& b) { return a.far < b.far; });
  std::vector<int> wanted;
  for (auto& p : seen)
    if (wanted.size() < FULL && p.far < (cast.count(p.id) ? CLOSE + 3 : CLOSE)) wanted.push_back(p.id);
  std::erase_if(cast, [&](auto& c) {
    if (util::has(wanted, c.first)) return false;
    c.second->busy = false;
    c.second->body->draw(&c.second->walker, false, time);
    return true;
  });
  bool hired = false;
  for (auto& [name, b] : batches) b->count = 0;
  brollies.start();
  for (auto& p : seen) {
    Look& look = const_cast<Look&>(lookOf(p.id));
    // Two in three have an umbrella with them, and need a free hand for it.
    p.umbrella = rain > 0.25 && p.pace < 2.5 && !p.film && p.pose == Pose::none && hash(p.id + 77) < 0.66;
    if (p.umbrella) brollies.add(p.at, p.floor, look.tall, p.id);
    const bool full = util::has(wanted, p.id);
    // Lying in the road is only drawn in full.
    if (p.pose != Pose::none && !full) continue;
    if (full) {
      Actor* actor = nullptr;
      if (auto it = cast.find(p.id); it != cast.end()) actor = it->second;
      for (auto& a : look.stage)
        if (!actor && !a->busy) actor = a.get();
      // Dressing somebody new takes a moment, so one at a time.
      if (!actor && !hired) {
        hired = true;
        look.stage.push_back(std::make_unique<Actor>());
        actor = look.stage.back().get();
        actor->body = std::make_unique<Pedestrian>(scene, *look.who, 1.7);
      }
      if (actor) {
        actor->busy = true;
        cast[p.id] = actor;
        Person& w = actor->walker;
        w.x = p.at.x, w.z = p.at.z, w.yaw = p.at.yaw;
        w.steps = std::floor(p.gait), w.progress = p.gait - w.steps;
        w.remaining = p.pace ? 1 : 0;
        w.run = p.pace > 2, w.sprint = p.pace > 4;
        w.stride = p.pace > 2 ? 1.15 : 0.74;
        w.pose = p.film ? Pose::film : p.pose;
        w.fall = p.fall, w.rise = p.rise;
        w.talking = p.talking, w.umbrella = p.umbrella;
        w.look = glance(p.id, p.at, player);
        actor->body->draw(&w, true, time + p.id % 17);
        continue;
      }
    }
    Batch& b = *batches[look.build];
    if (b.count >= ROOM) continue;
    Puppet& joints = puppets[look.who->woman];
    stride(joints, p.at, p.floor, p.gait, p.pace, p.film, p.umbrella, p.id, look.tall, time + p.id % 17);
    b.add(joints, atRest(look.who->woman), look.colours);
  }
  for (auto& [name, b] : batches) b->done();
  brollies.done();
}
void Crowd::hide() {
  for (auto& [name, b] : batches) b->count = 0, b->done();
  brollies.start();
  brollies.done();
  for (auto& [id, actor] : cast) actor->busy = false, actor->body->draw(nullptr, false, now);
  cast.clear();
  seen.clear();
}
std::optional<Crowd::Passer> Crowd::nearest(double x, double z, double reach) const {
  std::optional<Passer> best;
  for (auto& p : seen) {
    const double d = std::hypot(p.at.x - x, p.at.z - z);
    auto m = met.find(p.id);
    if (d < reach && (!best || d < best->d) && !(m != met.end() && m->second.kind == Meeting::knock)) best = Passer{p.id, p.at, d, lookOf(p.id).who->woman};
  }
  return best;
}
Crowd::Meeting* Crowd::talk(const Passer& who, P from, double seconds) {
  if (Meeting* m = meeting(who.id)) {
    if (m->kind == Meeting::knock) return nullptr;
    m->left = (std::isnan(m->since) ? 0 : now - m->since) + seconds;
    return m;
  }
  Meeting m;
  m.at = who.at;
  m.yaw = std::atan2(who.at.x - from.x, who.at.z - from.z);
  m.left = seconds;
  return &(met[who.id] = m);
}
void Crowd::knock(const Passer& who, P from) {
  Meeting m;
  const double dx = who.at.x - from.x, dz = who.at.z - from.z, d = std::hypot(dx, dz);
  m.kind = Meeting::knock;
  m.at = who.at;
  m.yaw = std::atan2(dx, dz);
  m.away = {dx / (d ? d : 1), dz / (d ? d : 1)};
  met[who.id] = m;
}
Crowd::Meeting* Crowd::meeting(int id) {
  auto it = met.find(id);
  return it == met.end() ? nullptr : &it->second;
}
Crowd::Meeting* Crowd::approach(const Passer& who, P player, double stop, double hold) {
  if (met.count(who.id)) return nullptr;
  for (int i = 1; i < 8; i++)
    if (road(who.at.x + (player.x - who.at.x) * i / 8, who.at.z + (player.z - who.at.z) * i / 8)) return nullptr;
  Meeting m;
  m.kind = Meeting::approach;
  m.visiting = true;
  m.home = m.pos = who.at;
  m.start = now;
  m.stop = stop, m.hold = hold;
  return &(met[who.id] = m);
}
void Crowd::release(int id) {
  Meeting* m = meeting(id);
  if (!m) return;
  if (m->kind == Meeting::talk) m->left = std::isnan(m->since) ? 0 : now - m->since;
  if (m->kind == Meeting::approach) m->kind = Meeting::back, m->since = now;
}
std::vector<Crowd::Passer> Crowd::around(double x, double z, double from, double to) const {
  std::vector<Passer> list;
  for (auto& p : seen) {
    const double d = std::hypot(p.at.x - x, p.at.z - z);
    if (!met.count(p.id) && p.pose == Pose::none && !p.talking && p.pace > 0 && p.pace < 2 && d > from && d < to) list.push_back({p.id, p.at, d, lookOf(p.id).who->woman});
  }
  return list;
}
