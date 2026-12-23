// Port of rig.js.
#include "rig.hpp"

// Builds the body of any car in models.js that has a `spec`. Everything that
// does not move is merged, so a car is about a dozen draws.
Rig body(const Model& model) {
  const CarSpec& spec = model.spec;
  const Look& look = model.look;
  Rig rig;
  auto root = T::Group();
  const auto front = spec.rows[0][0];
  const auto rear = spec.rows.back()[0];
  const Curve width(spec.rows, 1);
  const Curve shoulder(spec.rows, 2);
  const Curve deck(spec.rows, 3);
  const Curve sillOf(spec.cabin, 1);
  const Curve roofOf(spec.cabin, 2);
  auto paint = T::MeshPhysicalMaterial({.color = model.colors[0].color, .metalness = 0.32, .roughness = 0.3, .clearcoat = 1, .clearcoatRoughness = 0.05, .side = T::DoubleSide});
  auto rubber = T::MeshStandardMaterial({.color = 0x17191a, .roughness = 0.91, .side = T::DoubleSide});
  auto dark = T::MeshStandardMaterial({.color = 0x15161a, .metalness = 0.5, .roughness = 0.4, .side = T::DoubleSide});
  auto glass = T::MeshPhysicalMaterial({.color = 0x05070b, .metalness = 0.4, .roughness = 0.08, .clearcoat = 1, .clearcoatRoughness = 0.04, .side = T::DoubleSide});
  auto silver = T::MeshStandardMaterial({.color = 0xc3c8cb, .metalness = 0.9, .roughness = 0.2, .side = T::DoubleSide});
  auto alloy = T::MeshStandardMaterial({.color = look.rim, .metalness = look.rim == 0xf1f3f3 ? 0.1 : 0.85, .roughness = 0.28});
  auto stripe = T::MeshStandardMaterial({.color = look.stripe ? look.stripe : 0xffffff, .roughness = 0.35, .side = T::DoubleSide});
  auto light = T::MeshBasicMaterial({.color = 0xff283b});
  auto yellow = T::MeshStandardMaterial({.color = 0xffc400, .roughness = 0.4});
  std::vector<std::pair<T::Mat, std::vector<T::Geometry>>> sets;
  const auto put = [&](const T::Mat& material, const auto&... parts) {
    auto* set = util::find(sets, [&](auto& s) { return s.first == material; });
    if (!set) set = &sets.emplace_back(material, std::vector<T::Geometry>());
    (set->second.push_back(parts), ...);
  };
  const auto cabin = greenhouse(spec, 2);
  const auto add = [&](const T::Geometry& g, const auto& m) {
    auto o = T::Mesh(g, m);
    root->add(o);
    return o;
  };
  add(lower(spec, 2), paint);
  add(cabin.panels, paint);
  add(cabin.glass, glass);
  for (auto& g : liners(spec, width(spec.arches[1]) - 0.28)) put(rubber, g);

  const auto z0 = spec.cabin[0][0];
  const double mid = (spec.arches[0] + spec.arches[1]) / 2, gap = spec.arches[1] - spec.arches[0] - 2 * spec.radius - 0.06;
  // Where the side of the car is at a height, for parts that sit on it.
  const auto side = [&](double z, double y) {
    const double u = (y - spec.floor) / (shoulder(z) - spec.floor);
    return width(z) * (1 - 0.085 * std::pow(1 - util::least(1, u / 0.62), 2) - 0.055 * std::pow(util::most(0, (u - 0.62) / 0.38), 2));
  };
  put(dark, boxAt(width(0) * 1.7, 0.03, 3.1, 0, spec.floor + 0.01, 0));
  for (double s : Each{-1, 1}) {
    put(dark, boxAt(0.06, 0.09, gap, s * (side(mid, spec.floor + 0.05) - 0.005), spec.floor + 0.04, mid));
    // Doors: two shut lines and a flush handle.
    const double a = z0 + 0.36, b = util::least(a + 1.12, spec.arches[1] - spec.radius + 0.12);
    for (double z : Each{a, b}) {
      const double low = spec.floor + 0.12, high = shoulder(z) - 0.03;
      const auto g = T::PlaneGeometry(0.012, high - low, 1, 8).rotateY((s * PI) / 2);
      for (int i = 0; i < g.count(); i++) {
        const auto p = g.at(i);
        const double y = low + p.y + (high - low) / 2;
        g.setAt(i, s * (side(z, y) + 0.003), y, z + p.z);
      }
      g.computeVertexNormals();
      put(dark, g);
    }
    const double hy = shoulder(b) - 0.13;
    put(look.chrome ? silver : dark, boxAt(0.022, 0.03, 0.17, s * (side(b - 0.16, hy) + 0.004), hy, b - 0.16));
    // Mirrors: on the wings of the classic, on the doors of the rest.
    const double mz = z0 + 0.46, my = sillOf(mz) + 0.06 + (look.rack ? 0.08 : 0);
    if (look.chrome) {
      const auto y = deckAt(spec, 0.7, -1);
      put(silver, boxAt(0.02, 0.1, 0.02, s * (width(-1) - 0.14), y + 0.04, -1), tube(0.055, 0.05, s * (width(-1) - 0.14), y + 0.12, -1, 20, 'z'));
    } else {
      put(dark, boxAt(0.16, 0.03, 0.05, s * (width(mz) - 0.02), my - 0.03, mz));
      put(paint, T::SphereGeometry(1, 16, 10).scale(look.rack ? 0.11 : 0.125, look.rack ? 0.12 : 0.066, 0.075).translate(s * (width(mz) + 0.1), my + 0.02, mz));
      put(glass, boxAt(0.17, look.rack ? 0.16 : 0.085, 0.006, s * (width(mz) + 0.1), my + 0.02, mz + 0.072));
    }
    if (look.flares)
      for (const auto& arch : spec.arches) put(dark, T::TorusGeometry(spec.radius + 0.015, 0.034, 8, 30, PI).rotateY(PI / 2).translate(s * (width(arch) - 0.015), spec.hub, arch));
  }

  // ---- Nose -----------------------------------------------------------------
  const auto noseY = deck(front);
  const auto noseW = width(front);
  auto& beams = rig.beams;
  // A strip laid on the bonnet between two edges that run across the car.
  const auto inlay = [&](double s, double from, double to, const std::function<double(double)>& edge, double depth, double lift) {
    std::vector<double> pts;
    std::vector<unsigned> idx;
    for (double i = 0; i <= 14; i++) {
      const double t = i / 14, x = from + (to - from) * t;
      const auto z0 = edge(t);
      for (double z : Each{z0, z0 + depth * (0.55 + 0.8 * t * (1.3 - t))}) pts.push_back(s * x), pts.push_back(deckAt(spec, x, z) + lift), pts.push_back(z);
      if (const unsigned k = unsigned(i))
        idx.push_back(2 * k - 2), idx.push_back(2 * k - 1), idx.push_back(2 * k), idx.push_back(2 * k), idx.push_back(2 * k - 1), idx.push_back(2 * k + 1);
    }
    auto g = T::BufferGeometry(pts, idx).computeVertexNormals();
    return g;
  };
  for (double s : Each{-1, 1}) {
    auto lit = T::MeshBasicMaterial({.color = T::Color(2.6, 2.5, 2.3), .side = T::DoubleSide});
    beams.push_back(lit);
    if (look.lamps == "blade") {
      const double limit = width(front + 0.12) - 0.06;
      put(dark, inlay(s, limit - 0.5, limit, [&](double t) { return front + 0.085 + 0.3 * t * t; }, 0.13, 0.004));
      put(lit, inlay(s, limit - 0.47, limit - 0.02, [&](double t) { return front + 0.115 + 0.3 * t * t; }, 0.032, 0.008));
    } else if (look.lamps == "wide") {
      const double y = noseY + 0.05;
      put(dark, boxAt(0.46, 0.17, 0.12, 0, 0, 0).rotateY(-s * 0.34).translate(s * (noseW - 0.16), y, front + 0.1));
      put(lit, boxAt(0.17, 0.11, 0.02, 0, 0, 0).rotateY(-s * 0.34).translate(s * (noseW - 0.25), y, front + 0.005),
          boxAt(0.15, 0.11, 0.02, 0, 0, 0).rotateY(-s * 0.34).translate(s * (noseW - 0.04), y, front + 0.078));
    } else {
      for (double x : look.lamps == "quad" ? std::vector<double>{noseW - 0.15, noseW - 0.4} : std::vector<double>{look.small ? 0.47 : noseW - 0.2}) {
        const double r = look.lamps == "quad" ? 0.095
                         : look.small         ? 0.11
                                              : 0.125,
                     z = look.small ? front + 0.24 : front + 0.01,
                     y = look.small             ? 0.71
                         : look.lamps == "quad" ? noseY - 0.02
                                                : noseY - 0.13;
        put(look.small ? paint : dark, tube(r + 0.025, look.small ? 0.34 : 0.08, s * x, y, z + (look.small ? 0.17 : 0.01), 28, 'z'));
        put(silver, T::TorusGeometry(r + 0.008, 0.013, 8, 28).translate(s * x, y, z - 0.035));
        put(lit, T::SphereGeometry(r, 20, 12).scale(1, 1, 0.3).translate(s * x, y, z - 0.03));
      }
    }
  }
  if (look.grille == "slats") {
    put(dark, boxAt(0.98, 0.3, 0.05, 0, noseY - 0.13, front - 0.015));
    for (double i = 0; i < 7; i++) put(alloy, boxAt(0.035, 0.27, 0.04, -0.42 + i * 0.14, noseY - 0.13, front - 0.035));
  } else if (look.grille == "oval") {
    put(dark, T::SphereGeometry(1, 24, 14).scale(0.27, 0.115, 0.06).translate(0, 0.5, front - 0.002));
    put(silver, T::TorusGeometry(1, 0.07, 8, 36).scale(0.27, 0.115, 0.14).translate(0, 0.5, front - 0.03));
    for (double i = -4; i <= 4; i++) put(silver, boxAt(0.008, 0.19 * std::sqrt(1 - std::pow(i / 5, 2)), 0.02, i * 0.05, 0.5, front - 0.055));
  } else if (look.grille.size()) {
    const double wide = look.grille == "wide" ? noseW * 1.06 : noseW * 0.86, y = noseY - (look.grille == "wide" ? 0.02 : 0);
    put(dark, boxAt(wide, 0.13, 0.05, 0, y, front - 0.012));
    for (double i = 0; i < 3; i++) put(silver, boxAt(wide * 0.96, 0.008, 0.02, 0, y - 0.045 + i * 0.04, front - 0.036));
  }
  if (look.chrome) {
    for (const auto& [z, way] : std::vector{std::array<double, 2>{front - 0.04, 1}, std::array<double, 2>{rear + 0.04, -1}}) {
      put(silver, tube(0.045, 1.02, 0, 0.36, z, 16));
      for (double s : Each{-1, 1})
        put(silver, tube(0.045, 0.34, 0, 0, 0, 14).rotateY(-s * way * 0.8).translate(s * 0.61, 0.36, z + way * 0.11), boxAt(0.05, 0.18, 0.06, s * 0.26, 0.37, z - way * 0.02));
    }
  } else {
    put(dark, boxAt(noseW * 1.5, 0.15, 0.06, 0, spec.floor + 0.16, front - 0.008), boxAt(noseW * 1.9, 0.035, 0.34, 0, spec.floor, front + 0.14));
    put(dark, boxAt(width(rear) * 1.72, 0.17, 0.07, 0, spec.floor + 0.15, rear + 0.002));
    for (double i = 0; i < 5; i++) put(dark, boxAt(0.025, 0.13, 0.16, -0.4 + i * 0.2, spec.floor + 0.05, rear - 0.03));
  }
  if (look.splitter) {
    put(dark, boxAt(2.02, 0.03, 0.42, 0, 0.105, front + 0.06));
    for (double s : Each{-1, 1}) {
      put(dark, boxAt(0.02, 0.2, 0.32, s * 1.01, 0.2, front + 0.12));
      for (double y : Each{0.3, 0.42}) put(dark, boxAt(0.2, 0.012, 0.16, 0, 0, 0).rotateZ(s * 0.25).translate(s * (width(front + 0.2) + 0.02), y, front + 0.24));
    }
  }
  if (look.bull) {
    for (double s : Each{-1, 1}) put(dark, boxAt(0.06, 0.62, 0.06, s * 0.42, 0.72, front - 0.14), boxAt(0.06, 0.06, 0.3, s * 0.42, 0.5, front - 0.02));
    put(dark, tube(0.035, 0.9, 0, 1.0, front - 0.14, 12), tube(0.035, 0.9, 0, 0.76, front - 0.14, 12));
    put(dark, boxAt(1.86, 0.2, 0.18, 0, 0.5, front - 0.05), boxAt(1.86, 0.18, 0.16, 0, 0.5, rear + 0.06));
    // Snorkel up the windscreen pillar.
    put(dark, boxAt(0.07, 0.07, 0.4, 0.985, 1.09, -1.1), boxAt(0.07, 0.94, 0.08, 0.985, 1.53, -0.84, 0.1), boxAt(0.1, 0.13, 0.14, 0.985, 2.02, -0.8));
  }

  // ---- Bonnet, roof and tail --------------------------------------------------
  const auto ribbon = [&](double x, double w, double from, double to, const std::function<double(double, double)>& at) {
    std::vector<double> pts;
    std::vector<unsigned> idx;
    const double n = 26;
    for (double i = 0; i <= n; i++) {
      const double z = from + ((to - from) * i) / n;
      for (double u : Each{x - w / 2, x + w / 2}) pts.push_back(u), pts.push_back(at(u, z)), pts.push_back(z);
      if (const unsigned k = unsigned(i))
        idx.push_back(2 * k - 2), idx.push_back(2 * k), idx.push_back(2 * k - 1), idx.push_back(2 * k), idx.push_back(2 * k + 1), idx.push_back(2 * k - 1);
    }
    auto g = T::BufferGeometry(pts, idx).computeVertexNormals();
    return g;
  };
  const auto bonnetY = [&](double x, double z) { return deckAt(spec, x, z) + 0.006; };
  if (look.stripe) {
    const bool twin = look.lamps == "quad";
    for (double x : twin ? std::vector<double>{-0.17, 0.17} : std::vector<double>{0.42}) {
      const double w = twin ? 0.2 : 0.16;
      put(stripe, ribbon(x, w, front + 0.02, z0 + 0.02, bonnetY));
      put(stripe, ribbon(x, w, spec.roof[0] + 0.02, spec.roof[1] - 0.02, [&](double u, double z) { return roofOf(z) + 0.022 - 0.05 * u * u; }));
      if (twin) put(stripe, ribbon(x, w, spec.cabin.back()[0], rear - 0.02, bonnetY));
    }
    for (double s : twin ? std::vector<double>{} : std::vector<double>{-1, 1}) put(stripe, boxAt(0.006, 0.09, gap * 0.95, s * (side(mid, 0.4) + 0.004), 0.4, mid));
  }
  if (look.scoop) put(dark, boxAt(0.42, 0.05, 0.16, 0, deck(-1.5) + 0.02, -1.5));
  if (look.hood) {
    put(paint, boxAt(0.56, 0.1, 0.72, 0, deck(-1.45) + 0.03, -1.42, 0.05));
    put(dark, boxAt(0.48, 0.075, 0.02, 0, deck(-1.78) + 0.045, -1.785));
  }
  if (look.lip) put(dark, boxAt(1.5, 0.022, 0.12, 0, deck(rear - 0.1) + 0.012, rear - 0.05, -0.12));
  // One sheet of glass from the windscreen to the tail.
  if (look.glassRoof) put(glass, ribbon(0, 0.86, spec.roof[0] + 0.04, spec.roof[1] - 0.04, [&](double x, double z) { return roofOf(z) + 0.02 - 0.05 * x * x; }));
  if (look.spoiler == "roof") {
    const double y = roofOf(1.55) + 0.02;
    put(paint, boxAt(1.2, 0.035, 0.34, 0, y, 1.74, 0.1));
    for (double s : Each{-1, 1}) put(dark, boxAt(0.03, 0.09, 0.3, s * 0.6, y - 0.03, 1.74));
  } else if (look.spoiler == "duck")
    put(paint, boxAt(1.72, 0.07, 0.24, 0, deck(2.1) + 0.04, 2.12, -0.22));
  else if (look.spoiler == "wing") {
    put(dark, boxAt(2.0, 0.03, 0.36, 0, 1.2, 2.2, -0.14), boxAt(2.0, 0.025, 0.14, 0, 1.27, 2.36, -0.45));
    for (double s : Each{-1, 1}) put(dark, boxAt(0.02, 0.26, 0.52, s, 1.19, 2.22), boxAt(0.03, 0.42, 0.16, s * 0.42, 1.0, 2.12));
  }
  if (look.fin) {
    const std::vector<T::Vector2> fin{{-0.35, 1.06}, {-2.14, 1.16}, {-2.2, 0.8}, {-1.2, 0.84}};
    put(paint, T::ExtrudeGeometry(fin, 0.02).rotateY(PI / 2).translate(-0.01, 0, 0));
    // A snorkel above the windscreen and slats over the engine.
    put(dark, boxAt(0.26, 0.11, 0.36, 0, 1.17, 0.28, 0.05));
    for (double i = 0; i < 5; i++)
      for (double s : Each{-1, 1}) put(dark, boxAt(0.26, 0.012, 0.1, s * 0.56, deckAt(spec, 0.56, 0.95 + i * 0.15) + 0.012, 0.95 + i * 0.15));
  }
  if (look.rack) {
    for (double s : Each{-1, 1}) put(dark, boxAt(0.04, 0.05, 2.3, s * 0.68, 2.0, 0.7), boxAt(0.04, 0.12, 0.05, s * 0.68, 1.94, -0.3), boxAt(0.04, 0.12, 0.05, s * 0.68, 1.94, 1.7));
    for (double i = 0; i < 8; i++) put(dark, boxAt(1.36, 0.025, 0.06, 0, 2.0, -0.4 + i * 0.31));
    put(dark, boxAt(1.1, 0.08, 0.06, 0, 2.06, -0.5));
    for (double i = 0; i < 4; i++) put(stripe, boxAt(0.2, 0.055, 0.02, -0.39 + i * 0.26, 2.06, -0.536));
  }
  if (look.band) {
    auto belt = T::MeshStandardMaterial({.color = look.band, .roughness = 0.4});
    for (double s : Each{-1, 1}) put(belt, boxAt(0.008, 0.14, gap * 0.98, s * (side(mid, 0.62) + 0.004), 0.62, mid));
  }
  if (look.sign.size()) {
    Canvas ink(int(256), int(80));

    ink.fillStyle = "#ffb52e";
    ink.fillRect(0, 0, 256, 80);
    ink.fillStyle = "#15100a";
    ink.font = "900 62px Arial";
    ink.textAlign = "center";
    ink.fillText(look.sign, 128, 62);
    auto print = T::CanvasTexture(ink);

    auto lit = T::MeshBasicMaterial({.map = print});
    lit->color.setScalar(1.7);
    const double y = roofOf(0.2) + 0.13;
    put(dark, boxAt(0.62, 0.04, 0.2, 0, y - 0.1, 0.2));
    const auto board = add(T::BoxGeometry(0.56, 0.18, 0.15), std::vector<T::Mat>{dark, dark, dark, dark, lit, lit});
    board->position.set(0, y, 0.2);
  }
  if (look.spare) {
    put(rubber, tube(0.4, 0.24, 0, 1.06, rear + 0.13, 30, 'z'));
    put(alloy, tube(0.23, 0.26, 0, 1.06, rear + 0.135, 24, 'z'));
  }
  const double tailY = shoulder(rear) - 0.1;
  const auto tw = width(rear);
  if (look.tail == "bar") {
    put(dark, boxAt(tw * 1.86, 0.13, 0.03, 0, tailY, rear + 0.006));
    put(light, boxAt(tw * 1.76, 0.026, 0.02, 0, tailY + 0.02, rear + 0.024));
    for (double s : Each{-1, 1}) put(light, boxAt(0.2, 0.075, 0.02, s * (tw - 0.16), tailY, rear + 0.022));
  } else if (look.tail == "blocks") {
    put(dark, boxAt(tw * 1.84, 0.17, 0.03, 0, tailY, rear + 0.006));
    for (double s : Each{-1, 1})
      for (double i = 0; i < 3; i++) put(light, boxAt(0.105, 0.12, 0.02, s * (tw - 0.12 - i * 0.135), tailY, rear + 0.022));
  } else if (look.tail == "stack") {
    for (double s : Each{-1, 1}) {
      put(dark, boxAt(0.16, 0.36, 0.04, s * (tw - 0.11), 0.86, rear + 0.01));
      put(light, boxAt(0.11, 0.1, 0.02, s * (tw - 0.11), 0.97, rear + 0.034), boxAt(0.11, 0.1, 0.02, s * (tw - 0.11), 0.76, rear + 0.034));
    }
  } else
    for (double s : Each{-1, 1}) {
      put(silver, T::TorusGeometry(0.058, 0.01, 8, 20).translate(s * 0.42, 0.6, rear - 0.03));
      put(light, T::SphereGeometry(0.055, 16, 10).scale(1, 1, 0.5).translate(s * 0.42, 0.6, rear - 0.03));
    }
  for (const auto& x : look.pipes) {
    put(silver, tube(0.052, 0.2, x, spec.floor + 0.12, rear + 0.02, 20, 'z'));
    put(dark, tube(0.041, 0.21, x, spec.floor + 0.12, rear + 0.022, 18, 'z'));
  }
  // Number plate.

  Canvas pen(int(256), int(60));

  pen.fillStyle = "#ffd21f";
  pen.fillRect(0, 0, 256, 60);
  pen.fillStyle = "#111";
  pen.font = "900 46px Arial";
  pen.textAlign = "center";
  pen.fillText("RL26 " + util::upper(model.id.substr(0, 3)), 128, 47, 236);
  auto map = T::CanvasTexture(pen);

  const auto back = add(T::PlaneGeometry(0.5, 0.115), T::MeshStandardMaterial({.map = map, .roughness = 0.5}));
  back->position.set(look.spare ? -0.5 : 0, look.chrome ? 0.5 : look.spare ? 0.66 : util::most(spec.floor + 0.3, tailY - 0.2), rear + (look.chrome ? 0.01 : 0.045));

  for (const auto& [material, list] : sets) add(merge(list), material);

  // ---- Wheels -----------------------------------------------------------------
  const double r = look.wheel[0], w = look.wheel[1];
  const Wheel tyre = wheel(r, w, int(look.wheel[2]));
  for (double s : Each{-1, 1})
    for (double z : spec.arches) {
      auto assembly = T::Group();
      assembly->position.set(s * (width(z) - w / 2 - 0.02), r, z);
      assembly->add(T::Mesh(tyre.tire, rubber));
      assembly->add(T::Mesh(tyre.rim, alloy));
      assembly->add(T::Mesh(tyre.disc, look.closed ? alloy : dark));
      root->add(assembly);
      rig.wheels.push_back(assembly);
      if (!look.chrome) {
        auto caliper = add(T::BoxGeometry(0.06, 0.15, 0.1), yellow);
        caliper->position.set(assembly->position.x + s * (w / 2 - 0.07), r + 0.07, z + 0.15);
        caliper->rotation.x = -0.5;
      }
    }
  rig.root = root;
  rig.paint = paint;
  rig.light = light;
  rig.radius = r;
  for (auto& row : spec.rows) rig.top = std::max({rig.top, row[2] + 0.06, row[3] + 0.06});
  rig.tail = {tw - 0.16, look.tail == "stack" ? 0.86 : look.tail == "round" ? 0.6 : tailY, rear + 0.07};
  for (double x : look.pipes) rig.jets.push_back({x, spec.floor + 0.12, rear + 0.15});
  rig.signals = {{std::max(0.36, noseW - 0.07), look.chrome ? 0.56 : noseY - 0.16, front}, {std::max(0.3, tw - 0.07), look.tail == "stack" ? 0.64 : tailY - 0.13, rear + 0.01}};
  return rig;
}
// The dark patch under a car.
T::Object3D shade(double w, double l) {
  auto o =
      T::Mesh(T::PlaneGeometry(w, l),
              T::ShaderMaterial(
                  "varying vec2 v;void main(){v=uv;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}",
                  "varying vec2 v;void main(){vec2 q=abs(v-.5);gl_FragColor=vec4(.013,.014,.016,.95*(1.-smoothstep(.3,.5,length(pow(q,vec2(4.)))>0.?pow(dot(q*q,q*q),.25):0.)));}",
                  {}, {.transparent = true, .depthWrite = false}));
  o->position.y = 0.025;
  o->rotation.x = -PI / 2;
  return o;
}
