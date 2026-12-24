#include "clouds.hpp"
#include "glsl/clouds.hpp"
#include "weather.hpp"

constexpr int BROAD = 1536, TALL = 400, COLUMNS = 24, ROWS = 8, TILES = COLUMNS * ROWS, SIZE3 = 128;
static const char* const vertex = "varying vec2 st;void main(){st=position.xy*.5+.5;gl_Position=vec4(position.xy,0.,1.);}";
static const T::Material::Look bare{.depthWrite = false, .depthTest = false, .fog = false};
const T::Ref<T::Tex> billows = T::ref<T::Tex>({});

Clouds::Clouds(SkyUniforms& uniforms) : u(uniforms) {
  auto volume = std::make_shared<T::Texture>();
  volume->width = volume->height = volume->layers = SIZE3;
  volume->volume = volume->repeatX = volume->repeatY = true;
  volume->mipmaps = false;
  auto slice = T::ref(0.0);
  auto maker = T::ShaderMaterial(vertex, glsl::shapes, {{"slice", slice}}, bare);
  for (int i = 0; i < SIZE3; i++) {
    slice->value = (i + 0.5) / SIZE3;
    T::renderer.pass(maker, std::make_unique<T::Target>(volume, i).get());
  }
  billows->value = volume;
  for (auto& sky : skies) {
    sky.target = std::make_shared<T::Target>(BROAD, TALL, T::Texture::half);
    sky.target->texture->repeatX = true;
    sky.target->texture->dirty = true;
  }
  brush = T::ShaderMaterial(vertex, glsl::march, {{"volume", billows}, {"light", light}, {"drift", drift}, {"cover", cover}, {"seconds", time}}, bare);
}
void Clouds::begin(double seconds) {
  tile = 0;
  Sky& sky = skies[next];
  sky.drift = wind;
  sky.sun = u.sunDir->value;
  sky.cover = cover->value = u.cover->value;
  light->value = glow;
  drift->value = wind;
  time->value = seconds;
}
void Clouds::work(int count) {
  const int w = BROAD / COLUMNS, h = TALL / ROWS;
  for (; count > 0 && tile < TILES; count--, tile++) {
    const int box[] = {tile % COLUMNS * w, tile / COLUMNS * h, w, h};
    T::renderer.pass(brush, skies[next].target.get(), box);
  }
}
void Clouds::turn() {
  const int was = before;
  before = after, after = next, next = was;
}
void Clouds::paint(double seconds, const T::Vector3& eye) {
  // The wind, and the driver's own travel, slide the clouds overhead.
  wind.set(eye.x + seconds * 26, eye.z + seconds * 7);
  // Cloud keeps its glow from below until the sun is well down. After that the
  // moon, opposite the sun, takes over.
  const T::Vector3 sun = u.sunDir->value;
  glow = sun;
  if (glow.y < -0.13)
    glow.negate();
  else
    glow.y = std::max(glow.y, 0.02);
  glow.normalize();
  // Somebody changed the hour, or travelled: paint the new sky at once.
  if (skies[after].cover < 0 || skies[after].sun.dot(sun) < 0.985 || skies[after].drift.distanceTo(wind) > 900) {
    begin(seconds);
    work(TILES);
    turn();
    begin(seconds);
    cut = true;
    if (T::renderer.warming) skies[after].cover = -1;
  } else {
    // Every other frame. The street capture takes the ones in between. New
    // weather gets a few tiles in every frame, so it is there in seconds.
    if (std::abs(skies[after].cover - u.cover->value) > 0.12)
      work(3);
    else if (++beat % 2) {
      // Thirty tiles a second however slow the computer is. Any later and the
      // sun has moved too far, and the whole sky has to be done at once.
      work(int(util::clamp(util::round((seconds - worked) * 30), 1, 4)));
      worked = seconds;
    }
    if (tile >= TILES) {
      turn();
      begin(seconds);
      cut = false;
    }
  }
  const Sky &a = skies[before], &b = skies[after];
  u.cloudsBefore->value = a.target->texture;
  u.cloudsAfter->value = b.target->texture;
  u.slipBefore->value.set(wind.x - a.drift.x, wind.y - a.drift.y);
  u.slipAfter->value.set(wind.x - b.drift.x, wind.y - b.drift.y);
  u.turn->value = cut ? 1 : double(tile) / TILES;
}
