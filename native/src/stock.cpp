// Port of stock.js.
#include "stock.hpp"
#include "career.hpp"

using Colours = std::vector<int>;
static Colours operator+(Colours a, const Colours& b) { return util::append(a, b), a; }
static const Colours sweets{0xff3f6e, 0xffc52e, 0x56c45a, 0x7b4fe0, 0xff8b2b, 0x39b6e8}, toys{0xe5352b, 0x2667d0, 0xffcc33, 0x3ea94b, 0xff7ab0, 0x8a55d6},
    soft{0xe9d6c2, 0x37475a, 0xc9838c, 0x7fa08a, 0x20242b, 0xd7b45a, 0xf2efe8}, packs{0xd43a2e, 0xf5f0e2, 0x2b6cb0, 0xf2b632, 0x4d8f4f, 0x6d4a9c},
    clean{0xf4f7f8, 0x9fd4e4, 0xf2c6d3, 0xbfe0b8, 0x274b8f, 0xe9e2f4}, bread{0xd89a4e, 0xc37f36, 0xe3b065, 0xb56f2c}, dark{0x16181b, 0x2b2f34, 0x3b4046},
    packsAndsoft = packs + soft, toysAndsoft = toys + soft, toysAnddark = toys + dark;
static int pick(const Colours& list, int n) { return list[size_t((n % int(list.size()) + int(list.size())) % int(list.size()))]; }
constexpr int MOST = 1600; // of every shape

Shelves::Shelves(T::Scene& scene) {
  const auto matte = T::MeshStandardMaterial({.roughness = 0.6});
  // Screens and lit signs carry their own light.
  const auto lit = T::MeshBasicMaterial();
  const T::Geometry shapes[5] = {T::BoxGeometry(), T::CylinderGeometry(0.5, 0.5, 1, 14), T::CylinderGeometry(0.2, 0.5, 1, 14), T::SphereGeometry(0.5, 14, 10), T::BoxGeometry()};
  for (int i = 0; i < 5; i++) {
    sets[i] = T::InstancedMesh(shapes[i], i == glow ? lit : matte, MOST);
    sets[i]->frustumCulled = false;
    scene.add(sets[i]);
  }
}
void Shelves::put(Shape key, int color, double x, double y, double z, double w, double h, double d, double turn, double lean) {
  T::Node& mesh = *sets[key];
  if (mesh.count >= MOST) return;
  mesh.setMatrixAt(mesh.count, T::Matrix4().compose({x, y, z}, T::Quaternion().setFromEuler({0, turn, lean}), {w, h, d}));
  mesh.setColorAt(mesh.count++, T::Color(color));
}
// The four shelf kinds run from the bottom up; islands stand either side.
void Shelves::fill(const Business& b) {
  for (auto& mesh : sets) mesh->count = 0;
  if (b.shelves.empty()) return;
  // One shelf, 1.9 m long, seen from the aisle. s is -1 or 1 for the wall.
  const std::map<std::string, std::function<void(double, double, double, double, int)>> shelf = {
      {"sweets",
       [&](double, double x, double y, double z, int n) {
         for (int i = 0; i < 7; i++) {
           const auto v = z - 0.84 + i * 0.28;
           put(can, 0xe8f3f6, x, y + 0.16, v, 0.24, 0.32, 0.24);
           put(can, pick(sweets, i + n), x, y + 0.13, v, 0.25, 0.24, 0.25);
           put(can, 0xd5202b, x, y + 0.345, v, 0.2, 0.05, 0.2);
         }
       }},
      {"toys",
       [&](double s, double x, double y, double z, int n) {
         for (int i = 0; i < 6; i++) {
           const auto v = z - 0.8 + i * 0.32;
           const auto c = pick(toys, i * 2 + n);
           if ((i + n) % 3 == 0) {
             put(ball, 0xa97142, x, y + 0.15, v, 0.24, 0.28, 0.22);
             put(ball, 0xb98250, x, y + 0.35, v, 0.2, 0.2, 0.2);
             for (const double k : Each{-0.08, 0.08}) put(ball, 0xa97142, x, y + 0.45, v + k, 0.07, 0.07, 0.07);
           } else if ((i + n) % 3 == 1) {
             put(box, c, x, y + 0.21, v, 0.3, 0.42, 0.28);
             put(box, 0xf8f3e6, x - s * 0.152, y + 0.22, v, 0.01, 0.24, 0.2);
             put(box, pick(toys, i + 3), x - s * 0.16, y + 0.2, v, 0.01, 0.1, 0.14);
           } else {
             put(box, c, x, y + 0.11, v, 0.26, 0.1, 0.27);
             put(box, 0x243642, x, y + 0.19, v, 0.2, 0.08, 0.14);
             for (const double k : Each{-0.08, 0.08}) put(can, 0x17191b, x - s * 0.12, y + 0.06, v + k, 0.1, 0.06, 0.1, 0, PI / 2);
           }
         }
       }},
      {"boxes",
       [&](double s, double x, double y, double z, int n) {
         for (int i = 0; i < 8; i++) {
           const auto h = 0.28 + ((i * 3 + n) % 4) * 0.05;
           put(box, pick(packs, i >> 1), x, y + h / 2, z - 0.83 + i * 0.235, 0.3, h, 0.2);
           put(box, 0xfaf6ea, x - s * 0.152, y + h * 0.6, z - 0.83 + i * 0.235, 0.01, h * 0.3, 0.16);
         }
       }},
      {"tins",
       [&](double, double x, double y, double z, int n) {
         for (int i = 0; i < 8; i++)
           for (const double k : Each{0, 1}) {
             put(can, pick(packs, (i >> 1) + n + k), x, y + 0.12 + k * 0.24, z - 0.83 + i * 0.235, 0.2, 0.22, 0.2);
             put(can, 0xd6dadd, x, y + 0.235 + k * 0.24, z - 0.83 + i * 0.235, 0.18, 0.012, 0.18);
           }
       }},
      {"bottles",
       [&](double, double x, double y, double z, int n) {
         for (int i = 0; i < 10; i++) {
           const auto v = z - 0.86 + i * 0.19;
           const auto c = pick(n % 2 ? clean : packs, (i >> 1) + n);
           put(can, c, x, y + 0.15, v, 0.13, 0.3, 0.13);
           put(cone, c, x, y + 0.34, v, 0.13, 0.09, 0.13);
           put(can, 0xf6f4ee, x, y + 0.41, v, 0.05, 0.06, 0.05);
         }
       }},
      {"tubes",
       [&](double, double x, double y, double z, int n) {
         for (int i = 0; i < 12; i++) {
           const auto h = 0.16 + ((i + n) % 3) * 0.05;
           put(i % 3 ? box : can, pick(clean, i + n), x, y + h / 2, z - 0.87 + i * 0.16, 0.12, h, 0.1);
           put(can, 0xd9b060, x, y + h + 0.025, z - 0.87 + i * 0.16, 0.05, 0.05, 0.05);
         }
       }},
      {"screens",
       [&](double s, double x, double y, double z, int n) {
         // A wall of televisions: two rows, all showing something different.
         if (y > 1.5 || y < 0.6) {
           put(box, 0x111316, x - s * 0.1, y + 0.3, z, 0.07, 0.98, 1.72);
           const auto c = pick({0x2f8fe0, 0xe0662f, 0x38b27b, 0xc23a7a, 0xe8c547}, n);
           put(glow, c, x - s * 0.142, y + 0.3, z, 0.01, 0.9, 1.62);
           put(glow, 0xf3f6f8, x - s * 0.15, y + 0.04, z, 0.006, 0.16, 1.62);
           put(glow, pick({0x113a66, 0x5c1d12, 0x0f4d37, 0x54123a}, n + 1), x - s * 0.15, y + 0.42, z + 0.35, 0.006, 0.4, 0.5);
         }
       }},
      {"pastry",
       [&](double s, double x, double y, double z, int n) {
         put(box, 0xf7f4ec, x, y + 0.02, z, 0.42, 0.03, 1.9);
         for (int i = 0; i < 9; i++)
           for (const double k : Each{-0.1, 0.1}) {
             const auto c = pick(bread, i + n);
             if (n % 2)
               put(can, c, x + k, y + 0.085, z - 0.84 + i * 0.21, 0.09, 0.17, 0.09, 0, PI / 2);
             else {
               put(box, c, x + k, y + 0.07, z - 0.84 + i * 0.21, 0.16, 0.06, 0.15);
               put(box, pick(bread, i + 2), x + k, y + 0.105, z - 0.84 + i * 0.21, 0.11, 0.02, 0.1);
             }
           }
         put(glow, 0xffe2ae, x - s * 0.1, y + 0.56, z, 0.04, 0.02, 1.85);
       }},
      {"fruit",
       [&](double, double x, double y, double z, int n) {
         for (int b = 0; b < 3; b++) {
           put(box, 0x3d6b3c, x, y + 0.09, z - 0.62 + b * 0.62, 0.42, 0.18, 0.58);
           for (int i = 0; i < 12; i++)
             put(ball, pick({0xd8382c, 0xf2a12c, 0x7fb23a, 0xf0d23d, 0x7a3f87}, b + n), x - 0.13 + (i % 3) * 0.13, y + 0.22 + (i % 2) * 0.03, z - 0.81 + b * 0.62 + (i >> 2) * 0.19,
                 0.13, 0.13, 0.13);
         }
       }},
      {"folded",
       [&](double, double x, double y, double z, int n) {
         for (int i = 0; i < 5; i++)
           for (int k = 0; k < 4; k++) put(box, pick(soft, i + n + (k >> 1)), x, y + 0.05 + k * 0.09, z - 0.76 + i * 0.38, 0.36, 0.075, 0.3);
       }},
      {"shoes",
       [&](double s, double x, double y, double z, int n) {
         for (int i = 0; i < 6; i++)
           for (const double k : Each{-0.055, 0.055}) {
             const auto v = z - 0.8 + i * 0.32 + k;
             const auto c = pick(soft, i + n);
             put(box, 0xf3f1ea, x, y + 0.025, v, 0.28, 0.04, 0.09);
             put(box, c, x + s * 0.03, y + 0.08, v, 0.2, 0.08, 0.08);
             put(ball, c, x - s * 0.08, y + 0.06, v, 0.13, 0.09, 0.09);
             put(box, c, x + s * 0.08, y + 0.14, v, 0.08, 0.09, 0.08);
           }
       }},
      {"bags",
       [&](double s, double x, double y, double z, int n) {
         for (int i = 0; i < 4; i++) {
           const auto v = z - 0.7 + i * 0.47;
           const auto c = pick({0x7a2d2a, 0x20242b, 0xb98a52, 0x2f5f52, 0xd9cdb4}, i + n);
           put(box, c, x, y + 0.14, v, 0.16, 0.26, 0.34);
           put(box, 0xe1b860, x - s * 0.083, y + 0.19, v, 0.01, 0.03, 0.06);
           for (const double k : Each{-0.09, 0.09}) put(box, c, x, y + 0.34, v + k, 0.02, 0.16, 0.02);
           put(box, c, x, y + 0.42, v, 0.02, 0.02, 0.2);
         }
       }},
      {"parcels",
       [&](double s, double x, double y, double z, int n) {
         for (int i = 0; i < 4; i++) {
           const auto h = 0.26 + ((i * 5 + n) % 4) * 0.07;
           put(box, pick({0xb98a5a, 0xc59a6b, 0xa97c4d}, i + n), x, y + h / 2, z - 0.7 + i * 0.47, 0.4, h, 0.42);
           put(box, 0xe7d9b8, x - s * 0.202, y + h / 2, z - 0.7 + i * 0.47, 0.01, h, 0.06);
           put(box, 0xffffff, x - s * 0.204, y + h * 0.55, z - 0.58 + i * 0.47, 0.01, 0.1, 0.13);
         }
       }},
      {"books",
       [&](double, double x, double y, double z, int n) {
         for (int i = 0; i < 26; i++) {
           const auto h = 0.3 + ((i * 7 + n * 3) % 5) * 0.03;
           put(box, pick(packsAndsoft, i * 3 + n), x, y + h / 2, z - 0.88 + i * 0.07, 0.24, h, 0.056, 0, 0);
         }
       }},
      {"records",
       [&](double s, double x, double y, double z, int n) {
         for (int i = 0; i < 5; i++) {
           put(box, pick(toysAnddark, i * 2 + n), x - s * 0.06, y + 0.21, z - 0.74 + i * 0.37, 0.03, 0.34, 0.34, 0, s * 0.12);
           put(can, 0x111214, x - s * 0.085, y + 0.21, z - 0.74 + i * 0.37, 0.2, 0.01, 0.2, 0, PI / 2 + s * 0.12);
         }
       }},
  };
  // A waist-high island in the middle of each half of the shop.
  const auto plinth = [&](double x, double z, int color = 0x2b3238, int top = 0xf1ede2) {
    put(box, color, x, 0.38, z, 1.5, 0.76, 1.5);
    put(box, top, x, 0.79, z, 1.62, 0.06, 1.62);
  };
  const std::map<std::string, std::function<void(double, double)>> island = {
      {"sweets",
       [&](double x, double z) {
         plinth(x, z, 0xc4161c);
         for (int i = 0; i < 4; i++)
           for (int j = 0; j < 4; j++) {
             const auto u = x - 0.57 + i * 0.38;
             const auto v = z - 0.57 + j * 0.38;
             put(box, 0xf4f6f7, u, 0.91, v, 0.35, 0.18, 0.35);
             for (int k = 0; k < 7; k++)
               put(ball, pick(sweets, i + j * 2 + (k % 2)), u + 0.1 * std::cos(k * 2.4), 1.0 + (k % 3) * 0.02, v + 0.1 * std::sin(k * 2.4), 0.095, 0.085, 0.095);
           }
       }},
      {"tubs",
       [&](double x, double z) {
         plinth(x, z);
         for (int i = 0; i < 3; i++)
           for (int j = 0; j < 3; j++)
             for (int k = 0; k < 3 - ((i + j) % 2); k++) put(can, pick(packs, i + j), x - 0.5 + i * 0.5, 0.98 + k * 0.3, z - 0.5 + j * 0.5, 0.36, 0.28, 0.36);
       }},
      {"laptops",
       [&](double x, double z) {
         plinth(x, z, 0xe8eaee, 0xffffff);
         for (const double s : Each{-1, 1})
           for (const double k : Each{-0.42, 0.42}) {
             put(box, 0x9aa1a8, x + s * 0.42, 0.835, z + k, 0.36, 0.02, 0.5);
             put(box, 0x1a1c1f, x + s * 0.22, 0.99, z + k, 0.02, 0.32, 0.5, 0, s * 0.2);
             put(glow, s > 0 ? 0x5fc4ff : 0xb48bff, x + s * 0.235, 0.99, z + k, 0.012, 0.27, 0.45, 0, s * 0.2);
           }
         put(box, 0x4b1a87, x, 1.1, z, 0.03, 0.56, 0.4);
       }},
      {"fruit",
       [&](double x, double z) {
         plinth(x, z, 0x6b4a2c, 0x7d5a36);
         for (int i = 0; i < 2; i++)
           for (int j = 0; j < 2; j++) {
             const auto u = x - 0.38 + i * 0.76;
             const auto v = z - 0.38 + j * 0.76;
             put(box, 0x8a6137, u, 0.9, v, 0.7, 0.16, 0.7);
             for (int k = 0; k < 25; k++)
               put(ball, pick({0xd8382c, 0xf2a12c, 0x7fb23a, 0xf0d23d}, i * 2 + j), u - 0.24 + (k % 5) * 0.12, 1.0 + (k % 2) * 0.03, v - 0.24 + std::floor(k / 5) * 0.12, 0.125,
                   0.125, 0.125);
           }
       }},
      {"rails",
       [&](double x, double z) {
         for (const double s : Each{-1, 1}) {
           put(can, 0xc9d0d4, x, 0.75, z + s * 0.72, 0.04, 1.5, 0.04);
           put(box, 0xc9d0d4, x, 0.02, z + s * 0.72, 0.6, 0.04, 0.06);
         }
         put(box, 0xc9d0d4, x, 1.5, z, 0.04, 0.04, 1.48);
         for (int i = 0; i < 13; i++) {
           const auto c = pick(soft, i >> 1);
           const auto v = z - 0.63 + i * 0.105;
           put(box, c, x, 1.1, v, 0.44, 0.66, 0.055);
           for (const double s : Each{-1, 1}) put(box, c, x + s * 0.27, 1.23, v, 0.14, 0.4, 0.05, 0, s * 0.3);
           put(can, 0x8c949a, x, 1.46, v, 0.02, 0.07, 0.02);
         }
       }},
      {"catalogues",
       [&](double x, double z) {
         plinth(x, z);
         for (const double s : Each{-1, 1})
           for (const double k : Each{-0.4, 0.4}) {
             put(box, pick(packs, int(s + k * 5 + 3)), x + s * 0.4, 0.88, z + k, 0.46, 0.1, 0.34, s * 0.1);
             put(box, 0xfaf7ee, x + s * 0.4, 0.937, z + k, 0.44, 0.012, 0.32, s * 0.1);
           }
         put(box, 0x1f2a33, x, 1.02, z, 0.08, 0.4, 1.2);
       }},
      {"records",
       [&](double x, double z) {
         plinth(x, z, 0x17181b, 0x24262a);
         for (const double s : Each{-1, 1})
           for (int j = 0; j < 4; j++)
             for (int k = 0; k < 6; k++)
               put(box, pick(toysAndsoft, j * 3 + k + (s > 0 ? 4 : 0)), x + s * (0.15 + k * 0.1), 0.99, z - 0.57 + j * 0.38, 0.025, 0.33, 0.33, 0, s * -0.3);
       }},
  };
  for (const double s : Each{-1, 1})
    for (int k = -2; k < 3; k++)
      for (int j = 0; j < 4; j++) shelf.at(b.shelves[size_t(j) % b.shelves.size()])(s, 5.66 * s, 0.49 + j * 0.66, k * 2.2 + 0.98, j + k * 2 + (s > 0 ? 7 : 4));
  if (b.islands != "cafe")
    for (const double s : Each{-1, 1})
      for (const double z : Each{1.25, 3.85}) island.at(b.islands)(s * 4, z);
  for (auto& mesh : sets) mesh->instancesDirty = true;
}
