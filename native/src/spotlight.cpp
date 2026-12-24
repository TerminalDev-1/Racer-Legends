#include "spotlight.hpp"
#include "traffic.hpp"

constexpr double TALL = 90;
Spotlight::Spotlight(T::Scene& scene, std::function<T::Geometry(const Car&)> shell) : shellOf(std::move(shell)) {
  person = T::CapsuleGeometry(0.36, 1.15, 6, 16).translate(0, 0.94, 0);
  const auto pole = T::PlaneGeometry(1, TALL).translate(0, TALL / 2, 0), hoop = T::RingGeometry(0.82, 1, 48).rotateX(-PI / 2);
  for (int i = 0; i < 4; i++) {
    Mark m;
    for (int k = 0; k < 2; k++) m.tone[k] = T::ref(T::Color(AMBER)), m.power[k] = T::ref(1.);
    m.time = T::ref(0.);
    m.body = T::Mesh(person, T::ShaderMaterial(R"(varying vec3 n,v;void main(){vec4 p=modelViewMatrix*vec4(position+normal*.035,1.);
      n=normalize(mat3(viewMatrix*modelMatrix)*normal);v=normalize(-p.xyz);gl_Position=projectionMatrix*p;})",
                                               R"(uniform vec3 tone;uniform float power;varying vec3 n,v;
      void main(){float rim=1.-abs(dot(normalize(n),normalize(v)));gl_FragColor=vec4(tone,power*(.2+.8*rim*rim));})",
                                               {{"tone", m.tone[0]}, {"power", m.power[0]}}, {.transparent = true, .depthWrite = false, .depthTest = false, .fog = false}));
    m.beam = T::Mesh(pole, T::ShaderMaterial("varying vec2 at;void main(){at=uv;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}",
                                             R"(uniform vec3 tone;uniform float power,time;varying vec2 at;
      void main(){float side=max(0.,1.-abs(at.x*2.-1.));float a=pow(side,1.6)+.9*smoothstep(.82,1.,side);
      a*=pow(max(0.,1.-at.y),1.25)*(.82+.18*sin(at.y*70.-time*7.));gl_FragColor=vec4(tone*(1.+side*.6),a*power);})",
                                             {{"tone", m.tone[1]}, {"power", m.power[1]}, {"time", m.time}},
                                             {.side = T::DoubleSide, .transparent = true, .depthWrite = false, .fog = false, .blending = T::AdditiveBlending}));
    m.ring = T::Mesh(hoop, T::MeshBasicMaterial({.side = T::DoubleSide, .transparent = true, .depthWrite = false}));
    m.body->renderOrder = 7;
    m.beam->renderOrder = m.ring->renderOrder = 6;
    for (auto& o : {m.body, m.beam, m.ring}) {
      o->frustumCulled = false;
      o->visible = false;
      o->noReflection = true;
      scene.add(o);
    }
    marks.push_back(std::move(m));
  }
}
void Spotlight::hide() {
  for (auto& m : marks) m.body->visible = m.beam->visible = m.ring->visible = false;
}
void Spotlight::update(const std::vector<Sought>& found, double time, double day, const T::Vector3& eye) {
  hide();
  for (size_t i = 0; i < std::min(found.size(), marks.size()); i++) {
    const auto& [at, car, color, main, text, away] = found[i];
    Mark& m = marks[i];
    const double pulse = 0.5 + 0.5 * std::sin(time * 6), gone = std::hypot(at.x - eye.x, at.z - eye.z),
                 // Nobody needs help to find what is right in front of them.
        apart = util::smoothstep(gone, 5, 16);
    m.body->visible = m.beam->visible = m.ring->visible = true;
    m.body->geometry = car ? shellOf(*car) : person;
    m.body->position.set(at.x, 0, at.z);
    m.body->rotation.y = std::isnan(at.yaw) ? 0 : at.yaw;
    for (auto& t : m.tone) t->value = T::Color(color);
    m.power[0]->value = (main ? 0.5 + 0.3 * pulse : 0.4) * apart;
    m.beam->position.set(at.x, car ? 1.5 : 1.9, at.z);
    m.beam->rotation.y = std::atan2(eye.x - at.x, eye.z - at.z);
    // As wide on the screen from far away as it is from close by.
    m.beam->scale.x = std::max(car ? 1.6 : 0.8, gone * 0.022);
    m.time->value = time;
    m.power[1]->value = (main ? 1 : 0.6) * (0.5 + 0.5 * day) * apart;
    m.ring->position.set(at.x, 0.07, at.z);
    const double size = (car ? 3.1 : 0.9) + (main ? 0.35 * pulse : 0);
    m.ring->scale.set(size, size, size);
    m.ring->materials[0]->color = T::Color(color);
    m.ring->materials[0]->opacity = main ? 0.9 : 0.5;
  }
}
void Spotlight::tags(const std::vector<Sought>& found, const T::Camera& cam, double yaw, const Panels& on) {
  const double wide = screen.w, low = screen.h;
  std::vector<P> taken;
  for (size_t i = 0; i < std::min(found.size(), marks.size()); i++) {
    const auto& [at, car, color, main, text, away] = found[i];
    if (away < 7) continue;
    Mark& m = marks[i];
    T::Vector3 p = T::Vector3(at.x, car ? 2.5 : 2.35, at.z).applyMatrix4(cam.matrixWorldInverse);
    const bool behind = p.z > -0.5;
    p.applyMatrix4(cam.projectionMatrix);
    // Straight behind is at the bottom, not in the middle.
    const double x = behind ? -p.x : p.x, y = behind ? -1.5 : p.y;
    const std::string far = std::to_string(int(util::round(away))) + " m", font = std::string("700 ") + (main ? "24" : "19") + "px \"Barlow Condensed\"",
                      small = std::string("600 ") + (main ? "16" : "15") + "px Barlow";
    Canvas ruler(1, 1);
    ruler.font = font;
    const double name = ruler.measureText(text) + 16;
    ruler.font = small;
    const double room = std::max(ruler.measureText("888 m"), ruler.measureText(far)), badge = main ? 30 : 25, h = badge + 9;
    // The arrow is not always there, but there has to be room for it.
    const double half = (5 + 31 + name + 8 + room + 10) / 2, left = half + 18, top = std::max(142., on.top + 44), bottom = low - 118;
    double sx = (x + 1) / 2 * wide, sy = (1 - y) / 2 * low;
    const bool out = behind || sx < left || sx > wide - left || sy < 0 || sy > low;
    sx = std::max(left, std::min(wide - left, sx));
    sy = std::max(top, std::min(bottom, sy));
    if (on.radar.there() && sx > on.radar.left - left && sy < on.radar.bottom + 56) {
      if (out)
        sy = on.radar.bottom + 56;
      else
        sx = std::min(sx, on.radar.left - left);
    }
    if (sx < on.purse.right + left && sy < on.purse.bottom + 48) sy = on.purse.bottom + 48;
    // Neither do they cover the dial or the name of the street.
    if (on.dial.there() && sx > on.dial.left - left && sy > on.dial.top - 14) sy = on.dial.top - 14;
    if (on.street.there() && sx < on.street.right + left && sy > on.street.top - 10) sy = on.street.top - 10;
    if (on.talk.there() && sx > on.talk.left - left && sy > on.talk.top - 30) sy = on.talk.top - 30;
    // What the keys do is written in the middle, so go round that.
    const double aside = 236 + half;
    if (sy > low - 262 && std::abs(sx - wide / 2) < aside) {
      // A narrow window has no room beside them, only above.
      if (aside + left > wide / 2)
        sy = low - 262;
      else
        sx = wide / 2 + (sx < wide / 2 ? -aside : aside);
      sy = std::min(sy, low - 190);
    }
    // Two in the same corner stand on top of each other.
    while (util::some(taken, [&](const P& o) { return std::abs(o.x - sx) < 175 && std::abs(o.z - sy) < 42; }))
      sy += sx < on.purse.right + left && sy < on.purse.bottom + 220 ? 44 : -44;
    taken.push_back({sx, sy});
    char tone[8];
    std::snprintf(tone, sizeof tone, "#%06x", unsigned(color));
    const double shift = out ? 31 : 0, w = 5 + shift + name + 8 + room + 10;
    m.tag.w = w, m.tag.h = h;
    m.tag.draw(text + far + tone + (main ? "!" : "") + (out ? ">" : ""), [&](Canvas& c) {
      box(c, 0, 0, w, h, 9, slabPaint(0, h), slabSmall);
      box(c, 5 + shift, 4, name, badge, 6, tone, {{true, 0, 1, 0, 0, "#ffffff80"}});
      c.font = font;
      c.fillStyle = "#14191c";
      c.fillText(text, 13 + shift, main ? 27 : 23);
      c.font = small;
      c.fillText(far, 5 + shift + name + 8, main ? 25 : 22);
    });
    m.tag.show(sx - w / 2, sy - h);
    if (!out) continue;
    const double way = std::atan2(cam.position.x - at.x, cam.position.z - at.z) - yaw;
    m.needle.draw(tone, [&](Canvas& c) {
      c.translate(13, 13);
      c.beginPath();
      c.moveTo(0, -8), c.lineTo(7.1, 6.3), c.lineTo(0, 2.4), c.lineTo(-7.1, 6.3);
      c.closePath();
      c.fillStyle = tone;
      c.fill();
      c.strokeStyle = "#0b121680";
      c.lineWidth = 1;
      c.stroke();
    });
    m.needle.show(sx - w / 2 + 5.5, sy - h / 2 - 13, 1, -way, 13, 13);
  }
}
