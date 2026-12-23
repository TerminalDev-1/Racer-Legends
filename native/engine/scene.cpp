#include "graphics.hpp"
#include <cstdio>
#include <cstdlib>

namespace T {
Tex CanvasTexture(const Canvas& c, bool srgb, double anisotropy) {
  auto t = std::make_shared<Texture>();
  t->width = c.width, t->height = c.height;
  t->format = srgb ? Texture::srgb : Texture::rgba;
  t->anisotropy = anisotropy;
  // The first row of a texture is its lower edge.
  const size_t row = size_t(c.width) * 4;
  t->pixels.resize(c.pixels.size());
  for (size_t y = 0; y < size_t(c.height); y++) std::copy_n(&c.pixels[(size_t(c.height) - 1 - y) * row], row, &t->pixels[y * row]);
  return t;
}
Tex DataTexture(std::vector<uint8_t> pixels, int w, int h, Texture::Format format) {
  auto t = std::make_shared<Texture>();
  t->width = w, t->height = h, t->format = format;
  t->pixels = std::move(pixels);
  return t;
}
uint16_t toHalfFloat(double v) {
  const float f = float(util::clamp(v, -65504, 65504));
  uint32_t b;
  static_assert(sizeof b == sizeof f);
  std::copy_n(reinterpret_cast<const char*>(&f), 4, reinterpret_cast<char*>(&b));
  const uint32_t sign = b >> 16 & 0x8000, e = b >> 23 & 255, m = b & 0x7fffff;
  if (e < 103) return uint16_t(sign);
  if (e < 113) return uint16_t(sign | (((m | 0x800000) >> (126 - e)) + 0));
  return uint16_t(sign | ((e - 112) << 10) | m >> 13);
}
void patch(std::string& text, const std::string& from, const std::string& to) {
  const size_t at = text.find(from);
  if (at == std::string::npos) {
    std::fprintf(stderr, "Shader patch does not fit: %s\n", from.c_str());
    std::abort();
  }
  text.replace(at, from.size(), to);
}
std::string fillIn(std::string text, const std::vector<std::pair<std::string, std::string>>& values) {
  for (auto& [key, value] : values) {
    const std::string mark = "@{" + key + "}";
    for (size_t at = 0; (at = text.find(mark, at)) != std::string::npos; at += value.size()) text.replace(at, mark.size(), value);
  }
  if (const size_t at = text.find("@{"); at != std::string::npos) {
    std::fprintf(stderr, "Nothing to fill in for %s\n", text.substr(at, 60).c_str());
    std::abort();
  }
  return text;
}
std::string fixed(double v, int digits) {
  char t[64];
  std::snprintf(t, sizeof t, "%.*f", digits, v);
  return t;
}
static Mat make(Material::Kind kind, const Material::Look& l) {
  static int made = 0;
  auto m = std::make_shared<Material>();
  m->kind = kind;
  m->color = l.color, m->map = l.map, m->metalness = l.metalness, m->roughness = l.roughness, m->clearcoat = l.clearcoat, m->clearcoatRoughness = l.clearcoatRoughness;
  m->emissive = l.emissive, m->emissiveIntensity = l.emissiveIntensity, m->envMapIntensity = l.envMapIntensity, m->opacity = l.opacity, m->alphaTest = l.alphaTest,
  m->side = l.side, m->transparent = l.transparent, m->depthWrite = l.depthWrite, m->depthTest = l.depthTest;
  m->fog = l.fog, m->vertexColors = l.vertexColors, m->flat = l.flat, m->blending = l.blending, m->polygonOffset = l.polygonOffset;
  m->order = made++;
  return m;
}
Mat MeshStandardMaterial(const Material::Look& l) { return make(Material::standard, l); }
Mat MeshPhysicalMaterial(const Material::Look& l) { return make(Material::physical, l); }
Mat MeshLambertMaterial(const Material::Look& l) { return make(Material::lambert, l); }
Mat MeshBasicMaterial(const Material::Look& l) { return make(Material::basic, l); }
Mat SpriteMaterial(const Material::Look& l) {
  Mat m = make(Material::sprite, l);
  m->transparent = true;
  return m;
}
Mat ShaderMaterial(const std::string& vertex, const std::string& fragment, Uniforms uniforms, const Material::Look& l) {
  Mat m = make(Material::shader, l);
  m->vertexShader = vertex, m->fragmentShader = fragment, m->uniforms = std::move(uniforms);
  m->fog = false;
  return m;
}

Object3D Group() { return std::make_shared<Node>(); }
Object3D Mesh(const Geometry& g, const std::vector<Mat>& m) {
  auto o = Group();
  o->geometry = g, o->materials = m;
  return o;
}
Object3D Mesh(const Geometry& g, const Mat& m) { return Mesh(g, std::vector<Mat>{m}); }
Object3D InstancedMesh(const Geometry& g, const Mat& m, int count) {
  auto o = Mesh(g, m);
  o->instanced = true, o->count = count;
  o->instances.resize(size_t(count) * 15);
  for (int i = 0; i < count; i++) o->setMatrixAt(i, {}), o->setColorAt(i, {1, 1, 1});
  return o;
}
Object3D Sprite(const Mat& m) {
  static const Geometry quad = PlaneGeometry(1, 1);
  return Mesh(quad, m);
}
void Node::setMatrixAt(int i, const Matrix4& m) {
  float* f = &instances[size_t(i) * 15];
  for (int r = 0; r < 3; r++)
    for (int c = 0; c < 4; c++) f[r * 4 + c] = float(m.e[c * 4 + r]);
  instancesDirty = true;
}
void Node::setColorAt(int i, const Color& c) {
  float* f = &instances[size_t(i) * 15 + 12];
  f[0] = float(c.r), f[1] = float(c.g), f[2] = float(c.b);
  instancesDirty = true;
}
void Node::add(const Object3D& o) {
  if (o->parent) o->parent->remove(o);
  o->parent = this;
  children.push_back(o);
}
void Node::remove(const Object3D& o) {
  auto it = std::find(children.begin(), children.end(), o);
  if (it == children.end()) return;
  o->parent = nullptr;
  children.erase(it);
}
void Node::lookAt(double x, double y, double z) {
  // Objects turn their front to the target, unlike cameras.
  quaternion = Matrix4().lookAt({x, y, z}, position, {0, 1, 0}).turn();
  turned = true;
}
Matrix4 Node::local() const { return Matrix4().compose(position, turned ? quaternion : Quaternion().setFromEuler(rotation), scale); }
void Node::updateMatrixWorld() {
  if (still && placed) return;
  matrixWorld = parent ? parent->matrixWorld * local() : local();
  placed = true;
  for (auto& c : children)
    if (c->visible || !c->placed) c->updateMatrixWorld();
}
Matrix4& Node::updateWorldMatrix() { return matrixWorld = parent ? parent->updateWorldMatrix() * local() : local(); }
void Node::traverse(const std::function<void(Node&)>& each) {
  each(*this);
  for (auto& c : children) c->traverse(each);
}
Sphere Node::around() {
  Sphere s = skeleton ? skeleton->reach : geometry.bounds();
  if (instanced) {
    if (instancesDirty || spread.radius == 0) {
      Vector3 lo{INF, INF, INF}, hi{-INF, -INF, -INF};
      auto each = [&](auto use) {
        for (int i = 0; i < count; i++) {
          const float* f = &instances[size_t(i) * 15];
          double big = 0;
          for (int c = 0; c < 3; c++) big = std::max(big, double(f[c]) * f[c] + double(f[4 + c]) * f[4 + c] + double(f[8 + c]) * f[8 + c]);
          const Vector3 &c = s.center, p{f[0] * c.x + f[1] * c.y + f[2] * c.z + f[3], f[4] * c.x + f[5] * c.y + f[6] * c.z + f[7], f[8] * c.x + f[9] * c.y + f[10] * c.z + f[11]};
          use(p, std::sqrt(big) * s.radius);
        }
      };
      each([&](const Vector3& p, double r) {
        lo.set(std::min(lo.x, p.x - r), std::min(lo.y, p.y - r), std::min(lo.z, p.z - r));
        hi.set(std::max(hi.x, p.x + r), std::max(hi.y, p.y + r), std::max(hi.z, p.z + r));
      });
      spread.center = count ? (lo + hi) * 0.5 : Vector3{};
      spread.radius = 1e-6;
      each([&](const Vector3& p, double r) { spread.radius = std::max(spread.radius, p.distanceTo(spread.center) + r); });
    }
    s = spread;
  }
  return {s.center.clone().applyMatrix4(matrixWorld), s.radius * matrixWorld.maxScale()};
}
void Camera::lookAt(const Vector3& target) { quaternion = Matrix4().lookAt(position, target, up).turn(); }
void Camera::updateMatrixWorld() {
  matrixWorld.compose(position, quaternion, {1, 1, 1});
  matrixWorldInverse = matrixWorld;
  matrixWorldInverse.invert();
}
}
