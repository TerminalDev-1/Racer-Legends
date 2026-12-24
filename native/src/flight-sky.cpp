#include "flight-sky.hpp"
#include "glsl/flight-sky.hpp"
#include "../platform/platform.hpp"

// Repeat a deterministic volume of value noise. The graphics card interpolates
// eight neighbours per sample, including across the wrap seam.
static T::Tex weatherNoise() {
  constexpr int size = 64;
  auto t = std::make_shared<T::Texture>();
  t->width = t->height = t->layers = size;
  t->format = T::Texture::red;
  t->volume = t->repeatX = t->repeatY = true;
  t->mipmaps = false;
  t->pixels.resize(size * size * size);
  uint32_t seed = 7331;
  for (auto& p : t->pixels) seed = seed * 1664525u + 1013904223u, p = uint8_t(seed >> 24);
  return t;
}
FlightSky::FlightSky(const T::Vector3& sun, bool low) : solar(T::ref(sun)), saving(low) {
  weather->value = weatherNoise();
  const T::Uniforms uniforms{{"weather", weather}, {"seconds", seconds}, {"solar", solar},    {"eye", eye},       {"basis", basis},
                             {"lens", lens},       {"image", image},     {"depthMap", depth}, {"clouds", clouds}, {"clipRange", clip}};
  const std::string vertex = T::replaced(T::replaced(glsl::deckVertex, "uniform mat3 basis;", "uniform mat4 basis;"), "basis*vec3(", "mat3(basis)*vec3(");
  // The curve and the colours of the screen that three.js puts at the end.
  const std::string film =
      T::replaced(T::replaced(glsl::deckComposite, "#include <tonemapping_fragment>", "gl_FragColor.rgb=display(gl_FragColor.rgb);"), "#include <colorspace_fragment>", "");
  const std::string curve = R"(
  vec3 display(vec3 c){
    const mat3 into=mat3(vec3(.59719,.07600,.02840),vec3(.35458,.90834,.13383),vec3(.04823,.01566,.83777));
    const mat3 from=mat3(vec3(1.60475,-.10208,-.00327),vec3(-.53108,1.10813,-.07276),vec3(-.07367,-.00605,1.07602));
    c=into*(c*(1.12/.6));
    c=clamp(from*((c*(c+.0245786)-.000090537)/(c*(.983729*c+.4329510)+.238081)),0.,1.);
    return mix(pow(c,vec3(.41666))*1.055-.055,c*12.92,vec3(lessThanEqual(c,vec3(.0031308))));
  })";
  const T::Material::Look bare{.depthWrite = false, .depthTest = false, .fog = false};
  fog = T::ShaderMaterial(vertex, std::string("#define STEPS ") + (low ? "22" : "36") + glsl::deckShared + glsl::deckVolume, uniforms, bare);
  finish = T::ShaderMaterial(vertex, curve + glsl::deckShared + film, uniforms, bare);
}
void FlightSky::render(T::Scene& scene, T::Camera& camera, double time) {
  const int width = platform::width, height = platform::height;
  const double scale = std::min(0.66, std::sqrt((saving ? 96000. : 230400.) / (double(width) * height)));
  frame.setSize(width, height);
  deck.setSize(int(util::round(width * scale)), int(util::round(height * scale)));
  camera.aspect = double(width) / height;
  camera.updateProjectionMatrix();
  camera.updateMatrixWorld();
  T::renderer.width = width, T::renderer.height = height;
  T::renderer.prepare(scene, camera);
  T::renderer.render(scene, camera, &frame);
  const double half = std::tan(camera.fov * PI / 360);
  lens->value.set(half * camera.aspect, half);
  basis->value = camera.matrixWorld;
  eye->value = camera.position;
  clip->value.set(camera.near, camera.far);
  seconds->value = time;
  image->value = frame.texture;
  depth->value = frame.depthTexture;
  clouds->value = deck.texture;
  T::renderer.pass(fog, &deck);
  T::renderer.pass(finish, nullptr);
}
