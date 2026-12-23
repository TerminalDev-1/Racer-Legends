// Port of speedway.js.
#include "speedway.hpp"
#include "bodywork.hpp"
#include "world.hpp"

// The race circuit in the fields south of town: the tarmac, its kerbs and
// barriers, the grandstands, the pits and the lights. districts.js has the
// line it follows, so what you see is what the cars drive on.
static P at(double s) { return circuit.at(s); }
static P normalAt(double s) {
  const double yaw = at(s).yaw;
  return {std::cos(yaw), -std::sin(yaw)}; // to the right of the way round
}
// A strip that runs along the track between two distances from its middle.
static T::Geometry ribbon(double from, double to, double inner, double outer, double y, const std::function<T::Color(double, int)>& colour, double step = 4, double high = 0) {
  std::vector<double> pos;
  std::vector<double> uv;
  std::vector<double> col;
  std::vector<unsigned> idx;
  const double count = util::most(1, util::round((to - from) / step));
  T::Color tone;
  for (double i = 0; i <= count; i++) {
    const double s = from + ((to - from) * i) / count;
    const auto p = at(s);
    const auto n = normalAt(s);
    for (int k : {0, 1}) {
      const double off = k ? outer : inner;
      pos.push_back(p.x + n.x * off), pos.push_back(y + (k ? high : 0)), pos.push_back(p.z + n.z * off);
      uv.push_back(off / 8), uv.push_back(s / 8);
      tone = colour(s, k);
      col.push_back(tone.r), col.push_back(tone.g), col.push_back(tone.b);
    }
    if (const unsigned k = unsigned(i))
      idx.push_back(2 * k - 2), idx.push_back(2 * k - 1), idx.push_back(2 * k), idx.push_back(2 * k), idx.push_back(2 * k - 1), idx.push_back(2 * k + 1);
  }
  auto g = T::BufferGeometry(pos, idx, uv).computeVertexNormals();
  g->color.assign(col.begin(), col.end());
  return g;
}
static T::Tex grain(double base, double spread, double dots) {
  Canvas g(int(256), int(256));
  const auto grey = [](double v) { return "rgb(" + std::to_string(v) + "," + std::to_string(v) + "," + std::to_string(v) + ")"; };
  g.fillStyle = grey(base);
  g.fillRect(0, 0, 256, 256);
  double seed = 7;
  const auto next = [&]() { return (seed = util::mod(seed * 16807, 2147483647)) / 2147483647; };
  for (double i = 0; i < dots; i++) {
    const double v = base + (next() - 0.5) * spread;
    g.fillStyle = grey(v);
    const double x = next() * 256, y = next() * 256, w = 1 + next() * 2;
    g.fillRect(x, y, w, 1 + next() * 2);
  }
  auto map = T::CanvasTexture(g);
  map->repeatX = map->repeatY = true;

  map->anisotropy = 8;
  return map;
}

SpeedwayScene speedwayScene(T::Scene& scene, const Grouper& group, const T::Geometry& round, const T::Ref<double>& clock, const T::Ref<double>& phase, const Solid4& solid) {
  const T::Mat bulb = stock.bulb;
  const double length = circuit.length, START = circuit.nearest(300, SOUTH + 130)->s; // the chequered line
  const auto bend = [](double s) { return circuit.bend(s); };
  const auto plain = [](int hex) { return [hex](double, int) { return T::Color(hex); }; };
  auto tarmac = T::MeshStandardMaterial({.map = grain(196, 90, 9000), .roughness = 0.88, .side = T::DoubleSide, .vertexColors = true});
  auto painted = T::MeshStandardMaterial({.roughness = 0.6, .side = T::DoubleSide, .vertexColors = true});
  auto steel = T::MeshStandardMaterial({.metalness = 0.55, .roughness = 0.42, .side = T::DoubleSide, .vertexColors = true});
  // The floodlights reach the tarmac and the grass beside it after dark.
  tarmac->onBeforeCompile = [=](T::Shader& shader) {
    shader.uniforms["phase"] = phase;
    shader.fragmentShader = "uniform float phase;\n" + T::replaced(shader.fragmentShader, "#include <emissivemap_fragment>",
        "#include <emissivemap_fragment>\n totalEmissiveRadiance+=vec3(.1022,.1070,.1221)*texture2D(map,vMapUv).rgb*max(0.,min(1.,-phase*2.))*.34;");
  };
  // Everything of one kind in one stretch of track is a single mesh.
  std::vector<std::pair<T::Mat, std::vector<T::Geometry>>> bins;
  const auto put = [&](const T::Geometry& geo, const T::Mat& mat) {
    auto* bin = util::find(bins, [&](auto& b) { return b.first == mat; });
    (bin ? *bin : bins.emplace_back(mat, std::vector<T::Geometry>())).second.push_back(geo);
  };
  const auto flush = [&]() {
    for (const auto& [mat, list] : bins) {
      auto m = T::Mesh(T::mergeGeometries(list), mat);
      m->receiveShadow = true;
      m->castShadow = mat == steel;
      scene.add(m);
    }
    bins.clear();
  };
  // The racing line is darker with rubber, and wanders to the inside of bends.
  const double PIECE = length / 12;
  for (double k = 0; k < 12; k++) {
    const double a = k * PIECE, b = a + PIECE;
    const Each lanes = {-TRACK, -5, -2.5, 0, 2.5, 5, TRACK};
    for (double i = 0; i < 6; i++)
      put(ribbon(a, b, util::one(lanes, i), util::one(lanes, i + 1), 0.004,
                 [&](double s, int side) {
                   const double off = util::one(lanes, i + side);
                   const double line = util::most(-4, util::least(4, -bend(s + 6) * 190)), worn = std::exp(-(std::pow((off - line) / 2.4, 2)));
                   return T::Color(0x5b5e62).multiplyScalar(1 - 0.38 * worn);
                 }),
          tarmac);
    for (double s : Each{-1, 1}) {
      put(ribbon(a, b, s * TRACK, s * (VERGE + 0.4), -0.022, plain(0x8b7f66)), tarmac);
      put(ribbon(a, b, s * (TRACK - 0.42), s * (TRACK - 0.18), 0.02, plain(0xf4f3ec)), painted);
      // Two rails of armco with a gap where the road comes in.
      for (double y : Each{0.34, 0.72})
        for (double q = a; q < b - 0.1; q += PIECE / 4) {
          const double end = util::least(b, q + PIECE / 4);
          const auto clear = [&, s = s](double t) {
            const auto p = at(t);
            const auto n = normalAt(t);
            return std::abs(p.x + n.x * s * VERGE - 360) < 10 && p.z + n.z * s * VERGE < SOUTH + 126;
          };
          double from = q;
          for (double t = q; t <= end + 0.01; t += 2) {
            if (!clear(t)) continue;
            if (t - from > 2) put(ribbon(from, t, s * (VERGE + 0.4), s * (VERGE + 0.4), y, plain(0xc9ced1), 3, 0.27), steel);
            from = t + 2;
          }
          if (end - from > 0.5) put(ribbon(from, end, s * (VERGE + 0.4), s * (VERGE + 0.4), y, plain(0xc9ced1), 3, 0.27), steel);
        }
    }
    flush();
  }
  // Red and white kerbs, wherever it bends.
  for (double s : Each{-1, 1}) {
    double from = UNSET;
    for (double d = 0; d <= length + 4; d += 4) {
      const bool sharp = std::abs(bend(d)) > 0.0062 && d <= length;
      if (sharp && std::isnan(from)) from = d;
      if (!sharp && !std::isnan(from)) {
        if (d - from > 10)
          for (double q = from; q < d; q += 2)
            put(ribbon(q, q + 2, s * (TRACK - 0.1), s * (TRACK + 1.15), 0.03, plain(util::mod(util::round(q / 2), 2) ? 0xd42a24 : 0xf5f4ee), 2), painted);
        from = UNSET;
        flush();
      }
    }
    flush();
  }
  // The road in from the grid, and the paddock beside it.
  const auto lot = group(360, SOUTH + 66);
  const double grey = 0x67696b;
  lot.box(grey, 0, -0.05, 0, 16.4, 0.1, 118);
  for (double s : Each{-1, 1}) {
    lot.box(0xe9e6da, s * 7.6, 0.004, 0, 0.16, 0.012, 112);
    for (double v = -50; v <= 44; v += 4) {
      if (s > 0 && std::abs(v) < 10) continue;
      lot.box(0xf4f4ef, s * 8.7, 0.5, v, 0.14, 1, 0.14);
      if (!(s > 0 && std::abs(v + 4) < 10) && v < 44) lot.box(0xf4f4ef, s * 8.7, 0.8, v + 2, 0.09, 0.14, 4);
    }
  }
  for (double v = -50; v < 50; v += 8) lot.box(0xe9e6da, 0, 0.004, v, 0.14, 0.012, 3.4);
  const double px = (paddock.west + paddock.east) / 2 - 360, pw = paddock.east - paddock.west;
  lot.box(0x737578, px - 2.6, -0.05, 0, pw + 5.4, 0.1, paddock.south - paddock.north);
  for (double i = 0; i <= 12; i++) lot.box(0xe9e6da, 18 + i * 6, 0.006, -24, 0.14, 0.012, 11);
  // The pits: seven garages under one roof, with a row of lights.
  for (double i = 0; i < 7; i++) {
    const double u = 21 + i * 10.4;
    lot.box(0x2b3135, u, 2.1, 40.5, 9.4, 4.2, 0.4);
    lot.box(util::one({0xc7342b, 0x1f5a86, 0xe0a62f, 0x2f7050, 0x7a4c8c, 0xdadfe1, 0xd9702c}, i), u, 4.7, 36, 10.3, 0.9, 0.3);
    lot.box(0xffe9c4, u, 3.9, 37.6, 5, 0.1, 0.5, bulb);
    lot.box(0x3f484d, u, 0.9, 39.8, 7, 1.6, 0.8);
    lot.box(0xb63a2c, u - 1.8, 1.95, 39.7, 1.6, 0.5, 0.6);
    lot.box(0xe8ebec, u - 5.2, 2.2, 38.4, 0.24, 4.4, 5);
  }
  lot.box(0xe8ebec, 52.2, 5.3, 38.4, 74, 0.4, 7);
  lot.box(0x9aa3a8, 52.2, 7, 38.8, 60, 3, 5);
  for (double i = -9; i <= 9; i++) lot.box(0x16232c, 52.2 + i * 3.1, 7.1, 36.26, 2.5, 1.7, 0.1);
  for (double s : Each{-1, 1}) lot.box(0xf4f4f0, 52.2, 7 + s * 1.5, 38.8, 60.5, 0.2, 5.5);
  solid(360 + 52.2, SOUTH + 66 + 39, 74, 5);
  lot.finish();
  board(scene, util::upper(names->speedway) + "   •   PADDOCK", 412.2, 9.7, SOUTH + 66 + 36.2, 36, 2, PI, "#111518");

  // The gate on the edge of town.
  const auto door = group(360, SOUTH + 13, "tall");
  for (double s : Each{-1, 1}) {
    door.box(0x1a1f23, s * 11, 5, 0, 1.6, 10, 1.6);
    for (double k = 0; k < 10; k++) door.box(util::mod(k, 2) ? 0xf4f4f0 : 0xd42a24, s * 11, 0.5 + k, 0, 1.68, 0.5, 1.68);
  }
  door.box(0x111518, 0, 9.4, 0, 24, 3.4, 1);
  for (double i = 0; i < 24; i++)
    for (double s : Each{-1, 1})
      for (double j : Each{0, 1}) door.box(util::mod(i + j, 2) ? 0xf4f4f0 : 0x15181a, -11.5 + i, 11.35 + j * 0.5, s * 0.3, 1, 0.5, 0.5);
  door.finish();
  for (double s : Each{-1, 1}) board(scene, util::upper(names->speedway), 360, 9.4, SOUTH + 13 + s * 0.52, 22, 2.6, s > 0 ? 0 : PI, "#111518", "#ffffff");

  // The line: chequers on the road, a gantry above it and boxes for the grid.
  const auto home = at(START);
  const auto line = group(home.x, home.z, "tall");
  const auto right = normalAt(START);
  const P ahead{-std::sin(home.yaw), -std::cos(home.yaw)};
  const auto spot = [&](double across, double along) { return std::pair{right.x * across + ahead.x * along, right.z * across + ahead.z * along}; };
  for (double i = 0; i < 15; i++)
    for (double j = 0; j < 3; j++) {
      const auto [u, v] = spot(-7 + i, j - 1);
      line.box(util::mod(i + j, 2) ? 0xf5f5f0 : 0x17191b, u, 0.014, v, 1, 0.012, 1, {}, {}, home.yaw);
    }
  for (double s : Each{-1, 1}) {
    const auto [u, v] = spot(s * 13.4, 0);
    line.box(0x2a3035, u, 4.6, v, 0.8, 9.2, 0.8);
  }
  for (double y : Each{8.2, 9.6}) line.box(0x2a3035, 0, y, 0, 27.6, 0.3, 0.8, {}, {}, home.yaw);
  line.box(0x111518, 0, 8.9, 0, 20, 1.5, 0.5, {}, {}, home.yaw);
  line.finish();
  for (double s : Each{-1, 1}) board(scene, "START   •   FINISH", home.x - ahead.x * s * 0.27, 8.9, home.z - ahead.z * s * 0.27, 12, 1.2, home.yaw + (s > 0 ? 0 : PI), "#111518");
  auto lampGeo = T::SphereGeometry(0.34, 16, 12);
  const auto lamps = util::map(std::vector<double>{0, 1, 2, 3, 4}, [&](double i) {
    auto m = T::Mesh(lampGeo, T::MeshBasicMaterial({.color = 0x220503}));
    const auto [u, v] = spot(-3.2 + i * 1.6, -0.5);
    m->position.set(home.x + u, 7.6, home.z + v);
    scene.add(m);
    return m;
  });
  for (double i = 0; i < 6; i++) {
    const double s = START - 8 - i * 7;
    const auto p = at(s);
    const auto n = normalAt(s);
    const auto box = group(p.x + n.x * (util::mod(i, 2) ? 3 : -3), p.z + n.z * (util::mod(i, 2) ? 3 : -3));
    box.box(0xf4f3ec, -std::sin(p.yaw) * 2.6, 0.014, -std::cos(p.yaw) * 2.6, 2.6, 0.012, 0.16, {}, {}, p.yaw);
    for (double q : Each{-1, 1})
      box.box(0xf4f3ec, std::cos(p.yaw) * q * 1.22 - std::sin(p.yaw) * 2, 0.014, -std::sin(p.yaw) * q * 1.22 - std::cos(p.yaw) * 2, 0.16, 0.012, 1.3, {}, {}, p.yaw);
    box.finish();
  }

  // Tyre walls on the outside of the sharper bends.
  std::vector<std::array<double, 4>> tyres;
  for (double s = 0; s < length; s += 1.25) {
    const auto b = bend(s);
    if (std::abs(b) < 0.0085) continue;
    const auto p = at(s);
    const auto n = normalAt(s);
    const double out = util::sign(b) * (VERGE + 1);
    for (double k = 0; k < 3; k++) tyres.push_back({p.x + n.x * out, 0.16 + k * 0.29, p.z + n.z * out, util::mod(std::floor(s / 5), 2)});
  }
  auto wall = T::InstancedMesh(T::TorusGeometry(0.42, 0.19, 7, 14).rotateX(PI / 2), T::MeshStandardMaterial({.roughness = 0.8}), int(tyres.size()));
  T::Matrix4 place;
  const auto shade = [](int hex) { return T::Color(hex); };
  util::each(tyres, [&](const auto& a4, double i) {
    const auto& [x, y, z, k] = a4;
    wall->setMatrixAt(int(i), place.makeTranslation(x, y, z));
    wall->setColorAt(int(i), shade(int(k ? 0xc9302a : 0xe9e9e4)));
  });
  wall->frustumCulled = false;
  scene.add(wall);

  // Grandstands with people in them, along the start straight and at the hairpin.
  std::vector<std::array<double, 4>> fans;
  auto stand = [&](double s, double side, double rows, double wide) {
    const auto p = at(s);
    const auto n = normalAt(s);
    const double off = side * (VERGE + 4);
    const auto g = group(p.x + n.x * off, p.z + n.z * off, "tall");
    const double face = p.yaw + (side > 0 ? 0 : PI); // local +x leads away from the track
    const P ax{n.x * side, n.z * side};
    const P al{-std::sin(p.yaw), -std::cos(p.yaw)};
    const auto box = [&](double color, double out, double y, double along, double w, double h, double l, const T::Mat& m = {}, const T::Geometry& geo = {}) {
      g.box(color, ax.x * out + al.x * along, y, ax.z * out + al.z * along, w, h, l, m, geo, face);
    };
    for (double r = 0; r < rows; r++) {
      box(util::mod(r, 2) ? 0xa9aeb0 : 0xb7bcbe, r * 0.95, 0.5 + r * 0.24, 0, 0.98, 1 + r * 0.48, wide);
      box(world->paint, r * 0.95 + 0.15, 1.12 + r * 0.48, 0, 0.42, 0.12, wide - 1);
      for (double k = 0; k < (wide - 2) / 0.62; k++) {
        const double h = util::mod(std::abs(std::sin(k * 12.9898 + r * 78.233 + s) * 43758.5453), 1);
        if (h > 0.74) continue;
        const double along = -wide / 2 + 1.2 + k * 0.62;
        fans.push_back({g.root->position.x + ax.x * (r * 0.95 + 0.16) + al.x * along, 1.18 + r * 0.48, g.root->position.z + ax.z * (r * 0.95 + 0.16) + al.z * along, h});
      }
    }
    const double back = rows * 0.95 + 0.3, high = rows * 0.48 + 4.4;
    box(0x4f585d, back, high / 2, 0, 0.5, high, wide);
    box(0xeef0f0, back / 2 - 0.4, high, 0, back + 3, 0.3, wide + 2);
    box(world->paint, -1.9, high - 0.1, 0, 0.3, 0.7, wide + 2);
    for (double k = -2; k <= 2; k++) box(0xdfe3e4, 0.4, high / 2, (k * (wide - 2)) / 4, 0.22, high, 0.22, {}, round);
    for (double k = -2; k <= 2; k++) box(0xfff3da, back / 2, high - 0.2, (k * (wide - 4)) / 4, 3, 0.1, 0.5, bulb);
    box(0xe8ebec, -0.75, 0.62, 0, 0.12, 1.2, wide);
    solid(g.root->position.x + ax.x * (back / 2), g.root->position.z + ax.z * (back / 2), std::abs(ax.x) * (back + 2) + std::abs(al.x) * wide,
          std::abs(ax.z) * (back + 2) + std::abs(al.z) * wide);
    g.finish();
  };
  const double infield = util::sign(normalAt(START).z) ? util::sign(normalAt(START).z) : 1;
  stand(START - 20, infield, 12, 62);
  stand(START + 52, infield, 12, 62);
  stand(circuit.nearest(729, SOUTH + 230)->s, -util::sign(bend(circuit.nearest(729, SOUTH + 230)->s)) * -1, 9, 40);
  stand(circuit.nearest(470, SOUTH + 484)->s, util::sign(bend(circuit.nearest(530, SOUTH + 450)->s)), 9, 50);
  const auto bob = [&](const T::Mat& m) {
    m->onBeforeCompile = [=](T::Shader& shader) {
      shader.uniforms["clock"] = clock;
      shader.vertexShader =
          "uniform float clock;\n" +
          T::replaced(shader.vertexShader, "#include <begin_vertex>",
                      "#include <begin_vertex>\n float mood=fract(float(gl_InstanceID)*.618);transformed.y+=.07*max(0.,sin(clock*(2.5+mood*2.)+mood*40.))*step(.55,mood);");
    };
    return m;
  };
  auto bodies = T::InstancedMesh(T::CapsuleGeometry(0.2, 0.42, 3, 8).translate(0, 0.42, 0), bob(T::MeshStandardMaterial({.roughness = 0.9})), int(fans.size()));
  auto heads = T::InstancedMesh(T::SphereGeometry(0.125, 10, 8).scale(0.9, 1.15, 1).translate(0, 0.96, 0), bob(T::MeshStandardMaterial({.roughness = 0.75})), int(fans.size()));
  auto hair = T::InstancedMesh(T::SphereGeometry(0.137, 10, 6, 0, PI * 2, 0, 1.45).scale(0.95, 1.15, 1.04).translate(0, 0.98, 0), bob(T::MeshStandardMaterial({.roughness = 0.9})),
                               int(fans.size()));
  const std::vector<double> shirts{0xc7342b, 0xf1efe8, 0x1f4d78, 0xe0a62f, 0x2f6a4a, 0x2b2f33, 0x8a5a9c, 0xd97b52, 0x7fa3b8};
  const std::vector<double> skins{0xe8bd9a, 0xc68c62, 0x8a5a3c, 0x5d3a28, 0xf0cfb2};
  const std::vector<double> manes{0x1a1412, 0x3a2418, 0x6b4628, 0x9c7a4c, 0x2b2b2e, 0xc7342b};
  util::each(fans, [&](const auto& a5, double i) {
    const auto& [x, y, z, h] = a5;
    place.makeTranslation(x, y, z);
    for (const auto& m : {bodies, heads, hair}) m->setMatrixAt(int(i), place);
    bodies->setColorAt(int(i), shade(int(shirts[size_t(util::mod(std::floor(h * 997), double(shirts.size())))])));
    heads->setColorAt(int(i), shade(int(skins[size_t(util::mod(std::floor(h * 6733), double(skins.size())))])));
    hair->setColorAt(int(i), shade(int(manes[size_t(util::mod(std::floor(h * 3571), double(manes.size())))])));
  });
  for (const auto& m : {bodies, heads, hair}) {
    m->castShadow = m == bodies;
    scene.add(m);
  }

  // Hoardings, floodlights and trees, clear of the track everywhere.
  const auto& nodes = circuit.nodes;
  const auto free = [&](double x, double z, double r) {
    for (double i = 0; i < double(nodes.size()); i += 2)
      if (std::hypot(nodes[size_t(i)].x - x, nodes[size_t(i)].z - z) < r) return false;
    return !(std::abs(x - 360) < r - 3 && z < SOUTH + 134) && !(x > 360 && x < 460 && z < SOUTH + 112);
  };
  const char* const sponsors[][3] = {{"CROWN JEWELERS", "#0e1524", "#f2c14e"}, {"LEGENDS MOTORS", "#0d0f12", "#ffffff"}, {"NORTH BANK", "#192a41", "#ffffff"},
                                     {"RLN SPORT", "#b3211a", "#ffffff"},      {"STATION COFFEE", "#193c37", "#ffd697"}, {"PORT GOODS", "#e0912a", "#141414"}};
  for (double i = 0; i < 18; i++) {
    const double s = (i * length) / 18 + 14, side = util::mod(i, 2) ? 1 : -1;
    const auto p = at(s);
    const auto n = normalAt(s);
    const double x = p.x + n.x * side * (VERGE + 2.6), z = p.z + n.z * side * (VERGE + 2.6);
    if (!free(x, z, VERGE + 2) || (std::abs(s - START) < 100 && side == infield)) continue;
    const auto& [text, color, ink] = sponsors[size_t(util::mod(i, 6))];
    board(scene, text, x, 1.25, z, 11, 1.5, p.yaw - (side * PI) / 2, color, ink)->material()->side = T::DoubleSide;
  }
  for (double i = 0; i < 14; i++) {
    const double s = (i * length) / 14 + 30;
    const auto p = at(s);
    const auto n = normalAt(s);
    const double side = util::mod(i, 2) ? 1 : -1, x = p.x + n.x * side * 17.5, z = p.z + n.z * side * 17.5;
    if (!free(x, z, 15.5) || (std::abs(s - START) < 110 && side == infield)) continue;
    const auto g = group(x, z, "tall");
    g.box(0x8f999d, 0, 9, 0, 0.36, 18, 0.36, {}, round);
    g.box(0x596268, 0, 18.4, 0, 4.4, 2, 0.4, {}, {}, p.yaw - PI / 2);
    for (double k = -2; k <= 2; k++)
      for (double j : Each{-0.45, 0.45}) {
        const double c = std::cos(p.yaw - PI / 2), q = std::sin(p.yaw - PI / 2);
        g.box(0xfff6e2, c * k * 0.82 + q * -side * 0.24, 18.4 + j, -q * k * 0.82 + c * -side * 0.24, 0.66, 0.66, 0.12, bulb, {}, p.yaw - PI / 2);
      }
    g.finish();
  }
  // Posts behind the armco.
  std::vector<std::array<double, 2>> posts;
  for (double s = 0; s < length; s += 4)
    for (double side : Each{-1, 1}) {
      const auto p = at(s);
      const auto n = normalAt(s);
      const double x = p.x + n.x * side * (VERGE + 0.5), z = p.z + n.z * side * (VERGE + 0.5);
      if (!(std::abs(x - 360) < 10 && z < SOUTH + 126)) posts.push_back({x, z});
    }
  auto pegs = T::InstancedMesh(T::BoxGeometry(0.12, 1.05, 0.12), T::MeshStandardMaterial({.color = 0x7c858a, .roughness = 0.6}), int(posts.size()));
  util::each(posts, [&](const auto& a6, double i) {
    const auto& [x, z] = a6;
    pegs->setMatrixAt(int(i), place.makeTranslation(x, 0.5, z));
  });
  scene.add(pegs);
  double seed = 41;
  const auto random = [&]() { return (seed = util::mod(seed * 16807, 2147483647)) / 2147483647; };
  for (double gx = 80; gx < 790; gx += 90)
    for (double gz = SOUTH + 60; gz < SOUTH + 540; gz += 90) {
      const auto g = group(gx, gz);
      bool any = false;
      for (double k = 0; k < 7; k++) {
        const double u = (random() - 0.5) * 88, v = (random() - 0.5) * 88;
        if (!onEstate(gx + u, gz + v, 4) || !free(gx + u, gz + v, 27)) continue;
        any = true;
        if (k < 4)
          g.tree(u, v, -0.09);
        else
          g.bush(u, v, 1.6 + random() * 1.4);
      }
      if (any)
        g.finish();
      else
        scene.remove(g.root);
    }
  // Woods all round, so the circuit sits in a clearing.
  for (double k = 0; k < 26; k++) {
    const bool south = k < 15;
    const auto g = group(south ? 20 + k * 58 : util::mod(k, 2) ? 6 : 832, south ? SOUTH + 566 : SOUTH + 60 + (k - 15) * 46);
    for (double i = 0; i < 11; i++) {
      const double dice[] = {random(), random()};
      g.tree((dice[0] - 0.5) * (south ? 56 : 26) + (util::mod(k, 2) && !south ? 14 : 0), (dice[1] - 0.5) * (south ? 34 : 46), -0.09);
    }
    for (double i = 0; i < 4; i++) {
      const double u = (random() - 0.5) * 40, v = south ? -20 + random() * 5 : (random() - 0.5) * 46;
      g.bush(u, v, 2 + random() * 1.6);
    }
    g.finish();
  }

  return {[=](double state) {
    const bool go = state == GO;
    util::each(lamps, [&](const T::Object3D& m, double i) {
      m->material()->color = T::Color(go ? 0x2bff6a : i < state ? 0xff1f12 : 0x220503).multiplyScalar(go || i < state ? 2.4 : 1);
    });
  }};
}
