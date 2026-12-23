// Port of venues.js.
#include "venues.hpp"
#include "car.hpp"

// The buildings that are more than a shop: the dealership, the Crown Court
// and the news station. Each takes a whole block and faces its avenue.
// `o` is the way out of the front door along x, -1 or 1.
Civic civic(T::Scene& scene, const Grouper& group, const T::Geometry& round) {
  struct Stand {
    std::string id;
    int i;
    double x, z, y, yaw;
  };
  const T::Mat stone = stock.stone;
  Civic out;
  auto& doors = out.doors;
  auto& solid = out.solid;
  std::vector<Stand> stands; // cars on show outside
  auto pane = T::MeshStandardMaterial({.color = 0xa9cfdb, .metalness = 0.55, .roughness = 0.06, .opacity = 0.3, .transparent = true, .depthWrite = false});
  auto tiles = T::MeshStandardMaterial({.roughness = 0.35});
  const auto prism = T::CylinderGeometry(0.5, 0.5, 1, 3).rotateY(PI / 2).rotateZ(PI / 2); // a pediment, pointing up
  auto dome = T::SphereGeometry(0.5, 32, 16, 0, PI * 2, 0, PI / 2);
  auto screen = T::MeshBasicMaterial({.color = 0xffffff});

  for (const auto& [style, name, x, z, o, also] : venues) {
    const auto g = group(x, z);
    const auto root = g.root;
    const auto bulb = g.bulb;
    const auto sheet = [&](double w, double h, double u, double y, double v, double turn) {
      auto m = T::Mesh(T::PlaneGeometry(w, h), pane);
      m->position.set(u, y, v);
      m->rotation.y = turn;
      m->detail = true;
      root->add(m);
    };
    const auto sign = [&](const std::string& text, double y, double u, double w, double h, const std::string& color, const std::string& ink, double v = 0) {
      return board(scene, text, x + o * u, y, z + v, w, h, (o * PI) / 2, color, ink);
    };
    const auto block = [&](double u, double v, double w, double l) { return solid.push_back({.x = x + u, .z = z + v, .w = w / 2 + 0.35, .l = l / 2 + 0.35}); };
    double front = 0;
    if (style == DEALER) {
      front = 27;
      // A glass hall, 40 m wide, with a forecourt of cars in front of it.
      g.box(0xaeb5b9, o * 9, 0.13, 0, 36, 0.06, 42, tiles);
      g.box(0x3a4047, o * 36, 0.115, 0, 17.6, 0.04, 60);
      g.box(0xf2f4f5, o * 7, 6.5, 0, 46, 0.7, 46);
      g.box(0x15181b, o * 7, 6.08, 0, 46.3, 0.14, 46.3);
      g.box(0xfff4df, o * 8, 5.98, 0, 30, 0.06, 36, bulb);
      g.box(0xeceff0, -o * 11, 3.1, 0, 4, 6, 42);
      for (double s : Each{-1, 1}) g.box(0xe4e8ea, -o * 1, 3.1, s * 20.6, 22, 6, 0.6);
      for (double v = -20; v <= 20; v += 5)
        if (std::abs(v) > 2) g.box(0x2d3338, o * front, 3.1, v, 0.16, 6, 0.16);
      for (double s : Each{-1, 1}) {
        g.box(0x2d3338, o * front, 2.7, s * 1.7, 0.22, 5.2, 0.22);
        g.box(0xc9cfd2, o * (front + 0.16), 1.25, s * 0.16, 0.07, 1.1, 0.06);
        sheet(18.6, 6, o * front, 3.1, s * 11.2, (o * PI) / 2);
        sheet(17, 6, o * 18.5, 3.1, s * 20.4, s > 0 ? 0 : PI);
      }
      sheet(3.4, 5.2, o * front, 2.7, 0, (o * PI) / 2);
      g.box(0x2d3338, o * front, 5.35, 0, 0.24, 0.16, 3.6);
      sign("LEGENDS   MOTORS", 7.9, 29.4, 24, 2.1, "#0d0f12", "#cdf23c");
      g.box(0x1a1d20, o * 29.2, 7.9, 0, 0.3, 2.3, 24.4);
      // Flags and low walls along the pavement.
      for (double v : Each{-30, -22, 22, 30}) {
        g.box(0xd7dcde, o * 45, 3.6, v, 0.12, 7.2, 0.12);
        g.box(std::abs(v) > 25 ? 0xcdf23c : 0xff5a00, o * 45, 5.7, v + 0.62, 0.05, 2.6, 1.1);
      }
      for (double s : Each{-1, 1}) {
        g.box(0xb9b3a6, o * 45.6, 0.4, s * 17, 0.5, 0.55, 20);
        for (double k = 0; k < 4; k++) g.tree(-o * 34, s * (8 + k * 10));
      }
      block(o * 6, 0, 42, 41.5);
      // Four outside, three behind the glass.
      const Words show{"apex", "brute", "fenland", "pike", "bramley", "vantor", "legend"};
      util::each(show, [&](const char* id, double i) {
        const bool outside = i < 4;
        const double u = o * (outside ? 37.5 : 21.5);
        const double v = util::one<double>({-8.5, 9, 16.5, -16, -13, 7.5, 14.5}, i);
        if (outside) block(u, v, 5.6, 4.6);
        stands.push_back({.id = id, .i = int(i), .x = x + u, .z = z + v, .y = outside ? 0.14 : 0.2, .yaw = (o * -PI) / 2 + (outside ? 0.5 : 0.35) * (v > 0 ? -1 : 1)});
        if (!outside) g.box(0xc7ccd0, u, 0.17, v, 5.4, 0.08, 5.4, stone, round);
      });
    } else if (style == COURT) {
      front = 21;
      const double pale = 0xe2d9c4, shade = 0xcabfa6;
      // Steps, a portico of eight columns and a dome.
      for (double i = 0; i < 7; i++) g.box(util::mod(i, 2) ? 0xd2c8b2 : 0xdcd3be, o * (27.5 - i * 0.85), 0.1 + i * 0.07, 0, 17 - i * 0.2, 0.14 + i * 0.1, 46 - i * 1.4);
      g.box(pale, -o * 4, 8, 0, 44, 16, 66);
      for (double y : Each{0.9, 8.3, 15.7}) g.box(shade, -o * 4, y, 0, 45, 0.7, 67);
      for (double s : Each{-1, 1})
        for (double k = 0; k < 3; k++)
          for (double y : Each{4.4, 11.9}) {
            const double v = s * (20.2 + k * 4.7);
            g.box(0xf0e9d8, o * 18.1, y, v, 0.3, 4.7, 2.5);
            g.box(0x1b2932, o * 18.2, y, v, 0.3, 4.1, 1.9);
            g.box(0xd9cfb8, o * 18.32, y, v, 0.16, 4.1, 0.09);
            g.box(0xd9cfb8, o * 18.32, y + 0.5, v, 0.16, 0.09, 1.9);
            g.box(0xf0e9d8, o * 18.5, y + 2.6, v, 0.8, 0.3, 3);
          }
      g.box(shade, o * 23.5, 12.9, 0, 11.5, 1.5, 36);
      g.box(pale, o * 23.5, 14.1, 0, 12.4, 0.9, 37.6);
      g.box(pale, o * 23.5, 15.55, 0, 12, 5.4, 41.6, stone, prism);
      for (double k = 0; k < 8; k++) {
        const double v = -15.4 + k * 4.4;
        g.box(0xeae2cf, o * 27.4, 6.6, v, 1.75, 11.4, 1.75, stone, round);
        g.box(0xd6ccb4, o * 27.4, 1.05, v, 2.3, 0.5, 2.3, stone, round);
        g.box(0xd6ccb4, o * 27.4, 12.05, v, 2.3, 0.45, 2.3);
      }
      g.box(pale, -o * 6, 18.6, 0, 20, 5, 20, stone, round);
      for (double a = 0; a < 16; a++) g.box(0xf0e9d8, -o * 6 + 10.2 * std::cos((a * PI) / 8), 18.6, 10.2 * std::sin((a * PI) / 8), 0.8, 4.6, 0.8, stone, round);
      g.box(0x4f7a6c, -o * 6, 21, 0, 21, 17, 21, stone, dome);
      g.box(0xe2b64e, -o * 6, 30.4, 0, 1.6, 2.4, 1.6, stone, round);
      // Blind Justice, in gold, on top.
      g.box(0xe2b64e, -o * 6, 33, 0, 0.7, 3.4, 0.7, stone, round);
      g.box(0xe2b64e, -o * 6, 33.9, 0, 0.16, 0.16, 3.4);
      for (double s : Each{-1, 1}) g.box(0xe2b64e, -o * 6, 33.2, s * 1.6, 0.7, 0.1, 0.7, stone, round);
      // The doors and the name above them.
      g.box(0x3a2417, o * 18.2, 4, 0, 0.5, 6.4, 4.4);
      g.box(0xf0e9d8, o * 18.15, 4.2, 0, 0.4, 7.2, 5.4);
      for (double s : Each{-1, 1}) {
        g.box(0x55341f, o * 18.5, 3.9, s * 1.08, 0.12, 5.8, 1.9);
        g.box(0xd9a441, o * 18.6, 3.4, s * 0.2, 0.14, 0.5, 0.1);
        g.box(0x23282c, o * 30.5, 2.4, s * 17.4, 0.22, 4.4, 0.22);
        g.box(0xffe7b8, o * 30.5, 4.9, s * 17.4, 0.7, 0.8, 0.7, bulb);
      }
      sign(T::replaced(util::upper(venueName(COURT)), " ", "   "), 12.92, 29.35, 17, 1.25, "#cabfa6", "#3b3428");
      block(-o * 4, 0, 44.5, 66.5);
      for (double k = 0; k < 8; k++) block(o * 27.4, -15.4 + k * 4.4, 1.5, 1.5);
      for (double s : Each{-1, 1})
        for (double k = 0; k < 3; k++) g.tree(o * 38, s * (28 + k * 7));
    } else if (style == APPLE) {
      front = 24;
      const double stoneFloor = 0xd9d6cf, oakTop = 0xc89d6d;
      // A stone forecourt with trees in square planters, then a glass hall
      // under a thin white roof with an oak ceiling.
      g.box(stoneFloor, o * 35, 0.13, 0, 22, 0.06, 64);
      g.box(0xcfc9bd, -o * 6, 0.14, 0, 60, 0.08, 52);
      g.box(0xf4f3ef, -o * 6, 12.4, 0, 61.5, 0.8, 53.5);
      g.box(0x9aa0a4, -o * 6, 11.95, 0, 61.6, 0.1, 53.6);
      for (double v = -25; v <= 25; v += 1.25) g.box(0xb48a58, -o * 6, 11.7, v, 59, 0.34, 0.5);
      g.box(0xe7e3da, -o * 36, 6.2, 0, 1, 12.4, 52);
      for (double s : Each{-1, 1}) {
        sheet(24.2, 11.9, o * front, 6, s * 14.1, (o * PI) / 2);
        sheet(60, 11.9, -o * 6, 6, s * 26, s > 0 ? 0 : PI);
        g.box(0x2c3034, o * front, 1.55, s * 2.1, 0.16, 3.1, 0.16);
      }
      sheet(4, 9, o * front, 7.5, 0, (o * PI) / 2);
      sheet(4, 3.1, o * (front - 0.3), 1.55, 0, (o * PI) / 2);
      for (double v = -26; v <= 26; v += 4.4) g.box(0xcfd4d7, o * front, 6, v, 0.12, 11.9, 0.12);
      for (double s : Each{-1, 1})
        for (double u = -36; u <= front; u += 5) g.box(0xcfd4d7, o * u, 6, s * 26, 0.12, 11.9, 0.12);
      // Long oak tables of laptops, and the big screen at the back.
      for (double v : Each{-17, -8.5, 0, 8.5, 17})
        for (double u : Each{10, -6}) {
          g.box(oakTop, o * u, 0.92, v, 11, 0.09, 1.7);
          for (double e : Each{-4.6, 4.6}) g.box(0x8a6a48, o * (u + e), 0.45, v, 0.12, 0.86, 1.4);
          for (double k = -2; k <= 2; k++) {
            g.box(0xd7dade, o * (u + k * 2), 0.98, v, 0.6, 0.03, 0.42);
            g.box(0x1b1d20, o * (u + k * 2), 1.17, v - 0.2, 0.58, 0.38, 0.03, bulb);
          }
          block(o * u, v, 11, 1.7);
        }
      g.box(0x121417, -o * 35.3, 6.2, 0, 0.3, 7.6, 30);
      g.box(0x7d93a8, -o * 35.1, 6.2, 0, 0.06, 7, 29.2, bulb);
      for (double s : Each{-1, 1}) g.tree(-o * 24, s * 20);
      // Stone sign at the kerb, the name in plain type over the door.
      g.box(0xe9e6df, o * 41.5, 1.3, -20, 1.1, 2.6, 6.4);
      sign("Apple Store", 1.6, 42.08, 5.4, 0.9, "#e9e6df", "#1d1d1f", -20);
      sign("Apple", 10.4, 24.25, 5, 1.2, "#f4f3ef", "#1d1d1f");
      for (double v : Each{-24, -12, 12, 24}) {
        g.box(0xbdb7ab, o * 36, 0.45, v, 2.6, 0.7, 2.6);
        g.box(0x4a3b2c, o * 36, 0.82, v, 2.2, 0.04, 2.2);
        g.tree(o * 36, v, 0.84);
        block(o * 36, v, 2.6, 2.6);
      }
      for (double s : Each{-1, 1})
        for (double k = 0; k < 6; k++) g.box(0xa59e92, o * (29 + k * 2.6), 0.42, s * 6.5, 1.6, 0.56, 0.5);
      block(-o * 6, 0, 60, 52);
    } else if (style == MICROSOFT) {
      front = 22;
      const double dark = 0x2b2f33, panel = 0x3a4046;
      const std::vector<int> fins{0xe8553e, 0x7fba3a, 0x2aa3e8, 0xf6b92b};
      // Two glass storeys, a dark block of offices set back above them with a
      // roof terrace in front, and a deep portal around the entrance.
      g.box(0xd4d7d9, o * 33, 0.13, 0, 22, 0.06, 64);
      g.box(0xbfc4c7, -o * 8, 0.14, 0, 60, 0.08, 50);
      g.box(0xe9ecef, -o * 8, 14.2, 0, 61, 0.6, 51);
      g.box(0x9aa1a6, -o * 8, 13.85, 0, 61.2, 0.12, 51.2);
      for (double s : Each{-1, 1}) {
        sheet(21, 13.6, o * front, 7, s * 14.5, (o * PI) / 2);
        sheet(60, 13.6, -o * 8, 7, s * 25, s > 0 ? 0 : PI);
      }
      sheet(8, 6.4, o * front, 10.6, 0, (o * PI) / 2);
      sheet(3.6, 3.2, o * (front - 0.3), 1.6, 0, (o * PI) / 2);
      for (double v = -25; v <= 25; v += 3.6) g.box(0x5b6268, o * front, 7, v, 0.16, 13.6, 0.16);
      g.box(0x5b6268, o * front, 7.1, 0, 0.18, 0.18, 50);
      g.box(0xf2f4f5, o * (front + 1.2), 7.4, 0, 2.6, 0.6, 9.8);
      for (double s : Each{-1, 1}) g.box(0xf2f4f5, o * (front + 1.2), 3.7, s * 4.6, 2.6, 7.4, 0.6);
      g.box(0xfff0d8, o * (front + 1.2), 7.08, 0, 2.2, 0.05, 8.6, bulb);
      // A mezzanine you can see from the street, reached by an escalator.
      g.box(0xe9ecef, -o * 10, 7, 0, 40, 0.45, 46);
      g.box(0x1a1d20, -o * 10, 6.75, 0, 40.2, 0.06, 46.2);
      sheet(44, 1.1, o * 10, 7.8, 0, (o * PI) / 2);
      for (double k = 0; k < 14; k++) {
        g.box(0x9aa3a8, o * (16 - k * 1.25), 0.3 + k * 0.5, -14, 1.35, 0.55, 1.5);
        for (double e : Each{-0.85, 0.85}) g.box(0x1b1e21, o * (16 - k * 1.25), 1.25 + k * 0.5, -14 + e, 1.35, 0.1, 0.08);
      }
      // A wall of screens at the back and white tables of laptops in front.
      g.box(0x111316, -o * 37.3, 3.6, 0, 0.3, 6, 40);
      util::each(fins, [&](int c, double k) { g.box(c, -o * 37.1, 3.6, -15 + k * 10, 0.06, 5.4, 9.4, bulb); });
      for (double v : Each{-6, 6, 18})
        for (double u : Each{8, -8, -22}) {
          if (v == -6 && u == 8) continue;
          g.box(0xf4f5f6, o * u, 0.92, v, 8, 0.08, 2);
          g.box(0xc6cbcf, o * u, 0.46, v, 7, 0.86, 1.4);
          for (double k = -1; k <= 1; k++) {
            g.box(0x9ea6ad, o * (u + k * 2.4), 0.98, v, 0.7, 0.03, 0.5);
            g.box(0x151719, o * (u + k * 2.4), 1.2, v - 0.24, 0.68, 0.44, 0.03, bulb);
          }
          block(o * u, v, 8, 2);
        }
      // Offices above: dark panels with lit strips, and coloured fins.
      g.box(dark, -o * 12, 21, 0, 52, 13, 48);
      for (double y = 16.4; y < 27; y += 3.3) {
        g.box(0x9fc3d8, o * 14.05, y, 0, 0.1, 1.5, 46, bulb);
        g.box(panel, o * 14.15, y + 1.2, 0, 0.2, 0.6, 48.4);
      }
      for (double k = 0; k < 12; k++) g.box(fins[size_t(util::mod(k, 4))], o * 14.6, 21, -21 + k * 3.8, 0.9, 12.6, 0.36);
      g.box(0x23272b, -o * 16, 29, 0, 34, 3.4, 30);
      g.box(0x7c868d, -o * 16, 30.9, 0, 34.4, 0.3, 30.4);
      // The roof terrace over the glass storeys.
      for (double v = -24.5; v <= 24.5; v += 7) g.box(0x2f6b3c, o * 19.5, 14.9, v, 2.2, 0.9, 5);
      sheet(50, 1.1, o * 21.9, 15.05, 0, (o * PI) / 2);
      sign("Microsoft", 26.8, 14.3, 18, 2.4, "#2b2f33", "#ffffff");
      g.box(dark, o * 14.2, 26.8, 0, 0.3, 2.6, 18.4);
      for (double v : Each{-24, -14, 14, 24}) {
        g.box(0xb2b7ba, o * 34, 0.5, v, 3, 0.8, 3);
        g.tree(o * 34, v, 0.9);
        block(o * 34, v, 3, 3);
      }
      g.box(0x31363b, o * 42, 1.4, 20, 1.2, 2.8, 6.6);
      sign("Microsoft Store", 1.7, 42.62, 5.6, 0.9, "#31363b", "#ffffff", 20);
      block(-o * 8, 0, 60, 50);
    } else if (style == NEWS) {
      front = 20;
      // A dark glass tower with the live picture across the front of it.
      g.box(0x1b2228, -o * 2, 2.4, 0, 43, 4.6, 52);
      g.box(0x243039, -o * 4, 18, 0, 38, 27, 48);
      for (double y = 5.6; y < 31; y += 3.4) {
        g.box(0x5f8296, -o * 4, y + 1.1, 0, 38.3, 2, 48.3);
        g.box(0x9fc0cd, o * 15.1, y + 1.1, util::mod(y, 2) > 1 ? -19 : 18.5, 0.1, 1.7, 8);
        g.box(0x141a1f, -o * 4, y + 2.4, 0, 39, 0.5, 49);
      }
      for (double s : Each{-1, 1}) g.box(0xd7263d, -o * 4, 18, s * 24.4, 38.6, 27.4, 0.5);
      g.box(0x0b0d10, o * 15.6, 17.6, 0, 0.7, 13.6, 23.4);
      auto picture = T::Mesh(T::PlaneGeometry(22.4, 12.6), screen);
      picture->position.set(x + o * 15.99, 17.6, z);
      picture->rotation.y = (o * PI) / 2;
      scene.add(picture);
      sign("R L N   N E W S", 27, 15.9, 19, 2.6, "#d7263d", "#ffffff");
      // Entrance: a lit canopy and a red carpet of light.
      g.box(0xd7263d, o * 21.5, 4.9, 0, 5, 0.5, 13);
      g.box(0xfff2dc, o * 21.5, 4.62, 0, 4.4, 0.06, 12, bulb);
      for (double k = -3; k <= 3; k++)
        if (k) g.box(0xa9d2e2, o * 19.65, 2.3, k * 3.1, 0.12, 4, 2.9);
      for (double s : Each{-1, 1}) {
        g.box(0x0f1418, o * 19.8, 1.9, s * 0.72, 0.12, 3.5, 1.36);
        g.box(0xd7dde0, o * 19.9, 1.5, s * 0.14, 0.08, 0.9, 0.05);
      }
      // Dishes and a mast on the roof.
      g.box(0x39444c, -o * 4, 32.4, 0, 14, 2, 18);
      for (const auto& [u, v, d] : std::vector{std::array<double, 3>{-10, -14, 5}, std::array<double, 3>{4, 13, 6.4}, std::array<double, 3>{-14, 12, 4}}) {
        g.box(0x7c878d, o * u, 33.4, v, 0.4, 3.4, 0.4);
        auto dish = T::Mesh(T::SphereGeometry(d / 2, 28, 12, 0, PI * 2, 0, 1), T::MeshStandardMaterial({.color = 0xe9edef, .roughness = 0.5, .side = T::DoubleSide}));
        dish->position.set(o * u, 35.2 - d * 0.2, v);
        dish->rotation.set(PI + 0.75, v, 0);
        dish->castShadow = true;
        root->add(dish);
      }
      for (double i = 0; i < 9; i++) g.box(util::mod(i, 2) ? 0xf2f2ef : 0xd7263d, -o * 6, 34.5 + i * 2.4, 0, 0.7 - i * 0.05, 2.4, 0.7 - i * 0.05);
      g.box(0xff3b2a, -o * 6, 55.6, 0, 0.5, 0.6, 0.5, bulb);
      // Satellite vans at the kerb side of the building.
      for (double v : Each{-16, 17}) {
        const double u = o * 31;
        block(u, v, 2.4, 6);
        g.box(0xf1f3f4, u, 1.42, v, 2.1, 1.9, 5.2);
        g.box(0xf1f3f4, u, 1.05, v + 2.9, 2.05, 1.15, 1);
        g.box(0x16212a, u, 1.95, v + 2.62, 1.9, 0.75, 0.2);
        g.box(0xd7263d, u, 1.1, v - 0.4, 2.14, 0.5, 4.2);
        for (double s : Each{-1, 1})
          for (double k : Each{-1.7, 2.3}) g.box(0x17191b, u + s * 0.98, 0.42, v + k, 0.22, 0.66, 0.66);
        g.box(0x9aa5ab, u, 2.9, v - 0.9, 0.16, 1.1, 0.16);
        g.box(0xe9edef, u, 3.4, v - 0.9, 1.7, 0.2, 1.7, stone, round);
        sign("RLN  LIVE", 1.95, 32.08, 2.6, 0.6, "#f1f3f4", "#d7263d", v - 0.5);
      }
      block(-o * 2, 0, 43.4, 52.5);
      for (double s : Each{-1, 1})
        for (double k = 0; k < 3; k++) g.tree(o * 42, s * (27 + k * 7));
    }
    g.finish();
    doors.push_back({.avenue = x + o * 60, .x = x + o * (front + (style == COURT ? -2.2 : 0.45)), .z = z, .side = o, .style = style});
  }

  // The cars on show are real ones, made when somebody is near enough to see.
  auto root = T::Group();
  scene.add(root);
  struct Show {
    std::vector<T::Object3D> casting; // the 240 parts of them that throw a shadow
    bool built = false, shaded = true;
  };
  auto show = std::make_shared<Show>();
  out.screen = screen;
  out.update = [=](const T::Vector3& camera) {
    const double far = stands.size() ? std::hypot(stands[0].x - camera.x, stands[0].z - camera.z) : INF;
    root->visible = far < 190;
    if (!root->visible) return;
    // Nobody sees those shadows from streets away.
    if (show->built && show->shaded != (far < 80)) {
      show->shaded = !show->shaded;
      for (auto& part : show->casting) part->castShadow = show->shaded;
    }
    if (show->built) return;
    show->built = true;
    for (const auto& stand : stands) {
      Rig rig = forge(stand.id);
      rig.paint->color.setHex(modelOf(stand.id).colors[size_t(stand.i % 2)].color);
      for (auto& b : rig.beams) b->color = T::Color(0.8, 0.82, 0.85);
      rig.light->color = T::Color(0.4, 0.03, 0.04);
      rig.root->position.set(stand.x, stand.y, stand.z);
      rig.root->rotation.y = stand.yaw;
      root->add(rig.root);
    }
    root->traverse([&](T::Node& part) {
      if (part.castShadow) show->casting.push_back(part.shared_from_this());
    });
  };
  return out;
}
