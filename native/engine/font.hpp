#pragma once
// Reads the outlines out of a TrueType font file.
#include "util.hpp"
#include <span>
#include <unordered_map>

struct Glyphs {
  struct Curve { // a point, with the control point that leads to it
    double cx, cy, x, y;
    bool line;
  };
  struct Shape {
    double x, y;
    std::vector<Curve> curves;
  };
  struct Glyph {
    double advance = 0;
    std::vector<Shape> shapes;
  };
  double unit = 1000, ascent = 0, descent = 0;
  bool good = false;
  explicit Glyphs(const std::string& file);
  explicit Glyphs(std::span<const unsigned char> file);
  int find(unsigned code) const; // 0 when the font has no such character
  const Glyph& glyph(int id);
  double kern(int a, int b) const;
  // The colourful parts of an emoji, from the back to the front.
  struct Layer {
    int glyph;
    double rgba[4]; // from 0 to 255, and how solid from 0 to 1
    bool ink;       // in the colour of the text
  };
  std::vector<Layer> layers(int id) const;

private:
  void read();
  std::vector<uint8_t> d;
  size_t cmap = 0, glyf = 0, loca = 0, hmtx = 0, kernAt = 0, colours = 0, palette = 0;
  int glyphs = 0, metrics = 0, wide = 0, format = 0, kerns = 0;
  std::unordered_map<int, Glyph> known;
  unsigned u8(size_t p) const { return p < d.size() ? d[p] : 0; }
  unsigned u16(size_t p) const { return u8(p) << 8 | u8(p + 1); }
  int i16(size_t p) const { return int16_t(u16(p)); }
  unsigned u32(size_t p) const { return u16(p) << 16 | u16(p + 2); }
  void outline(int id, const double m[6], std::vector<Shape>& out, int depth);
};
// The font file for a family, or the nearest there is.
Glyphs& fontFor(const std::string& family, int weight, bool italic);
// Whichever font has the character, starting with this one.
Glyphs& fontWith(Glyphs& first, unsigned code);
