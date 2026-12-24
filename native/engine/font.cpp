#include "font.hpp"
#include "../assets/assets.hpp"
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>

Glyphs::Glyphs(std::span<const unsigned char> file) : d(file.begin(), file.end()) { read(); }
Glyphs::Glyphs(const std::string& file) {
  if (FILE* f = std::fopen(file.c_str(), "rb")) {
    std::fseek(f, 0, SEEK_END);
    d.resize(size_t(std::ftell(f)));
    std::fseek(f, 0, SEEK_SET);
    if (std::fread(d.data(), 1, d.size(), f) != d.size()) d.clear();
    std::fclose(f);
  }
  read();
}
void Glyphs::read() {
  if (d.size() < 12) return;
  size_t base = 0;
  if (u32(0) == 0x74746366) base = u32(12); // a collection: take the first
  size_t head = 0, maxp = 0, hhea = 0, map = 0;
  for (unsigned i = 0; i < u16(base + 4); i++) {
    const size_t at = base + 12 + i * 16, off = u32(at + 8);
    switch (u32(at)) {
      case 0x68656164:
        head = off;
        break;
      case 0x6d617870:
        maxp = off;
        break;
      case 0x68686561:
        hhea = off;
        break;
      case 0x686d7478:
        hmtx = off;
        break;
      case 0x6c6f6361:
        loca = off;
        break;
      case 0x676c7966:
        glyf = off;
        break;
      case 0x636d6170:
        map = off;
        break;
      case 0x6b65726e:
        kernAt = off;
        break;
      case 0x434f4c52:
        colours = off;
        break;
      case 0x4350414c:
        palette = off;
        break;
    }
  }
  if (!head || !maxp || !hhea || !hmtx || !loca || !glyf || !map) return;
  unit = u16(head + 18);
  wide = i16(head + 50);
  glyphs = int(u16(maxp + 4));
  ascent = i16(hhea + 4);
  descent = i16(hhea + 6);
  metrics = int(u16(hhea + 34));
  for (unsigned i = 0; i < u16(map + 2); i++) {
    const unsigned kind = u16(map + 4 + i * 8), enc = u16(map + 6 + i * 8);
    const size_t at = map + u32(map + 8 + i * 8);
    const int f = int(u16(at));
    if ((kind == 3 && (enc == 1 || enc == 10)) || kind == 0)
      if ((f == 12 && format != 12) || (f == 4 && !format)) cmap = at, format = f;
  }
  if (kernAt && u16(kernAt) == 0 && u16(kernAt + 2) && (u16(kernAt + 8) >> 8) == 0) kerns = int(u16(kernAt + 10));
  good = cmap != 0;
}
int Glyphs::find(unsigned c) const {
  if (format == 12) {
    unsigned lo = 0, hi = u32(cmap + 12);
    while (lo < hi) {
      const unsigned mid = (lo + hi) / 2;
      const size_t g = cmap + 16 + mid * 12;
      if (c < u32(g))
        hi = mid;
      else if (c > u32(g + 4))
        lo = mid + 1;
      else
        return int(u32(g + 8) + c - u32(g));
    }
    return 0;
  }
  if (c > 0xffff) return 0;
  const unsigned n = u16(cmap + 6) / 2;
  for (unsigned i = 0; i < n; i++) {
    const size_t end = cmap + 14 + i * 2, start = end + n * 2 + 2, delta = start + n * 2, range = delta + n * 2;
    if (c > u16(end)) continue;
    if (c < u16(start)) return 0;
    if (!u16(range)) return int((c + u16(delta)) & 0xffff);
    const unsigned g = u16(range + u16(range) + 2 * (c - u16(start)));
    return g ? int((g + u16(delta)) & 0xffff) : 0;
  }
  return 0;
}
double Glyphs::kern(int a, int b) const {
  const unsigned want = unsigned(a) << 16 | unsigned(b);
  int lo = 0, hi = kerns;
  while (lo < hi) {
    const int mid = (lo + hi) / 2;
    const size_t p = kernAt + 18 + size_t(mid) * 6;
    if (u32(p) == want) return i16(p + 4);
    if (u32(p) < want)
      lo = mid + 1;
    else
      hi = mid;
  }
  return 0;
}
void Glyphs::outline(int id, const double m[6], std::vector<Shape>& out, int depth) {
  if (id < 0 || id >= glyphs || depth > 5) return;
  const size_t i = size_t(id), from = wide ? u32(loca + i * 4) : u16(loca + i * 2) * 2u, end = wide ? u32(loca + i * 4 + 4) : u16(loca + i * 2 + 2) * 2u;
  if (end <= from) return;
  size_t p = glyf + from;
  const int contours = i16(p);
  p += 10;
  if (contours < 0) {
    for (unsigned flags = 32; flags & 32;) {
      flags = u16(p);
      const int part = int(u16(p + 2));
      p += 4;
      double c[6] = {1, 0, 0, 1, 0, 0};
      if (flags & 1)
        c[4] = i16(p), c[5] = i16(p + 2), p += 4;
      else
        c[4] = int8_t(u8(p)), c[5] = int8_t(u8(p + 1)), p += 2;
      if (!(flags & 2)) c[4] = c[5] = 0;
      if (flags & 8)
        c[0] = c[3] = i16(p) / 16384.0, p += 2;
      else if (flags & 64)
        c[0] = i16(p) / 16384.0, c[3] = i16(p + 2) / 16384.0, p += 4;
      else if (flags & 128) {
        for (int k = 0; k < 4; k++) c[k] = i16(p + size_t(k) * 2) / 16384.0;
        p += 8;
      }
      const double n[6] = {m[0] * c[0] + m[2] * c[1], m[1] * c[0] + m[3] * c[1],        m[0] * c[2] + m[2] * c[3],
                           m[1] * c[2] + m[3] * c[3], m[0] * c[4] + m[2] * c[5] + m[4], m[1] * c[4] + m[3] * c[5] + m[5]};
      outline(part, n, out, depth + 1);
    }
    return;
  }
  std::vector<int> ends;
  for (int k = 0; k < contours; k++, p += 2) ends.push_back(int(u16(p)));
  if (ends.empty()) return;
  const int count = ends.back() + 1;
  p += 2 + u16(p);
  std::vector<uint8_t> flags;
  while (int(flags.size()) < count && p < d.size()) {
    const uint8_t f = uint8_t(u8(p++));
    flags.push_back(f);
    if (f & 8)
      for (unsigned r = u8(p++); r; r--) flags.push_back(f);
  }
  flags.resize(size_t(count));
  std::vector<double> xs, ys;
  auto read = [&](std::vector<double>& v, int small, int same) {
    int at = 0;
    for (int k = 0; k < count; k++) {
      const int f = flags[size_t(k)];
      if (f & small)
        at += (f & same) ? int(u8(p)) : -int(u8(p)), p++;
      else if (!(f & same))
        at += i16(p), p += 2;
      v.push_back(at);
    }
  };
  read(xs, 2, 16);
  read(ys, 4, 32);
  int first = 0;
  for (int last : ends) {
    const int n = last - first + 1;
    if (n > 1) {
      auto X = [&](int k) {
        const size_t j = size_t(first + (k % n + n) % n);
        return m[0] * xs[j] + m[2] * ys[j] + m[4];
      };
      auto Y = [&](int k) {
        const size_t j = size_t(first + (k % n + n) % n);
        return m[1] * xs[j] + m[3] * ys[j] + m[5];
      };
      auto on = [&](int k) { return (flags[size_t(first + (k % n + n) % n)] & 1) != 0; };
      int k0 = 0;
      while (k0 < n && !on(k0)) k0++;
      Shape shape;
      const bool none = k0 == n;
      if (none)
        k0 = 0, shape.x = (X(0) + X(-1)) / 2, shape.y = (Y(0) + Y(-1)) / 2;
      else
        shape.x = X(k0), shape.y = Y(k0);
      for (int k = none ? 0 : 1; k < n + (none ? 0 : 1); k++) {
        const int j = k0 + k;
        if (on(j))
          shape.curves.push_back({0, 0, X(j), Y(j), true});
        else if (on(j + 1))
          shape.curves.push_back({X(j), Y(j), X(j + 1), Y(j + 1), false}), k++;
        else
          shape.curves.push_back({X(j), Y(j), (X(j) + X(j + 1)) / 2, (Y(j) + Y(j + 1)) / 2, false});
      }
      out.push_back(shape);
    }
    first = last + 1;
  }
}
const Glyphs::Glyph& Glyphs::glyph(int id) {
  auto it = known.find(id);
  if (it != known.end()) return it->second;
  Glyph g;
  g.advance = u16(hmtx + size_t(std::min(id, metrics - 1)) * 4);
  const double m[6] = {1, 0, 0, 1, 0, 0};
  outline(id, m, g.shapes, 0);
  return known[id] = g;
}

std::vector<Glyphs::Layer> Glyphs::layers(int id) const {
  std::vector<Layer> out;
  if (!colours || !palette) return out;
  int lo = 0, hi = int(u16(colours + 2));
  while (lo < hi) {
    const int mid = (lo + hi) / 2;
    const size_t p = colours + u32(colours + 4) + size_t(mid) * 6;
    const int here = int(u16(p));
    if (here < id)
      lo = mid + 1;
    else if (here > id)
      hi = mid;
    else {
      const size_t first = u16(p + 2), n = u16(p + 4), shades = palette + u32(palette + 8) + u16(palette + 12) * 4;
      for (size_t i = first; i < first + n; i++) {
        const size_t l = colours + u32(colours + 8) + i * 4, which = u16(l + 2), at = shades + which * 4;
        if (which == 0xffff)
          out.push_back({int(u16(l)), {}, true});
        else // blue comes first in the file
          out.push_back({int(u16(l)), {double(u8(at + 2)), double(u8(at + 1)), double(u8(at)), u8(at + 3) / 255.}, false});
      }
      return out;
    }
  }
  return out;
}

static Glyphs& load(const std::string& name) {
  static std::map<std::string, std::unique_ptr<Glyphs>> files;
  auto& f = files[name];
  if (!f) {
    const char* root = std::getenv("WINDIR");
    f = std::make_unique<Glyphs>(std::string(root ? root : "C:\\Windows") + "\\Fonts\\" + name);
  }
  return *f;
}
Glyphs& fontFor(const std::string& family, int weight, bool italic) {
  std::string key;
  for (char c : family)
    if (c != '"' && c != '\'') key += char(std::tolower(c));
  if (key.find("barlow") != std::string::npos) {
    static Glyphs wide[] = {Glyphs(asset(barlow_600)), Glyphs(asset(barlow_700)), Glyphs(asset(barlow_800))},
                  narrow[] = {Glyphs(asset(barlow_condensed_600)), Glyphs(asset(barlow_condensed_700)), Glyphs(asset(barlow_condensed_800))};
    return (key.find("condensed") != std::string::npos ? narrow : wide)[weight >= 800 ? 2 : weight >= 700 ? 1 : 0];
  }
  const bool bold = weight >= 600;
  std::string file;
  if (key.find("georgia") != std::string::npos)
    file = bold ? italic ? "georgiaz.ttf" : "georgiab.ttf" : italic ? "georgiai.ttf" : "georgia.ttf";
  else if (key.find("segoe") != std::string::npos || key.find("system") != std::string::npos)
    file = italic          ? bold ? "segoeuiz.ttf" : "segoeuii.ttf"
           : weight >= 800 ? "seguibl.ttf"
           : weight >= 700 ? "segoeuib.ttf"
           : weight >= 600 ? "seguisb.ttf"
           : weight <= 300 ? "segoeuil.ttf"
                           : "segoeui.ttf";
  else if (key.find("times") != std::string::npos || key == "serif")
    file = bold ? italic ? "timesbi.ttf" : "timesbd.ttf" : italic ? "timesi.ttf" : "times.ttf";
  else if (key.find("mono") != std::string::npos || key.find("consolas") != std::string::npos)
    file = bold ? "consolab.ttf" : "consola.ttf";
  else if (key.find("courier") != std::string::npos)
    file = bold ? "courbd.ttf" : "cour.ttf";
  else if (key.find("impact") != std::string::npos)
    file = "impact.ttf";
  else if (key.find("trebuchet") != std::string::npos)
    file = bold ? "trebucbd.ttf" : "trebuc.ttf";
  else if (key.find("verdana") != std::string::npos)
    file = bold ? "verdanab.ttf" : "verdana.ttf";
  else if (key.find("comic") != std::string::npos)
    file = bold ? "comicbd.ttf" : "comic.ttf";
  else
    file = weight >= 900 && !italic ? "ariblk.ttf" : bold ? italic ? "arialbi.ttf" : "arialbd.ttf" : italic ? "ariali.ttf" : "arial.ttf";
  Glyphs& f = load(file);
  return f.good ? f : load("arial.ttf");
}
Glyphs& fontWith(Glyphs& first, unsigned code) {
  if (code < 128 || first.find(code)) return first;
  if (code >= 0x1f000)
    if (Glyphs& f = load("seguiemj.ttf"); f.good && f.find(code)) return f;
  for (const char* file : {"segoeui.ttf", "seguisym.ttf", "seguiemj.ttf", "arial.ttf"}) {
    Glyphs& f = load(file);
    if (f.good && f.find(code)) return f;
  }
  return first;
}
