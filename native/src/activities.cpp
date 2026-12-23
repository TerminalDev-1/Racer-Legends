#include "activities.hpp"
#include "car.hpp"
#include "citychase.hpp"
#include "world.hpp"

// ---- Rings and gates ---------------------------------------------------------
Beacon::Beacon(T::Scene& scene, int colour, double r, double high) : r(r) {
  const T::Color c(colour);
  const auto tint = T::ref(T::Vector3{c.r, c.g, c.b});
  const auto fade = [&](const T::Ref<double>& power, const std::string& code) {
    return T::ShaderMaterial(
        "varying vec2 st,look;varying vec3 at;void main(){st=uv;at=position;look=cameraPosition.xz-(modelMatrix*vec4(position,1.)).xz;"
        "gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}",
        "varying vec2 st,look;varying vec3 at;uniform vec3 tint;uniform float time,power;void main(){" + code + "}", {{"tint", tint}, {"time", time}, {"power", power}},
        {.side = T::DoubleSide, .transparent = true, .depthWrite = false, .fog = false, .blending = T::AdditiveBlending});
  };
  auto disc = T::Mesh(T::CircleGeometry(r, 64).rotateX(-PI / 2), fade(power[0], "float d=length(at.xz)/" + T::fixed(r) + R"(,a=atan(at.z,at.x);
    float rim=smoothstep(.86,.9,d)*smoothstep(1.,.965,d);
    float dash=smoothstep(.72,.745,d)*smoothstep(.8,.775,d)*step(.5,fract(a*3.8197+time*.35));
    float fill=.1*d*d;
    gl_FragColor=vec4(tint*(rim*1.5+dash*.9+fill)*power,1.);)"));
  disc->position.y = 0.07;
  // Thin where you look along it, or it would have corners.
  curtain = T::Mesh(T::CylinderGeometry(r * 0.96, r * 0.96, high, 64, 1, true).translate(0, high / 2, 0),
                    fade(power[1],
                         "float v=1.-st.y,face=smoothstep(.05,.75,abs(dot(normalize(at.xz),normalize(look))));"
                         "gl_FragColor=vec4(tint*face*(pow(v,3.)*.42+.05*v)*(.86+.14*sin(st.x*150.+time*2.))*power,1.);"));
  root->add(disc), root->add(curtain);
  root->visible = false;
  scene.add(root);
}
void Beacon::show(double x, double z, double now, double strength, const T::Vector3& eye) {
  root->visible = true;
  const double near = util::clamp((std::hypot(eye.x - x, eye.z - z) - r - 2) / 10, 0, 1);
  curtain->visible = near > 0;
  root->position.set(x, 0, z);
  time->value = now;
  power[0]->value = strength, power[1]->value = strength * near;
}
Gateway::Gateway(T::Scene& scene) {
  lit = T::MeshBasicMaterial({.color = 0xffffff});
  const auto dark = T::MeshStandardMaterial({.color = 0x15191d, .roughness = 0.5});
  for (auto& post : posts) {
    post = T::Group();
    auto base = T::Mesh(T::CylinderGeometry(0.42, 0.55, 0.3, 20), dark), tube = T::Mesh(T::CapsuleGeometry(0.13, 3.6, 6, 14), lit);
    base->position.y = 0.15;
    tube->position.y = 2.1;
    post->add(base), post->add(tube);
    root->add(post);
  }
  root->visible = false;
  scene.add(root);
}
void Gateway::show(const Checkpoint& gate, double half, int colour, double glow) {
  root->visible = true;
  root->position.set(gate.x, 0, gate.z);
  root->rotation.y = util::or0(gate.yaw);
  posts[0]->position.x = -half, posts[1]->position.x = half;
  lit->color = T::Color(colour).multiplyScalar(glow);
}

// ---- Things that go flying -------------------------------------------------------
static constexpr double SIZE = 1.35;
static T::Tex planking() {
  Canvas g(256, 256);
  g.fillStyle = "#a87c4c";
  g.fillRect(0, 0, 256, 256);
  double seed = 5;
  const auto next = [&] { return (seed = std::fmod(seed * 16807, 2147483647)) / 2147483647; };
  for (int i = 0; i < 6; i++) {
    const double hue = 29 + next() * 6, much = 34 + next() * 10, light = 40 + next() * 13;
    g.fillStyle = hsl(hue, much, light);
    g.fillRect(0, i * 43, 256, 41);
    g.strokeStyle = "#5a3d2266";
    for (int k = 0; k < 7; k++) {
      const double y = i * 43 + next() * 41, a = next() * 8 - 4, b = next() * 8 - 4;
      g.beginPath();
      g.moveTo(0, y);
      g.bezierCurveTo(80, y + a, 170, y + b, 256, y);
      g.stroke();
    }
  }
  g.fillStyle = "#8d6438";
  g.fillRect(0, 0, 256, 26), g.fillRect(0, 230, 256, 26), g.fillRect(0, 0, 26, 256), g.fillRect(230, 0, 26, 256);
  g.strokeStyle = "#4b321b";
  g.lineWidth = 3;
  g.strokeRect(26, 26, 204, 204);
  g.fillStyle = "#3d2a18";
  for (const double x : Each{13, 243})
    for (const double y : Each{13, 70, 128, 186, 243}) g.fillRect(x - 3, y - 3, 6, 6);
  g.font = "bold 30px Arial";
  g.textAlign = "center";
  g.fillStyle = "#2b1c0fcc";
  g.fillText("RECALLED", 128, 122);
  g.font = "bold 22px Arial";
  g.fillText("DO NOT PLUG IN", 128, 154);
  return T::CanvasTexture(g, true, 8);
}
static T::Geometry tinted(const T::Geometry& shape, int hex) {
  const T::Geometry g = shape.toNonIndexed();
  const T::Color c(hex);
  g->color.clear();
  for (int i = 0; i < g.count(); i++)
    for (const double part : {c.r, c.g, c.b}) g->color.push_back(float(part));
  return g;
}
Loose::Loose(T::Scene& scene) {
  const auto batch = [&](const T::Geometry& g, const T::Material::Look& look, int count) {
    auto m = T::InstancedMesh(g, T::MeshStandardMaterial(look), count);
    m->castShadow = m->receiveShadow = true;
    m->frustumCulled = false;
    m->count = 0;
    scene.add(m);
    return m;
  };
  crates = batch(T::BoxGeometry(SIZE, SIZE, SIZE), {.map = planking(), .roughness = 0.85}, 20);
  planks = batch(T::RoundedBoxGeometry(SIZE, 0.05, 0.22, 2, 0.015), {.color = 0xa37748, .roughness = 0.9}, 20 * 8);
  toasters =
      batch(T::mergeGeometries({tinted(T::RoundedBoxGeometry(0.34, 0.22, 0.2, 3, 0.05), 0xd3d8dc), tinted(T::BoxGeometry(0.24, 0.02, 0.035).translate(0, 0.11, 0.04), 0x181a1c),
                                tinted(T::BoxGeometry(0.24, 0.02, 0.035).translate(0, 0.11, -0.04), 0x181a1c),
                                tinted(T::BoxGeometry(0.03, 0.06, 0.05).translate(0.18, 0.03, 0), 0x181a1c)}),
            {.metalness = 0.75, .roughness = 0.25, .vertexColors = true}, 20 * 3);
  cones = batch(T::mergeGeometries({tinted(T::RoundedBoxGeometry(0.46, 0.045, 0.46, 2, 0.02).translate(0, 0.022, 0), 0x22262a),
                                    tinted(T::CylinderGeometry(0.115, 0.17, 0.25, 20).translate(0, 0.16, 0), 0xff5a14),
                                    tinted(T::CylinderGeometry(0.075, 0.115, 0.2, 20).translate(0, 0.385, 0), 0xf6f7f4),
                                    tinted(T::CylinderGeometry(0.035, 0.075, 0.24, 20).translate(0, 0.605, 0), 0xff5a14)}),
                {.roughness = 0.55, .vertexColors = true}, 26);
}
void Loose::knock(const Prop& p, bool cone) {
  const auto fly = [&](const T::Object3D& mesh, double spread, double lift, double rest) {
    Piece f;
    f.mesh = mesh, f.rest = rest, f.down = cone ? PI / 2 - 0.2 : 0;
    f.x = p.x + (next() - 0.5) * spread, f.y = cone ? 0.05 : 0.3 + next() * 0.9, f.z = p.z + (next() - 0.5) * spread;
    f.vx = p.vx * (0.55 + next() * 0.5);
    f.vx += (next() - 0.5) * 5;
    f.vy = lift * (0.5 + next());
    f.vz = p.vz * (0.55 + next() * 0.5);
    f.vz += (next() - 0.5) * 5;
    f.rx = next() * 3, f.ry = next() * 3, f.rz = next() * 3;
    f.wx = (next() - 0.5) * 14, f.wy = (next() - 0.5) * 9, f.wz = (next() - 0.5) * 14;
    flying.push_back(f);
  };
  if (cone) return fly(cones, 0, 2.4, 0.17);
  for (int i = 0; i < 8; i++) fly(planks, 1, 4.2, 0.03);
  for (int i = 0; i < 3; i++) fly(toasters, 0.6, 5, 0.11);
}
void Loose::draw(double dt, const Run* run) {
  const auto put = [](const T::Object3D& mesh, double x, double y, double z, double rx = 0, double ry = 0, double rz = 0) {
    if (mesh->count * 15 < int(mesh->instances.size())) mesh->setMatrixAt(mesh->count++, T::Matrix4().compose({x, y, z}, T::Quaternion().setFromEuler({rx, ry, rz}), {1, 1, 1}));
  };
  for (auto& m : {crates, planks, toasters, cones}) m->count = 0;
  if (run)
    for (auto& p : run->props)
      if (!p.down) run->event->kind == Event::slalom ? put(cones, p.x, 0.02, p.z, 0, p.x) : put(crates, p.x, SIZE / 2, p.z, 0, std::fmod(p.i * 1.7, 1.2));
  for (auto& f : flying) {
    if (f.vx || f.vy || f.vz) {
      f.vy -= 9.81 * dt;
      f.x += f.vx * dt, f.y += f.vy * dt, f.z += f.vz * dt;
      f.rx += f.wx * dt, f.ry += f.wy * dt, f.rz += f.wz * dt;
      if (f.y < f.rest) {
        f.y = f.rest;
        f.vy = std::abs(f.vy) > 1.2 ? -f.vy * 0.32 : 0;
        f.vx *= 0.62, f.vz *= 0.62;
        f.wx *= 0.45, f.wy *= 0.6, f.wz *= 0.45;
      }
      if (!f.vy && std::hypot(f.vx, f.vz) < 0.25) f.vx = f.vz = 0;
    }
    // Whatever has come to rest lies flat.
    if (f.y <= f.rest + 0.02) {
      const double ease = std::min(1., dt * 9);
      const auto flat = [&](double a, double to) { return a + (util::round((a - to) / PI) * PI + to - a) * ease; };
      f.rx = flat(f.rx, f.down);
      f.rz = flat(f.rz, 0);
    }
    put(f.mesh, f.x, f.y, f.z, f.rx, f.ry, f.rz);
  }
}
Arrows::Arrows(T::Scene& scene) {
  mesh = T::InstancedMesh(T::ShapeGeometry(std::vector<T::Vector2>{{0, 0.95}, {0.85, 0}, {0.85, -0.55}, {0, 0.4}, {-0.85, -0.55}, {-0.85, 0}}).rotateX(-PI / 2),
                          T::MeshBasicMaterial({.opacity = 0.8, .side = T::DoubleSide, .transparent = true, .depthWrite = false, .polygonOffset = -2}), 22);
  mesh->frustumCulled = false;
  mesh->count = 0;
  scene.add(mesh);
}
void Arrows::draw(const std::vector<Spot>& spots) {
  mesh->count = std::min(22, int(spots.size()));
  for (int i = 0; i < mesh->count; i++) {
    const Spot& p = spots[size_t(i)];
    mesh->setMatrixAt(i, T::Matrix4().compose({p.x, 0.045, p.z}, T::Quaternion().setFromEuler({0, p.yaw, 0}), {1, 1, 1}));
    T::Color tone;
    tone.setHSL(0.4 - 0.4 * util::clamp(p.heat, 0, 1), 0.95, 0.5);
    mesh->setColorAt(i, tone.multiplyScalar(1.25 * std::min(1., (22 - i) / 7.)));
  }
}

// ---- All of it together ----------------------------------------------------------
static int lifeColour() {
  return mode == Mode::criminal ? 0xff3b4e : mode == Mode::police ? 0x3f8cff : mode == Mode::anthropic ? 0xe08a5b : mode == Mode::chase ? 0xffb02e : 0x2fd07c;
}
Activities::Activities(T::Scene& scene, City& town, Ledger& ledger, Patrol& police, CityChase* chase, Hands h)
    : supplies(cityChase ? std::make_unique<Supplies>() : nullptr),
      events(
          mode,
          [&ledger] {
            const Model& m = ledger.car();
            return Perf{.top = m.top, .grip = m.grip, .go = m.go, .stop = m.stop};
          },
          [this](Events::News what, int n) { hear(what, n); }),
      scene(scene),
      town(town),
      ledger(ledger),
      police(police),
      chase(chase),
      hands(std::move(h)),
      props(scene),
      arrows(scene) {
  for (size_t i = 0; i < events.nodes.size(); i++) rings.push_back(std::make_unique<Beacon>(scene, lifeColour(), 6.5, 8));
  if (supplies)
    for (auto& s : supplies->list) aid.push_back(std::make_unique<Beacon>(scene, s.colour, 7, 14));
  stopAt = std::make_unique<Beacon>(scene, 0xffd23a, 7, 12);
  for (auto& g : gates) g = std::make_unique<Gateway>(scene);
}
bool Activities::holding() const {
  return board || cut || (events.run && (events.run->stage == Run::count || events.run->event->kind == Event::strike || events.run->event->kind == Event::ride));
}
std::optional<Sweep> Activities::contact(P from, P to) const {
  if (!events.run || events.run->rivals.empty()) return {};
  std::vector<const Body*> list;
  for (auto& r : events.run->rivals) list.push_back(&r);
  return sweep(from, to, list);
}
Rival* Activities::rivalOf(const Body* b) {
  if (events.run)
    for (auto& r : events.run->rivals)
      if (&r == b) return &r;
  return nullptr;
}

// ---- Cars to race against --------------------------------------------------------
void Activities::garage() {
  if (!grid.empty()) return;
  static constexpr std::pair<const char*, int> cars[] = {{"apex", 0}, {"pike", 1}, {"brute", 2}, {"legend", 1}, {"bramley", 0}};
  for (auto [id, tint] : cars) {
    Rider r{forge(id), T::Group(), nullptr, ""};
    const auto& colors = modelOf(id).colors;
    r.rig.paint->color.setHex(colors[size_t(tint) % colors.size()].color);
    for (auto& b : r.rig.beams) b->color.setRGB(2.2, 2.1, 1.9);
    r.root->add(r.rig.root);
    r.root->visible = false;
    scene.add(r.root);
    grid.push_back(std::move(r));
  }
}
static T::Object3D nameTag(const std::string& text) {
  Canvas g(256, 64);
  g.font = "800 34px Barlow";
  const double w = g.measureText(text) + 30;
  g.fillStyle = "#0c1512d9";
  g.beginPath();
  g.roundRect(128 - w / 2, 8, w, 48, 9);
  g.fill();
  g.fillStyle = "#ffffff";
  g.textAlign = "center";
  g.fillText(text, 128, 44);
  auto tag = T::Sprite(T::SpriteMaterial({.map = T::CanvasTexture(g), .transparent = true, .depthWrite = false}));
  tag->scale.set(2.6, 0.65, 1);
  tag->position.y = 2.05;
  return tag;
}
void Activities::drawRivals(const T::Vector3& eye) {
  for (size_t i = 0; i < grid.size(); i++) {
    Rider& car = grid[i];
    Run* run = events.run.get();
    car.root->visible = run && i < run->rivals.size();
    if (!car.root->visible) continue;
    Rival& r = run->rivals[i];
    car.root->position.set(r.x, 0, r.z);
    car.root->rotation.y = r.yaw;
    if (car.name != r.name) {
      if (car.tag) car.root->remove(car.tag);
      car.root->add(car.tag = nameTag(car.name = r.name));
    }
    const double away = std::hypot(eye.x - r.x, eye.z - r.z);
    car.tag->material()->opacity = std::max(0., std::min({1., (away - 7) / 5, (95 - away) / 25}));
    const bool slowing = r.speed < util::orElse(r.was, r.speed) - 0.02;
    car.rig.light->color = T::Color(slowing ? 0xffabb0 : 0xff2034).multiplyScalar(slowing ? 5 : 1.8);
    for (auto& w : car.rig.wheels) w->rotation.x -= r.speed * run->dt / car.rig.radius;
    r.was = r.speed;
  }
}

// ---- What the rules tell us --------------------------------------------------------
void Activities::hear(Events::News what, int n) {
  using News = Events::News;
  Run* run = events.run.get();
  const bool track = run && run->origin;
  switch (what) {
    case News::begin:
      break;
    case News::count:
      flash(std::to_string(n));
      hands.tone(440, 0.16);
      if (track) town.track.lights(6 - n * 2 + 1);
      break;
    case News::go:
      flash("GO", true);
      hands.tone(880, 0.5);
      if (track) town.track.lights(GO);
      break;
    case News::prop: {
      const bool cone = run->event->kind == Event::slalom;
      props.knock(run->props[size_t(n)], cone);
      hands.thud(cone ? 0.12 : 0.34);
      break;
    }
    case News::found:
      hands.say(std::string("That is the one · Take it to ") + names->scrap);
      hands.tone(660, 0.3);
      break;
    case News::tipoff:
      police.truce = false;
      police.cooldown = 0;
      if (police.units.empty()) police.start("Smuggling", "Night cargo", 110);
      hands.say("Somebody talked · Police on the way");
      break;
    case News::gate: {
      const Checkpoint& gate = run->gates[size_t(n)];
      hands.tone(gate.stop ? 620 : 740, 0.18);
      if (run->event->kind == Event::fare) {
        static const char* const lines[] = {"Step on it, please.", "Is this thing insured?", "Take the scenic route. Actually, don’t."};
        hands.say(run->gate % 2 ? "“" + std::string(lines[(run->gate >> 1) % 3]) + "”"
                  : run->bumps  ? "“My neck. My actual neck.”"
                                : std::string("“Smoothest ride in ") + world->city + ".”");
      } else if (gate.stop)
        hands.say((run->event->kind == Event::blue ? "Dealt with · " : "Delivered · ") + std::to_string(int(run->gates.size()) - run->gate) + " to go");
      if (gate.line && run->laps > 1) flash("LAP " + std::to_string(run->lap));
      plan.reset();
      break;
    }
    case News::finish:
      ended();
      break;
    case News::clear:
      tidy();
      break;
  }
}
void Activities::supply(const Supplies::Supply& s) {
  hands.tone(880, 0.25);
  hands.tone(1320, 0.35);
  if (s.effect == Supplies::repair) hands.repair();
  if (s.effect == Supplies::boost) hands.boost(10);
  if (s.effect == Supplies::stun)
    for (auto& u : police.units) u->stun = 7;
  if (s.effect == Supplies::heat && chase) chase->cooler();
  if (s.effect == Supplies::lose && !police.units.empty()) {
    police.finish();
    if (chase)
      if (const auto line = chase->hear("lost"); !line.empty()) hands.say(line);
  }
  flash(util::upper(s.title), true);
}

// ---- Setting off, and what comes after -----------------------------------------------
void Activities::open(const Events::Node& node) {
  board = &node;
  pick = 0;
  after.reset();
  hands.halt();
}
void Activities::choose(int i) {
  if (!board || i < 0 || i >= int(board->list.size())) return;
  const Event& event = *board->list[size_t(i)];
  if (!police.units.empty() && !police.custody()) {
    close();
    return hands.say("Lose the police first");
  }
  if (event.price && !ledger.pay(event.title, event.price)) return hands.say(std::string("You need ") + reward(event));
  close();
  begin(event);
}
void Activities::begin(const Event& event) {
  last = &event;
  after.reset();
  dark([this, &event] {
    const Events::Player me = hands.me();
    const P from = me;
    const Events::Node& node = *util::find(events.nodes, [&](const Events::Node& n) { return n.name == event.where; });
    // Another go at a trip through town starts where the first one did.
    const bool back = distance(node, from) > 25;
    events.begin(event, back ? P{node.x, node.z, from.yaw} : from);
    const Run& run = *events.run;
    props.clear();
    if (!run.rivals.empty()) garage();
    if (event.kind == Event::strike) {
      const P at = town.quarter.tester.at;
      hands.onFoot(Walker(at.x, at.z, at.yaw));
      level = pressed = 0;
    } else if (event.kind == Event::ride)
      town.quarter.train.board();
    else {
      hands.seat();
      if (run.grid)
        hands.place(*run.grid);
      else if (back)
        hands.place({node.x, node.z, from.yaw});
      hands.halt();
    }
    if (event.kind == Event::fare && fares.empty())
      for (int k = 0; k < 3; k++) fares.push_back(std::make_unique<Pedestrian>(scene.root, "passenger" + std::to_string(k)));
    plan.reset();
    if (run.origin) town.track.lights(0);
  });
}
void Activities::ended() {
  const Run& run = *events.run;
  const Event& event = *run.event;
  const Run::Result& result = run.result;
  if (event.kind == Event::ride) return dark([this] { events.quit(), hands.view(); });
  if (result.pay) ledger.earn(event.title, result.pay);
  // The car belongs to the yard now.
  if (event.kind == Event::order && result.won) hands.handOver();
  after = 0;
  const bool medal = result.medal < 3;
  hands.tone(medal ? 660 : 330, 0.3);
  if (medal) hands.tone(result.medal ? 830 : 990, 0.6);
  std::string name = medal ? MEDALS[result.medal] : "";
  if (medal) name[0] = char(std::toupper(name[0]));
  hands.say(event.title + " · " +
            (medal                   ? name + (result.pay ? " · +" + std::string(world->money) + std::to_string(result.pay) : "")
             : result.reason.empty() ? "No medal"
                                     : result.reason));
  if (run.origin) town.track.lights(0);
}
void Activities::dismiss() {
  after.reset();
  events.quit();
}
void Activities::tidy() {
  for (auto& g : gates) g->hide();
  stopAt->hide();
  arrows.clear();
  for (auto& f : fares) f->draw(nullptr, false, 0);
  waitingAt = -1;
  town.quarter.tester.set(0, 0);
  town.track.lights(0);
}

// ---- The road to go ------------------------------------------------------------------
// The way to the next stop, worked out again now and then in case of a detour.
void Activities::lead(const Events::Player& me, double dt) {
  Run& run = *events.run;
  const Checkpoint* gate = run.next();
  std::vector<Arrows::Spot> list;
  if (run.road && run.stage != Run::over) {
    const Survey& road = *run.road;
    const int from = int(util::round((run.s + run.origin) / road.step)), n = int(road.spots.size());
    double far = 0;
    for (int i = from + 3; i < from + 25 && (road.loop || i < n - 1); i++) {
      far += road.step;
      const auto& p = road.pick(i);
      const double v = run.plan[size_t(road.loop ? ((i % n) + n) % n : std::min(n - 1, i))], allowed = std::sqrt(v * v + 2 * run.perf.stop * far);
      list.push_back({p.x, p.z, p.yaw, (me.v * 1.04 - allowed) / 9 + 0.5});
    }
    return arrows.draw(list);
  }
  if (!gate || !gate->stop || run.stage != Run::going) return arrows.clear();
  planAge -= dt;
  if (!plan || planAge <= 0) {
    planAge = 0.8;
    Route path = through(me, {*gate});
    const double length = path.length;
    plan = Plan{std::move(path), length};
  }
  // From the car to wherever the road is, then along it.
  const Route& path = plan->path;
  double start = 0, least = INF;
  for (double s = 0; s < std::min(60., path.length); s += 3)
    if (const double d = distance(path.at(s), me); d < least) least = d, start = s;
  plan->left = std::max(distance(me, *gate) * 0.9, path.length - start);
  for (double s = start + 9; s < start + std::min(path.length, 96.) && s < path.length - 4; s += 5) {
    const P p = path.at(s);
    list.push_back({p.x, p.z, bearing(p, path.at(std::min(path.length, s + 2))), 0});
  }
  arrows.draw(list);
}
void Activities::markers(const Events::Player&, double time, const T::Vector3& eye) {
  const Run& run = *events.run;
  const Checkpoint *gate = run.next(), *more = run.next(1);
  stopAt->hide();
  for (auto& g : gates) g->hide();
  if (!gate || (run.stage != Run::going && run.stage != Run::count)) return;
  if (gate->stop) return stopAt->show(gate->x, gate->z, time, 1, eye);
  const double half = run.event->kind == Event::slalom ? 3.1 : run.origin ? 9.2 : 9;
  gates[0]->show(*gate, half, gate->line && !more ? 0xffffff : 0xffc81e, 2.2);
  if (more) gates[1]->show(*more, half, 0x3a6fd0, 0.8);
}
void Activities::passengers(double time) {
  const Run* run = events.run.get();
  if (!run || run->event->kind != Event::fare) return;
  const int i = run->gate / 2;
  const bool waiting = run->gate % 2 == 0 && run->stage == Run::going && run->next();
  if (waiting && waitingAt != run->gate) {
    // On the nearest pavement, watching for the car.
    const Checkpoint& gate = *run->next();
    waitingAt = run->gate;
    fare = Person();
    fare.pose = Pose::waiting;
    fare.x = gate.x, fare.z = gate.z;
    [&] {
      for (double r = 5; r < 16; r += 0.7)
        for (int a = 0; a < 12; a++) {
          const double x = gate.x + r * std::cos(a * 0.5236), z = gate.z + r * std::sin(a * 0.5236);
          if (road(x, z) || !town.walkable(x, z)) continue;
          fare.x = x, fare.z = z;
          return;
        }
    }();
  }
  const Events::Player me = hands.me();
  fare.yaw = std::atan2(fare.x - me.x, fare.z - me.z);
  for (int k = 0; k < int(fares.size()); k++) fares[size_t(k)]->draw(k == i ? &fare : nullptr, k == i && waiting, time);
}

// ---- What the game asks ----------------------------------------------------------------
std::string Activities::hint() const {
  if (board || cut || after || events.run || cityChase || police.custody()) return "";
  const Walker* w = hands.walker();
  const Events::Player me = hands.me();
  const Events::Node* node = events.near(me, w ? 9 : 11);
  if (!node || (!w && me.v > 7)) return "";
  return node->name + " · " + (node->list.size() == 1 ? node->list[0]->title : std::to_string(node->list.size()) + " events");
}
bool Activities::use() {
  if (hint().empty()) return false;
  open(*events.near(hands.me(), hands.walker() ? 9 : 11));
  return true;
}
bool Activities::key(Key k) {
  if (board) {
    const int n = int(board->list.size());
    if (k >= Key::D1 && k <= Key::D9)
      choose(int(k) - int(Key::D1));
    else if (k == Key::Up || k == Key::W)
      pick = (pick + n - 1) % n;
    else if (k == Key::Down || k == Key::S)
      pick = (pick + 1) % n;
    else if (k == Key::Enter || k == Key::Space || k == Key::F)
      choose(pick);
    else if (k == Key::Escape || k == Key::Backspace)
      close();
    else
      return k != Key::G && k != Key::P && k != Key::M;
    return true;
  }
  if (after && (k == Key::F || k == Key::Enter || k == Key::Escape)) return dismiss(), true;
  if ((after || events.active()) && k == Key::R && last && last->kind != Event::ride) return begin(*last), true;
  if (!events.active()) return false;
  if (k == Key::Backspace) return events.fail("Left early"), true;
  if (events.run->stage == Run::strike && (k == Key::Space || k == Key::F || k == Key::Q || k == Key::Enter)) {
    if (events.light() > 0 && events.run->t >= 0.6) {
      hands.punch();
      pressed = 1;
      if (const double power = events.swing(); power >= 0) {
        level = power;
        flash(std::to_string(int(util::round(power * 100))), power > 0.85);
        hands.tone(300 + power * 800, 0.25);
        if (power > 0.95) hands.tone(1560, 0.8);
      }
    }
    return true;
  }
  if (events.run->stage == Run::ride) {
    if (k == Key::Space) events.finish(3);
    return true;
  }
  return false;
}
bool Activities::click(double x, double y) {
  if (!reading()) return false;
  for (auto& s : spots)
    if (x >= s.x && y >= s.y && x < s.x + s.w && y < s.y + s.h) {
      if (s.what >= 0)
        choose(s.what);
      else if (s.what == -1 && last)
        begin(*last);
      else
        dismiss();
      break;
    }
  return true;
}
double Activities::shot(T::Camera& cam) const {
  if (riding() && !(cut && cut->t < 0.3)) {
    town.quarter.train.ride(cam);
    return 78;
  }
  if (events.run && events.run->stage == Run::strike) {
    const P at = town.quarter.tester.at;
    cam.position.set(at.x + 2.5, 2.05, at.z - 3.7);
    cam.lookAt({at.x - 0.15, 3.15, at.z + 1.6});
    return 66;
  }
  return 0;
}
void Activities::update(double dt, double time, const T::Vector3& eye, bool away) {
  if (cut) {
    const double before = cut->t;
    cut->t += dt;
    if (before < 0.34 && cut->t >= 0.34) {
      const auto then = std::move(cut->then);
      then();
    }
    if (cut && cut->t > 0.7) cut.reset();
  }
  Events::Player me = hands.me();
  me.chased = !police.units.empty(), me.busted = police.custody();
  if (events.run) events.run->dt = dt;
  if (!cut || cut->t > 0.34) {
    events.sense(me);
    events.update(dt, me);
  }
  Run* run = events.run.get();
  const auto far = [&](double x, double z) { return std::hypot(x - eye.x, z - eye.z); };
  // The rings are out of the way while something is on.
  for (size_t i = 0; i < rings.size(); i++) {
    const Events::Node& n = events.nodes[i];
    const double d = far(n.x, n.z);
    if (run || d > 330 || away)
      rings[i]->hide();
    else
      rings[i]->show(n.x, n.z, time, std::min(1., (330 - d) / 80) * (0.55 + 0.45 * std::min(1., d / 30)), eye);
  }
  if (supplies) {
    if (const auto* s = supplies->update(dt, me, chase->stage != CityChase::Stage::over && !hands.walker())) supply(*s);
    if (chase->stage == CityChase::Stage::ready) supplies->restart();
    for (size_t i = 0; i < aid.size(); i++) {
      const auto& s = supplies->list[i];
      far(s.x, s.z) > 420 ? aid[i]->hide() : aid[i]->show(s.x, s.z, time, s.wait ? 0.12 : 1, eye);
    }
  }
  if (after && (*after += dt) > 14) dismiss();
  if ((run = events.run.get())) {
    markers(me, time, eye);
    run->stage != Run::over ? lead(me, dt) : arrows.clear();
    if (run->event->kind == Event::strike) {
      pressed = std::max(0., pressed - dt * 3);
      town.quarter.tester.set(run->stage == Run::strike && run->t >= 0.6 ? events.light() : level, std::sin(pressed * PI));
    }
    if (run->stage == Run::ride && !cut && *town.quarter.train.done) events.finish(3);
  }
  passengers(time);
  props.draw(dt, events.run.get());
  drawRivals(eye);
}
void Activities::reset() {
  close();
  after.reset(), cut.reset();
  curtain = 0, shown = INF;
  props.clear();
  events.quit();
  if (supplies) supplies->restart();
}
