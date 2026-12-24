#include "broadcast.hpp"
#include "career.hpp"
#include "world.hpp"
#include <utility>

constexpr int W = 960, H = 540;
constexpr P RIVER{-34, 30}, STREET{180, 120};
Broadcast::Broadcast(Newsroom& n, T::Scene& c, const std::vector<Door>& doors, Info i)
    : news(n), city(c), info(std::move(i)), sent(W, H, T::Texture::srgb), wall(1536, 448, T::Texture::srgb), raw(640, 360, T::Texture::half, true, 4) {
  // Stories without a picture get one of the place from the air.
  const auto site = [&](int style) {
    const auto* d = util::find(doors, [&](auto& o) { return o.style == style; });
    return d ? P{d->x, d->z} : STREET;
  };
  places = {{"pad-motors", site(DEALER)}, {"trial", site(COURT)}, {"pad-river", RIVER}, {"dive", RIVER}, {"boats", RIVER}, {"fire", RIVER}, {"escape", RIVER}};
  chopper.fov = 34, chopper.aspect = 16.0 / 9, chopper.near = 1, chopper.far = 900;
  chopper.updateProjectionMatrix();
  T::renderer.clear(&sent, T::Color(0));
}
// Built the first time a camera in there is needed.
Studio& Broadcast::room() {
  if (!built) built = studio(wall.texture, sent.texture, [this]() -> const Newsroom::Slot& { return news.program(); });
  return *built;
}
const T::Target* Broadcast::photo(const Report& s) const {
  const auto p = album.find(s.id);
  return p == album.end() ? nullptr : p->second.target.get();
}
const Canvas* Broadcast::picture(const Report& s) const {
  const auto p = album.find(s.id);
  return p == album.end() ? nullptr : p->second.copy.get();
}
void Broadcast::photograph(const Report& story, const T::Tex& frame) {
  Photo p;
  p.target = std::make_unique<T::Target>(640, 360, T::Texture::srgb);
  cover(p.target.get(), frame, 0, 0, 640, 360);
  p.copy = T::renderer.read(*p.target);
  album[story.id] = std::move(p);
  std::erase_if(album, [&](auto& e) { return !util::some(news.stories, [&](auto& s) { return s.id == e.first; }); });
  photos++;
}
// ---- Pictures ----------------------------------------------------------------------
void Broadcast::shoot(T::Scene& what, T::Camera& eye) {
  auto& r = T::renderer;
  if (&what == &city) {
    // The shadows are the ones the game itself has just drawn.
    bool was[3];
    for (int i = 0; i < 3; i++) was[i] = std::exchange(r.cascades[i].needsUpdate, false);
    r.prepare(what, eye);
    r.render(what, eye, &raw);
    for (int i = 0; i < 3; i++) r.cascades[i].needsUpdate = was[i];
  } else {
    if (!shade.map) shade.map = std::make_shared<T::Target>(2048, 2048, T::Texture::depth, true);
    std::swap(shade, r.cascades[0]);
    built->light();
    r.prepare(what, eye);
    r.render(what, eye, &raw);
    std::swap(shade, r.cascades[0]);
  }
}
static const char* const onto = R"(
  varying vec2 st;uniform vec4 place,size;
  void main(){st=position.xy*.5+.5;vec2 p=vec2(st.x,1.-st.y)*place.zw+place.xy;gl_Position=vec4(p.x/size.x*2.-1.,1.-p.y/size.y*2.,0.,1.);})";
void Broadcast::cover(const T::Target* to, const T::Tex& picture, double x, double y, double w, double h, double zoom, double px, double gain) const {
  static const auto map = T::ref<T::Tex>({});
  static const auto place = T::ref<T::Vector4>({}), size = T::ref<T::Vector4>({}), crop = T::ref<T::Vector4>({});
  static const T::Mat m =
      T::ShaderMaterial(onto, R"(
    varying vec2 st;uniform sampler2D map;uniform vec4 crop,size;
    void main(){
     // Sixteen looks per dot, because the photo is smaller than the frame it is of.
     vec2 s=crop.xy+st*crop.zw,d=vec2(dFdx(s.x),dFdy(s.y))*.25;vec3 x=vec3(0.);
     for(int i=0;i<16;i++)x+=min(texture(map,s+d*(vec2(i%4,i/4)-1.5)).rgb,12.);
     x/=16.;
     if(size.z>0.){x*=size.z;x=pow(clamp((x*(2.51*x+.03))/(x*(2.43*x+.59)+.14),0.,1.),vec3(1./2.2));}
     else if(size.w>0.)x=mix(12.92*x,1.055*pow(x,vec3(1./2.4))-.055,step(.0031308,x));
     gl_FragColor=vec4(x,1.);
    })",
                        {{"map", map}, {"place", place}, {"size", size}, {"crop", crop}}, {.transparent = true, .depthWrite = false, .depthTest = false, .fog = false});
  const double k = std::max(w / picture->width, h / picture->height) * zoom, sw = w / k / picture->width, sh = h / k / picture->height;
  map->value = picture;
  place->value.set(x, y, w, h);
  // A picture that is stored for the screen comes out of the card as light.
  size->value.set(to->width, to->height, gain, picture->format == T::Texture::srgb);
  crop->value.set((1 - sw) * px, (1 - sh) / 2, sw, sh);
  T::renderer.quad(m, to);
}
// For stories nobody has a picture of: slanted bands that drift across.
void Broadcast::backdrop(const T::Target* to, double x, double y, double w, double h, double time) const {
  static const auto place = T::ref<T::Vector4>({}), size = T::ref<T::Vector4>({});
  static const T::Mat m = T::ShaderMaterial(onto, R"(
    varying vec2 st;uniform vec4 place,size;
    void main(){
     vec2 wh=place.zw,p=vec2(st.x,1.-st.y)*wh;
     float t=dot(p,wh)/dot(wh,wh);
     vec3 c=t<.6?mix(vec3(20.,34.,63.),vec3(12.,20.,38.),t/.6):mix(vec3(12.,20.,38.),vec3(74.,15.,28.),(t-.6)/.4);
     c/=255.;
     float along=p.x-(wh.y-p.y)*.5;
     for(int i=0;i<9;i++){
      float at=mod(float(i)*wh.x*.21+size.z*14.,wh.x+wh.y*2.)-wh.y;
      float in_=clamp(along-at+.5,0.,1.)*clamp(at+wh.x*.07-along+.5,0.,1.);
      c=i%3>0?mix(c,vec3(1.),.031*in_):mix(c,vec3(.878,.141,.235),.133*in_);
     }
     gl_FragColor=vec4(c,1.);
    })",
                                            {{"place", place}, {"size", size}}, {.transparent = true, .depthWrite = false, .depthTest = false, .fog = false});
  place->value.set(x, y, w, h);
  size->value.set(to->width, to->height, time, 0);
  T::renderer.quad(m, to);
}
// ---- Graphics ----------------------------------------------------------------------
static std::string font(double size, int weight = 800) { return std::to_string(weight) + " " + T::fixed(size) + "px Barlow Condensed"; }
static void fit(Canvas& c, const std::string& text, double width, double size, int weight) {
  do c.font = font(size, weight);
  while (c.measureText(text) > width && --size > 12);
}
void Broadcast::fill(double x, double y, double w, double h, const char* color, double alpha) {
  plain.draw(color, [&](Canvas& c) {
    c.fillStyle = color;
    c.fillRect(0, 0, 8, 8);
  });
  plain.stretch(x, y, w, h, alpha);
}
void Broadcast::lower(const Newsroom::Slot& p, double time) {
  using Slot = Newsroom::Slot;
  const bool live = !!news.live;
  const double slide = 1 - std::min(1., p.t * 3);
  const std::string line = live                      ? (p.shot == Slot::live ? news.live->title : p.story.headline)
                           : p.shot == Slot::weather ? world->city + std::string(" · ") + info.weather()
                                                     : p.story.headline;
  const std::string kind = live ? "BREAKING NEWS" : p.shot == Slot::weather ? "WEATHER" : p.story.kicker;
  title.draw(line + kind, [&](Canvas& c) {
    c.fillStyle = live ? "#d3152c" : "#c81e33";
    c.fillRect(44, 0, live ? 190 : 150, 34);
    c.fillStyle = "#fff";
    c.font = font(25, 900);
    c.fillText(kind, 56, 26);
    c.fillStyle = "#f7f8fa";
    c.fillRect(44, 34, W - 88, 62);
    c.fillStyle = "#0d1524";
    fit(c, line, W - 124, 42, 800);
    c.fillText(line, 60, 79);
  });
  title.show(-W * slide * slide * slide, H - 148);
  // The ticker along the bottom.
  std::string all;
  for (auto& s : news.rundown())
    for (const char c : s.headline + "     •     ") all += c >= 'a' && c <= 'z' ? char(c - 32) : c;
  if (static std::string measured; measured != all) {
    Canvas c(8, 8);
    c.font = font(24, 700);
    strip.w = std::ceil(c.measureText(all));
    measured = all;
  }
  strip.draw(all, [&](Canvas& c) {
    c.fillStyle = "#dfe6ee";
    c.font = font(24, 700);
    c.fillText(all, 0, 30);
  });
  fill(0, H - 44, W, 44, "#0b1220");
  for (double x = 130 - std::fmod(time * 78, strip.w); x < W; x += strip.w) strip.show(x, H - 44);
  const std::string hour = info.clock();
  clock.draw(hour, [&](Canvas& c) {
    c.fillStyle = "#0b1220";
    c.fillRect(0, 0, 118, 44);
    c.fillStyle = "#c81e33";
    c.fillRect(0, 0, 112, 44);
    c.fillStyle = "#fff";
    c.font = font(26, 900);
    c.fillText(hour, 24, 31);
  });
  clock.show(0, H - 44);
  // Corner: the station, and whether it is live.
  bug.draw("", [&](Canvas& c) {
    c.fillStyle = "#c81e33";
    c.fillRect(0, 0, 92, 42);
    c.fillStyle = "#fff";
    c.font = "italic " + font(34, 900);
    c.fillText("RLN", 16, 34);
  });
  bug.show(W - 132, 26);
  if (!live) return;
  const bool bright = std::sin(time * 5) > -0.3;
  badge.draw(bright ? "1" : "0", [&](Canvas& c) {
    c.fillStyle = bright ? "#e3162f" : "#7c0d1b";
    c.fillRect(0, 0, 84, 38);
    c.fillStyle = "#fff";
    c.font = font(28, 900);
    c.fillText("LIVE", 16, 29);
  });
  badge.show(40, 26);
  if (p.shot != Slot::live) return;
  sky.draw(hour, [&](Canvas& c) {
    c.fillStyle = "#000a";
    c.fillRect(0, 0, 190, 38);
    c.fillStyle = "#fff";
    c.font = font(22, 700);
    c.fillText("RLN SKY 1  " + hour, 14, 27);
  });
  sky.show(124, 26);
}
void Broadcast::compose(const Newsroom::Slot& p, double time) {
  using Slot = Newsroom::Slot;
  const T::Target* shown = p.shot == Slot::weather ? nullptr : photo(p.story);
  if (p.shot == Slot::photo && shown)
    cover(&sent, shown->texture, 0, 0, W, H, 1.05 + p.t * 0.012, 0.5 + 0.04 * std::sin(p.t * 0.3));
  else
    cover(&sent, raw.texture, 0, 0, W, H, 1, 0.5, p.shot == Slot::live || p.shot == Slot::photo ? 0.72 : 0.95);
  if (p.shot == Slot::anchor) {
    // The picture over the shoulder.
    const double x = p.who ? 70 : W - 70 - 350;
    fill(x - 4, 92, 358, 206, "#fff");
    if (shown)
      cover(&sent, shown->texture, x, 96, 350, 198);
    else {
      backdrop(&sent, x, 96, 350, 198, time);
      word.draw(p.story.kicker, [&](Canvas& c) {
        c.textAlign = "center";
        fit(c, p.story.kicker, 350 * 0.8, 198 * 0.42, 900);
        c.fillStyle = "#ffffff";
        c.fillText(p.story.kicker, 175, 198 * 0.6);
      });
      word.show(x, 96);
    }
  } else if (p.shot == Slot::weather) {
    const std::string hour = info.clock(), now = info.weather(), next = "Next: " + info.forecast();
    card.draw(hour + now + next, [&](Canvas& c) {
      c.fillStyle = "#0d1524d8";
      c.fillRect(0, 0, 270, 250);
      c.fillStyle = "#fff";
      c.font = font(34, 800);
      c.fillText(world->city, 22, 44, 226);
      c.font = font(84, 800);
      c.fillText(hour, 22, 130);
      c.font = font(44, 700);
      c.fillStyle = "#ffd25e";
      c.fillText(now, 22, 190);
      c.fillStyle = "#b9c6d8";
      c.font = font(24, 600);
      c.fillText(next, 22, 230);
    });
    card.show(W - 330, 96);
  }
  lower(p, time);
}
// Behind the anchors: the story, very large.
void Broadcast::backwall(const Newsroom::Slot& p, double time) {
  const Report& story = p.shot == Newsroom::Slot::weather ? news.rundown()[0] : p.story;
  screen.target = &wall;
  if (const T::Target* shown = photo(story)) {
    cover(&wall, shown->texture, 0, 0, wall.width, wall.height, 1.1, 0.5);
    fill(0, 0, wall.width, wall.height, "#07102a", 0.55);
  } else
    backdrop(&wall, 0, 0, wall.width, wall.height, time);
  const char* under = news.live ? "LIVE" : "NEWS";
  logos.draw(under, [&](Canvas& c) {
    c.textAlign = "center";
    for (const double x : {256., 1280.}) {
      c.fillStyle = "#ffffff";
      c.font = "italic " + font(120, 900);
      c.fillText("RLN", x, 200);
      c.fillStyle = "#e0243c";
      c.fillRect(x - 130, 232, 260, 10);
      c.fillStyle = "#fff";
      c.font = font(54, 700);
      c.fillText(under, x, 300);
    }
  });
  logos.show(0, 0, 0.92);
}
void Broadcast::update(double dt, double time, double rate, const Focus& focus) {
  using Slot = Newsroom::Slot;
  if (!rate && !first) return;
  wait -= dt;
  if (wait > 0) return;
  wait = 1 / (rate ? rate : 1);
  first = false;
  const Slot p = news.program();
  swing += wait * 0.05;
  // Everything below is measured in dots of the picture that is sent.
  const Screen window = std::exchange(screen, {1, W, H, &sent});
  if (p.shot == Slot::photo && !photo(p.story)) {
    const auto known = places.find(p.story.kind.empty() ? p.story.id : p.story.kind);
    const bool filed = p.story.at || known != places.end();
    const P at = p.story.at ? *p.story.at : filed ? known->second : STREET;
    const double a = 0.9 + p.t * 0.035, far = !filed || (at.x == RIVER.x && at.z == RIVER.z) ? 78 : 118;
    chopper.position.set(at.x + std::sin(a) * far, far * 0.55, at.z + std::cos(a) * far);
    chopper.lookAt({at.x, 4, at.z});
    chopper.updateMatrixWorld();
    info.reveal(chopper.position);
    shoot(city, chopper);
  } else if (p.shot == Slot::live) {
    // Slowly round them, high enough to clear the roofs.
    const double wide = 34 + 5 * std::sin(swing * 2);
    const T::Vector3& at = focus.at;
    chopper.position.set(at.x + std::sin(swing) * wide, at.y + 40, at.z + std::cos(swing) * wide);
    chopper.lookAt({at.x + 0.5 * std::sin(time * 1.1), at.y + 0.5, at.z + 0.4 * std::sin(time * 0.8)});
    chopper.updateMatrixWorld();
    focus.show(true);
    shoot(city, chopper);
    focus.show(false);
  } else if (p.shot != Slot::photo) {
    backwall(p, time);
    Studio& set = room();
    set.avatar->draw(nullptr, false, 0);
    set.people(time, p);
    shoot(set.scene, set.shot(p));
  }
  screen.target = &sent;
  compose(p, time);
  screen = window;
}
