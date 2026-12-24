#include "chunks.hpp"
#include "gl.hpp"
#include "graphics.hpp"
#include <chrono>
#include <deque>
#include <utility>
#include <cstdio>
#include <cstring>
#include <set>

namespace T {
Renderer renderer;
#ifdef CHECK
static void check(const char* where, const std::string& what = "") {
  static int told = 0;
  if (const GLenum e = glGetError(); e && told++ < 12) std::fprintf(stderr, "GL error %x at %s %s\n", e, where, what.c_str());
}
#else
#define check(...)
#endif

// ---- Pictures ----------------------------------------------------------------
struct Pixels {
  GLint inside;
  GLenum layout, type;
};
static Pixels pixelsOf(Texture::Format f) {
  switch (f) {
    case Texture::srgb:
      return {GL_SRGB8_ALPHA8, GL_RGBA, GL_UNSIGNED_BYTE};
    case Texture::red:
      return {GL_R8, GL_RED, GL_UNSIGNED_BYTE};
    case Texture::half:
      return {GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT};
    case Texture::floats:
      return {GL_RGBA32F, GL_RGBA, GL_FLOAT};
    case Texture::half3:
      return {GL_R11F_G11F_B10F, GL_RGB, GL_HALF_FLOAT};
    case Texture::depth:
      return {GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT};
    default:
      return {GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE};
  }
}
void Texture::use(int unit) {
  const GLenum kind = cube ? GL_TEXTURE_CUBE_MAP : volume ? GL_TEXTURE_3D : GL_TEXTURE_2D;
  glActiveTexture(GLenum(GL_TEXTURE0 + unit));
  if (!id) glGenTextures(1, &id);
  glBindTexture(kind, id);
  if (!dirty) return;
  dirty = false;
  const Pixels p = pixelsOf(format);
  const void* data = pixels.empty() ? nullptr : pixels.data();
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  int levels = 1;
  if (mipmaps)
    while ((std::max(width, height) >> levels) > 0) levels++;
  if (cube) {
    for (int level = 0; level < levels; level++)
      for (GLenum f = 0; f < 6; f++)
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + f, level, p.inside, std::max(1, width >> level), std::max(1, height >> level), 0, p.layout, p.type, nullptr);
  } else if (volume)
    glTexImage3D(kind, 0, p.inside, width, height, layers, 0, p.layout, p.type, data);
  else
    glTexImage2D(kind, 0, p.inside, width, height, 0, p.layout, p.type, data);
  if (mipmaps && data) glGenerateMipmap(kind);
  glTexParameteri(kind, GL_TEXTURE_MAX_LEVEL, mipmaps ? levels - 1 : 0);
  glTexParameteri(kind, GL_TEXTURE_MAG_FILTER, nearest ? GL_NEAREST : GL_LINEAR);
  glTexParameteri(kind, GL_TEXTURE_MIN_FILTER, nearest ? GL_NEAREST : mipmaps ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
  glTexParameteri(kind, GL_TEXTURE_WRAP_S, repeatX ? GL_REPEAT : GL_CLAMP_TO_EDGE);
  glTexParameteri(kind, GL_TEXTURE_WRAP_T, repeatY ? GL_REPEAT : GL_CLAMP_TO_EDGE);
  if (volume || cube) glTexParameteri(kind, GL_TEXTURE_WRAP_R, repeatX ? GL_REPEAT : GL_CLAMP_TO_EDGE);
  if (anisotropy > 1) glTexParameterf(kind, 0x84FE, float(anisotropy));
  if (compare) {
    glTexParameteri(kind, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTexParameteri(kind, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
  }
  // It lives in the graphics card now.
  if (!changing) std::vector<uint8_t>().swap(pixels);
}
Texture::~Texture() {
  if (id) glDeleteTextures(1, &id);
}

Target::Target(int w, int h, Texture::Format f, bool withDepth, int s, bool read) : width(w), height(h), samples(s), depth(withDepth), format(f), readDepth(read) { build(); }
Target::Target(const Tex& whole, int part, int level, bool withDepth)
    : width(std::max(1, whole->width >> level)), height(std::max(1, whole->height >> level)), texture(whole), depth(withDepth), format(whole->format), readDepth(false) {
  whole->use(0);
  glGenFramebuffers(1, &fbo);
  glBindFramebuffer(GL_FRAMEBUFFER, fbo);
  if (whole->cube)
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GLenum(GL_TEXTURE_CUBE_MAP_POSITIVE_X + part), whole->id, level);
  else
    glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, whole->id, level, part);
  if (!withDepth) return;
  glGenRenderbuffers(1, &softDepth);
  glBindRenderbuffer(GL_RENDERBUFFER, softDepth);
  glRenderbufferStorageMultisample(GL_RENDERBUFFER, 0, GL_DEPTH_COMPONENT24, width, height);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, softDepth);
}
Target::~Target() { drop(); }
void Target::setSize(int w, int h) {
  if (w == width && h == height) return;
  width = std::max(1, w), height = std::max(1, h);
  drop();
  build();
}
void Target::drop() {
  if (fbo) glDeleteFramebuffers(1, &fbo);
  if (soft) glDeleteFramebuffers(1, &soft);
  if (softColor) glDeleteRenderbuffers(1, &softColor);
  if (softDepth) glDeleteRenderbuffers(1, &softDepth);
  fbo = soft = softColor = softDepth = 0;
}
void Target::build() {
  auto fresh = [&](Tex& t, Texture::Format f) {
    if (!t) t = std::make_shared<Texture>(), t->mipmaps = false;
    t->width = width, t->height = height, t->format = f, t->dirty = true;
    t->use(0);
  };
  if (format != Texture::depth) fresh(texture, format);
  if (format == Texture::depth || readDepth) {
    if (!depthTexture)
      depthTexture = std::make_shared<Texture>(), depthTexture->mipmaps = false, depthTexture->nearest = format != Texture::depth, depthTexture->compare = format == Texture::depth;
    fresh(depthTexture, Texture::depth);
  }
  glGenFramebuffers(1, &fbo);
  glBindFramebuffer(GL_FRAMEBUFFER, fbo);
  if (texture)
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture->id, 0);
  else {
    const GLenum none = GL_NONE;
    glDrawBuffers(1, &none);
    glReadBuffer(GL_NONE);
  }
  if (depthTexture) glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthTexture->id, 0);
  auto store = [&](unsigned& id, GLenum inside, GLenum at) {
    glGenRenderbuffers(1, &id);
    glBindRenderbuffer(GL_RENDERBUFFER, id);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, inside, width, height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, at, GL_RENDERBUFFER, id);
  };
  if (samples) {
    glGenFramebuffers(1, &soft);
    glBindFramebuffer(GL_FRAMEBUFFER, soft);
    store(softColor, GLenum(pixelsOf(format).inside), GL_COLOR_ATTACHMENT0);
    if (depth) store(softDepth, GL_DEPTH_COMPONENT24, GL_DEPTH_ATTACHMENT);
  } else if (depth && !depthTexture)
    store(softDepth, GL_DEPTH_COMPONENT24, GL_DEPTH_ATTACHMENT);
  if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) std::fprintf(stderr, "A picture of %d x %d cannot be drawn into\n", width, height);
}
void Target::resolve() const {
  if (!soft) return;
  glBindFramebuffer(GL_READ_FRAMEBUFFER, soft);
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo);
  glBlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
  if (depthTexture) glBlitFramebuffer(0, 0, width, height, 0, 0, width, height, GL_DEPTH_BUFFER_BIT, GL_NEAREST);
}

// ---- Shaders -----------------------------------------------------------------
static std::map<std::string, int>& slots() {
  static std::map<std::string, int> s = {{"position", 0},
                                         {"normal", 1},
                                         {"uv", 2},
                                         {"color", 3},
                                         {"turnX", 4},
                                         {"turnY", 5},
                                         {"turnZ", 6},
                                         {"instanceColor", 7},
                                         // There are only sixteen, so shapes that are never the same one share them.
                                         {"row", 8},
                                         {"seed", 8},
                                         {"at", 8},
                                         {"look", 9},
                                         {"tip", 8},
                                         {"edge", 8},
                                         {"ink", 8},
                                         {"tone", 8},
                                         {"ownAt", 8},
                                         {"harmAt", 9},
                                         {"dent", 10},
                                         {"shade", 8},
                                         {"marks", 9},
                                         {"skinIndex", 10},
                                         {"skinWeight", 11},
                                         {"bone", 10},
                                         {"weight", 11},
                                         {"slot", 12}};
  return s;
}
static int slotOf(const std::string& name) {
  auto& s = slots();
  auto it = s.find(name);
  if (it != s.end()) return it->second;
  std::fprintf(stderr, "No place for %s\n", name.c_str());
  return s[name] = 13;
}
struct Program {
  GLuint id = 0;
  struct Slot {
    GLint at;
    int unit;
    Uniform value;
  };
  std::vector<Slot> own;
  GLuint shaders[2] = {}; // until the driver is done with them
  std::unique_ptr<Shader> waiting;
  bool mapped = false;
  GLint model = -1, transform = -1, diffuse = -1, emissive = -1, opacity = -1, roughness = -1, metalness = -1, clearcoat = -1, clearcoatRoughness = -1, alphaTest = -1,
        receives = -1, map = -1, bones = -1;
};
static std::map<std::string, GLuint> compiled;
static std::deque<GLuint> halves;
static void complain(GLuint shader) {
  GLint good;
  glGetShaderiv(shader, GL_COMPILE_STATUS, &good);
  if (good) return;
  char log[4000];
  glGetShaderInfoLog(shader, sizeof log, nullptr, log);
  std::fprintf(stderr, "Shader does not compile:\n%s\n", log);
  GLint size = 0;
  glGetShaderiv(shader, GL_SHADER_SOURCE_LENGTH, &size);
  std::string text(size_t(std::max(1, size)), 0);
  glGetShaderSource(shader, size, nullptr, text.data());
  int line = 1;
  std::string out = "1: ";
  for (char c : text) {
    out += c;
    if (c == '\n') out += std::to_string(++line) + ": ";
  }
  if (FILE* f = std::fopen("shader-error.txt", "w")) std::fputs(out.c_str(), f), std::fclose(f);
}
// Only starts it: asking how it went would make the driver stop and wait.
static GLuint build(const std::string& vertex, const std::string& fragment, GLuint* shaders) {
  const std::string key = vertex + "\1" + fragment;
  if (auto it = compiled.find(key); it != compiled.end()) return it->second;
  auto stage = [](GLenum kind, const std::string& text) {
    const GLuint s = glCreateShader(kind);
    const char* p = text.c_str();
    glShaderSource(s, 1, &p, nullptr);
    glCompileShader(s);
    return s;
  };
  const GLuint id = glCreateProgram(), v = stage(GL_VERTEX_SHADER, vertex), f = stage(GL_FRAGMENT_SHADER, fragment);
  glAttachShader(id, v);
  glAttachShader(id, f);
  for (auto& [name, slot] : slots()) glBindAttribLocation(id, GLuint(slot), name.c_str());
  // Joining the two halves waits for both. So that comes later while there are more to start.
  if (renderer.warming)
    halves.push_back(id);
  else
    glLinkProgram(id);
  shaders[0] = v, shaders[1] = f;
  renderer.programs++;
  return compiled[key] = id;
}
static void replaceAll(std::string& s, const std::string& a, const std::string& b) {
  for (size_t at = 0; (at = s.find(a, at)) != std::string::npos; at += b.size()) s.replace(at, a.size(), b);
}
// In how many ways a material can be used: as it is, in many copies, or on a skeleton.
enum Use { plain, instanced, skinned };
static int useOf(const Node& o) { return o.skeleton ? skinned : o.instanced ? instanced : plain; }
static std::shared_ptr<Program> compile(const Material& m, int use, bool depthOnly) {
  std::string define = "#version 330 core\nprecision highp float;\n";
  auto say = [&](bool on, const char* what) {
    if (on) define += std::string("#define ") + what + "\n";
  };
  const bool lit = m.kind <= Material::lambert, solid = m.kind <= Material::basic;
  say(use == instanced, "USE_INSTANCING");
  say(use == skinned, "USE_SKINNING");
  say(m.alphaTest > 0, "USE_ALPHATEST");
  Shader s;
  if (depthOnly) {
    s = {chunks::depthVertex, chunks::depthFragment, {}};
    if (m.onBeforeShadow) m.onBeforeShadow(s);
  } else if (solid) {
    s = {chunks::vertex, chunks::fragment, m.uniforms};
    say(m.kind <= Material::physical, "STANDARD");
    say(m.kind == Material::basic, "BASIC");
    say(m.clearcoat > 0, "USE_CLEARCOAT");
    say(!!m.map, "USE_MAP");
    say(m.vertexColors, "USE_COLOR");
    say(m.side == DoubleSide, "DOUBLE_SIDED");
    say(m.flat, "FLAT_SHADED");
    say(lit, "RECEIVES");
    if (m.onBeforeCompile) m.onBeforeCompile(s);
  } else if (m.kind == Material::sprite)
    s = {chunks::spriteVertex, chunks::spriteFragment, {}};
  else
    s = {m.vertexShader, m.fragmentShader, m.uniforms};
  say(m.fog, "USE_FOG");
  if (m.kind == Material::shader && use == instanced) {
    const size_t at = s.vertexShader.find("void main(){");
    if (at != std::string::npos) s.vertexShader.insert(at + 12, "instanceMatrix=transpose(mat4(turnX,turnY,turnZ,vec4(0.,0.,0.,1.)));");
  }
  // Markers nobody used.
  for (std::string* text : {&s.vertexShader, &s.fragmentShader})
    for (size_t at; (at = text->find("#include <")) != std::string::npos;) text->erase(at, text->find('>', at) - at + 1);
  auto p = std::make_shared<Program>();
  // Extra data per corner or per copy gets its place before anything is linked.
  for (size_t at = 0; (at = s.vertexShader.find("attribute ", at)) != std::string::npos;) {
    const size_t type = at + 10, end = s.vertexShader.find(';', at);
    for (size_t from = s.vertexShader.find(' ', type) + 1; from < end;) {
      const size_t to = std::min(end, s.vertexShader.find(',', from));
      slotOf(s.vertexShader.substr(from, to - from));
      from = to + 1;
    }
    at = end;
  }
  replaceAll(s.vertexShader, "flat varying", "flat out");
  replaceAll(s.fragmentShader, "flat varying", "flat in");
  p->id = build(define + chunks::frame + chunks::vertexHead + s.vertexShader, define + chunks::frame + chunks::fragmentHead + s.fragmentShader, p->shaders);
  p->mapped = !!m.map;
  p->waiting = std::make_unique<Shader>(std::move(s));
  return p;
}
static void finish(Program* p) {
  if (p->shaders[0]) {
    GLint good;
    glGetProgramiv(p->id, GL_LINK_STATUS, &good);
    if (!good) {
      for (GLuint s : p->shaders) complain(s);
      char log[4000];
      glGetProgramInfoLog(p->id, sizeof log, nullptr, log);
      std::fprintf(stderr, "Shader does not link:\n%s\n", log);
    }
    for (GLuint& s : p->shaders) glDeleteShader(std::exchange(s, 0));
  }
  const GLuint block = glGetUniformBlockIndex(p->id, "Frame");
  if (block != GL_INVALID_INDEX) glUniformBlockBinding(p->id, block, 0);
  const auto s = std::move(p->waiting);
  auto at = [&](const char* name) { return glGetUniformLocation(p->id, name); };
  p->model = at("modelMatrix"), p->transform = at("mapTransform"), p->diffuse = at("diffuse"), p->emissive = at("emissive"), p->opacity = at("opacity"),
  p->roughness = at("roughness"), p->metalness = at("metalness");
  p->clearcoat = at("clearcoat"), p->clearcoatRoughness = at("clearcoatRoughness"), p->alphaTest = at("alphaTest"), p->receives = at("receives"), p->map = at("map"),
  p->bones = at("bones");
  glUseProgram(p->id);
  glUniform1i(p->map, 0);
  const char* const fixed[] = {"shadowMap0", "shadowMap1", "shadowMap2", "envMap"};
  for (int i = 0; i < 4; i++) glUniform1i(at(fixed[i]), i + 1);
  int unit = 5;
  for (auto& [name, value] : s->uniforms) {
    const GLint where = at(name.c_str());
    if (where < 0) continue;
    const bool picture = std::holds_alternative<Ref<Tex>>(value);
    p->own.push_back({where, picture ? unit : -1, value});
    if (picture) glUniform1i(where, unit++);
  }
}

// ---- The current state, so nothing is set twice --------------------------------
static GLuint nowProgram = 0, nowArray = 0;
static int nowSide = -1, nowBlend = -1, nowWrite = -1, nowTest = -1, nowMirrored = -1;
static void toggle(GLenum what, bool on) { on ? glEnable(what) : glDisable(what); }
static void forget() {
  nowProgram = nowArray = 0;
  nowSide = nowBlend = nowWrite = nowTest = nowMirrored = -1;
}
static void setState(int side, int blend, bool write, bool test) {
  if (side != nowSide) {
    toggle(GL_CULL_FACE, side != DoubleSide);
    if (side != DoubleSide) glCullFace(side == FrontSide ? GL_BACK : GL_FRONT);
    nowSide = side;
  }
  if (blend != nowBlend) {
    toggle(GL_BLEND, blend >= 0);
    if (blend == NormalBlending)
      glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    else if (blend == AdditiveBlending)
      glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE, GL_ONE, GL_ONE);
    nowBlend = blend;
  }
  if (int(write) != nowWrite) glDepthMask(write), nowWrite = write;
  if (int(test) != nowTest) toggle(GL_DEPTH_TEST, test), nowTest = test;
}

// ---- Shapes --------------------------------------------------------------------
GeometryData::~GeometryData() {
  if (buffers[0]) glDeleteBuffers(5, buffers);
  for (auto& a : extra)
    if (a.buffer) glDeleteBuffers(1, &a.buffer);
  if (array) glDeleteVertexArrays(1, &array);
}
Node::~Node() {
  if (buffer) glDeleteBuffers(1, &buffer);
  if (some) glDeleteBuffers(1, &some);
  if (array) glDeleteVertexArrays(1, &array);
  for (auto& c : children) c->parent = nullptr;
}
static void feed(const GeometryData& g, int slot, GLuint buffer, int size, bool instanced = false) {
  (void)g;
  glBindBuffer(GL_ARRAY_BUFFER, buffer);
  glEnableVertexAttribArray(GLuint(slot));
  glVertexAttribPointer(GLuint(slot), size, GL_FLOAT, GL_FALSE, 0, nullptr);
  if (instanced) glVertexAttribDivisor(GLuint(slot), 1);
}
static void upload(GeometryData& g) {
  if (!g.dirty) {
    for (auto& a : g.extra)
      if (a.dirty) {
        a.dirty = false;
        glBindBuffer(GL_ARRAY_BUFFER, a.buffer);
        glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(a.data.size() * sizeof a.data[0]), a.data.data(), GL_DYNAMIC_DRAW);
      }
    return;
  }
  g.dirty = false;
  if (!g.buffers[0]) glGenBuffers(5, g.buffers);
  glBindVertexArray(0);
  nowArray = 0;
  auto put = [](GLenum kind, GLuint id, const auto& v) {
    glBindBuffer(kind, id);
    glBufferData(kind, GLsizeiptr(v.size() * sizeof v[0]), v.data(), GL_STATIC_DRAW);
  };
  put(GL_ARRAY_BUFFER, g.buffers[0], g.position);
  if (!g.normal.empty()) put(GL_ARRAY_BUFFER, g.buffers[1], g.normal);
  if (!g.uv.empty()) put(GL_ARRAY_BUFFER, g.buffers[2], g.uv);
  if (!g.color.empty()) put(GL_ARRAY_BUFFER, g.buffers[3], g.color);
  if (!g.index.empty()) put(GL_ELEMENT_ARRAY_BUFFER, g.buffers[4], g.index);
  for (auto& a : g.extra) {
    if (!a.buffer) glGenBuffers(1, &a.buffer);
    put(GL_ARRAY_BUFFER, a.buffer, a.data);
  }
}
static void describe(const GeometryData& g) {
  feed(g, 0, g.buffers[0], 3);
  if (!g.normal.empty()) feed(g, 1, g.buffers[1], 3);
  if (!g.uv.empty()) feed(g, 2, g.buffers[2], 2);
  if (!g.color.empty()) feed(g, 3, g.buffers[3], 3);
  for (auto& a : g.extra) feed(g, slotOf(a.name), a.buffer, a.size, a.instanced);
  if (!g.index.empty()) glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g.buffers[4]);
}
static void bind(Node& o) {
  GeometryData& g = *o.geometry.data;
  upload(g);
  GLuint& array = o.instanced || !o.only.empty() ? o.array : g.array;
  if (!array) {
    glGenVertexArrays(1, &array);
    glBindVertexArray(array);
    describe(g);
    if (!o.only.empty()) {
      glGenBuffers(1, &o.some);
      glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, o.some);
      glBufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(o.only.size() * 4), o.only.data(), GL_STATIC_DRAW);
    }
    if (o.instanced) {
      if (!o.buffer) glGenBuffers(1, &o.buffer);
      glBindBuffer(GL_ARRAY_BUFFER, o.buffer);
      for (int k = 0; k < 4; k++) {
        glEnableVertexAttribArray(GLuint(4 + k));
        glVertexAttribPointer(GLuint(4 + k), k < 3 ? 4 : 3, GL_FLOAT, GL_FALSE, 60, reinterpret_cast<const void*>(size_t(k) * 16));
        glVertexAttribDivisor(GLuint(4 + k), 1);
      }
    }
    nowArray = array;
  }
  if (o.instanced && o.instancesDirty) {
    glBindBuffer(GL_ARRAY_BUFFER, o.buffer);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(o.instances.size() * 4), o.instances.data(), GL_DYNAMIC_DRAW);
    o.instancesDirty = false;
  }
  if (nowArray != array) glBindVertexArray(nowArray = array);
}

// ---- Drawing ---------------------------------------------------------------------
struct FrameData {
  float projection[16], view[16], shadow[3][16], look[3][4], eye[4], sunColor[4], sunView[4], sky[4], ground[4], fog[4], lampAt[12][4], lampColor[12][4], lampWay[12][4],
      lampEdge[12][4], env[4];
};
static GLuint frameBuffer = 0;
static void put(float* to, const Matrix4& m) {
  for (int i = 0; i < 16; i++) to[i] = float(m.e[i]);
}
static void put(float* to, double a, double b, double c, double d = 0) { to[0] = float(a), to[1] = float(b), to[2] = float(c), to[3] = float(d); }
static void fill(Scene& s, const Vector3& eye, const Matrix4& view, const Matrix4& projection) {
  FrameData f{};
  put(f.projection, projection);
  put(f.view, view);
  for (int i = 0; i < 3; i++) {
    const Cascade& c = renderer.cascades[i];
    put(f.shadow[i], c.matrix);
    put(f.look[i], c.normalBias, c.bias, c.radius);
  }
  int n = 0;
  for (auto& l : s.lamps) {
    if (n == 12 || l->intensity <= 0) continue;
    put(f.lampAt[n], l->position.x, l->position.y, l->position.z, l->distance);
    put(f.lampColor[n], l->color.r * l->intensity, l->color.g * l->intensity, l->color.b * l->intensity, l->decay);
    put(f.lampWay[n], l->direction.x, l->direction.y, l->direction.z, l->angle > 0 ? std::cos(l->angle) : 0);
    f.lampEdge[n][0] = float(std::cos(l->angle * (1 - l->penumbra)));
    n++;
    if (l->shadows) f.env[1] = float(n);
  }
  put(f.eye, eye.x, eye.y, eye.z, n);
  put(f.sunColor, s.sunColor.r * s.sunIntensity, s.sunColor.g * s.sunIntensity, s.sunColor.b * s.sunIntensity);
  const Vector3& d = s.sunDirection;
  const double* e = view.e;
  put(f.sunView, e[0] * d.x + e[4] * d.y + e[8] * d.z, e[1] * d.x + e[5] * d.y + e[9] * d.z, e[2] * d.x + e[6] * d.y + e[10] * d.z);
  put(f.sky, s.sky.r * s.ambient, s.sky.g * s.ambient, s.sky.b * s.ambient);
  put(f.ground, s.ground.r * s.ambient, s.ground.g * s.ambient, s.ground.b * s.ambient);
  put(f.fog, s.fogColor.r, s.fogColor.g, s.fogColor.b, s.fogDensity);
  f.env[0] = s.environment ? float(s.environmentIntensity) : 0; // or the sky of the last scene would shine in this one
  if (!frameBuffer) glGenBuffers(1, &frameBuffer);
  glBindBuffer(GL_UNIFORM_BUFFER, frameBuffer);
  glBufferData(GL_UNIFORM_BUFFER, sizeof f, &f, GL_DYNAMIC_DRAW);
  glBindBufferBase(GL_UNIFORM_BUFFER, 0, frameBuffer);
}
static void setUniform(const Program::Slot& s) {
  if (auto p = std::get_if<Ref<double>>(&s.value))
    glUniform1f(s.at, float((*p)->value));
  else if (auto q = std::get_if<Ref<Vector2>>(&s.value))
    glUniform2f(s.at, float((*q)->value.x), float((*q)->value.y));
  else if (auto v = std::get_if<Ref<Vector3>>(&s.value))
    glUniform3f(s.at, float((*v)->value.x), float((*v)->value.y), float((*v)->value.z));
  else if (auto w = std::get_if<Ref<Vector4>>(&s.value))
    glUniform4f(s.at, float((*w)->value.x), float((*w)->value.y), float((*w)->value.z), float((*w)->value.w));
  else if (auto c = std::get_if<Ref<Color>>(&s.value))
    glUniform3f(s.at, float((*c)->value.r), float((*c)->value.g), float((*c)->value.b));
  else if (auto m = std::get_if<Ref<Matrix4>>(&s.value)) {
    float f[16];
    put(f, (*m)->value);
    glUniformMatrix4fv(s.at, 1, GL_FALSE, f);
  } else if (auto t = std::get_if<Ref<Tex>>(&s.value))
    if ((*t)->value) (*t)->value->use(s.unit);
}
static std::vector<GLuint> building; // started ahead of time
static const Program& useProgram(Material& m, int use, bool depthOnly) {
  auto& p = m.programs[depthOnly][use];
  if (!p || p->mapped != !!m.map) p = compile(m, use, depthOnly);
  if (renderer.warming) {
    if (p->waiting) building.push_back(p->id);
    return *p;
  }
  if (p->waiting) {
    while (!halves.empty()) glLinkProgram(halves.front()), halves.pop_front();
    finish(p.get()), nowProgram = 0;
  }
  if (nowProgram != p->id) glUseProgram(nowProgram = p->id);
  if (m.map && p->map >= 0) {
    m.map->use(0);
    glUniform4f(p->transform, float(m.map->repeat.x), float(m.map->repeat.y), float(m.map->offset.x), float(m.map->offset.y));
  } else
    glUniform4f(p->transform, 1, 1, 0, 0);
  if (p->alphaTest >= 0) glUniform1f(p->alphaTest, float(m.alphaTest));
  if (depthOnly) {
    for (auto& s : p->own) setUniform(s);
    return *p;
  }
  glUniform3f(p->diffuse, float(m.color.r), float(m.color.g), float(m.color.b));
  if (p->emissive >= 0) {
    const double k = m.emissiveIntensity;
    glUniform3f(p->emissive, float(m.emissive.r * k), float(m.emissive.g * k), float(m.emissive.b * k));
  }
  glUniform1f(p->opacity, float(m.opacity));
  glUniform1f(p->roughness, float(m.roughness));
  glUniform1f(p->metalness, float(m.metalness));
  if (p->clearcoat >= 0) glUniform1f(p->clearcoat, float(m.clearcoat)), glUniform1f(p->clearcoatRoughness, float(m.clearcoatRoughness));
  for (auto& s : p->own) setUniform(s);
  return *p;
}
struct Item {
  Node* node;
  Material* material;
  int start, count;
  double far;
};
static void drawItem(const Item& i, const Program& p) {
  if (renderer.warming) return;
  check("state");
  Node& o = *i.node;
  float f[16];
  put(f, o.skeleton ? Matrix4() : o.matrixWorld);
  glUniformMatrix4fv(p.model, 1, GL_FALSE, f);
  if (o.skeleton) {
    Skeleton& s = *o.skeleton;
    if (s.seen != renderer.frame) {
      s.seen = renderer.frame;
      for (size_t b = 0; b < s.bones.size(); b++) {
        const Matrix4 m = s.bones[b]->matrixWorld * s.inverses[b];
        for (size_t r = 0; r < 3; r++)
          for (size_t c = 0; c < 4; c++) s.rows[b * 3 + r][c] = float(m.e[c * 4 + r]);
      }
    }
    glUniform4fv(p.bones, GLsizei(s.bones.size() * 3), s.rows[0]);
  }
  // A mirrored part shows its corners the other way round.
  const double* e = o.matrixWorld.e;
  const bool mirrored = !o.skeleton && e[0] * (e[5] * e[10] - e[9] * e[6]) - e[4] * (e[1] * e[10] - e[9] * e[2]) + e[8] * (e[1] * e[6] - e[5] * e[2]) < 0;
  if (int(mirrored) != nowMirrored) glFrontFace(mirrored ? GL_CW : GL_CCW), nowMirrored = mirrored;
  bind(o);
  const GeometryData& g = *o.geometry.data;
  const void* from = reinterpret_cast<const void*>(size_t(i.start) * 4);
  const int many = o.instanced ? o.count : o.copies;
  if (many)
    g.index.empty() ? glDrawArraysInstanced(GL_TRIANGLES, i.start, i.count, many) : glDrawElementsInstanced(GL_TRIANGLES, i.count, GL_UNSIGNED_INT, from, many);
  else
    g.index.empty() && o.only.empty() ? glDrawArrays(GL_TRIANGLES, i.start, i.count) : glDrawElements(GL_TRIANGLES, i.count, GL_UNSIGNED_INT, from);
  check("draw", o.name);
  renderer.draws++;
  renderer.triangles += i.count / 3 * std::max(1, many);
}
template <class Use>
static void walk(Node& o, const Use& use) {
  if (!o.visible) return;
  if (o.geometry && !o.materials.empty() && (!o.instanced || o.count)) use(o);
  for (auto& c : o.children) walk(*c, use);
}
static void split(Node& o, double far, std::vector<Item>& items) {
  const GeometryData& g = *o.geometry.data;
  const int all = !o.only.empty() ? int(o.only.size()) : g.index.empty() ? o.geometry.count() : int(g.index.size());
  if (o.materials.size() == 1)
    items.push_back({&o, o.materials[0].get(), 0, all, far});
  else
    for (auto& part : g.groups)
      if (size_t(part.material) < o.materials.size() && o.materials[size_t(part.material)])
        items.push_back({&o, o.materials[size_t(part.material)].get(), part.start, part.count, far});
}
void Renderer::start() {
  float most = 0;
  glGetFloatv(0x84FF, &most);
  glDepthFunc(GL_LEQUAL);
  glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
  for (auto& c : cascades) c.map = std::make_shared<Target>(2048, 2048, Texture::depth, true);
}
void Renderer::prepare(Scene& scene, const Camera& camera) {
  forget();
  scene.root->updateMatrixWorld();
  frame++;
  if (!scene.shadows) return;
  static std::vector<Item> items;
  for (auto& c : cascades) {
    if (!c.needsUpdate) continue;
    c.matrix = Matrix4().compose({0.5, 0.5, 0.5}, {}, {0.5, 0.5, 0.5}) * c.projection * c.view;
    fill(scene, camera.position, c.view, c.projection);
    Frustum f;
    f.from(c.projection * c.view);
    items.clear();
    walk(*scene.root, [&](Node& o) {
      if (!o.castShadow) return;
      if (o.frustumCulled) {
        const Sphere s = o.around();
        if (!warming && !f.meets(s.center, s.radius)) return;
      }
      split(o, 0, items);
    });
    std::stable_sort(items.begin(), items.end(), [](const Item& a, const Item& b) { return a.material->order < b.material->order; });
    setState(FrontSide, -1, true, true);
    glBindFramebuffer(GL_FRAMEBUFFER, c.map->fbo);
    glViewport(0, 0, 2048, 2048);
    glClear(GL_DEPTH_BUFFER_BIT);
    const Material* was = nullptr;
    const Program* p = nullptr;
    int kind = -1;
    for (auto& i : items) {
      const Material& m = *i.material;
      if (m.transparent) continue;
      if (&m != was || kind != useOf(*i.node)) {
        p = &useProgram(*i.material, useOf(*i.node), true);
        setState(m.side == FrontSide ? BackSide : m.side == BackSide ? FrontSide : DoubleSide, -1, true, true);
        was = &m, kind = useOf(*i.node);
      }
      drawItem(i, *p);
    }
  }
}
bool Renderer::ready() const {
  // A few at a time, so that the loading screen keeps moving.
  using clock = std::chrono::steady_clock;
  for (const auto from = clock::now(); !halves.empty();) {
    glLinkProgram(halves.front()), halves.pop_front();
    if (clock::now() - from > std::chrono::milliseconds(12)) return false;
  }
  // A driver that cannot tell is asked for nothing, and waited for later.
  static const bool tells = [] {
    GLint n = 0;
    glGetIntegerv(GL_NUM_EXTENSIONS, &n);
    for (GLint i = 0; i < n; i++)
      if (const std::string name = reinterpret_cast<const char*>(glGetStringi(GL_EXTENSIONS, GLuint(i))); name.ends_with("_parallel_shader_compile")) return true;
    return false;
  }();
  if (!tells) return true;
  return std::all_of(building.begin(), building.end(), [](GLuint id) {
    GLint done = 1;
    glGetProgramiv(id, 0x91B1, &done); // GL_COMPLETION_STATUS
    return done;
  });
}
void Renderer::clear(const Target* target, const Color& c) {
  glBindFramebuffer(GL_FRAMEBUFFER, target ? target->soft ? target->soft : target->fbo : 0);
  glDepthMask(GL_TRUE);
  nowWrite = 1;
  glClearColor(float(c.r), float(c.g), float(c.b), 1);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}
void Renderer::render(Scene& scene, const Camera& camera, const Target* target, bool wipe) {
  const Vector3 eye = camera.matrixWorld.position();
  fill(scene, eye, camera.matrixWorldInverse, camera.projectionMatrix);
  Frustum f;
  f.from(camera.projectionMatrix * camera.matrixWorldInverse);
  static std::vector<Item> solid, clear;
  solid.clear(), clear.clear();
  walk(*scene.root, [&](Node& o) {
    double far = o.matrixWorld.position().distanceTo(eye);
    if (o.frustumCulled) {
      const Sphere s = o.around();
      if (!warming && !f.meets(s.center, s.radius)) return;
      far = s.center.distanceTo(eye) - s.radius;
    }
    split(o, far, o.materials[0] && o.materials[0]->transparent ? clear : solid);
  });
  std::sort(solid.begin(), solid.end(), [](const Item& a, const Item& b) {
    if (a.node->renderOrder != b.node->renderOrder) return a.node->renderOrder < b.node->renderOrder;
    if (a.material != b.material) return a.material->order < b.material->order;
    return a.far < b.far;
  });
  std::sort(clear.begin(), clear.end(),
            [](const Item& a, const Item& b) { return a.node->renderOrder != b.node->renderOrder ? a.node->renderOrder < b.node->renderOrder : a.far > b.far; });
  if (target) {
    glBindFramebuffer(GL_FRAMEBUFFER, target->soft ? target->soft : target->fbo);
    glViewport(0, 0, target->width, target->height);
  }
  if (wipe) {
    glDepthMask(GL_TRUE);
    nowWrite = 1;
    const Color c = scene.foggy ? scene.fogColor : Color(0, 0, 0);
    glClearColor(float(c.r), float(c.g), float(c.b), 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  }
  for (int i = 0; i < 3; i++) cascades[i].map->depthTexture->use(i + 1);
  if (scene.environment) scene.environment->use(4);
  for (auto* list : {&solid, &clear}) {
    const Material* was = nullptr;
    const Program* p = nullptr;
    int kind = -1;
    for (auto& i : *list) {
      const Material& m = *i.material;
      if (&m != was || kind != useOf(*i.node)) {
        p = &useProgram(*i.material, useOf(*i.node), false);
        setState(m.side, m.transparent ? int(m.blending) : -1, m.depthWrite, m.depthTest);
        if (m.polygonOffset)
          glEnable(GL_POLYGON_OFFSET_FILL), glPolygonOffset(float(m.polygonOffset), float(m.polygonOffset * 4));
        else
          glDisable(GL_POLYGON_OFFSET_FILL);
        was = &m, kind = useOf(*i.node);
      }
      if (p->receives >= 0) glUniform1f(p->receives, i.node->receiveShadow && scene.shadows);
      drawItem(i, *p);
    }
  }
  check("render");
  if (target) target->resolve();
  check("resolve");
}
void Renderer::pass(const Mat& m, const Target* target, const int* box) {
  static const Object3D triangle = Mesh(BufferGeometry({-1, -1, 0, 3, -1, 0, -1, 3, 0}, {}, {}, {0, 0, 1, 0, 0, 1, 0, 0, 1}), m);
  glBindFramebuffer(GL_FRAMEBUFFER, target ? target->fbo : 0);
  glViewport(0, 0, target ? target->width : width, target ? target->height : height);
  setState(DoubleSide, m->transparent ? int(m->blending) : -1, false, false);
  if (box) glEnable(GL_SCISSOR_TEST), glScissor(box[0], box[1], box[2], box[3]);
  drawItem({triangle.get(), m.get(), 0, 3, 0}, useProgram(*m, plain, false));
  if (box) glDisable(GL_SCISSOR_TEST);
}
void Renderer::quad(const Mat& m, const Target* target) {
  static const Object3D square = Mesh(BufferGeometry({-1, -1, 0, 1, -1, 0, 1, 1, 0, -1, 1, 0}, {0, 1, 2, 0, 2, 3}), m);
  glBindFramebuffer(GL_FRAMEBUFFER, target ? target->fbo : 0);
  glViewport(0, 0, target ? target->width : width, target ? target->height : height);
  setState(DoubleSide, int(m->blending), false, false);
  drawItem({square.get(), m.get(), 0, 6, 0}, useProgram(*m, plain, false));
}
static std::shared_ptr<Canvas> grab(GLuint from, int w, int h) {
  auto c = std::make_shared<Canvas>(w, h);
  const size_t row = size_t(w) * 4;
  std::vector<uint8_t> p(row * size_t(h));
  glBindFramebuffer(GL_FRAMEBUFFER, from);
  glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, p.data());
  for (size_t y = 0; y < size_t(h); y++) std::copy_n(&p[(size_t(h) - 1 - y) * row], row, &c->pixels[y * row]);
  return c;
}
std::shared_ptr<Canvas> Renderer::read(const Target& from) { return grab(from.fbo, from.width, from.height); }
std::shared_ptr<Canvas> Renderer::read() {
  auto c = grab(0, width, height);
  for (size_t i = 3; i < c->pixels.size(); i += 4) c->pixels[i] = 255;
  return c;
}
}
