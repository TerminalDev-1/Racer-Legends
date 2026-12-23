#include "../engine/gl.hpp"
#include "cinema.hpp"
#include "../platform/platform.hpp"
#include "glsl/cinema.hpp"
#include "river.hpp"

using F = T::Texture;
static T::Mat pass(const std::string& fragment, const T::Uniforms& u, const std::string& vertex = glsl::passVertex) {
  return T::ShaderMaterial(vertex, "varying vec2 st;\n" + fragment, u, {.depthWrite = false, .depthTest = false, .fog = false});
}
static T::Ref<T::Tex> picture(const T::Tex& t) { return T::ref<T::Tex>(t); }

Cinema::Cinema(T::Scene& s, T::Camera& c, const T::Object3D& st, Pavement& p, const T::Object3D& vehicle, const T::Object3D& inside, Atmosphere& a, Ocean& w)
    : scene(s), camera(c), street(st), car(vehicle), cabin(inside), pavement(p), sky(a), water(w), frame(8, 8, F::half, true, 2, true), road(8, 8, F::half, true), shafts(8, 8, F::half), smoothShafts(8, 8, F::half), finished(8, 8, F::rgba), corners(8, 8, F::rgba) {
  // Five shrinking copies carry the glow. Together they cost a third of the
  // pixels of one full-size pass.
  for (int i = 0; i < 5; i++) down.push_back(std::make_shared<T::Target>(8, 8, F::half));
  for (int i = 0; i < 4; i++) up.push_back(std::make_shared<T::Target>(8, 8, F::half));
  pavement.reflection->value = road.texture;
  water.mirrorMap->value = road.texture;
  const auto depth = picture(frame.depthTexture), color = picture(frame.texture);
  shrink.material = pass(glsl::shrink, {{"src", shrink.src}, {"texel", shrink.texel}, {"first", shrink.first}});
  grow.material = pass(glsl::grow, {{"src", grow.src}, {"base", grow.base}, {"texel", grow.texel}});
  settle.src->value = shafts.texture;
  settle.material = pass(glsl::settle, {{"src", settle.src}, {"texel", settle.texel}});
  ray = pass(glsl::ray, {{"src", color}, {"zBuffer", depth}, {"sun", sun}, {"aspect", aspect}});
  contact = pass(glsl::contact, {{"zBuffer", depth}, {"pixels", size}, {"zRange", zRange}, {"murky", murky}, {"slant", slant}});
  T::Uniforms g{{"colorBuffer", color}, {"zBuffer", depth}, {"bloomMap", picture(up[0]->texture)}, {"shaftMap", picture(smoothShafts.texture)}, {"shaftColor", shaftColor}, {"exposure", exposure}, {"pixels", size}, {"zRange", zRange}, {"day", sky.uniforms.day},
                {"warm", sky.uniforms.warm}, {"clock", sky.uniforms.time}, {"windshield", windshield}, {"aoMap", picture(corners.texture)}, {"sunAt", sunAt}, {"sunTint", sunTint}, {"sunRay", sky.uniforms.sunDir}, {"air", air}, {"before", before}, {"eye", eye}, {"streak", streak}};
  for (int i = 0; i < 3; i++) corner[i] = T::ref<T::Vector3>({}), g["corner[" + std::to_string(i) + "]"] = corner[i];
  grade = pass(glsl::grade, g, glsl::gradeVertex);
  present.src->value = finished.texture;
  present.first->value = 0.5;
  present.material = pass(glsl::present, {{"src", present.src}, {"texel", present.texel}, {"sharp", present.first}, {"clock", sky.uniforms.time}});
}
// Things that would only cost time, or get in the way, in a reflection.
void Cinema::hide(bool on) {
  if (on) {
    hidden = util::filter(scene.root->children, [](auto& o) { return o->visible && o->noReflection; });
    for (auto& o : hidden) o->visible = false;
  } else
    for (auto& o : hidden) o->visible = true;
}
void Cinema::develop(bool room) {
  auto& r = T::renderer;
  const T::Target* src = &frame;
  for (int i = 0; i < 5; i++) {
    shrink.src->value = src->texture;
    shrink.texel->value.set(1.0 / src->width, 1.0 / src->height);
    shrink.first->value = !i;
    r.pass(shrink.material, down[size_t(i)].get());
    src = down[size_t(i)].get();
  }
  for (size_t i = 4; i-- > 0;) {
    grow.src->value = src->texture;
    grow.base->value = down[i]->texture;
    grow.texel->value.set(1.0 / src->width, 1.0 / src->height);
    r.pass(grow.material, up[i].get());
    src = up[i].get();
  }
  // Light shafts fade in as the sun nears the view and hide behind cloud.
  const auto& u = sky.uniforms;
  const T::Vector3 rays = u.sunDir->value, direction = camera.direction();
  const double warm = u.warm->value, day = u.day->value, mist = u.mist->value;
  const T::Vector3 seen = (rays * 500 + camera.position).applyMatrix4(camera.projectionMatrix * camera.matrixWorldInverse);
  const double strength = room || rays.y < -0.06 ? 0 : util::smoothstep(direction.dot(rays), 0.35, 0.85) * (1 - mist) * day;
  const double x = seen.x * 0.5 + 0.5, y = seen.y * 0.5 + 0.5, inside = util::least(x, 1 - x, y, 1 - y);
  sunAt->value.set(x, y, strength ? util::smoothstep(inside, 0, 0.04) : 0, camera.aspect);
  sunTint->value.set(1, 0.9 - 0.34 * warm, 0.74 - 0.52 * warm);
  if (strength > 0.01) {
    sun->value.set(x, y, strength);
    aspect->value = camera.aspect;
    r.pass(ray, &shafts);
    settle.texel->value.set(1.0 / shafts.width, 1.0 / shafts.height);
    r.pass(settle.material, &smoothShafts);
  } else r.clear(&smoothShafts, T::Color(0));
  shaftColor->value.set(0.3 + 0.5 * warm, 0.27 + 0.18 * warm, 0.22 - 0.06 * warm);
  exposure->value = r.exposure;
  // The view ray of any pixel, one metre deep.
  const double lean = std::tan(camera.fov * PI / 360);
  const double* e = camera.matrixWorld.e;
  corner[0]->value = direction;
  corner[1]->value = T::Vector3{e[0], e[1], e[2]} * (lean * camera.aspect);
  corner[2]->value = T::Vector3{e[4], e[5], e[6]} * lean;
  const double haze = room ? 0 : day * (1 - 0.8 * u.cover->value) * (1 - mist) * util::smoothstep(rays.y, -0.02, 0.12);
  air->value = T::Vector3{1, 0.86 - 0.36 * warm, 0.66 - 0.5 * warm} * (haze * (0.3 + 0.5 * warm));
  // Under water, shade in far corners would show through the murk.
  murky->value = camera.position.y < WATER;
  zRange->value.set(camera.near, camera.far);
  slant->value.set(lean * camera.aspect, lean);
  r.pass(contact, &corners);
  // Where everything was a moment ago, for the blur of speed.
  const double moved = eye->value.distanceTo(camera.position);
  eye->value = camera.position;
  before->value = earlier;
  streak->value = room || moved > 3 || moved < 0.12 ? 0 : 0.55 * util::smoothstep(moved, 0.12, 0.4);
  earlier = camera.projectionMatrix * camera.matrixWorldInverse;
  r.pass(grade, &finished);
  r.pass(present.material, nullptr);
}
void Cinema::render(T::Scene* room) {
  // Quality follows the real cost of a frame on the graphics card.
  if (asking) {
    GLint ready = 0;
    glGetQueryObjectiv(query, GL_QUERY_RESULT_AVAILABLE, &ready);
    if (ready) {
      GLuint64 ns = 0;
      glGetQueryObjectui64v(query, GL_QUERY_RESULT, &ns);
      const double ms = double(ns) / 1e6;
      if (ms < 200) cost = cost ? cost + (ms - cost) * 0.12 : ms;
      asking = false;
    }
  }
  const bool measure = !asking && !(++ticks % 6);
  if (!query) glGenQueries(1, &query);
  if (measure) glBeginQuery(GL_TIME_ELAPSED, query);
  draw(room);
  if (measure) glEndQuery(GL_TIME_ELAPSED), asking = true;
}
void Cinema::draw(T::Scene* room) {
  auto& r = T::renderer;
  // Avoid resolution changes for isolated compilation or loading spikes.
  const double now = platform::now(), elapsed = (now - then) * 1000;
  then = now;
  if (!room && elapsed < 2000) {
    // Saving power makes frames cheaper, so it only ends once there is room to
    // spare. Otherwise the picture would keep switching back and forth.
    missed = util::clamp(missed + (cost > (saving ? 14 : 27) ? 1 : -0.25), 0, 24);
    if (missed >= 10) saving = true;
    if (missed == 0) saving = false;
  }
  if (elapsed < 150) {
    slow += cost > 15.5;
    fast += cost < 11.5;
    if (++frames >= 90) {
      scale = slow > 62 ? std::max(0.72, scale - 0.14) : fast > 85 ? std::min(1.0, scale + 0.14) : scale;
      frames = slow = fast = 0;
    }
  }
  windshield->value = !room && cabin->visible ? sky.climate.rain : 0;
  const bool lean = saving && !room;
  const double most = std::min(1.0, std::sqrt(2304000.0 / (double(r.width) * r.height)));
  const double resolution = most * sharpest * (lean ? 0.66 : r.height > 720 ? 0.86 * scale : 1);
  const int w = std::max(16, int(util::round(r.width * resolution))), h = std::max(16, int(util::round(r.height * resolution)));
  if (w != size->value.x || h != size->value.y) {
    size->value.set(w, h);
    frame.setSize(w, h);
    road.setSize(int(util::round(w * 0.4)), int(util::round(h * 0.4)));
    finished.setSize(w, h);
    present.texel->value.set(1.0 / w, 1.0 / h);
    corners.setSize(w >> 1, h >> 1);
    shafts.setSize((w + 3) / 4, (h + 3) / 4);
    smoothShafts.setSize(shafts.width, shafts.height);
    for (size_t i = 0; i < 5; i++) {
      const int a = std::max(2, w >> (i + 1)), b = std::max(2, h >> (i + 1));
      down[i]->setSize(a, b);
      if (i < 4) up[i]->setSize(a, b);
    }
  }
  camera.updateMatrixWorld();
  if (room) {
    r.prepare(*room, camera);
    r.render(*room, camera, &frame);
    develop(true);
    return;
  }
  r.prepare(scene, camera);
  pavement.rain->value = sky.climate.rain;
  // Everything shiny reflects a live picture of the street around the car, or
  // around the camera when the car is elsewhere.
  const bool close = car->position.distanceTo(camera.position) < 25, outside = car->visible, inside = cabin->visible;
  T::Vector3 around = close ? car->position : camera.position;
  around.y = std::max(1.18, close ? 1.18 : camera.position.y);
  car->visible = cabin->visible = false;
  hide(true);
  live.capture(scene, around, lean ? 4 : 2);
  car->visible = outside;
  // Reflects the camera across the road, or across the water when it is down on
  // it. Drawn with every frame, because a late one slides over the road.
  const bool afloat = camera.position.y < 0.9 && camera.position.x < EAST - 1.2 && camera.position.x > WEST + 1.2;
  T::Camera mirror = camera;
  mirror.position.y = 2 * (afloat ? WATER : 0) - mirror.position.y;
  T::Vector3 way = camera.direction();
  way.y *= -1;
  mirror.up = T::Vector3{0, 1, 0}.applyQuaternion(camera.quaternion);
  mirror.up.y *= -1;
  mirror.lookAt(mirror.position + way);
  mirror.updateMatrixWorld();
  pavement.project->value = water.mirrorProjection->value = mirror.projectionMatrix * mirror.matrixWorldInverse;
  street->visible = false;
  water.eye->value = camera.position;
  r.render(scene, mirror, &road);
  hide(false);
  street->visible = true;
  cabin->visible = inside;
  r.render(scene, camera, &frame);
  develop(false);
}
