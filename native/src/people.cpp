#include "people.hpp"
#include "../assets/assets.hpp"
#include "../engine/unpack.hpp"
#include <cstdlib>

// ---- The shapes ---------------------------------------------------------------
namespace {
struct Piece {
  size_t from = 0, size = 0;
};
struct Level {
  double box[6];
  std::map<char, Piece> at;
};
struct Shapes {
  std::vector<uint8_t> raw;
  std::map<std::string, std::vector<Level>> all;
  // The list in front says where every shape is: {"name":[{"box":[...],"at":{"d":[from,size],...}},...],...}
  Shapes() {
    raw = util::unpack(asset(people));
    const size_t size = raw.at(0) | size_t(raw[1]) << 8 | size_t(raw[2]) << 16 | size_t(raw[3]) << 24;
    const std::string text(raw.begin() + 4, raw.begin() + 4 + std::ptrdiff_t(size));
    raw.erase(raw.begin(), raw.begin() + 4 + std::ptrdiff_t(size));
    std::string word;
    std::vector<Level>* now = nullptr;
    for (size_t i = 0; i < text.size(); i++) {
      if (text[i] != '"') continue;
      const size_t end = text.find('"', i + 1);
      word = text.substr(i + 1, end - i - 1);
      i = end + 2; // what comes after the colon
      auto numbers = [&](double* to, int n) {
        const char* p = &text[i + 1];
        for (char* next; n--; p = next + 1) *to++ = std::strtod(p, &next);
      };
      if (word == "at") continue;
      if (word == "box") {
        now->emplace_back();
        numbers(now->back().box, 6);
      } else if (word.size() == 1) {
        double v[2];
        numbers(v, 2);
        now->back().at[word[0]] = {size_t(v[0]), size_t(v[1])};
      } else
        now = &all[word];
    }
  }
};
Shapes& shapes() {
  static Shapes s;
  return s;
}
}
bool sculpted(const std::string& name) { return shapes().all.count(name); }
// Undo the packing that tools/sculpt/index.js does.
T::Geometry shape(const std::string& name, int level) {
  static std::map<std::string, T::Geometry> made;
  T::Geometry& g = made[name + char('0' + level)];
  if (g) return g;
  auto it = shapes().all.find(name);
  if (it == shapes().all.end()) {
    std::fprintf(stderr, "Nobody has sculpted %s\n", name.c_str());
    std::abort();
  }
  const Level& l = it->second[size_t(level)];
  auto get = [&](char k) -> const uint8_t* {
    auto p = l.at.find(k);
    return p == l.at.end() ? nullptr : &shapes().raw[p->second.from];
  };
  const uint8_t *d = get('d'), *e = get('e'), *c = get('c'), *b = get('b'), *w = get('w'), *m = get('m');
  const size_t n = l.at.at('e').size / 4, corners = l.at.at('c').size / 2;
  g.data = std::make_shared<T::GeometryData>();
  g->position.resize(n * 3), g->normal.resize(n * 3), g->index.resize(corners);
  std::vector<float> shade(n), marks(n * 4, name.starts_with("hair") ? 1.f : 0.f);
  for (size_t k = 0; k < 3; k++) {
    const double size = (l.box[k + 3] - l.box[k]) / 65535;
    int v = 0;
    for (size_t i = 0; i < n; i++) {
      const int z = d[n * k + i] << 8 | d[n * (3 + k) + i];
      v = (v + ((z >> 1) ^ -(z & 1))) & 65535;
      g->position[i * 3 + k] = float(l.box[k] + v * size);
    }
  }
  for (size_t k = 0; k < 4; k++) {
    int v = 0;
    for (size_t i = 0; i < n; i++) {
      v = (v + e[n * k + i]) & 255;
      const float f = std::max(-1.f, float(int8_t(v)) / 127);
      if (k < 3)
        g->normal[i * 3 + k] = f;
      else
        shade[i] = f;
    }
  }
  unsigned high = 0;
  for (size_t i = 0; i < corners; i++) {
    const unsigned back = unsigned(c[i] << 8 | c[corners + i]);
    g->index[i] = high - back;
    if (!back) high++;
  }
  if (m)
    for (size_t i = 0; i < n * 4; i++) marks[i] = float(m[i]) / 255;
  g->extra.push_back({"shade", 1, std::move(shade)});
  g->extra.push_back({"marks", 4, std::move(marks)});
  if (b) {
    std::vector<float> bones(n * 4), weights(n * 4);
    for (size_t i = 0; i < n * 4; i++) bones[i] = b[i], weights[i] = float(w[i]) / 255;
    g->extra.push_back({"skinIndex", 4, std::move(bones)});
    g->extra.push_back({"skinWeight", 4, std::move(weights)});
  }
  return g;
}

// ---- The joints -----------------------------------------------------------------
const std::vector<T::Matrix4>& atRest(bool woman) {
  static std::vector<T::Matrix4> kept[2];
  auto& list = kept[woman];
  if (!list.empty()) return list;
  constexpr double OUT = 0.44, APART = 0.075; // how the arms and legs stood while they were sculpted
  auto at = [](double x, double y, double z, double a = 0) { return T::Matrix4().compose({x, y, z}, T::Quaternion().setFromAxisAngle({0, 0, 1}, a), {1, 1, 1}); };
  list = {at(0, HIP, 0), at(0, HIP + BODY, 0)};
  for (const double s : {-1., 1.}) {
    const auto thigh = at(s * LEG.x, HIP, 0, s * APART), shin = thigh * at(0, -LEG.thigh, 0), foot = shin * at(0, -LEG.shin, 0),
               arm = at(s * shoulders(woman), HIP + BODY + ARM.y, 0, s * OUT), forearm = arm * at(0, -ARM.upper, 0);
    for (auto& m : {thigh, shin, foot, arm, forearm}) list.push_back(m);
  }
  for (auto& m : list) m.invert();
  return list;
}
Puppet puppet(bool woman) {
  auto joint = [](const T::Object3D& parent, double x, double y, double z) {
    auto o = T::Group();
    o->position.set(x, y, z);
    if (parent) parent->add(o);
    return o;
  };
  Puppet r;
  r.root = joint(nullptr, 0, 0, 0);
  r.hip = joint(r.root, 0, HIP, 0);
  r.body = joint(r.hip, 0, BODY, 0);
  r.head = joint(r.body, HEAD[0], HEAD[1], HEAD[2]);
  for (int i = 0; i < 2; i++) {
    Limb& l = r.limbs[i];
    l.s = i ? 1 : -1;
    l.thigh = joint(r.hip, l.s * LEG.x, 0, 0);
    l.shin = joint(l.thigh, 0, -LEG.thigh, 0);
    l.foot = joint(l.shin, 0, -LEG.shin, 0);
    l.arm = joint(r.body, l.s * shoulders(woman), ARM.y, 0);
    l.forearm = joint(l.arm, 0, -ARM.upper, 0);
    l.hand = joint(l.forearm, 0, 0, 0); // turns on the forearm, as wrists do
  }
  return r;
}

// ---- A person ---------------------------------------------------------------------
static const T::Camera* eye = nullptr;
void watch(const T::Camera* camera) { eye = camera; }
static const char* const gripNames[] = {"hand-relaxed", "hand-flat", "hand-grip"};
Figure::Figure(const Puppet& j, const Who& who, double keenness) : root(j.root), keen(keenness) {
  const std::string g = who.woman ? "-f" : "";
  auto skeleton = std::make_shared<T::Skeleton>();
  skeleton->bones = {j.hip.get(), j.body.get()};
  for (auto& l : j.limbs)
    for (auto& b : {l.thigh, l.shin, l.foot, l.arm, l.forearm}) skeleton->bones.push_back(b.get());
  skeleton->inverses = atRest(who.woman);
  skeleton->reach = {{0, 0.95, 0}, 1.35};
  struct How {
    int last = 2;
    bool shadow = true, flip = false;
  };
  auto add = [&](const std::string& name, const T::Mat& material, const T::Object3D& parent, const How& how = {}) {
    const T::Geometry s = shape(name, 1);
    auto m = T::Mesh(s, material);
    m->castShadow = how.shadow;
    m->receiveShadow = true;
    if (how.flip) m->scale.x = -1;
    if (s->extra.size() > 2) {
      m->skeleton = skeleton;
      j.root->add(m);
    } else
      parent->add(m);
    parts.push_back({name, m, how.last});
    return int(parts.size()) - 1;
  };
  const int brows = who.browColour < 0 ? who.hairColour : who.browColour;
  const T::Mat flesh = skin(who.skin, brows);
  static const T::Geometry ball = [] {
    auto s = T::SphereGeometry(0.0121, 28, 20).rotateX(-PI / 2);
    s->extra = {{"shade", 1, std::vector<float>(size_t(s.count()), 1)}, {"marks", 4, std::vector<float>(size_t(s.count()) * 4)}};
    return s;
  }();
  static const T::Geometry cap = [] {
    auto s = T::SphereGeometry(0.0132, 20, 10, 0, PI * 2, 0, PI / 2);
    s->extra = {{"shade", 1, std::vector<float>(size_t(s.count()), 1)}, {"marks", 4, std::vector<float>(size_t(s.count()) * 4)}};
    return s;
  }();
  if (who.blank) {
    // A mannequin's head: smooth, with nothing on the front at all.
    const T::Mat doll = T::MeshStandardMaterial({.color = who.skin, .roughness = 0.48});
    static const T::Geometry egg = T::SphereGeometry(1, 40, 28), neck = T::CylinderGeometry(0.044, 0.06, 0.15, 24);
    auto top = T::Mesh(egg, doll), below = T::Mesh(neck, doll);
    top->scale.set(0.087, 0.115, 0.097);
    top->position.set(0, 0.13, -0.012);
    below->position.set(0, 0, 0.004);
    for (auto& m : {top, below}) {
      m->castShadow = m->receiveShadow = true;
      j.head->add(m);
    }
  } else {
    add("head-" + who.face, skin(who.skin, brows, {.speak = speak}), j.head);
    const T::Mat white = eyeball(who.iris);
    for (const double s : {-1., 1.}) {
      auto m = T::Mesh(ball, white), lid = T::Mesh(cap, flesh);
      m->position.set(s * 0.0318, 0.148, -0.0822);
      m->receiveShadow = lid->receiveShadow = true;
      lid->position = m->position;
      lid->visible = false;
      j.head->add(m);
      j.head->add(lid);
      eyes.push_back(m);
      lids.push_back(lid);
    }
  }
  static const std::map<std::string, int> kinds = {{"buzz", 1}, {"curls", 2}, {"afro", 2},     {"long", 6},      {"bob", 6},    {"waves", 6}, {"side", 6},
                                                   {"pony", 7}, {"bun", 7},   {"underBun", 7}, {"balaclava", 3}, {"beanie", 3}, {"wig", 4},   {"hijab", 5}};
  const auto found = kinds.find(who.hair);
  const int kind = found == kinds.end() ? 0 : found->second;
  if (!who.hair.empty() && !who.blank) add("hair-" + who.face + "-" + who.hair, hairy(who.hairColour, kind, kind == 3 ? speak : Talk{}), j.head);
  if (who.beard) add("beard-" + who.face, hairy(who.beardColour < 0 ? who.hairColour : who.beardColour, 1, speak), j.head, {.last = 1, .shadow = false});
  if (who.hat) add("hat-" + who.hat.part, wearing(who.hat.part, who.hat.look), j.head);
  if (who.hood) {
    const int i = add("hat-hood", wearing("hood", *who.hood), j.body);
    parts[size_t(i)].m->position.set(HEAD[0], HEAD[1], HEAD[2]);
  }
  // How far down each top hangs over the trousers.
  static const std::map<std::string, double> covers = {{"coat", 0.9}, {"tee", 0.915},  {"shirt", 0.905},  {"suit", 0.85},   {"jacket", 0.985},
                                                       {"robe", 0.6}, {"kurta", 0.75}, {"hoodie", 0.955}, {"puffer", 0.95}, {"overcoat", 0.72}};
  const std::string cut = who.top.look.shape ? who.top.look.shape : who.top.part;
  add("top-" + cut + (cut == "robe" ? "" : g), wearing(who.top.part, who.top.look, who.woman), nullptr);
  if (cut == "polo" || cut == "tee") add("arms" + g, flesh, nullptr);
  const auto down = covers.find(cut);
  add((who.shoes.part == "boot" ? "legs-cargo" : "legs-jeans") + g, wearing(who.legs.part, who.legs.look, who.woman, down == covers.end() ? 9 : down->second), nullptr);
  if (who.vest) add("vest" + g, wearing("vest", *who.vest), nullptr);
  if (who.belt) add("belt" + g, wearing("belt", *who.belt), nullptr);
  if (who.radio) add("radio" + g, wearing("radio", {.color = 0x0b0c0e, .rough = 0.7}), nullptr, {.last = 1, .shadow = false});
  if (who.apron) add("apron", wearing("apron", *who.apron), nullptr);
  if (who.pack) pack = add("pack", wearing("pack", *who.pack), nullptr);
  const T::Mat palm = who.gloves ? wearing("glove", *who.gloves) : skin(who.skin, brows, {.hand = true, .rough = 0.56});
  for (int i = 0; i < 2; i++) {
    add(who.shoes.part, wearing(who.shoes.part, who.shoes.look), j.limbs[i].foot, {.flip = !i});
    hands[i] = add(gripNames[0], palm, j.limbs[i].hand, {.shadow = false, .flip = !i});
  }
}
void Figure::fit(const Part& p) {
  const T::Geometry s = shape(p.name, level);
  if (p.m->geometry.data != s.data) p.m->geometry = s;
  p.m->visible = level <= p.last && (pack < 0 || p.m != parts[size_t(pack)].m || packed);
}
void Figure::update(double time, bool talking, bool asleep) {
  int next = 0;
  if (eye) {
    root->updateWorldMatrix();
    const double d = root->matrixWorld.position().distanceTo(eye->position) * eye->fov * keen / 55;
    next = d < (level == 0 ? 7.8 : 7) ? 0 : d < (level == 1 ? 38 : 34) ? 1 : 2;
  }
  if (next != level) {
    level = next;
    for (auto& p : parts) fit(p);
    for (auto& e : eyes) e->visible = level < 2;
  }
  if (level > 1) {
    for (auto& l : lids) l->visible = false;
    return;
  }
  speak->value = talking ? 0.0034 * std::max(0., 1 + std::sin(time * 21) * 0.7 + std::sin(time * 13.3) * 0.5) : 0;
  // Eyes dart about a little and blink.
  const double shut = asleep ? 1 : std::max(0., 1 - std::abs(util::mod(time, 4.2) - 3.7) * 9), beat = std::floor(time * 0.8);
  auto dart = [&](double n) { return asleep ? 0 : std::sin(beat * n) * std::sin(beat * n * 2.7); };
  for (auto& e : eyes) e->rotation.set(0.05 * dart(1.7), 0.13 * dart(2.9), 0);
  for (auto& lid : lids) {
    lid->visible = shut > 0.02;
    // A cap that rolls forward over the eye.
    lid->rotation.x = 0.36 - 0.74 * std::min(1., shut);
  }
}
void Figure::grip(int i, Grip how) {
  if (grips[i] == how) return;
  grips[i] = how;
  Part& p = parts[size_t(hands[i])];
  p.name = gripNames[int(how)];
  if (level >= 0) fit(p);
}
void Figure::carry(bool on) {
  if (packed == on) return;
  packed = on;
  if (pack >= 0 && level >= 0) fit(parts[size_t(pack)]);
}
