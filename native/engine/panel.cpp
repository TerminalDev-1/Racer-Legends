#include "panel.hpp"
#include "gl.hpp"

Screen screen;
const std::vector<BoxShadow> slabLift{{false, 0, 18, 30, 0, "#0b12164a"}, {false, 0, 9, 5, 0, "#0b12164d"}, {false, 0, 6, 0, 0, "#8f9ba2"}, {false, 0, 4, 0, 0, "#b9c2c7"},
                                      {true, 0, -5, 7, -4, "#7c8a9240"},  {true, 0, 0, 0, 1, "#ffffffc7"},  {true, 0, 2, 0, 0, "#ffffff"}},
    slabSmall{{false, 0, 10, 18, 0, "#0b12163d"}, {false, 0, 6, 4, 0, "#0b12164d"}, {false, 0, 4, 0, 0, "#8f9ba2"},
              {false, 0, 3, 0, 0, "#b9c2c7"},     {true, 0, 0, 0, 1, "#ffffffc7"},  {true, 0, 1.5, 0, 0, "#ffffff"}},
    keyLift{{false, 0, 4, 5, 0, "#0b12164d"}, {false, 0, 3, 0, 0, "#a3afb6"}, {true, 0, 0, 0, 1, "#aeb9bf80"}, {true, 0, 1.5, 0, 0, "#ffffff"}},
    keyDown{{true, 0, 0, 0, 1, "#aeb9bf"}, {true, 0, 2, 4, 0, "#0b12162e"}},
    alarmLift{{false, 0, 4, 5, 0, "#0b121659"}, {false, 0, 3, 0, 0, "#8f130c"}, {true, 0, 0, 0, 1, "#0000001f"}, {true, 0, 1.5, 0, 0, "#ffffff73"}},
    wellSink{{false, 0, 1, 0, 0, "#ffffff"}, {true, 0, 0, 0, 1, "#0b12161f"}, {true, 0, 2, 5, 0, "#0b121652"}};

Paint vertical(double y, double h, const std::vector<std::pair<double, const char*>>& stops) {
  Paint p = Canvas::createLinearGradient(0, y, 0, y + h);
  for (auto& [at, color] : stops) p.addColorStop(at, color);
  return p;
}
Paint slabPaint(double y, double h) { return vertical(y, h, {{0, "#ffffff"}, {0.4, "#f5f7f8"}, {1, "#e4e9ec"}}); }

SignColors signs{"#00774f", "#0a9a69", "#004b32", "#ffd21c", "#ffe579", "#b88c00"};
Paint platePaint(double y, double h) { return vertical(y, h, {{0, signs.plateLight}, {0.6, signs.plate}}); }
std::vector<BoxShadow> plateLift() {
  return {{false, 0, 3, 4, 0, "#0b121640"}, {false, 0, 2, 0, 0, signs.plateDeep}, {true, 0, 0, 0, 1.5, "#0000001c"}, {true, 0, 1, 0, 0, "#ffffffb3"}};
}
std::vector<BoxShadow> mainLift() {
  return {{false, 0, 4, 5, 0, "#0b121659"}, {false, 0, 3, 0, 0, signs.deep}, {true, 0, 0, 0, 1, "#0000001f"}, {true, 0, 1.5, 0, 0, "#ffffff73"}};
}
double keycap(Canvas& c, double x, double y, const std::string& name, bool colored) {
  c.save();
  c.font = "700 13px Barlow";
  const bool arrow = name == "up" || name == "down" || name == "left" || name == "right";
  const double w = std::max(24., arrow ? 24. : c.measureText(name) + 14);
  if (colored)
    box(c, x, y, w, 23, 5, "#ffffff2e", {{true, 0, 0, 0, 1, "#ffffff59"}});
  else
    box(c, x, y, w, 23, 5, vertical(y, 23, {{0, "#ffffff"}, {0.7, "#edf1f3"}, {1, "#e1e7ea"}}),
        {{false, 0, 3, 3, 0, "#0b121640"}, {false, 0, 2, 0, 0, "#a3afb6"}, {true, 0, 0, 0, 1, "#aeb9bf99"}, {true, 0, 1, 0, 0, "#ffffff"}});
  c.fillStyle = c.strokeStyle = colored ? "#ffffff" : "#14191c";
  if (arrow) {
    const double s = name == "up" || name == "left" ? 1 : -1, m = x + w / 2, n = y + 11.5;
    if (name == "left" || name == "right") c.translate(m, n), c.rotate(-PI / 2), c.translate(-m, -n);
    c.lineWidth = 2;
    c.beginPath();
    c.moveTo(m, n + 5 * s), c.lineTo(m, n - 4.4 * s);
    c.stroke();
    c.beginPath();
    c.moveTo(m - 4, n - 0.6 * s), c.lineTo(m, n - 4.8 * s), c.lineTo(m + 4, n - 0.6 * s);
    c.stroke();
  } else {
    c.textAlign = "center";
    c.fillText(name, x + w / 2, y + 16.2);
  }
  c.restore();
  return w;
}
std::vector<std::string> wrapText(Canvas& c, const std::string& text, double width) {
  std::vector<std::string> lines;
  std::string line, word;
  for (size_t i = 0; i <= text.size(); i++) {
    if (i < text.size() && text[i] != ' ') {
      word += text[i];
      continue;
    }
    const std::string more = line.empty() ? word : line + " " + word;
    if (!line.empty() && c.measureText(more) > width)
      lines.push_back(line), line = word;
    else
      line = more;
    word.clear();
  }
  if (!line.empty()) lines.push_back(line);
  return lines;
}

// How much of a pixel lies inside a box with round corners, or in its blur.
static double cover(double px, double py, double x, double y, double w, double h, double r, double blur) {
  if (w <= 0 || h <= 0) return 0;
  r = util::clamp(r, 0, std::min(w, h) / 2);
  const double dx = std::abs(px - x - w / 2) - w / 2 + r, dy = std::abs(py - y - h / 2) - h / 2 + r;
  const double d = std::hypot(std::max(0., dx), std::max(0., dy)) + std::min(0., std::max(dx, dy)) - r;
  if (blur < 0.6) return util::clamp(0.5 - d, 0, 1);
  return 0.5 * std::erfc(d / (blur * 0.5 * 1.41421356));
}
static void over(uint8_t* to, const double* c, double a) {
  if (a <= 0) return;
  const double under = to[3] / 255.0 * (1 - a), all = a + under;
  for (int i = 0; i < 3; i++) to[i] = uint8_t((c[i] * 255 * a + to[i] * under) / all + 0.5);
  to[3] = uint8_t(all * 255 + 0.5);
}
void box(Canvas& c, double x, double y, double w, double h, double r, const Paint& background, const std::vector<BoxShadow>& shadows) {
  // The canvas may be scaled and moved, never turned.
  const double k = c.s.m[0], X = x * k + c.s.m[4], Y = y * k + c.s.m[5], W = w * k, H = h * k, R = r * k;
  auto each = [&](double grow, auto shade) {
    const int x0 = std::max(0, int(std::floor(X - grow))), x1 = std::min(c.width, int(std::ceil(X + W + grow))), y0 = std::max(0, int(std::floor(Y - grow))),
              y1 = std::min(c.height, int(std::ceil(Y + H + grow)));
    for (int j = y0; j < y1; j++)
      for (int i = x0; i < x1; i++) shade(i + 0.5, j + 0.5, &c.pixels[size_t(j * c.width + i) * 4]);
  };
  for (auto& s : shadows) {
    if (s.inset) continue;
    const Paint p(s.color);
    const double by = s.spread * k;
    each((s.blur * 1.4 + std::max(0., s.spread) + std::max(std::abs(s.x), std::abs(s.y))) * k + 1, [&](double i, double j, uint8_t* to) {
      over(to, p.c, p.c[3] * cover(i, j, X + s.x * k - by, Y + s.y * k - by, W + 2 * by, H + 2 * by, R + by, s.blur * k) * (1 - cover(i, j, X, Y, W, H, R, 0)));
    });
  }
  c.save();
  c.fillStyle = background;
  c.beginPath();
  c.roundRect(x, y, w, h, r);
  c.fill();
  c.restore();
  for (auto& s : shadows) {
    if (!s.inset) continue;
    const Paint p(s.color);
    const double by = s.spread * k;
    each(1, [&](double i, double j, uint8_t* to) {
      over(to, p.c, p.c[3] * cover(i, j, X, Y, W, H, R, 0) * (1 - cover(i, j, X + s.x * k + by, Y + s.y * k + by, W - 2 * by, H - 2 * by, R - by, s.blur * k)));
    });
  }
}

void Piece::draw(const std::string& key, const std::function<void(Canvas&)>& paint) {
  if (picture && key == shown && drawn == screen.scale) return;
  shown = key;
  drawn = screen.scale;
  Canvas c(int(std::ceil((w + 2 * edge) * screen.scale)), int(std::ceil((h + 2 * edge) * screen.scale)));
  c.setTransform(screen.scale, 0, 0, screen.scale, edge * screen.scale, edge * screen.scale);
  paint(c);
  picture = T::CanvasTexture(c, false);
  picture->mipmaps = false;
}
void Piece::show(double x, double y, double alpha, double turn, double px, double py) const {
  if (!picture) return;
  const double k = screen.scale, X = (x - edge) * k, Y = (y - edge) * k;
  // On whole pixels, so letters stay sharp.
  put(turn ? X : util::round(X), turn ? Y : util::round(Y), picture->width, picture->height, alpha, turn, (px + edge) * k, (py + edge) * k);
}
void Piece::stretch(double x, double y, double w, double h, double alpha) const {
  if (picture) put(x * screen.scale, y * screen.scale, w * screen.scale, h * screen.scale, alpha, 0, 0, 0);
}
void Piece::put(double x, double y, double w, double h, double alpha, double turn, double px, double py) const {
  if (alpha <= 0) return;
  static const auto map = T::ref<T::Tex>({});
  static const auto place = T::ref<T::Vector4>({}), pivot = T::ref<T::Vector4>({}), size = T::ref<T::Vector4>({});
  static const T::Mat m =
      T::ShaderMaterial(R"(
    varying vec2 st;uniform vec4 place,pivot,size;
    void main(){
     st=position.xy*.5+.5;vec2 p=vec2(st.x,1.-st.y)*place.zw-pivot.xy;
     p=mat2(pivot.z,pivot.w,-pivot.w,pivot.z)*p+pivot.xy+place.xy;
     gl_Position=vec4(p.x/size.x*2.-1.,1.-p.y/size.y*2.,0.,1.);
    })",
                        "varying vec2 st;uniform sampler2D map;uniform vec4 size;void main(){gl_FragColor=texture(map,st)*vec4(1.,1.,1.,size.z);}",
                        {{"map", map}, {"place", place}, {"pivot", pivot}, {"size", size}}, {.transparent = true, .depthWrite = false, .depthTest = false, .fog = false});
  map->value = picture;
  place->value.set(x, y, w, h);
  pivot->value.set(px, py, std::cos(turn), std::sin(turn));
  const T::Target* to = screen.target;
  size->value.set(to ? to->width : T::renderer.width, to ? to->height : T::renderer.height, alpha, 0);
  T::renderer.quad(m, to);
}
void showPicture(const T::Tex& picture, double x, double y, double w, double h, double radius, double alpha) {
  static const auto map = T::ref<T::Tex>({});
  static const auto place = T::ref<T::Vector4>({}), size = T::ref<T::Vector4>({});
  static const T::Mat m = T::ShaderMaterial(R"(
    varying vec2 at;uniform vec4 place,size;
    void main(){
     at=vec2(position.x*.5+.5,.5-position.y*.5)*place.zw;vec2 p=at+place.xy;
     gl_Position=vec4(p.x/size.x*2.-1.,1.-p.y/size.y*2.,0.,1.);
    })",
                                            R"(
    varying vec2 at;uniform sampler2D map;uniform vec4 place,size;
    void main(){
     vec2 d=abs(at-place.zw*.5)-place.zw*.5+size.w;
     float edge=length(max(d,0.))+min(max(d.x,d.y),0.)-size.w;
     vec3 x=texture(map,vec2(at.x/place.z,1.-at.y/place.w)).rgb;
     x=mix(12.92*x,1.055*pow(x,vec3(1./2.4))-.055,step(.0031308,x));
     gl_FragColor=vec4(x,size.z*clamp(.5-edge,0.,1.));
    })",
                                            {{"map", map}, {"place", place}, {"size", size}}, {.transparent = true, .depthWrite = false, .depthTest = false, .fog = false});
  const double k = screen.scale;
  map->value = picture;
  place->value.set(x * k, y * k, w * k, h * k);
  const T::Target* to = screen.target;
  size->value.set(to ? to->width : T::renderer.width, to ? to->height : T::renderer.height, alpha, radius * k);
  T::renderer.quad(m, to);
}
